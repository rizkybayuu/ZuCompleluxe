/* zumawebpbg.dll.c - Animated WebP Background Canvas Engine for Zuma Deluxe.
 *
 * Responsibilities:
 *  - Animated background canvas player (.webp) for level backgrounds
 *  - Intercepts GetImage via Anim_LoadImage (allocates PopCap Image on game CRT heap)
 *  - Registers loaded WebP frames in g_loaded for pixel signature matching
 *  - Flattens transparent pixels to black (flat()) for background canvas
 *  - Exports Anim_PreDraw, Anim_LoadImage, Anim_LevelLoad, Anim_MatchLoaded
 *
 * Derived strictly from proven 8-module baseline (d926d91).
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

typedef void (__fastcall *BitsChangedFn)(void *img);

typedef struct {
    void       *level, *img;
    uint32_t   *bits;          /* last written bits */
    WebpPlayer *player;        /* NULL = no animation for this slot */
    char        path[160];
    char        level_id[64];  /* LevelDesc mId associated with this slot */
    DWORD       resolved_at;
    uint32_t    last_blit_crc; /* checksum of bits right after our last blit */
    uint32_t    checked_crc;   /* checksum of bits when last resolved */
    int         used, dirty;
    unsigned    ticks;         /* frame change counter (for logging) */
} Slot;

static Slot g_slots[MAX_SLOTS];
static int  g_next_victim = 0;
__attribute__((unused)) static int  g_dumps = 0;

__attribute__((unused)) static int  g_log_on = 0;
__attribute__((unused)) static int  g_verbose = 0;
__attribute__((unused)) static char g_log_path[MAX_PATH] = "zumawebp.log";
static const char *volatile g_stage = "init";

static void logf_(const char *fmt, ...)
{
    if (GetFileAttributesA("zumatest.log") == INVALID_FILE_ATTRIBUTES) return;
    FILE *f = fopen("zumatest.log", "a");
    if (!f) return;
    fprintf(f, "[%8lu][WebP-BG] ", (unsigned long)GetTickCount());
    va_list ap; va_start(ap, fmt); vfprintf(f, fmt, ap); va_end(ap);
    fputc('\n', f);
    fflush(f);
    fclose(f);
}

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

    /* Safe Guard: DDImage::ReInit pixel copy overflow recovery */
    if (code == 0xC0000005) {
        uintptr_t uaddr = (uintptr_t)addr;
        uintptr_t uexe  = (uintptr_t)exe;
        if (uaddr >= uexe + 0x41B70 && uaddr <= uexe + 0x423B7) {
            logf_("[GUARD] Recovered AV in DDImage::ReInit at %p (Zuma.exe+0x%lX, ecx=%p), resuming at UnlockSurface",
                  addr, (unsigned long)(uaddr - uexe), (void *)ep->ContextRecord->Ecx);
            ep->ContextRecord->Eip = (DWORD)(uexe + 0x423B8);
            return EXCEPTION_CONTINUE_EXECUTION;
        }
    }
    static LONG n = 0;
    if (InterlockedIncrement(&n) > 6) return EXCEPTION_CONTINUE_SEARCH;
    logf_("CRASH code=%08lX addr=%p (%s+0x%lX) stage=%s", (unsigned long)code, addr,
          mbi.AllocationBase == (void *)self ? "zumawebpbg.dll" : "Zuma.exe",
          (unsigned long)((uint8_t *)addr - (uint8_t *)mbi.AllocationBase), g_stage);
    return EXCEPTION_CONTINUE_SEARCH;
}

static uint32_t flat(uint32_t p)
{
    uint32_t a = p >> 24;
    if (a == 255) return p;
    uint32_t r = (((p >> 16) & 0xFF) * a + 127) / 255;
    uint32_t g = (((p >> 8)  & 0xFF) * a + 127) / 255;
    uint32_t b = (( p        & 0xFF) * a + 127) / 255;
    return 0xFF000000u | (r << 16) | (g << 8) | b;
}

static int file_exists(const char *p)
{
    DWORD a = GetFileAttributesA(p);
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

static int check_webp_candidate(const char *base, char *path_out, size_t cap)
{
    char tmp[300];
    size_t len = strlen(base);
    if (len == 0 || len >= sizeof(tmp) - 6) return 0;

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

    if (check_webp_candidate(t, path_out, cap)) return 1;

    char *last_slash = strrchr(t, '/');
    char *dot = strrchr(last_slash ? last_slash : t, '.');
    if (dot && dot != (last_slash ? last_slash + 1 : t)) {
        *dot = 0;
        if (check_webp_candidate(t, path_out, cap)) return 1;
    }

    return 0;
}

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

static int scan_object(const uint8_t *o, size_t len, char *path_out, size_t cap, size_t *off_out)
{
    for (size_t off = 0; off + 0x18 <= len; off += 4) {
        uint32_t size;
        const char *s = string_at(o, len, off, &size);
        if (!s) continue;
        if (try_explicit_path(s, size, path_out, cap)) {
            if (off_out) *off_out = off;
            return 1;
        }
    }
    return 0;
}

static char g_how[64];

static int find_bg_path(const void *level, char *path_out, size_t cap)
{
    if (file_exists(FORCE_FILE)) { _snprintf(path_out, cap, "%s", FORCE_FILE); path_out[cap - 1] = 0; _snprintf(g_how, sizeof g_how, "force-file"); return 1; }
    if (!level || IsBadReadPtr(level, LEVEL_SCAN_BYTES)) return 0;
    const uint8_t *lv = (const uint8_t *)level;
    size_t off = 0;
    if (scan_object(lv, LEVEL_SCAN_BYTES, path_out, cap, &off)) {
        _snprintf(g_how, sizeof g_how, "level+0x%X xml-path", (unsigned)off);
        return 1;
    }
    for (size_t po = 0; po + 4 <= LEVEL_SCAN_BYTES; po += 4) {
        uintptr_t p = *(const uintptr_t *)(lv + po);
        if (p < 0x10000 || p >= 0x7FFF0000 || (p & 3)) continue;
        if (IsBadReadPtr((void *)p, LEVEL_SCAN_BYTES)) continue;
        if (scan_object((const uint8_t *)p, LEVEL_SCAN_BYTES, path_out, cap, &off)) {
            _snprintf(g_how, sizeof g_how, "level+0x%X->+0x%X xml-path", (unsigned)po, (unsigned)off);
            return 1;
        }
    }
    return 0;
}

#define VA_G_APP 0x0057EF00u

static uint32_t calc_bits_crc(const uint32_t *bits, int w, int h)
{
    if (!bits || w <= 0 || h <= 0) return 0;
    size_t n = (size_t)w * (size_t)h;
    uint32_t hval = 2166136261u;
    size_t step = n / 64;
    if (step < 1) step = 1;
    for (size_t i = 0; i < n; i += step) {
        hval ^= bits[i];
        hval *= 16777619u;
    }
    return hval ? hval : 1;
}

static int read_msvc_string(const uint8_t *str_obj, char *out, size_t cap)
{
    if (!out || cap == 0) return 0;
    out[0] = 0;
    if (!str_obj || IsBadReadPtr(str_obj, 0x1C)) return 0;
    uint32_t size = *(const uint32_t *)(str_obj + 0x14);
    uint32_t res  = *(const uint32_t *)(str_obj + 0x18);
    if (size == 0 || size >= cap || size > 255 || size > res) return 0;
    const char *s = (res < 0x10) ? (const char *)(str_obj + 4) : *(const char **)(str_obj + 4);
    if (!s || IsBadReadPtr(s, size)) return 0;
    memcpy(out, s, size);
    out[size] = 0;
    return (int)size;
}

static const uint8_t *get_level_desc_for_holemgr(const void *hole_mgr)
{
    if (!hole_mgr) return NULL;
    void **app_ptr = (void **)(uintptr_t)VA_G_APP;
    if (IsBadReadPtr(app_ptr, sizeof(void *)) || !*app_ptr) return NULL;
    uint8_t *app = (uint8_t *)*app_ptr;
    if (IsBadReadPtr(app + 0x5E4, sizeof(void *))) return NULL;
    uint8_t *board = *(uint8_t **)(app + 0x5E4);
    if (!board || IsBadReadPtr(board, 0x100)) return NULL;

    const void *active_hm  = *(const void **)(board + 0x74);
    const void *staging_hm = *(const void **)(board + 0x78);
    const uint8_t *desc = NULL;
    if (hole_mgr == active_hm) {
        desc = *(const uint8_t **)(board + 0xF8);
    } else if (hole_mgr == staging_hm) {
        desc = *(const uint8_t **)(board + 0xFC);
    }
    if (!desc || IsBadReadPtr(desc, 0x90)) return NULL;
    return desc;
}

static void reset_slot_player(Slot *s)
{
    if (!s) return;
    if (s->player) {
        wp_close(s->player);
        s->player = NULL;
    }
    s->bits = NULL;
    s->path[0] = 0;
    s->resolved_at = 0;
    s->last_blit_crc = 0;
    s->checked_crc = 0;
    s->dirty = 0;
    s->ticks = 0;
}

static void invalidate_holemgr_slots_if_changed(void *level_ptr, const char *cur_level_id)
{
    if (!level_ptr || !cur_level_id || !cur_level_id[0]) return;
    for (int i = 0; i < MAX_SLOTS; i++) {
        if (g_slots[i].used && g_slots[i].level == level_ptr) {
            if (g_slots[i].level_id[0] != 0 && strcmp(g_slots[i].level_id, cur_level_id) != 0) {
                logf_("LEVEL-CHANGE on holeMgr=%p: '%s' -> '%s' (closing slot %d path=%s)",
                      level_ptr, g_slots[i].level_id, cur_level_id, i, g_slots[i].path);
                reset_slot_player(&g_slots[i]);
            }
            _snprintf(g_slots[i].level_id, sizeof(g_slots[i].level_id), "%s", cur_level_id);
            g_slots[i].level_id[sizeof(g_slots[i].level_id) - 1] = 0;
        }
    }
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

#define MAX_LOADED 64
#define NSAMPLES   256
#define MATCH_TOL  4
typedef struct { char path[160]; int w, h; uint32_t seq; int n; uint32_t idx[NSAMPLES]; uint32_t val[NSAMPLES]; } Loaded;
static Loaded g_loaded[MAX_LOADED];
static int    g_loaded_n = 0;
static int    g_loaded_next = 0;
static uint32_t g_seq = 0;

static int sample_pixels(const uint32_t *p, size_t n, uint32_t *idx, uint32_t *val)
{
    if (!p || n == 0) return 0;
    size_t cnt = 0, i;
    int mode = 0;

    for (i = 0; i < n; i++) if ((p[i] >> 24) == 0xFF) cnt++;
    if (cnt > 0) {
        mode = 0;
    } else {
        for (i = 0; i < n; i++) if ((p[i] >> 24) > 0) cnt++;
        if (cnt > 0) mode = 1;
        else mode = 2;
    }

    if (mode == 2) {
        size_t take = n < NSAMPLES ? n : NSAMPLES;
        for (size_t k = 0; k < take; k++) {
            size_t pos = (k * n) / take;
            idx[k] = (uint32_t)pos;
            val[k] = p[pos];
        }
        return (int)take;
    }

    size_t take = cnt < NSAMPLES ? cnt : NSAMPLES, seen = 0, k = 0;
    for (i = 0; i < n && k < take; i++) {
        uint32_t a = p[i] >> 24;
        if (mode == 0 && a != 0xFF) continue;
        if (mode == 1 && a == 0) continue;
        if ((size_t)((uint64_t)k * cnt / take) == seen) {
            idx[k] = (uint32_t)i;
            val[k] = p[i];
            k++;
        }
        seen++;
    }
    return (int)k;
}

static int sample_bad(const Loaded *L, const uint32_t *bits)
{
    int bad = 0;
    for (int k = 0; k < L->n; k++) {
        uint32_t b = bits[L->idx[k]], a = L->val[k];
        for (int sh = 0; sh <= 24; sh += 8) {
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
    for (k = 0; k < g_loaded_n; k++)
        if (strcmp(g_loaded[k].path, path) == 0) break;
    if (k == g_loaded_n) {
        k = g_loaded_next; g_loaded_next = (g_loaded_next + 1) % MAX_LOADED;
        if (g_loaded_n < MAX_LOADED) g_loaded_n++;
    }
    _snprintf(g_loaded[k].path, sizeof g_loaded[k].path, "%s", path);
    g_loaded[k].path[sizeof g_loaded[k].path - 1] = 0;
    g_loaded[k].w = w; g_loaded[k].h = h; g_loaded[k].seq = ++g_seq;
    g_loaded[k].n = sample_pixels(pix, (size_t)w * (size_t)h, g_loaded[k].idx, g_loaded[k].val);
    logf_("REGISTRY +%s %dx%d samples=%d", path, w, h, g_loaded[k].n);
}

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
    return 0;
}

__declspec(dllexport) int __cdecl Anim_MatchLoaded(const uint32_t *bits, int w, int h, int is_sprite, char *path_out, size_t cap)
{
    return match_loaded(bits, w, h, is_sprite, path_out, cap);
}

static void resolve_slot(Slot *s, DWORD now, const uint32_t *bits, int w, int h)
{
    char path[160];
    s->resolved_at = now ? now : 1;
    if (s->player) return;
    int found = 0;
    if (!file_exists(FORCE_FILE)) found = match_loaded(bits, w, h, 0, path, sizeof path);
    if (!found) found = find_bg_path(s->level, path, sizeof path);
    if (!found) return;

    WebpPlayer *np = wp_open(path);
    if (!np) {
        _snprintf(s->path, sizeof s->path, "%s", path);
        return;
    }
    s->player = np;
    _snprintf(s->path, sizeof s->path, "%s", path);
    s->path[sizeof s->path - 1] = 0;
    s->dirty = 1;
    logf_("OPEN-BG %s %dx%d frames=%u level=%p img=%p via=%s", path, wp_width(np), wp_height(np), wp_frame_count(np), s->level, s->img, g_how);
}

static void blit(uint32_t *dst, int dw, int dh, const uint32_t *src, int sw, int sh)
{
    int copy_w = (sw < dw) ? sw : dw;
    int copy_h = (sh < dh) ? sh : dh;

    for (int y = 0; y < copy_h; y++) {
        const uint32_t *srow = src + (size_t)y * sw;
        uint32_t *drow = dst + (size_t)y * dw;
        for (int x = 0; x < copy_w; x++) {
            drow[x] = flat(srow[x]);
        }
        for (int x = copy_w; x < dw; x++) {
            drow[x] = 0xFF000000u;
        }
    }

    if (copy_h < dh) {
        for (int y = copy_h; y < dh; y++) {
            uint32_t *drow = dst + (size_t)y * dw;
            for (int x = 0; x < dw; x++) {
                drow[x] = 0xFF000000u;
            }
        }
    }
}

__declspec(dllexport) void __cdecl Anim_LevelLoad(const char *level_id, void *dd_image)
{
    (void)level_id; (void)dd_image;
}

#define VA_OPERATOR_NEW  0x004D1910u   /* game's operator new(uint) (game CRT heap) */
#define VA_IMAGE_CTOR    0x00499660u   /* ImageLib::Image::Image() - fastcall, ecx=this */
typedef void *(__cdecl *GameNewFn)(unsigned);
typedef void  (__fastcall *ImageCtorFn)(void *self);

static int resolve_webp_path(const char *name, char *out, size_t cap)
{
    char t[300];
    size_t i;
    for (i = 0; name[i] && i < sizeof t - 1; i++) t[i] = (name[i] == '\\') ? '/' : name[i];
    t[i] = 0;

    if (check_webp_candidate(t, out, cap)) return 1;

    char *last_slash = strrchr(t, '/');
    char *dot = strrchr(last_slash ? last_slash : t, '.');
    if (dot && dot != (last_slash ? last_slash + 1 : t)) {
        *dot = 0;
        if (check_webp_candidate(t, out, cap)) return 1;
    }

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
    if (!resolve_webp_path(name, path, sizeof path)) return NULL;

    logf_("LOADIMG request: %s -> %s", name, path);
    WebpPlayer *p = wp_open(path);
    if (!p) { logf_("LOADIMG-OPEN-FAIL %s : %s", path, wp_last_error()); return NULL; }
    wp_update(p, 0);
    const uint32_t *src = wp_pixels(p);
    int w = wp_width(p), h = wp_height(p);
    if (!src || w <= 0 || h <= 0) { wp_close(p); return NULL; }

    uint32_t *pix = (uint32_t *)((GameNewFn)(uintptr_t)VA_OPERATOR_NEW)((unsigned)w * (unsigned)h * 4u);
    uint32_t *img = (uint32_t *)((GameNewFn)(uintptr_t)VA_OPERATOR_NEW)(0x10);
    if (!pix || !img) { wp_close(p); return NULL; }
    for (size_t i = 0, n = (size_t)w * (size_t)h; i < n; i++) pix[i] = src[i];
    ((ImageCtorFn)(uintptr_t)VA_IMAGE_CTOR)(img);
    img[1] = (uint32_t)w;
    img[2] = (uint32_t)h;
    img[3] = (uint32_t)(uintptr_t)pix;
    register_loaded(path, w, h, pix);
    wp_close(p);
    logf_("LOADIMG ok %s %dx%d", path, w, h);
    return img;
}

static void animate_image(void *level_ptr, void *dd_image, const uint8_t *level_desc, const char *cur_level_id)
{
    if (!dd_image) return;
    g_stage = "animate_image(bg)";
    uint8_t *img = (uint8_t *)dd_image;
    if (IsBadReadPtr(img, 0x44)) return;

    BitsChangedFn notify;
    uintptr_t vt = *(uintptr_t *)img;
    if (vt == VTBL_MEMIMAGE)      notify = (BitsChangedFn)(uintptr_t)VA_MEMIMG_BITSCHANGED;
    else if (vt == VTBL_DDIMAGE)  notify = (BitsChangedFn)(uintptr_t)VA_DDIMG_BITSCHANGED;
    else return;

    int       w    = *(int *)(img + 0x04);
    int       h    = *(int *)(img + 0x08);
    uint32_t *bits = *(uint32_t **)(img + 0x14);
    if (!bits || w <= 0 || h <= 0) return;
    if (IsBadWritePtr(bits, (UINT_PTR)w * (UINT_PTR)h * 4u)) return;

    DWORD now = GetTickCount();
    Slot *s = get_slot(level_ptr, dd_image);
    if (cur_level_id && cur_level_id[0]) {
        _snprintf(s->level_id, sizeof(s->level_id), "%s", cur_level_id);
        s->level_id[sizeof(s->level_id) - 1] = 0;
    }

    if (s->player && s->bits && s->bits != bits) {
        reset_slot_player(s);
    }

    uint32_t cur_crc = calc_bits_crc(bits, w, h);
    if (s->player && s->bits == bits && s->last_blit_crc != 0 && cur_crc != s->last_blit_crc) {
        logf_("RESET-SLOT external pixel overwrite on bg (%s) level=%p img=%p", s->path, level_ptr, dd_image);
        reset_slot_player(s);
    }

    if (level_desc && !file_exists(FORCE_FILE)) {
        char bg_img_str[260];
        char expected_webp[300];
        int has_bg_str = read_msvc_string(level_desc + 0x3C, bg_img_str, sizeof(bg_img_str));
        int has_bg_webp = has_bg_str && resolve_webp_path(bg_img_str, expected_webp, sizeof(expected_webp));

        if (!has_bg_webp) {
            if (s->player) {
                logf_("CLOSE-BG stage '%s' (image='%s') has no WebP, closing stuck %s",
                      cur_level_id ? cur_level_id : "?", bg_img_str, s->path);
                reset_slot_player(s);
            }
            s->resolved_at = now ? now : 1;
            s->checked_crc = cur_crc;
            return;
        } else {
            if (s->player && _stricmp(s->path, expected_webp) != 0) {
                logf_("SWITCH-BG stage '%s': '%s' -> '%s'",
                      cur_level_id ? cur_level_id : "?", s->path, expected_webp);
                reset_slot_player(s);
            }
            if (!s->player) {
                WebpPlayer *np = wp_open(expected_webp);
                if (np) {
                    s->player = np;
                    _snprintf(s->path, sizeof(s->path), "%s", expected_webp);
                    s->path[sizeof(s->path) - 1] = 0;
                    s->dirty = 1;
                    s->resolved_at = now ? now : 1;
                    s->checked_crc = cur_crc;
                    logf_("OPEN %s %dx%d frames=%u level=%p img=%p via=LevelDesc(%s)",
                          expected_webp, wp_width(np), wp_height(np), wp_frame_count(np),
                          s->level, s->img, cur_level_id ? cur_level_id : "?");
                }
            }
        }
    }

    if (!s->player) {
        if (!s->resolved_at || s->checked_crc != cur_crc || (now - s->resolved_at) >= RESOLVE_INTERVAL_MS) {
            s->checked_crc = cur_crc;
            resolve_slot(s, now, bits, w, h);
        }
    }
    if (!s->player) return;

    g_stage = "wp_update";
    int changed = wp_update(s->player, now);
    if (!changed && s->bits == bits && !s->dirty) return;

    const uint32_t *src = wp_pixels(s->player);
    if (!src) return;
    g_stage = "blit";
    blit(bits, w, h, src, wp_width(s->player), wp_height(s->player));
    s->bits = bits;
    s->dirty = 0;
    s->last_blit_crc = calc_bits_crc(bits, w, h);
    g_stage = "BitsChanged";
    notify(dd_image);
    if (s->ticks++ < 3) logf_("ANIM-TICK bg %s #%u img=%p %dx%d", s->path, s->ticks, dd_image, w, h);
}

__declspec(dllexport) void __cdecl Anim_PreDraw(void *level_ptr, void *dd_image)
{
    g_stage = "Anim_PreDraw";
    const uint8_t *level_desc = get_level_desc_for_holemgr(level_ptr);
    char cur_level_id[64] = {0};
    if (level_desc) {
        read_msvc_string(level_desc + 0x04, cur_level_id, sizeof(cur_level_id));
        if (cur_level_id[0]) {
            invalidate_holemgr_slots_if_changed(level_ptr, cur_level_id);
        }
    }

    animate_image(level_ptr, dd_image, level_desc, cur_level_id);
}

__declspec(dllexport) int __cdecl ZWB_IsActive(void)
{
    return 1;
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID r)
{
    (void)h; (void)r;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
        AddVectoredExceptionHandler(1, veh_);
        logf_("zumawebpbg.dll loaded (Animated WebP Background Canvas Engine active)");
    }
    if (reason == DLL_PROCESS_DETACH) {
        for (int i = 0; i < MAX_SLOTS; i++) {
            if (g_slots[i].player) wp_close(g_slots[i].player);
        }
    }
    return TRUE;
}
