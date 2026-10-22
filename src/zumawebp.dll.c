/* zumawebp.dll.c - Sidecar DLL for animated WebP backgrounds for Zuma Deluxe v1.0.0.1.
 *
 * Convention: levels/<id>/bg.webp -> played as background for level <id>.
 * Multi-layer animated sprites are delegated to zumasprite.dll.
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
#define VA_DDIMG_BITSCHANGED  0x0044CD10u   /* DDImage::BitsChanged */
#define FORCE_FILE            "zuma_anim_force.webp"
#define LEVEL_SCAN_BYTES      0x200
#define RESOLVE_INTERVAL_MS   3000
#define MAX_SLOTS             16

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
    unsigned    ticks;         /* frame change counter */
} Slot;

static Slot g_slots[MAX_SLOTS];
static int  g_next_victim = 0;
static const char *volatile g_stage = "init";

static void logf_(const char *fmt, ...)
{
    if (GetFileAttributesA("zumatest.log") == INVALID_FILE_ATTRIBUTES) return;
    FILE *f = fopen("zumatest.log", "a");
    if (!f) return;
    fprintf(f, "[%8lu][WebP] ", (unsigned long)GetTickCount());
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
    static LONG n = 0;
    if (InterlockedIncrement(&n) > 6) return EXCEPTION_CONTINUE_SEARCH;
    logf_("CRASH code=%08lX addr=%p (%s+0x%lX) stage=%s", (unsigned long)code, addr,
          mbi.AllocationBase == (void *)self ? "zumawebp.dll" : "Zuma.exe",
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
    if (size == 0 || size > 260 || res < size) return NULL;
    const char *chars = (res >= 16) ? *(const char * const *)(o + off) : (const char *)(o + off);
    if (!chars || IsBadReadPtr(chars, size)) return NULL;
    *psize = size;
    return chars;
}

static int scan_object(const uint8_t *o, size_t len, char *path_out, size_t cap, int is_level)
{
    if (!o || len < 0x18 || IsBadReadPtr(o, len)) return 0;
    for (size_t off = 0; off + 0x18 <= len; off += 4) {
        uint32_t sz = 0;
        const char *s = string_at(o, len, off, &sz);
        if (!s) continue;
        if (try_explicit_path(s, sz, path_out, cap)) return 1;
    }
    return 0;
}

static int find_bg_path(const void *level, char *path_out, size_t cap)
{
    if (file_exists(FORCE_FILE)) {
        _snprintf(path_out, cap, "%s", FORCE_FILE);
        path_out[cap - 1] = 0;
        return 1;
    }
    if (!level) return 0;
    const uint8_t *lv = (const uint8_t *)level;
    if (scan_object(lv, LEVEL_SCAN_BYTES, path_out, cap, 1)) return 1;

    for (size_t off = 0; off + 4 <= LEVEL_SCAN_BYTES; off += 4) {
        const uint8_t *sub = *(const uint8_t * const *)(lv + off);
        if (sub && !IsBadReadPtr(sub, 0x80)) {
            if (scan_object(sub, 0x80, path_out, cap, 0)) return 1;
        }
    }
    return 0;
}

static uint32_t calc_bits_crc(const uint32_t *bits, int w, int h)
{
    if (!bits || w <= 0 || h <= 0) return 0;
    size_t total = (size_t)w * (size_t)h;
    uint32_t crc = 0x811C9DC5u;
    size_t step = total > 256 ? total / 256 : 1;
    for (size_t i = 0; i < total; i += step) {
        uint32_t p = bits[i];
        crc = (crc ^ (p & 0xFF)) * 0x01000193u;
        crc = (crc ^ ((p >> 8) & 0xFF)) * 0x01000193u;
        crc = (crc ^ ((p >> 16) & 0xFF)) * 0x01000193u;
        crc = (crc ^ ((p >> 24) & 0xFF)) * 0x01000193u;
    }
    return crc;
}

static int read_msvc_string(const uint8_t *str_obj, char *out, size_t cap)
{
    if (!str_obj || !out || cap == 0) return 0;
    if (IsBadReadPtr(str_obj, 0x18)) return 0;
    uint32_t size = *(const uint32_t *)(str_obj + 0x10);
    uint32_t res  = *(const uint32_t *)(str_obj + 0x14);
    if (size == 0 || size > 260 || res < size) return 0;

    const char *chars = (res >= 16) ? *(const char * const *)str_obj : (const char *)str_obj;
    if (!chars || IsBadReadPtr(chars, size)) return 0;

    size_t copy_len = size < (cap - 1) ? size : (cap - 1);
    memcpy(out, chars, copy_len);
    out[copy_len] = '\0';
    return 1;
}

static const uint8_t *get_level_desc_for_holemgr(const void *hole_mgr)
{
    if (!hole_mgr || IsBadReadPtr(hole_mgr, 0x120)) return NULL;
    const uint8_t *board = *(const uint8_t * const *)((const uint8_t *)hole_mgr + 0x118);
    if (!board || IsBadReadPtr(board, 0x150)) return NULL;
    const uint8_t *level_desc = *(const uint8_t * const *)(board + 0x148);
    if (!level_desc || IsBadReadPtr(level_desc, 0x80)) return NULL;
    return level_desc;
}

static void reset_slot_player(Slot *s)
{
    if (!s) return;
    if (s->player) {
        wp_close(s->player);
        s->player = NULL;
    }
    s->path[0] = '\0';
    s->level_id[0] = '\0';
    s->bits = NULL;
    s->last_blit_crc = 0;
    s->checked_crc = 0;
    s->resolved_at = 0;
    s->ticks = 0;
    s->dirty = 0;
}

static void invalidate_holemgr_slots_if_changed(void *level_ptr, const char *cur_lvl_id)
{
    if (!cur_lvl_id || !cur_lvl_id[0]) return;
    for (int i = 0; i < MAX_SLOTS; i++) {
        if (g_slots[i].used && g_slots[i].level == level_ptr) {
            if (g_slots[i].level_id[0] && _stricmp(g_slots[i].level_id, cur_lvl_id) != 0) {
                reset_slot_player(&g_slots[i]);
                _snprintf(g_slots[i].level_id, sizeof(g_slots[i].level_id), "%s", cur_lvl_id);
                g_slots[i].level_id[sizeof(g_slots[i].level_id) - 1] = 0;
            }
        }
    }
}

static Slot *get_slot(void *level, void *img)
{
    for (int i = 0; i < MAX_SLOTS; i++) {
        if (g_slots[i].used && g_slots[i].level == level && g_slots[i].img == img) {
            return &g_slots[i];
        }
    }
    for (int i = 0; i < MAX_SLOTS; i++) {
        if (!g_slots[i].used) {
            g_slots[i].used = 1;
            g_slots[i].level = level;
            g_slots[i].img = img;
            return &g_slots[i];
        }
    }
    int v = g_next_victim;
    g_next_victim = (g_next_victim + 1) % MAX_SLOTS;
    reset_slot_player(&g_slots[v]);
    g_slots[v].used = 1;
    g_slots[v].level = level;
    g_slots[v].img = img;
    return &g_slots[v];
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
}

static int match_loaded(const uint32_t *bits, int w, int h, char *path_out, size_t cap)
{
    if (!g_loaded_n || !bits) return 0;
    int best = -1, best_bad = 1 << 30;
    for (int k = 0; k < g_loaded_n; k++) {
        if (g_loaded[k].w != w || g_loaded[k].h != h || g_loaded[k].n < 1) continue;
        int bad = sample_bad(&g_loaded[k], bits);
        if (bad < best_bad || (bad == best_bad && best >= 0 && g_loaded[k].seq > g_loaded[best].seq)) {
            best_bad = bad; best = k;
        }
    }
    if (best < 0) return 0;
    int n = g_loaded[best].n;
    if (best_bad * 8 <= n) {
        _snprintf(path_out, cap, "%s", g_loaded[best].path); path_out[cap - 1] = 0;
        return 1;
    }
    return 0;
}

static void resolve_slot(Slot *s, DWORD now, const uint32_t *bits, int w, int h)
{
    char path[160];
    s->resolved_at = now ? now : 1;
    if (s->player) return;
    int found = 0;
    if (!file_exists(FORCE_FILE)) found = match_loaded(bits, w, h, path, sizeof path);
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
    logf_("OPEN %s %dx%d frames=%u level=%p img=%p", path, wp_width(np), wp_height(np), wp_frame_count(np), s->level, s->img);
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

static int resolve_webp_path(const char *name, char *out, size_t cap)
{
    if (!name || !name[0]) return 0;
    if (check_webp_candidate(name, out, cap)) return 1;

    char tmp[300];
    const char *slash = strrchr(name, '/');
    if (!slash) slash = strrchr(name, '\\');
    const char *base = slash ? slash + 1 : name;

    _snprintf(tmp, sizeof(tmp), "images/%s", base);
    if (check_webp_candidate(tmp, out, cap)) return 1;

    _snprintf(tmp, sizeof(tmp), "levels/%s", base);
    if (check_webp_candidate(tmp, out, cap)) return 1;

    return 0;
}

__declspec(dllexport) void * __cdecl Anim_LoadImage(const uint8_t *str, char alpha)
{
    (void)alpha;
    if (!str || IsBadReadPtr(str, 0x18)) return NULL;
    char name[260];
    if (!read_msvc_string(str, name, sizeof name)) return NULL;

    char webp_path[300];
    if (!resolve_webp_path(name, webp_path, sizeof webp_path)) return NULL;

    WebpPlayer *p = wp_open(webp_path);
    if (!p) return NULL;
    int w = wp_width(p), h = wp_height(p);
    const uint32_t *pix = wp_pixels(p);
    if (!pix) { wp_close(p); return NULL; }

    register_loaded(webp_path, w, h, pix);
    wp_close(p);
    return NULL;
}

static void animate_image(void *level_ptr, void *dd_image, const char *hint_path,
                          const uint8_t *level_desc, const char *cur_level_id)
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
        reset_slot_player(s);
    }

    if (level_desc && !file_exists(FORCE_FILE)) {
        char bg_img_str[260];
        char expected_webp[300];
        int has_bg_str = read_msvc_string(level_desc + 0x3C, bg_img_str, sizeof(bg_img_str));
        int has_bg_webp = has_bg_str && resolve_webp_path(bg_img_str, expected_webp, sizeof(expected_webp));

        if (!has_bg_webp) {
            if (s->player) {
                reset_slot_player(s);
            }
            s->resolved_at = now ? now : 1;
            s->checked_crc = cur_crc;
            return;
        } else {
            if (s->player && _stricmp(s->path, expected_webp) != 0) {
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
    if (s->ticks++ < 3) logf_("TICK %s #%u img=%p %dx%d", s->path, s->ticks, dd_image, w, h);
}

typedef void (__cdecl *fn_ZSP_AnimateSprites)(void *level_ptr, const uint8_t *level_desc, const char *cur_level_id);
static fn_ZSP_AnimateSprites g_pfnAnimateSprites = NULL;

static void call_sprite_anim(void *level_ptr, const uint8_t *level_desc, const char *cur_level_id)
{
    if (!g_pfnAnimateSprites) {
        HMODULE hSpr = GetModuleHandleA("zumasprite.dll");
        if (!hSpr) hSpr = LoadLibraryA("modules\\zumasprite.dll");
        if (!hSpr) hSpr = LoadLibraryA("zumasprite.dll");
        if (hSpr) {
            g_pfnAnimateSprites = (fn_ZSP_AnimateSprites)GetProcAddress(hSpr, "ZSP_AnimateSprites");
        }
    }
    if (g_pfnAnimateSprites) {
        g_pfnAnimateSprites(level_ptr, level_desc, cur_level_id);
    }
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

    animate_image(level_ptr, dd_image, NULL, level_desc, cur_level_id); /* background */
    call_sprite_anim(level_ptr, level_desc, cur_level_id);               /* sprites via zumasprite.dll */
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID r)
{
    (void)h; (void)r;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
        AddVectoredExceptionHandler(1, veh_);
        logf_("zumawebp.dll loaded (Animated WebP Background Engine active)");
    }
    return TRUE;
}
