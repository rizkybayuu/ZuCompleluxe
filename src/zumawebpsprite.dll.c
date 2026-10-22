/* zumawebpsprite.dll.c - Multi-Layer Animated Sprite Engine for ZuCompleluxe.
 *
 * Dedicated sidecar for traversing, matching, and animating sprite layers 0..4
 * defined in LevelDesc and Level sprite lists (Level+8+k*12).
 * Preserves alpha transparency at native 1:1 pixel aspect ratio.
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
#define MAX_SPRITE_SLOTS      64
#define LEVEL_SPRITE_LAYERS   5       /* sprite list at Level+8+k*12 (pri 0..4) */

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
} SpriteSlot;

static SpriteSlot g_slots[MAX_SPRITE_SLOTS];
static int        g_next_victim = 0;
static const char *volatile g_stage = "init";

static void logf_(const char *fmt, ...)
{
    if (GetFileAttributesA("zumatest.log") == INVALID_FILE_ATTRIBUTES) return;
    FILE *f = fopen("zumatest.log", "a");
    if (!f) return;
    fprintf(f, "[%8lu][Sprite] ", (unsigned long)GetTickCount());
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

static void reset_slot_player(SpriteSlot *s)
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

static SpriteSlot *get_slot(void *level, void *img)
{
    for (int i = 0; i < MAX_SPRITE_SLOTS; i++) {
        if (g_slots[i].used && g_slots[i].level == level && g_slots[i].img == img) {
            return &g_slots[i];
        }
    }
    for (int i = 0; i < MAX_SPRITE_SLOTS; i++) {
        if (!g_slots[i].used) {
            g_slots[i].used = 1;
            g_slots[i].level = level;
            g_slots[i].img = img;
            return &g_slots[i];
        }
    }
    int v = g_next_victim;
    g_next_victim = (g_next_victim + 1) % MAX_SPRITE_SLOTS;
    reset_slot_player(&g_slots[v]);
    g_slots[v].used = 1;
    g_slots[v].level = level;
    g_slots[v].img = img;
    return &g_slots[v];
}

static void blit(uint32_t *dst, int dw, int dh, const uint32_t *src, int sw, int sh)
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

static int find_sprite_webp_in_leveldesc(const uint8_t *level_desc, int pri, int x, int y,
                                         const char *cur_lvl, char *out, size_t cap)
{
    if (!level_desc || IsBadReadPtr(level_desc, 0x110)) return 0;
    const uint8_t *vec = level_desc + 0xEC;
    if (IsBadReadPtr(vec, 12)) return 0;
    const uint8_t *first = *(const uint8_t * const *)vec;
    const uint8_t *last  = *(const uint8_t * const *)(vec + 4);
    if (!first || !last || last < first) return 0;
    size_t count = (size_t)(last - first) / 0x48;
    if (count > 64) count = 64;

    for (size_t i = 0; i < count; i++) {
        const uint8_t *item = first + i * 0x48;
        if (IsBadReadPtr(item, 0x48)) break;
        int item_pri = *(const int *)(item + 0x00);
        int item_x   = *(const int *)(item + 0x04);
        int item_y   = *(const int *)(item + 0x08);

        if (item_pri == pri && item_x == x && item_y == y) {
            char img_name[260];
            if (read_msvc_string(item + 0x0C, img_name, sizeof(img_name))) {
                if (resolve_webp_path(img_name, out, cap)) return 1;
                if (cur_lvl && cur_lvl[0]) {
                    char scoped[300];
                    _snprintf(scoped, sizeof(scoped), "levels/%s/%s", cur_lvl, img_name);
                    if (resolve_webp_path(scoped, out, cap)) return 1;
                }
            }
        }
    }
    return 0;
}

static void animate_image(void *level_ptr, void *dd_image, const char *hint_path,
                          const uint8_t *level_desc, const char *cur_level_id)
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
    SpriteSlot *s = get_slot(level_ptr, dd_image);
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

    if (hint_path && hint_path[0] && !file_exists(FORCE_FILE)) {
        if (s->player && _stricmp(s->path, hint_path) != 0) {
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
                logf_("OPEN %s %dx%d frames=%u level=%p img=%p via=LevelDesc(%s)",
                      hint_path, wp_width(np), wp_height(np), wp_frame_count(np),
                      s->level, s->img, cur_level_id ? cur_level_id : "?");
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
    blit(bits, w, h, src, wp_width(s->player), wp_height(s->player));
    s->bits = bits;
    s->dirty = 0;
    s->last_blit_crc = calc_bits_crc(bits, w, h);
    g_stage = "BitsChanged";
    notify(dd_image);
    if (s->ticks++ < 3) logf_("TICK %s #%u img=%p %dx%d", s->path, s->ticks, dd_image, w, h);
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

__declspec(dllexport) void __cdecl ZSP_AnimateSprites(void *level_ptr, const uint8_t *level_desc, const char *cur_level_id)
{
    g_stage = "ZSP_AnimateSprites";
    const uint8_t *lv = (const uint8_t *)level_ptr;
    if (!lv || IsBadReadPtr(lv, 8 + LEVEL_SPRITE_LAYERS * 12)) return;

    char resolved_id[64] = {0};
    if (!level_desc) {
        level_desc = get_level_desc_for_holemgr(level_ptr);
    }
    if (level_desc && (!cur_level_id || !cur_level_id[0])) {
        read_msvc_string(level_desc + 0x04, resolved_id, sizeof(resolved_id));
        cur_level_id = resolved_id;
    }

    for (int k = 0; k < LEVEL_SPRITE_LAYERS; k++) {
        const uint8_t *head = *(const uint8_t * const *)(lv + 8 + k * 12);
        if (!head || IsBadReadPtr(head, 8)) continue;
        const uint8_t *node = *(const uint8_t * const *)head;
        for (int guard = 0; node && node != head && guard < 256; guard++) {
            if (IsBadReadPtr(node, 0x20)) break;
            void *simg = *(void * const *)(node + 0x1C);
            if (simg) {
                int x = *(const int *)(node + 0x0C);
                int y = *(const int *)(node + 0x10);
                char hint_webp[300] = {0};
                if (level_desc) {
                    find_sprite_webp_in_leveldesc(level_desc, k, x, y, cur_level_id, hint_webp, sizeof(hint_webp));
                }
                animate_image(level_ptr, simg, hint_webp[0] ? hint_webp : NULL, level_desc, cur_level_id);
            }
            node = *(const uint8_t * const *)node;
        }
    }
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
    return TRUE;
}
