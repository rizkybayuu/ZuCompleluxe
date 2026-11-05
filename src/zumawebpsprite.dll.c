/* zumawebpsprite.dll.c - Multi-Layer Animated Sprite Engine for Zuma Deluxe.
 *
 * Responsibilities:
 *  - Traverses sprite layers 0..4 in Level object (Level+8+k*12)
 *  - Resolves sprite WebP files from LevelDesc (level_desc+0x80 linked list)
 *  - Preserves alpha transparency at native 1:1 pixel aspect ratio
 *  - Exports ZSP_AnimateSprites(void *level_ptr) and ZSP_IsActive()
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
#define VA_DDIMG_BITSCHANGED  0x0044CD10u   /* DDImage::BitsChanged */
#define FORCE_FILE            "zuma_anim_force.webp"
#define RESOLVE_INTERVAL_MS   3000
#define MAX_SLOTS             64
#define LEVEL_SPRITE_LAYERS   5       /* sprite list at Level+8+k*12 (see Level::Load 0x00415B10) */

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
static const char *volatile g_stage = "init";

static void logf_(const char *fmt, ...)
{
    if (GetFileAttributesA("zumatest.log") == INVALID_FILE_ATTRIBUTES) return;
    FILE *f = fopen("zumatest.log", "a");
    if (!f) return;
    fprintf(f, "[%8lu][WebP-Sprite] ", (unsigned long)GetTickCount());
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
          mbi.AllocationBase == (void *)self ? "zumawebpsprite.dll" : "Zuma.exe",
          (unsigned long)((uint8_t *)addr - (uint8_t *)mbi.AllocationBase), g_stage);
    return EXCEPTION_CONTINUE_SEARCH;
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

/* Identical to d926d91: std::list traversal at level_desc+0x80 */
static int find_sprite_webp_in_leveldesc(const uint8_t *level_desc, int pri, int x, int y, const char *cur_level_id, char *out_path, size_t cap)
{
    if (!level_desc || IsBadReadPtr(level_desc, 0x88)) return 0;
    const uint8_t *head = *(const uint8_t * const *)(level_desc + 0x80);
    if (!head || IsBadReadPtr(head, 8)) return 0;
    const uint8_t *node = *(const uint8_t * const *)head;
    for (int guard = 0; node && node != head && guard < 128; guard++) {
        if (IsBadReadPtr(node, 0x3C)) break;
        int spri = *(const int *)(node + 0x24);
        int sx   = *(const int *)(node + 0x28);
        int sy   = *(const int *)(node + 0x2C);
        /* Pri-packing (M2): lower 16 bits is priority, upper 16 bits is blend mode */
        int clean_spri = spri & 0xFFFF;
        if ((clean_spri == pri || (pri == 19 && clean_spri > 19)) && sx == x && sy == y) {
            char img_name[260];
            if (read_msvc_string(node + 0x08, img_name, sizeof(img_name))) {
                if (resolve_webp_path(img_name, out_path, cap)) return 1;
                if (cur_level_id && cur_level_id[0]) {
                    char prefixed[300];
                    _snprintf(prefixed, sizeof(prefixed), "levels/%s/%s", cur_level_id, img_name);
                    prefixed[sizeof(prefixed) - 1] = 0;
                    if (resolve_webp_path(prefixed, out_path, cap)) return 1;
                }
            }
        }
        node = *(const uint8_t * const *)node;
    }
    return 0;
}

/* Blit for sprites: PRESERVES ALPHA TRANSPARENCY (identical to d926d91 keep_alpha=1) */
static void blit_sprite(uint32_t *dst, int dw, int dh, const uint32_t *src, int sw, int sh)
{
    int copy_w = (sw < dw) ? sw : dw;
    int copy_h = (sh < dh) ? sh : dh;

    for (int y = 0; y < copy_h; y++) {
        const uint32_t *srow = src + (size_t)y * sw;
        uint32_t *drow = dst + (size_t)y * dw;
        memcpy(drow, srow, (size_t)copy_w * sizeof(uint32_t));
        if (copy_w < dw) {
            memset(drow + copy_w, 0, (size_t)(dw - copy_w) * sizeof(uint32_t));
        }
    }

    if (copy_h < dh) {
        for (int y = copy_h; y < dh; y++) {
            memset(dst + (size_t)y * dw, 0, (size_t)dw * sizeof(uint32_t));
        }
    }
}

typedef int (__cdecl *fAnim_MatchLoaded)(const uint32_t *bits, int w, int h, int is_sprite, char *path_out, size_t cap);

static void animate_image(void *level_ptr, void *dd_image, const char *hint_path, const uint8_t *level_desc, const char *cur_level_id)
{
    if (!dd_image) return;
    g_stage = "animate_image(sprite)";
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
        logf_("RESET-SLOT external pixel overwrite on sprite (%s) level=%p img=%p", s->path, level_ptr, dd_image);
        reset_slot_player(s);
    }

    /* Primary resolution via hint_path from LevelDesc */
    if (hint_path && hint_path[0] && !file_exists(FORCE_FILE)) {
        if (s->player && _stricmp(s->path, hint_path) != 0) {
            logf_("SWITCH-SPRITE stage '%s': '%s' -> '%s'",
                  cur_level_id ? cur_level_id : "?", s->path, hint_path);
            reset_slot_player(s);
        }
        if (!s->player) {
            WebpPlayer *np = wp_open(hint_path);
            if (np) {
                s->player = np;
                _snprintf(s->path, sizeof(s->path), "%s", hint_path);
                s->path[sizeof(s->path) - 1] = 0;
                s->dirty = 1;
                s->resolved_at = now ? now : 1;
                s->checked_crc = cur_crc;
                logf_("OPEN-SPRITE %s %dx%d frames=%u level=%p img=%p via=LevelDesc(%s)",
                      hint_path, wp_width(np), wp_height(np), wp_frame_count(np),
                      s->level, s->img, cur_level_id ? cur_level_id : "?");
            }
        }
    }

    /* Fallback resolution via Anim_MatchLoaded from zumawebpbg.dll */
    if (!s->player && (!s->resolved_at || s->checked_crc != cur_crc || (now - s->resolved_at) >= RESOLVE_INTERVAL_MS)) {
        s->resolved_at = now ? now : 1;
        s->checked_crc = cur_crc;
        HMODULE hBg = GetModuleHandleA("zumawebpbg.dll");
        if (hBg) {
            fAnim_MatchLoaded pfnMatch = (fAnim_MatchLoaded)GetProcAddress(hBg, "Anim_MatchLoaded");
            char fallback_path[160];
            if (pfnMatch && pfnMatch(bits, w, h, 1, fallback_path, sizeof(fallback_path))) {
                WebpPlayer *np = wp_open(fallback_path);
                if (np) {
                    s->player = np;
                    _snprintf(s->path, sizeof(s->path), "%s", fallback_path);
                    s->path[sizeof(s->path) - 1] = 0;
                    s->dirty = 1;
                    logf_("OPEN-SPRITE %s %dx%d frames=%u via=loader-match", fallback_path, wp_width(np), wp_height(np), wp_frame_count(np));
                }
            }
        }
    }

    if (!s->player) return;

    g_stage = "wp_update";
    int changed = wp_update(s->player, now);
    if (!changed && s->bits == bits && !s->dirty) return;

    const uint32_t *src = wp_pixels(s->player);
    if (!src) return;
    g_stage = "blit";
    blit_sprite(bits, w, h, src, wp_width(s->player), wp_height(s->player));
    s->bits = bits;
    s->dirty = 0;
    s->last_blit_crc = calc_bits_crc(bits, w, h);
    g_stage = "BitsChanged";
    notify(dd_image);
    if (s->ticks++ < 3) logf_("ANIM-TICK sprite %s #%u img=%p %dx%d", s->path, s->ticks, dd_image, w, h);
}

typedef void *(__stdcall *ZplGetListFn)(void *hm, int pri);
typedef int   (__stdcall *ZplRangeFn)(int *lo, int *hi);
static ZplGetListFn s_zplGetList;
static ZplRangeFn   s_zplRange;
static int          s_zplResolved;

static void zpl_resolve(void) {
    HMODULE m;
    if (s_zplResolved) return;
    s_zplResolved = 1;
    m = GetModuleHandleA("zumapriolayer.dll");
    if (!m) return;
    s_zplGetList = (ZplGetListFn)GetProcAddress(m, "ZPL_GetList");
    s_zplRange   = (ZplRangeFn)GetProcAddress(m, "ZPL_GetPriRange");
    if (s_zplGetList && s_zplRange) {
        logf_("ZPL resolved successfully: GetList=%p Range=%p", s_zplGetList, s_zplRange);
    }
}

static void animate_list(const uint8_t *head, int pri, void *level_ptr, const uint8_t *level_desc, const char *cur_level_id, int *total)
{
    if (!head || IsBadReadPtr(head, 8)) return;
    const uint8_t *node = *(const uint8_t * const *)head;
    for (int guard = 0; node && node != head && guard < 256; guard++) {
        if (IsBadReadPtr(node, 0x20)) break;
        void *simg = *(void * const *)(node + 0x1C);
        if (simg) {
            if (total) (*total)++;
            int x = *(const int *)(node + 0x0C);
            int y = *(const int *)(node + 0x10);
            char hint_webp[300] = {0};
            if (level_desc) {
                find_sprite_webp_in_leveldesc(level_desc, pri, x, y, cur_level_id, hint_webp, sizeof(hint_webp));
            }
            animate_image(level_ptr, simg, hint_webp[0] ? hint_webp : NULL, level_desc, cur_level_id);
        }
        node = *(const uint8_t * const *)node;
    }
}

static void animate_sprites(void *level_ptr, const uint8_t *level_desc, const char *cur_level_id)
{
    g_stage = "animate_sprites";
    const uint8_t *lv = (const uint8_t *)level_ptr;
    int total = 0;
    if (!lv || IsBadReadPtr(lv, 8 + LEVEL_SPRITE_LAYERS * 12)) return;
    for (int k = 0; k < LEVEL_SPRITE_LAYERS; k++) {
        const uint8_t *head = *(const uint8_t * const *)(lv + 8 + k * 12);
        animate_list(head, k, level_ptr, level_desc, cur_level_id, &total);
    }
    zpl_resolve();
    if (s_zplGetList && s_zplRange) {
        int lo = 0, hi = 0;
        s_zplRange(&lo, &hi);
        for (int p = lo; p <= hi; p++) {
            const uint8_t *L = (const uint8_t *)s_zplGetList((void *)lv, p);
            if (L && !IsBadReadPtr(L, 8)) {
                const uint8_t *head = *(const uint8_t * const *)(L + 4);
                animate_list(head, p, level_ptr, level_desc, cur_level_id, &total);
            }
        }
    }
}

/* Exported function called from patch_anim_hook.py (push edi / Level*) */
__declspec(dllexport) void __cdecl ZSP_AnimateSprites(void *level_ptr)
{
    g_stage = "ZSP_AnimateSprites";
    if (!level_ptr) return;
    const uint8_t *level_desc = get_level_desc_for_holemgr(level_ptr);
    char cur_level_id[64] = {0};
    if (level_desc) {
        read_msvc_string(level_desc + 0x04, cur_level_id, sizeof(cur_level_id));
        if (cur_level_id[0]) {
            invalidate_holemgr_slots_if_changed(level_ptr, cur_level_id);
        }
    }
    animate_sprites(level_ptr, level_desc, cur_level_id);
}

__declspec(dllexport) int __cdecl ZSP_IsActive(void)
{
    return 1;
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID r)
{
    (void)h; (void)r;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
        AddVectoredExceptionHandler(1, veh_);
        logf_("zumawebpsprite.dll loaded (Multi-Layer Animated Sprite Engine active)");
    }
    if (reason == DLL_PROCESS_DETACH) {
        for (int i = 0; i < MAX_SLOTS; i++) {
            if (g_slots[i].player) wp_close(g_slots[i].player);
        }
    }
    return TRUE;
}
