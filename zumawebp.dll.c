/* zuma_anim.c - Sidecar DLL animated WebP background untuk Zuma Deluxe v1.0.0.1 (Tahap 3).
 *
 * Konvensi: levels/<id>/bg.webp  -> dimainkan sebagai background level <id>.
 *           Tanpa file itu, background asli TIDAK disentuh.
 * Uji cepat: letakkan "zuma_anim_force.webp" di folder game -> dipakai untuk SEMUA background.
 *
 * Hook (patch_anim_hook.py) memanggil Anim_PreDraw(Level*, Image*) sebelum DrawImage(background).
 * ID level dicari dengan memindai memori objek Level (dan objek yang ditunjuknya) untuk std::string
 * yang isinya = nama folder berisi bg.webp. Tidak ada offset ID yang ditebak; kalau tidak ketemu,
 * dump memori Level ditulis ke zumawebp.log supaya offset bisa dipastikan.
 *
 * Build (32-bit): lihat build_dll.txt
 */
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0501
#endif
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include "zumawebp_player.h"

#define VTBL_DDIMAGE          0x005039A4u
#define VTBL_MEMIMAGE         0x005034DCu
#define VA_MEMIMG_BITSCHANGED 0x00448390u   /* MemoryImage::BitsChanged */
#define VA_DDIMG_BITSCHANGED  0x0044CD10u   /* DDImage::BitsChanged (release mSurface) */
#define FORCE_FILE            "zuma_anim_force.webp"
#define LEVEL_SCAN_BYTES      0x200
#define RESOLVE_INTERVAL_MS   3000
#define MAX_SLOTS             64
#define LEVEL_SPRITE_LAYERS   5       /* list sprite di Level+8+k*12 (lihat Level::Load 0x00415B10) */

typedef void (__fastcall *BitsChangedFn)(void *img);

typedef struct {
    void       *level, *img;
    uint32_t   *bits;          /* bits yang terakhir kita tulis */
    WebpPlayer *player;        /* NULL = tidak ada animasi untuk slot ini */
    char        path[160];
    DWORD       resolved_at;
    int         used, dirty, is_sprite;
    unsigned    ticks;         /* berapa kali frame berganti (untuk log) */
} Slot;

static Slot g_slots[MAX_SLOTS];
static int  g_next_victim = 0;
static int  g_dumps = 0;

/* LOG: SELALU AKTIF -> zumawebp.log di folder exe (dikosongkan tiap game start).
 * Matikan dengan membuat file kosong "zumawebp_nolog.txt". Log ekstra-detail (dump memori dll) aktif bila
 * ada "zumawebp_debug.txt". Tiap baris diawali GetTickCount (ms). Dibuka-tutup per baris -> tetap utuh walau crash. */
static int  g_log_on = 0;
static int  g_verbose = 0;
static char g_log_path[MAX_PATH] = "zumawebp.log";
static const char *volatile g_stage = "init";   /* tahap terakhir; dicetak saat crash */

static void logf_(const char *fmt, ...)
{
    if (!g_log_on) return;
    FILE *f = fopen(g_log_path, "a");
    if (!f) return;
    fprintf(f, "[%8lu] ", (unsigned long)GetTickCount());
    va_list ap; va_start(ap, fmt); vfprintf(f, fmt, ap); va_end(ap);
    fputc('\n', f);
    fclose(f);
}

/* Tangkap crash (access violation dsb) yang terjadi di kode DLL ini atau di Zuma.exe, bukan yang disebabkan
 * IsBadReadPtr (alamat fault-nya di kernel32 -> diabaikan). Hanya mencatat, lalu biarkan handler game jalan. */
static LONG CALLBACK veh_(PEXCEPTION_POINTERS ep)
{
    DWORD code = ep->ExceptionRecord->ExceptionCode;
    if (code != 0xC0000005 && code != 0xC000001D && code != 0xC0000094 && code != 0xC00000FD &&
        code != 0xC0000096 && code != 0xC0000374 && code != 0xC0000409) return EXCEPTION_CONTINUE_SEARCH;
    MEMORY_BASIC_INFORMATION mbi;
    void *addr = ep->ExceptionRecord->ExceptionAddress;
    if (!VirtualQuery(addr, &mbi, sizeof mbi)) return EXCEPTION_CONTINUE_SEARCH;
    HMODULE self = NULL, exe = GetModuleHandleA(NULL);
    extern IMAGE_DOS_HEADER __ImageBase;
    self = (HMODULE)&__ImageBase;
    if (mbi.AllocationBase != (void *)self && mbi.AllocationBase != (void *)exe) return EXCEPTION_CONTINUE_SEARCH;
    static LONG n = 0;
    if (InterlockedIncrement(&n) > 6) return EXCEPTION_CONTINUE_SEARCH;
    logf_("CRASH code=%08lX addr=%p (%s+0x%lX) stage=%s", (unsigned long)code, addr,
          mbi.AllocationBase == (void *)self ? "zumawebp.dll" : "Zuma.exe",
          (unsigned long)((uint8_t *)addr - (uint8_t *)mbi.AllocationBase), g_stage);
    if (code == 0xC0000005 && ep->ExceptionRecord->NumberParameters >= 2)
        logf_("CRASH detail: %s address %p", ep->ExceptionRecord->ExceptionInformation[0] ? "write" : "read",
              (void *)ep->ExceptionRecord->ExceptionInformation[1]);
    logf_("CRASH regs eip=%08lX esp=%08lX ebp=%08lX eax=%08lX ecx=%08lX edx=%08lX esi=%08lX edi=%08lX",
          ep->ContextRecord->Eip, ep->ContextRecord->Esp, ep->ContextRecord->Ebp, ep->ContextRecord->Eax,
          ep->ContextRecord->Ecx, ep->ContextRecord->Edx, ep->ContextRecord->Esi, ep->ContextRecord->Edi);
    return EXCEPTION_CONTINUE_SEARCH;
}

/* WebP bisa punya alpha. Background level adalah lapisan paling bawah dan Zuma tidak membersihkan layar
 * sebelum menggambarnya, jadi piksel transparan dikomposit di atas HITAM (alpha benar, bukan RGB mentah). */
static uint32_t flat(uint32_t p)
{
    uint32_t a = p >> 24;
    if (a == 255) return p;
    uint32_t r = (((p >> 16) & 0xFF) * a + 127) / 255;
    uint32_t g = (((p >> 8)  & 0xFF) * a + 127) / 255;
    uint32_t b = (( p        & 0xFF) * a + 127) / 255;
    return 0xFF000000u | (r << 16) | (g << 8) | b;
}

static int is_idchar(unsigned c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
}

static int file_exists(const char *p)
{
    DWORD a = GetFileAttributesA(p);
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

/* s[0..n) adalah nama folder level? Jika levels/<s>/bg.webp ada -> isi path_out. */
static int try_candidate(const char *s, size_t n, char *path_out, size_t cap)
{
    if (n < 1 || n > 48) return 0;
    for (size_t i = 0; i < n; i++) if (!is_idchar((unsigned char)s[i])) return 0;
    char path[160];
    _snprintf(path, sizeof path, "levels/%.*s/bg.webp", (int)n, s);
    path[sizeof path - 1] = 0;
    if (!file_exists(path)) return 0;
    _snprintf(path_out, cap, "%s", path);
    path_out[cap - 1] = 0;
    return 1;
}

/* Cek apakah file .webp ada untuk path dasar 'base' (bisa sudah berakhiran .webp atau belum).
 * Jika ada, salin ke path_out dan return 1. */
static int check_webp_candidate(const char *base, char *path_out, size_t cap)
{
    char tmp[300];
    size_t len = strlen(base);
    if (len == 0 || len >= sizeof(tmp) - 6) return 0;

    /* 1. Jika sudah berakhiran .webp */
    if (len >= 5 && _strnicmp(base + len - 5, ".webp", 5) == 0) {
        if (file_exists(base)) {
            _snprintf(path_out, cap, "%s", base);
            path_out[cap - 1] = 0;
            return 1;
        }
        _snprintf(tmp, sizeof(tmp), "levels/%s", base);
        tmp[sizeof(tmp) - 1] = 0;
        if (file_exists(tmp)) {
            _snprintf(path_out, cap, "%s", tmp);
            path_out[cap - 1] = 0;
            return 1;
        }
        return 0;
    }

    /* 2. Coba tambahkan .webp */
    _snprintf(tmp, sizeof(tmp), "%s.webp", base);
    tmp[sizeof(tmp) - 1] = 0;
    if (file_exists(tmp)) {
        _snprintf(path_out, cap, "%s", tmp);
        path_out[cap - 1] = 0;
        return 1;
    }

    _snprintf(tmp, sizeof(tmp), "levels/%s.webp", base);
    tmp[sizeof(tmp) - 1] = 0;
    if (file_exists(tmp)) {
        _snprintf(path_out, cap, "%s", tmp);
        path_out[cap - 1] = 0;
        return 1;
    }

    return 0;
}

/* s[0..n) adalah path (mengandung '/' atau '\\'), mis. "levels/spiral/bg" atau "levels/spiral/bg.webp"
 * atau "levels/spiral/bg.png" persis seperti yang tertulis di levels.xml / memori Level */
static int try_explicit_path(const char *s, size_t n, char *path_out, size_t cap)
{
    if (n < 3 || n > 200) return 0;
    char t[260];
    int has_sep = 0;
    for (size_t i = 0; i < n; i++) {
        unsigned char ch = (unsigned char)s[i];
        if (ch < 0x20 || ch >= 0x7F) return 0;
        if (ch == '\\') ch = '/';
        if (ch == '/') has_sep = 1;
        t[i] = (char)ch;
    }
    t[n] = 0;
    if (!has_sep) return 0;

    /* Cek langsung atau dengan penambahan .webp */
    if (check_webp_candidate(t, path_out, cap)) return 1;

    /* Jika ada ekstensi lain (.png, .jpg, dll), kupas dan coba .webp */
    char *last_slash = strrchr(t, '/');
    char *dot = strrchr(last_slash ? last_slash : t, '.');
    if (dot && dot != (last_slash ? last_slash + 1 : t)) {
        *dot = 0;
        if (check_webp_candidate(t, path_out, cap)) return 1;
    }

    return 0;
}

/* std::string (layout MSVC: buf[16]/ptr @+0, size @+0x10, reserve @+0x14) di offset off dalam objek o.
 * Return pointer ke karakter (atau NULL jika bukan string yang valid) dan isi *psize. */
static const char *string_at(const uint8_t *o, size_t len, size_t off, uint32_t *psize)
{
    if (off + 0x18 > len) return NULL;
    uint32_t size = *(const uint32_t *)(o + off + 0x10);
    uint32_t res  = *(const uint32_t *)(o + off + 0x14);
    if (size < 1 || size > res) return NULL;
    if (res == 15) {
        if (o[off + size] != 0) return NULL;
        *psize = size;
        return (const char *)(o + off);
    }
    if (res > 15 && res < 0x10000) {
        uintptr_t p = *(const uintptr_t *)(o + off);
        if (p < 0x10000 || IsBadReadPtr((void *)p, size + 1)) return NULL;
        if (((const char *)p)[size] != 0) return NULL;
        *psize = size;
        return (const char *)p;
    }
    return NULL;
}

/* mode 0 = cari path .webp eksplisit (sumber paling pasti: nilai image= dari levels.xml)
 * mode 1 = cari nama folder level (id) yang punya levels/<id>/bg.webp */
static int scan_object(const uint8_t *o, size_t len, int mode, char *path_out, size_t cap, size_t *off_out)
{
    for (size_t off = 0; off + 0x18 <= len; off += 4) {
        uint32_t size;
        const char *s = string_at(o, len, off, &size);
        if (!s) continue;
        if (mode == 0 ? try_explicit_path(s, size, path_out, cap) : try_candidate(s, size, path_out, cap)) {
            if (off_out) *off_out = off;
            return 1;
        }
    }
    return 0;
}

static char g_how[64];   /* dari mana path terakhir ditemukan (untuk log) */

/* Urutan prioritas (dari paling tepercaya):
 *   1. path .webp eksplisit langsung di objek Level
 *   2. id level langsung di objek Level
 *   3. path .webp eksplisit di objek yang ditunjuk Level
 *   4. id di objek yang ditunjuk Level  (PALING RAWAN SALAH: objek bersama bisa memuat id level lain)
 * Sebelumnya urutannya campur: id dari objek yang ditunjuk bisa menang atas id milik Level sendiri. */
static int find_bg_path(const void *level, char *path_out, size_t cap)
{
    if (file_exists(FORCE_FILE)) { _snprintf(path_out, cap, "%s", FORCE_FILE); path_out[cap - 1] = 0; _snprintf(g_how, sizeof g_how, "force-file"); return 1; }
    if (!level || IsBadReadPtr(level, LEVEL_SCAN_BYTES)) return 0;
    const uint8_t *lv = (const uint8_t *)level;
    size_t off = 0;
    int mode;
    for (mode = 0; mode < 2; mode++)
        if (scan_object(lv, LEVEL_SCAN_BYTES, mode, path_out, cap, &off)) {
            _snprintf(g_how, sizeof g_how, "level+0x%X %s", (unsigned)off, mode ? "id" : "xml-path");
            return 1;
        }
    for (mode = 0; mode < 2; mode++) {
        for (size_t po = 0; po + 4 <= LEVEL_SCAN_BYTES; po += 4) {      /* satu tingkat pointer */
            uintptr_t p = *(const uintptr_t *)(lv + po);
            if (p < 0x10000 || p >= 0x7FFF0000 || (p & 3)) continue;
            if (IsBadReadPtr((void *)p, LEVEL_SCAN_BYTES)) continue;
            if (scan_object((const uint8_t *)p, LEVEL_SCAN_BYTES, mode, path_out, cap, &off)) {
                _snprintf(g_how, sizeof g_how, "level+0x%X->+0x%X %s", (unsigned)po, (unsigned)off, mode ? "id" : "xml-path");
                return 1;
            }
        }
    }
    return 0;
}

static void dump_level(const uint8_t *lv)
{
    if (!g_log_on || !g_verbose || g_dumps++ >= 4 || !lv || IsBadReadPtr(lv, LEVEL_SCAN_BYTES)) return;
    FILE *f = fopen(g_log_path, "a");
    if (!f) return;
    fprintf(f, "NOID level dump @%p:\n", (const void *)lv);
    for (int r = 0; r < LEVEL_SCAN_BYTES; r += 16) {
        fprintf(f, "  +%03X:", r);
        for (int i = 0; i < 16; i++) fprintf(f, " %02X", lv[r + i]);
        fputc('\n', f);
    }
    fclose(f);
}

static Slot *get_slot(void *level, void *img)
{
    for (int i = 0; i < MAX_SLOTS; i++)
        if (g_slots[i].used && g_slots[i].level == level && g_slots[i].img == img) return &g_slots[i];
    Slot *s = &g_slots[g_next_victim];
    g_next_victim = (g_next_victim + 1) % MAX_SLOTS;
    if (s->player) wp_close(s->player);
    memset(s, 0, sizeof *s);
    s->used = 1; s->level = level; s->img = img;
    return s;
}

/* ---- Registry gambar .webp yang dimuat lewat Anim_LoadImage ----
 * Game memuat bg level lewat GetImage("levels/<id>/bg.webp") -> kita tahu PERSIS file mana yang dipakai.
 * Game lalu menyalin pikselnya ke DDImage level (Image asli dibuang). Di PreDraw kita cocokkan isi piksel
 * DDImage (masih frame pertama) dengan hash yang dicatat di sini -> path pasti, tanpa menebak offset Level. */
#define MAX_LOADED 64
#define NSAMPLES   256
#define MATCH_TOL  4          /* toleransi per-channel: game mengubah piksel ~ (c*255)>>8 saat menyalin ke DDImage */
/* Sampel = NSAMPLES piksel OPAQUE (alpha 255) yang tersebar merata di file aslinya, disimpan bersama indeksnya.
 * (Versi lama mengambil piksel di posisi tetap lalu membuang yang transparan: pada SPRITE yang sebagian besar
 *  transparan, sampel opaque < 8 -> dianggap "tidak cukup bukti" -> sprite tidak pernah ketemu -> tetap still.) */
typedef struct { char path[160]; int w, h; uint32_t seq; int n; uint32_t idx[NSAMPLES]; uint32_t val[NSAMPLES]; } Loaded;
static Loaded g_loaded[MAX_LOADED];
static int    g_loaded_n = 0;      /* jumlah terisi (maks MAX_LOADED) */
static int    g_loaded_next = 0;
static uint32_t g_seq = 0;

static int sample_opaque(const uint32_t *p, size_t n, uint32_t *idx, uint32_t *val)
{
    size_t cnt = 0, i;
    for (i = 0; i < n; i++) if ((p[i] >> 24) == 0xFF) cnt++;
    if (!cnt) return 0;
    size_t take = cnt < NSAMPLES ? cnt : NSAMPLES, seen = 0, k = 0;
    for (i = 0; i < n && k < take; i++) {
        if ((p[i] >> 24) != 0xFF) continue;
        if ((size_t)((uint64_t)k * cnt / take) == seen) { idx[k] = (uint32_t)i; val[k] = p[i]; k++; }
        seen++;
    }
    return (int)k;
}

/* Bandingkan sampel registry dengan piksel DDImage pada indeks yang sama (hanya RGB, toleransi MATCH_TOL).
 * Sedikit yang meleset itu wajar: Sprite ber-pri negatif digambar game langsung ke bitmap background. */
static int sample_bad(const Loaded *L, const uint32_t *bits)
{
    int bad = 0;
    for (int k = 0; k < L->n; k++) {
        uint32_t b = bits[L->idx[k]], a = L->val[k];
        for (int sh = 0; sh <= 16; sh += 8) {
            int d = (int)((a >> sh) & 0xFF) - (int)((b >> sh) & 0xFF);
            if (d < 0) d = -d;
            if (d > MATCH_TOL) { bad++; break; }
        }
    }
    return bad;
}

static void register_loaded(const char *path, int w, int h, const uint32_t *pix)
{
    int k;
    for (k = 0; k < g_loaded_n; k++)                      /* file yang sama: perbarui entri (bisa berubah isinya) */
        if (strcmp(g_loaded[k].path, path) == 0) break;
    if (k == g_loaded_n) {
        k = g_loaded_next; g_loaded_next = (g_loaded_next + 1) % MAX_LOADED;
        if (g_loaded_n < MAX_LOADED) g_loaded_n++;
    }
    _snprintf(g_loaded[k].path, sizeof g_loaded[k].path, "%s", path);
    g_loaded[k].path[sizeof g_loaded[k].path - 1] = 0;
    g_loaded[k].w = w; g_loaded[k].h = h; g_loaded[k].seq = ++g_seq;
    g_loaded[k].n = sample_opaque(pix, (size_t)w * (size_t)h, g_loaded[k].idx, g_loaded[k].val);
    logf_("REGISTRY +%s %dx%d opaque-samples=%d", path, w, h, g_loaded[k].n);
}

static void log_registry(int w, int h)
{
    for (int k = 0; k < g_loaded_n; k++)
        logf_("  registry[%d] %s %dx%d n=%d %s", k, g_loaded[k].path, g_loaded[k].w, g_loaded[k].h, g_loaded[k].n,
              (g_loaded[k].w == w && g_loaded[k].h == h) ? "<- ukuran sama" : "");
}

/* strict: <= 1/8 sampel boleh meleset. Sprite yang gagal strict dicoba lagi longgar (<= 1/2) sebagai cadangan. */
static int match_loaded(const uint32_t *bits, int w, int h, int is_sprite, char *path_out, size_t cap)
{
    if (!g_loaded_n || !bits) return 0;
    for (int pass = 0; pass < (is_sprite ? 2 : 1); pass++) {
        int best = -1, best_bad = 1 << 30;
        for (int k = 0; k < g_loaded_n; k++) {
            if (g_loaded[k].w != w || g_loaded[k].h != h || g_loaded[k].n < 1) continue;
            int bad = sample_bad(&g_loaded[k], bits);
            if (bad < best_bad || (bad == best_bad && best >= 0 && g_loaded[k].seq > g_loaded[best].seq)) { best_bad = bad; best = k; }
        }
        if (best < 0) break;
        int n = g_loaded[best].n;
        if (pass == 0 ? best_bad * 8 <= n : best_bad * 2 <= n) {
            _snprintf(path_out, cap, "%s", g_loaded[best].path); path_out[cap - 1] = 0;
            _snprintf(g_how, sizeof g_how, "loader-match%s bad=%d/%d", pass ? "-loose" : "", best_bad, n);
            return 1;
        }
    }
    {
        static int miss_logged = 0;
        if (miss_logged++ < 8) {
            logf_("MATCH-MISS %s %dx%d registry=%d", is_sprite ? "sprite" : "bg", w, h, g_loaded_n);
            log_registry(w, h);
        }
    }
    return 0;
}

static void resolve_slot(Slot *s, DWORD now, const uint32_t *bits, int w, int h)
{
    char path[160];
    s->resolved_at = now ? now : 1;
    if (s->player) return;                       /* sudah punya animasi: jangan resolve ulang (hindari ganti file) */
    int found = 0;
    if (!file_exists(FORCE_FILE)) found = match_loaded(bits, w, h, s->is_sprite, path, sizeof path);   /* 1. pasti: dari loader */
    if (!found && !s->is_sprite) found = find_bg_path(s->level, path, sizeof path);   /* 2. cadangan: scan Level (bg saja, sprite jangan ketuker bg) */
    if (!found) {
        static int logged_noid = 0;              /* level tanpa bg.webp juga lewat sini (normal) */
        if (logged_noid++ < 6) logf_("NOID level=%p img=%p (bukan level webp / tidak ketemu)", s->level, s->img);
        return;
    }

    WebpPlayer *np = wp_open(path);
    if (!np) {
        if (strcmp(path, s->path) != 0) logf_("OPEN-FAIL %s : %s", path, wp_last_error());
        _snprintf(s->path, sizeof s->path, "%s", path);
        return;
    }
    s->player = np;
    _snprintf(s->path, sizeof s->path, "%s", path);
    s->dirty = 1;
    logf_("OPEN %s %dx%d frames=%u level=%p img=%p via=%s", path, wp_width(np), wp_height(np), wp_frame_count(np), s->level, s->img, g_how);
}

static void blit(uint32_t *dst, int dw, int dh, const uint32_t *src, int sw, int sh, int keep_alpha)
{
    if (sw == dw && sh == dh) {
        size_t n = (size_t)dw * (size_t)dh;
        for (size_t i = 0; i < n; i++) dst[i] = keep_alpha ? src[i] : flat(src[i]);   /* bg: komposit di atas hitam; sprite: alpha asli */
        return;
    }
    for (int y = 0; y < dh; y++) {
        const uint32_t *srow = src + (size_t)((int64_t)y * sh / dh) * sw;
        uint32_t *drow = dst + (size_t)y * dw;
        for (int x = 0; x < dw; x++) {
            uint32_t p = srow[(int64_t)x * sw / dw];
            drow[x] = keep_alpha ? p : flat(p);
        }
    }
}

__declspec(dllexport) void __cdecl Anim_LevelLoad(const char *level_id, void *dd_image)
{
    (void)level_id; (void)dd_image;   /* tidak dipakai: ID level dicari lewat Level* */
}

/* ---- Loader .webp: dipanggil dari cave di GetImage (0x0049A660) ---- */
#define VA_OPERATOR_NEW  0x004D1910u   /* operator new(uint) milik game (heap CRT game) */
#define VA_IMAGE_CTOR    0x00499660u   /* ImageLib::Image::Image() - fastcall, ecx=this */
typedef void *(__cdecl *GameNewFn)(unsigned);
typedef void  (__fastcall *ImageCtorFn)(void *self);

static int resolve_webp_path(const char *name, char *out, size_t cap)
{
    char t[300];
    size_t i;
    for (i = 0; name[i] && i < sizeof t - 1; i++) t[i] = (name[i] == '\\') ? '/' : name[i];
    t[i] = 0;

    /* 1. Prioritas Utama: Cek apakah ada file .webp untuk path ini (misal bg.webp, atau input + .webp) */
    if (check_webp_candidate(t, out, cap)) return 1;

    /* 2. Jika nama memiliki ekstensi lain (misal .png, .jpg, .bmp, .img), kupas ekstensi dan coba .webp */
    char *last_slash = strrchr(t, '/');
    char *dot = strrchr(last_slash ? last_slash : t, '.');
    if (dot && dot != (last_slash ? last_slash + 1 : t)) {
        *dot = 0;
        if (check_webp_candidate(t, out, cap)) return 1;
    }

    /* 3. Jika nama berupa "levels/<folder>/<name>" dan <name> == <folder> (misal levels/spiral/spiral),
     *    cek apakah ada "levels/<folder>/bg.webp" sebagai background */
    if (last_slash && last_slash > t) {
        char folder[120];
        const char *folder_start = t;
        if (_strnicmp(t, "levels/", 7) == 0) folder_start = t + 7;
        size_t flen = (size_t)(last_slash - folder_start);
        if (flen > 0 && flen < sizeof(folder)) {
            memcpy(folder, folder_start, flen);
            folder[flen] = 0;
            const char *file_part = last_slash + 1;
            if (_stricmp(file_part, folder) == 0 || _stricmp(file_part, "bg") == 0) {
                char bgpath[260];
                _snprintf(bgpath, sizeof(bgpath), "levels/%s/bg.webp", folder);
                bgpath[sizeof(bgpath) - 1] = 0;
                if (file_exists(bgpath)) {
                    _snprintf(out, cap, "%s", bgpath);
                    out[cap - 1] = 0;
                    return 1;
                }
            }
        }
    }

    /* 4. Nama polos tanpa folder (misal "bg" atau "bg.webp"): cari di levels/<folder>/ */
    if (!last_slash) {
        WIN32_FIND_DATAA fd;
        HANDLE h = FindFirstFileA("levels/*", &fd);
        if (h != INVALID_HANDLE_VALUE) {
            do {
                if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != '.') {
                    char candidate[300];
                    _snprintf(candidate, sizeof(candidate), "levels/%s/%s", fd.cFileName, t);
                    candidate[sizeof(candidate) - 1] = 0;
                    if (check_webp_candidate(candidate, out, cap)) {
                        FindClose(h);
                        return 1;
                    }
                }
            } while (FindNextFileA(h, &fd));
            FindClose(h);
        }
    }

    return 0;
}

/* str = std::string* milik game (MSVC7.1): buf/ptr @+4, size @+0x14, reserve @+0x18.
 * Return ImageLib::Image* (16 byte: vtbl, w, h, bits ARGB) atau NULL -> game lanjut ke loader asli. */
__declspec(dllexport) void * __cdecl Anim_LoadImage(const uint8_t *str, char alpha)
{
    (void)alpha;
    g_stage = "Anim_LoadImage";
    if (!str || IsBadReadPtr(str, 0x1C)) return NULL;
    uint32_t size = *(const uint32_t *)(str + 0x14);
    uint32_t res  = *(const uint32_t *)(str + 0x18);
    if (size < 1 || size > 255 || size > res) return NULL;
    const char *s = (res < 0x10) ? (const char *)(str + 4) : *(const char **)(str + 4);
    if (!s || IsBadReadPtr(s, size)) return NULL;

    char name[260];
    if (size >= sizeof name) return NULL;
    memcpy(name, s, size); name[size] = 0;

    char path[300];
    if (!resolve_webp_path(name, path, sizeof path)) return NULL; /* bukan .webp / file tidak ada -> fallback ke loader asli Zuma */

    logf_("LOADIMG request: %s -> %s", name, path);
    WebpPlayer *p = wp_open(path);
    if (!p) { logf_("LOADIMG-OPEN-FAIL %s : %s", path, wp_last_error()); return NULL; }
    wp_update(p, 0);
    const uint32_t *src = wp_pixels(p);
    int w = wp_width(p), h = wp_height(p);
    if (!src || w <= 0 || h <= 0) { wp_close(p); return NULL; }

    /* WAJIB heap game: destruktor Image memanggil _free(bits) milik CRT game */
    uint32_t *pix = (uint32_t *)((GameNewFn)(uintptr_t)VA_OPERATOR_NEW)((unsigned)w * (unsigned)h * 4u);
    uint32_t *img = (uint32_t *)((GameNewFn)(uintptr_t)VA_OPERATOR_NEW)(0x10);
    if (!pix || !img) { wp_close(p); return NULL; }
    for (size_t i = 0, n = (size_t)w * (size_t)h; i < n; i++) pix[i] = src[i];   /* alpha asli dipertahankan (sprite/cutout butuh transparansi) */
    ((ImageCtorFn)(uintptr_t)VA_IMAGE_CTOR)(img);
    img[1] = (uint32_t)w;
    img[2] = (uint32_t)h;
    img[3] = (uint32_t)(uintptr_t)pix;
    register_loaded(path, w, h, pix);
    wp_close(p);
    logf_("LOADIMG ok %s %dx%d", path, w, h);
    return img;
}

/* Animasikan SATU image (DDImage/MemoryImage). is_sprite=0: background level; is_sprite=1: sprite layer. */
static void animate_image(void *level_ptr, void *dd_image, int is_sprite)
{
    if (!dd_image) return;
    g_stage = is_sprite ? "animate_image(sprite)" : "animate_image(bg)";
    uint8_t *img = (uint8_t *)dd_image;
    if (IsBadReadPtr(img, 0x44)) return;

    BitsChangedFn notify;
    uintptr_t vt = *(uintptr_t *)img;
    if (vt == VTBL_MEMIMAGE)      notify = (BitsChangedFn)(uintptr_t)VA_MEMIMG_BITSCHANGED;
    else if (vt == VTBL_DDIMAGE)  notify = (BitsChangedFn)(uintptr_t)VA_DDIMG_BITSCHANGED;
    else {
        static int skip_logged = 0;
        if (skip_logged++ < 6) logf_("SKIP vtbl tidak dikenal %08X img=%p level=%p", (unsigned)vt, dd_image, level_ptr);
        return;
    }

    int       w    = *(int *)(img + 0x04);
    int       h    = *(int *)(img + 0x08);
    uint32_t *bits = *(uint32_t **)(img + 0x14);
    if (!bits || w <= 0 || h <= 0) {
        static int skip2 = 0;
        if (skip2++ < 6) logf_("SKIP bits=%p w=%d h=%d img=%p", (void *)bits, w, h, dd_image);
        return;
    }
    if (IsBadWritePtr(bits, (UINT_PTR)w * (UINT_PTR)h * 4u)) return;

    DWORD now = GetTickCount();
    Slot *s = get_slot(level_ptr, dd_image);
    s->is_sprite = is_sprite;
    if (s->player && s->bits && s->bits != bits) {            /* alamat piksel berubah = gambar lain (heap dipakai ulang) */
        wp_close(s->player); s->player = NULL; s->bits = NULL; s->path[0] = 0; s->resolved_at = 0;
    }
    if (!s->resolved_at || (now - s->resolved_at) >= RESOLVE_INTERVAL_MS) resolve_slot(s, now, bits, w, h);
    if (!s->player) return;

    g_stage = "wp_update";
    int changed = wp_update(s->player, now);
    if (!changed && s->bits == bits && !s->dirty) return;     /* tidak ada yang perlu ditulis */

    const uint32_t *src = wp_pixels(s->player);
    if (!src) return;
    g_stage = "blit";
    blit(bits, w, h, src, wp_width(s->player), wp_height(s->player), is_sprite);
    s->bits = bits;
    s->dirty = 0;
    g_stage = "BitsChanged";
    notify(dd_image);
    if (s->ticks++ < 3) logf_("ANIM-TICK %s %s #%u img=%p %dx%d (BitsChanged dipanggil)", is_sprite ? "sprite" : "bg", s->path, s->ticks, dd_image, w, h);
}

/* Sprite ber-pri 0..4 tersimpan di std::list pada Level+8+k*12 (head/sentinel), node: next@+0, x@+0xC, y@+0x10, image@+0x1C.
 * (Level::Load 0x00415B10 mengisi, Level::DrawSprites 0x00405AF0 menggambar). Sprite pri<0 sudah "dibakar" ke bg -> tidak bisa. */
static void animate_sprites(void *level_ptr)
{
    g_stage = "animate_sprites";
    const uint8_t *lv = (const uint8_t *)level_ptr;
    int total = 0;
    if (!lv || IsBadReadPtr(lv, 8 + LEVEL_SPRITE_LAYERS * 12)) return;
    for (int k = 0; k < LEVEL_SPRITE_LAYERS; k++) {
        const uint8_t *head = *(const uint8_t * const *)(lv + 8 + k * 12);
        if (!head || IsBadReadPtr(head, 8)) continue;
        const uint8_t *node = *(const uint8_t * const *)head;             /* head->next */
        for (int guard = 0; node && node != head && guard < 256; guard++) {
            if (IsBadReadPtr(node, 0x20)) break;
            void *simg = *(void * const *)(node + 0x1C);
            if (simg) {
                static int nlog = 0;
                total++;
                if (g_log_on && nlog < 40 && !IsBadReadPtr(simg, 0x18)) {
                    nlog++;
                    logf_("SPRITE layer=%d node=%p img=%p vt=%08X w=%d h=%d bits=%p", k, (const void *)node, simg,
                          (unsigned)*(uintptr_t *)simg, *(int *)((uint8_t *)simg + 4), *(int *)((uint8_t *)simg + 8),
                          (void *)*(uint32_t **)((uint8_t *)simg + 0x14));
                }
                animate_image(level_ptr, simg, 1);
            }
            node = *(const uint8_t * const *)node;                        /* node->next */
        }
    }
    if (!total) {
        static int nl = 0;
        if (nl++ < 5) logf_("SPRITE none: layer 0..4 kosong level=%p (pri negatif / tidak ada Sprite)", level_ptr);
    }
}

__declspec(dllexport) void __cdecl Anim_PreDraw(void *level_ptr, void *dd_image)
{
    g_stage = "Anim_PreDraw";
    { static int pl = 0; if (pl++ < 3) logf_("PREDRAW hook hidup level=%p bg=%p", level_ptr, dd_image); }
    animate_image(level_ptr, dd_image, 0);     /* background (perilaku lama, tidak berubah) */
    animate_sprites(level_ptr);                /* sprite layer 0..4 */
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID r)
{
    (void)r;
    if (reason == DLL_PROCESS_ATTACH) {
        char exe[MAX_PATH], cwd[MAX_PATH];
        DWORD n = GetModuleFileNameA(NULL, exe, sizeof exe);
        if (n && n < sizeof exe) {                          /* log di folder exe, bukan folder kerja saat ini */
            char *sl = strrchr(exe, '\\');
            if (sl) { sl[1] = 0; _snprintf(g_log_path, sizeof g_log_path, "%szumawebp.log", exe); g_log_path[sizeof g_log_path - 1] = 0; }
        }
        g_log_on  = file_exists("zumawebp_debug.txt");
        g_verbose = g_log_on;
        if (g_log_on) { FILE *lf = fopen(g_log_path, "w"); if (lf) fclose(lf); }
        GetCurrentDirectoryA(sizeof cwd, cwd);
        GetModuleFileNameA(h, exe, sizeof exe);
        logf_("=== zumawebp start === dll=%s cwd=%s build=" __DATE__ " " __TIME__ " verbose=%d", exe, cwd, g_verbose);
        logf_("files: zuma_anim_force.webp=%d levels/=%d", file_exists(FORCE_FILE), (int)(GetFileAttributesA("levels") != INVALID_FILE_ATTRIBUTES));
        AddVectoredExceptionHandler(1, veh_);
    }
    if (reason == DLL_PROCESS_DETACH) {
        int c = 0;
        for (int i = 0; i < MAX_SLOTS; i++) if (g_slots[i].player) c++;
        logf_("=== zumawebp end (slot beranimasi: %d)", c);
        for (int i = 0; i < MAX_SLOTS; i++) if (g_slots[i].player) wp_close(g_slots[i].player);
    }
    return TRUE;
}
