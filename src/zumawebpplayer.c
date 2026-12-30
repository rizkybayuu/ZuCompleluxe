/* zumawebpplayer.c - Universal Animated WebP Playback Engine for Zuma Deluxe
 *
 * Drives all detected multi-frame .webp images cleanly across:
 *   - Menus, UI screens, buttons, dialogs, and overlays via WidgetManager::DrawScreen hook
 *   - Level background canvas (ZWP_PreDraw, opaque alpha flatten for hole rendering)
 *   - Multi-layer Sprites & Cutouts 0..20 via zumapriority.dll (ZWP_AnimateSprites)
 *
 * Modular hybrid design:
 *   - Subscribes dynamically to zumawebploader.dll (safe if disabled -> graceful no-op)
 *   - Links dynamically to zumapriority.dll!ZPR_GetList / ZPR_GetPriRange
 *   - Uses vtable[16] (BitsChanged) and 100% AOB resolution (zero hardcoded VAs)
 */
#define ZWP_BUILD
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0501
#endif
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include "zumawebpplayer.h"
#include "zumawebploader.h"
#include "zumawebp_player.h"
#include "zuma_hook_util.h"
#include "zuma_conf_path.h"

#define LEVEL_SPRITE_LAYERS 5
#define RESOLVE_INTERVAL_MS 3000

typedef uint8_t (__attribute__((thiscall)) *DrawScreenFn)(void *self);
typedef void (__attribute__((thiscall)) *ZwpDrawImgXYFn)(void *g, void *img, int x, int y);
typedef void (__attribute__((thiscall)) *ZwpDrawImgSrcFn)(void *g, void *img, int x, int y, const void *src);
typedef void (__attribute__((thiscall)) *ZwpDrawImgDstSrcFn)(void *g, void *img, const void *dst, const void *src);
typedef void (__attribute__((thiscall)) *ZwpDrawImgFXYFn)(void *g, void *img, float x, float y);
typedef int  (__stdcall *ZwlSubscribeFn)(ZWL_EventCallback cb, void *userdata);
typedef void (__stdcall *ZwlUnsubscribeFn)(ZWL_EventCallback cb, void *userdata);
typedef int  (__stdcall *ZwlResolvePathFn)(const char *req, char *out, size_t cap, int *is_webp, char *stem, size_t stem_cap);
typedef void *(__stdcall *ZprGetListFn)(void *hm, int pri);
typedef int   (__stdcall *ZprGetPriRangeFn)(int *lo, int *hi);

/* ------------------------------ Logging ------------------------------ */

static int s_log_count = 0;

static void logf_(const char *fmt, ...)
{
    if (s_log_count >= 100) return;
    char gdir[MAX_PATH] = {0};
    char logpath[MAX_PATH] = {0};
    zuma_get_game_dir(gdir, MAX_PATH);
    FILE *f = NULL;
    if (gdir[0] && strlen(gdir) + 16 < MAX_PATH) {
        snprintf(logpath, sizeof(logpath), "%s\\zumatest.log", gdir);
        if (GetFileAttributesA(logpath) != INVALID_FILE_ATTRIBUTES) f = fopen(logpath, "a");
    }
    if (!f && GetFileAttributesA("zumatest.log") != INVALID_FILE_ATTRIBUTES) {
        f = fopen("zumatest.log", "a");
    }
    if (!f) return;
    s_log_count++;
    fprintf(f, "[%8lu][WebPPlayer] ", (unsigned long)GetTickCount());
    va_list ap; va_start(ap, fmt); vfprintf(f, fmt, ap); va_end(ap);
    fputc('\n', f);
    fflush(f);
    fclose(f);
}

/* ------------------------------ Pixel Helpers ------------------------------ */

static uint32_t flat_pixel(uint32_t p)
{
    uint32_t a = p >> 24;
    if (a == 255) return p;
    uint32_t r = (((p >> 16) & 0xFF) * a + 127) / 255;
    uint32_t g = (((p >> 8)  & 0xFF) * a + 127) / 255;
    uint32_t b = (( p        & 0xFF) * a + 127) / 255;
    return 0xFF000000u | (r << 16) | (g << 8) | b;
}

static void blit_flat(uint32_t *dst, int dw, int dh, const uint32_t *src, int sw, int sh)
{
    int copy_w = (sw < dw) ? sw : dw;
    int copy_h = (sh < dh) ? sh : dh;
    for (int y = 0; y < copy_h; y++) {
        const uint32_t *srow = src + (size_t)y * sw;
        uint32_t *drow = dst + (size_t)y * dw;
        for (int x = 0; x < copy_w; x++) drow[x] = flat_pixel(srow[x]);
        for (int x = copy_w; x < dw; x++) drow[x] = 0xFF000000u;
    }
    for (int y = copy_h; y < dh; y++) {
        uint32_t *drow = dst + (size_t)y * dw;
        for (int x = 0; x < dw; x++) drow[x] = 0xFF000000u;
    }
}

static void blit_rgba(uint32_t *dst, int dw, int dh, const uint32_t *src, int sw, int sh)
{
    if (dw == sw && dh == sh) {
        memcpy(dst, src, (size_t)dw * (size_t)dh * sizeof(uint32_t));
        return;
    }
    int copy_w = (sw < dw) ? sw : dw;
    int copy_h = (sh < dh) ? sh : dh;
    for (int y = 0; y < copy_h; y++) {
        const uint32_t *srow = src + (size_t)y * sw;
        uint32_t *drow = dst + (size_t)y * dw;
        memcpy(drow, srow, (size_t)copy_w * sizeof(uint32_t));
        if (copy_w < dw) memset(drow + copy_w, 0, (size_t)(dw - copy_w) * sizeof(uint32_t));
    }
    for (int y = copy_h; y < dh; y++) {
        memset(dst + (size_t)y * dw, 0, (size_t)dw * sizeof(uint32_t));
    }
}

static uint32_t calc_bits_crc(const uint32_t *bits, int w, int h)
{
    if (!bits || w <= 0 || h <= 0) return 0;
    size_t n = (size_t)w * (size_t)h;
    uint32_t hval = 2166136261u;
    size_t step = n / 16;
    if (step < 1) step = 1;
    for (size_t i = 0; i < n; i += step) {
        hval ^= bits[i];
        hval *= 16777619u;
    }
    return hval ? hval : 1;
}

static void sync_webp_surface_fast(void *dd_img, const uint32_t *bits, int w, int h, int is_opaque, uint32_t slot_ticks)
{
    if (!dd_img || !bits || w <= 0 || h <= 0) return;
    if (!zhu_is_ddimage(dd_img, NULL)) {
        zhu_img_bits_changed(dd_img);
        return;
    }

    const int vc80 = zuma_abi_is_vc80();
    uint8_t *img = (uint8_t *)dd_img;
    void *dd_surf = *(void *const *)(img + (vc80 ? 0x70u : 0x48u));
    uint8_t no_lock = img[vc80 ? 0x75u : 0x4Cu];
    void **vt = *(void ***)img;

    if (is_opaque && dd_surf != NULL && no_lock == 0u && vt != NULL) {
        typedef uint8_t (__attribute__((thiscall)) *LockFn)(void *self);
        typedef uint8_t (__attribute__((thiscall)) *UnlockFn)(void *self);
        size_t lock_slot   = vc80 ? 47u : 34u;
        size_t unlock_slot = vc80 ? 48u : 35u;
        if (!IsBadReadPtr(vt, (unlock_slot + 1u) * sizeof(void *))) {
            LockFn fn_lock     = (LockFn)(uintptr_t)vt[lock_slot];
            UnlockFn fn_unlock = (UnlockFn)(uintptr_t)vt[unlock_slot];
            if (fn_lock && fn_unlock &&
                !IsBadCodePtr((FARPROC)(uintptr_t)fn_lock) &&
                !IsBadCodePtr((FARPROC)(uintptr_t)fn_unlock)) {
                int32_t lock_cnt = *(const int32_t *)(img + (vc80 ? 0x7Cu : 0x50u));
                const uint8_t *desc = img + (vc80 ? 0x80u : 0x54u);
                int did_lock = 0;
                if (lock_cnt > 0 && *(const void *const *)(desc + 0x24u) != NULL) {
                    did_lock = 0;
                } else if (fn_lock(dd_img)) {
                    did_lock = 1;
                } else {
                    did_lock = -1;
                }
                if (did_lock >= 0) {
                    void *lp_surf = *(void *const *)(desc + 0x24u);
                    LONG l_pitch  = *(const LONG *)(desc + 0x10u);
                    DWORD bpp     = *(const DWORD *)(desc + 0x54u);
                    DWORD rmask   = *(const DWORD *)(desc + 0x58u);
                    if (lp_surf && bpp == 32u && rmask == 0x00FF0000u && l_pitch >= (LONG)(w * 4)) {
                        if (l_pitch == (LONG)(w * 4)) {
                            memcpy(lp_surf, bits, (size_t)w * (size_t)h * 4u);
                        } else {
                            uint8_t *drow = (uint8_t *)lp_surf;
                            const uint8_t *srow = (const uint8_t *)bits;
                            size_t rb = (size_t)w * 4u;
                            for (int y = 0; y < h; y++) {
                                memcpy(drow, srow, rb);
                                drow += (size_t)l_pitch;
                                srow += rb;
                            }
                        }
                        if (did_lock == 1) fn_unlock(dd_img);
                        img[vc80 ? 0x51u : 0x2Du] = 0u; /* mHasTrans */
                        img[vc80 ? 0x52u : 0x2Eu] = 0u; /* mHasAlpha */
                        img[vc80 ? 0x64u : 0x3Cu] = 0u; /* mBitsChanged */
                        (*(uint32_t *)(img + (vc80 ? 0x3Cu : 0x18u)))++; /* mBitsChangedCount */
                        return;
                    }
                    if (did_lock == 1) fn_unlock(dd_img);
                }
            }
        }
    }

    if (!is_opaque && slot_ticks > 0u && dd_surf == NULL) {
        const uint32_t rle_off = vc80 ? 0x58u : 0x30u;
        if (*(void *const *)(img + rle_off + 0u) == NULL &&
            *(void *const *)(img + rle_off + 4u) == NULL &&
            *(void *const *)(img + rle_off + 8u) == NULL) {
            img[vc80 ? 0x51u : 0x2Du] = 1u; /* mHasTrans */
            img[vc80 ? 0x52u : 0x2Eu] = 1u; /* mHasAlpha */
            img[vc80 ? 0x64u : 0x3Cu] = 0u; /* mBitsChanged */
            (*(uint32_t *)(img + (vc80 ? 0x3Cu : 0x18u)))++; /* mBitsChangedCount */
            return;
        }
    }

    zhu_img_bits_changed(dd_img);
}

/* ------------------------------ Dynamic Animation Slots ------------------------------ */

typedef struct AnimSlot {
    void       *dd_img;
    void       *level_ptr;     /* non-NULL for HoleMgr BG/legacy sprite slots */
    WebpPlayer *player;
    uint32_t   *bits;
    uint32_t    last_blit_crc;
    uint32_t    checked_crc;
    DWORD       resolved_at;
    DWORD       last_drawn_ms; /* last timestamp this image was actually rendered on screen */
    char        path[300];
    char        level_id[64];
    int         flatten;       /* 1 for opaque level BG canvas, 0 for alpha sprites/UI/overlays */
    int         dirty;
    int         failed;
    int         from_loader;
    int         hibernated;
    int         paused;
    int         needs_frame0_reset;
    uint32_t    known_frames;
    unsigned    ticks;
} AnimSlot;

static AnimSlot *g_slots = NULL;
static int g_slot_count = 0;
static int g_slot_cap = 0;
static CRITICAL_SECTION g_cs;
static int g_cs_init = 0;

/* Fast lockless filter so non-WebP DrawImage calls cost ~1-2 pointer checks with zero locks */
#define MAX_FAST_TRACK 128
static void * volatile s_slot_imgs[MAX_FAST_TRACK];
static volatile int    s_slot_img_count = 0;
static volatile LONG   s_global_enabled = 1;
static int             t_in_drawscreen = 0;

/* Negative/positive resolution caches so 100Hz ZWP_PreDraw / ZWP_AnimateSprites never storm disk GetFileAttributesA */
#define MAX_BG_RESOLVE_CACHE 8
typedef struct BgResolveCache {
    void *level_ptr;
    void *dd_image;
    char  level_id[64];
    char  bg_str[260];
    int   has_webp;
    char  webp_path[300];
} BgResolveCache;
static BgResolveCache s_bg_cache[MAX_BG_RESOLVE_CACHE];
static int            s_bg_cache_cursor = 0;

#define MAX_NON_WEBP_SPRITES 256
typedef struct NonWebpSpriteEntry {
    const void *img;
    const void *desc;
} NonWebpSpriteEntry;
static NonWebpSpriteEntry s_non_webp_sprites[MAX_NON_WEBP_SPRITES];
static int                s_non_webp_count = 0;
static int                s_non_webp_cursor = 0;

static void clear_caches_for_image(const void *dd_img)
{
    if (!dd_img) return;
    for (int i = 0; i < MAX_BG_RESOLVE_CACHE; i++) {
        if (s_bg_cache[i].dd_image == dd_img) {
            s_bg_cache[i].level_ptr = NULL;
            s_bg_cache[i].dd_image = NULL;
        }
    }
    for (int i = s_non_webp_count - 1; i >= 0; i--) {
        if (s_non_webp_sprites[i].img == dd_img) {
            s_non_webp_sprites[i] = s_non_webp_sprites[s_non_webp_count - 1];
            s_non_webp_count--;
        }
    }
}

static void clear_bg_cache_for_holemgr(const void *level_ptr)
{
    if (!level_ptr) return;
    for (int i = 0; i < MAX_BG_RESOLVE_CACHE; i++) {
        if (s_bg_cache[i].level_ptr == level_ptr) {
            s_bg_cache[i].level_ptr = NULL;
            s_bg_cache[i].dd_image = NULL;
        }
    }
}

static void rebuild_fast_filter_locked(void)
{
    int cnt = 0;
    for (int i = 0; i < g_slot_count && cnt < MAX_FAST_TRACK; i++) {
        if (g_slots[i].dd_img && !g_slots[i].failed) {
            s_slot_imgs[cnt++] = g_slots[i].dd_img;
        }
    }
    s_slot_img_count = cnt;
}

static void ensure_cs(void)
{
    if (!g_cs_init) {
        InitializeCriticalSection(&g_cs);
        g_cs_init = 1;
    }
}

static void reset_slot(AnimSlot *s)
{
    if (!s) return;
    if (s->player) {
        wp_close(s->player);
        s->player = NULL;
    }
    s->bits = NULL;
    s->last_blit_crc = 0;
    s->checked_crc = 0;
    s->resolved_at = 0;
    s->dirty = 0;
    s->failed = 0;
    s->hibernated = 0;
    s->ticks = 0;
}

static int find_slot_index_locked(const void *dd_img, const void *level_ptr)
{
    for (int i = 0; i < g_slot_count; i++) {
        if (level_ptr) {
            if (g_slots[i].dd_img == dd_img && g_slots[i].level_ptr == level_ptr) return i;
        } else {
            if (g_slots[i].dd_img == dd_img) return i;
        }
    }
    return -1;
}

static AnimSlot *upsert_slot_locked(void *dd_img, void *level_ptr, const char *path, int flatten, int from_loader)
{
    int idx = find_slot_index_locked(dd_img, level_ptr);
    if (idx >= 0) {
        AnimSlot *s = &g_slots[idx];
        if (path && path[0] && _stricmp(s->path, path) != 0) {
            reset_slot(s);
            s->needs_frame0_reset = 0;
            snprintf(s->path, sizeof(s->path), "%s", path);
            s->path[sizeof(s->path) - 1] = 0;
            s->dirty = 1;
        }
        s->flatten = flatten;
        s->from_loader = from_loader;
        rebuild_fast_filter_locked();
        return s;
    }

    if (g_slot_count >= g_slot_cap) {
        int new_cap = g_slot_cap ? g_slot_cap * 2 : 64;
        AnimSlot *tmp = (AnimSlot *)realloc(g_slots, (size_t)new_cap * sizeof(AnimSlot));
        if (!tmp) return NULL;
        g_slots = tmp;
        g_slot_cap = new_cap;
    }
    AnimSlot *s = &g_slots[g_slot_count++];
    memset(s, 0, sizeof(*s));
    s->dd_img = dd_img;
    s->level_ptr = level_ptr;
    s->flatten = flatten;
    s->dirty = 1;
    s->from_loader = from_loader;
    s->last_drawn_ms = 0;
    if (path) {
        snprintf(s->path, sizeof(s->path), "%s", path);
        s->path[sizeof(s->path) - 1] = 0;
    }
    rebuild_fast_filter_locked();
    return s;
}

static void remove_slots_for_image(const void *dd_img)
{
    if (!dd_img || !g_cs_init) return;
    EnterCriticalSection(&g_cs);
    clear_caches_for_image(dd_img);
    int removed = 0;
    for (int i = g_slot_count - 1; i >= 0; i--) {
        if (g_slots[i].dd_img == dd_img) {
            reset_slot(&g_slots[i]);
            g_slots[i] = g_slots[g_slot_count - 1];
            memset(&g_slots[g_slot_count - 1], 0, sizeof(AnimSlot));
            g_slot_count--;
            removed = 1;
        }
    }
    if (removed) rebuild_fast_filter_locked();
    LeaveCriticalSection(&g_cs);
}

static void touch_drawn_image(const void *img)
{
    if (!img || !g_cs_init) return;
    int cnt = s_slot_img_count;
    if (cnt <= 0) return;
    int hit = 0;
    for (int i = 0; i < cnt && i < MAX_FAST_TRACK; i++) {
        if (s_slot_imgs[i] == img) { hit = 1; break; }
    }
    if (!hit) return;

    DWORD now = GetTickCount();
    if (!now) now = 1;
    EnterCriticalSection(&g_cs);
    for (int i = 0; i < g_slot_count; i++) {
        if (g_slots[i].dd_img == img) {
            g_slots[i].last_drawn_ms = now;
        }
    }
    LeaveCriticalSection(&g_cs);
}

static void invalidate_holemgr_slots_if_changed(void *level_ptr, const char *cur_level_id)
{
    if (!level_ptr || !cur_level_id || !cur_level_id[0] || !g_cs_init) return;
    static void *s_fast_hm[4] = {0};
    static char  s_fast_lvl[4][64] = {{0}};
    static int   s_fast_next = 0;
    for (int i = 0; i < 4; i++) {
        if (s_fast_hm[i] == level_ptr && strcmp(s_fast_lvl[i], cur_level_id) == 0) {
            return;
        }
    }
    EnterCriticalSection(&g_cs);
    clear_bg_cache_for_holemgr(level_ptr);
    for (int i = 0; i < g_slot_count; i++) {
        if (g_slots[i].level_ptr == level_ptr) {
            if (g_slots[i].level_id[0] != 0 && strcmp(g_slots[i].level_id, cur_level_id) != 0) {
                logf_("Level change '%s' -> '%s' on hm=%p (closing %s)",
                      g_slots[i].level_id, cur_level_id, level_ptr, g_slots[i].path);
                reset_slot(&g_slots[i]);
                g_slots[i].path[0] = 0;
                g_slots[i].needs_frame0_reset = 0;
            }
            snprintf(g_slots[i].level_id, sizeof(g_slots[i].level_id), "%s", cur_level_id);
            g_slots[i].level_id[sizeof(g_slots[i].level_id) - 1] = 0;
        }
    }
    int slot = -1;
    for (int i = 0; i < 4; i++) {
        if (s_fast_hm[i] == level_ptr) { slot = i; break; }
    }
    if (slot < 0) {
        slot = s_fast_next;
        s_fast_next = (s_fast_next + 1) & 3;
    }
    s_fast_hm[slot] = level_ptr;
    snprintf(s_fast_lvl[slot], sizeof(s_fast_lvl[slot]), "%s", cur_level_id);
    s_fast_lvl[slot][sizeof(s_fast_lvl[slot]) - 1] = 0;
    LeaveCriticalSection(&g_cs);
}

static int tick_single_slot(AnimSlot *s, DWORD now)
{
    if (!s || !s->dd_img || !s->path[0] || s->failed) return 0;
    if (s->player && s->ticks > 0u && !s->dirty && !wp_is_due(s->player, now)) return 0;

    uint8_t *img = (uint8_t *)s->dd_img;
    if (IsBadReadPtr(img, zhu_img_min_bytes())) return 0;

    int w = zhu_img_width(img);
    int h = zhu_img_height(img);
    uint32_t *bits = zhu_img_get_bits(img);
    if (!bits || w <= 0 || h <= 0) return 0;
    if (IsBadWritePtr(bits, (UINT_PTR)w * (UINT_PTR)h * 4u)) return 0;

    if (s->player && s->bits && s->bits != bits) {
        reset_slot(s);
    }

    if (s->player && s->bits == bits && s->last_blit_crc != 0) {
        uint32_t cur_crc = calc_bits_crc(bits, w, h);
        if (cur_crc != s->last_blit_crc) {
            /* External code overwrote pixels on this slot cleanly */
            reset_slot(s);
        }
    }

    if (!s->player) {
        WebpPlayer *np = wp_open_ex(s->path, 0);
        if (!np) {
            s->failed = 1;
            rebuild_fast_filter_locked();
            return 0;
        }
        if (wp_frame_count(np) <= 1) {
            wp_close(np);
            s->failed = 1; /* static webp; no animation ticks needed */
            rebuild_fast_filter_locked();
            return 0;
        }
        s->player = np;
        s->dirty = 1;
        s->hibernated = 0;
        s->resolved_at = now ? now : 1;
        logf_("Playing animated WebP: %s (%dx%d, frames=%u, img=%p, flat=%d)",
              s->path, wp_width(np), wp_height(np), wp_frame_count(np), s->dd_img, s->flatten);
    }

    int changed = wp_consume_ready_to_surface(s->player, now, bits, w, h, s->flatten);
    if (!changed) return 0;

    s->bits = bits;
    s->dirty = 0;
    s->last_blit_crc = calc_bits_crc(bits, w, h);
    sync_webp_surface_fast(s->dd_img, bits, w, h, s->flatten || !wp_has_alpha(s->player), s->ticks);
    s->needs_frame0_reset = (wp_current_frame(s->player) != 0) ? 1 : 0;
    s->ticks++;
    return 1;
}

/* ------------------------------ Loader Subscription ------------------------------ */

static int s_subscribed = 0;
static HMODULE s_subscribed_mod = NULL;

static void __stdcall on_loader_event(int evt, const ZWL_ImageInfo *info, void *userdata)
{
    (void)userdata;
    if (!info || !info->dd_img) return;
    ensure_cs();

    if (evt == ZWL_EVT_DESTROYED) {
        remove_slots_for_image(info->dd_img);
        return;
    }

    if (evt == ZWL_EVT_LOADED) {
        if (info->is_webp && info->frame_count > 1 && info->resolved_path[0]) {
            EnterCriticalSection(&g_cs);
            AnimSlot *s = upsert_slot_locked((void *)(uintptr_t)info->dd_img, NULL, info->resolved_path, 0, 1);
            if (s) s->known_frames = (uint32_t)info->frame_count;
            LeaveCriticalSection(&g_cs);
        }
    }
}

static HMODULE ensure_loader_subscribed(void)
{
    HMODULE hZwl = GetModuleHandleA("zumawebploader.dll");
    if (!hZwl) {
        if (s_subscribed) {
            s_subscribed = 0;
            s_subscribed_mod = NULL;
        }
        return NULL;
    }
    if (!s_subscribed || s_subscribed_mod != hZwl) {
        ZwlSubscribeFn fnSub = (ZwlSubscribeFn)(uintptr_t)GetProcAddress(hZwl, "ZWL_Subscribe");
        if (!fnSub) fnSub = (ZwlSubscribeFn)(uintptr_t)GetProcAddress(hZwl, "ZWL_Subscribe@8");
        if (fnSub) {
            s_subscribed = 1;
            s_subscribed_mod = hZwl;
            fnSub(on_loader_event, NULL);
        }
    }
    return hZwl;
}

/* ------------------------------ LevelDesc Helpers ------------------------------ */

static const uint8_t *get_level_desc_for_holemgr(const void *hole_mgr)
{
    if (!hole_mgr) return NULL;
    void **app_ptr = zhu_get_app_ptr(logf_);
    if (!app_ptr || IsBadReadPtr(app_ptr, sizeof(void *)) || !*app_ptr) return NULL;
    uint8_t *board = zhu_app_board(*app_ptr);
    uint32_t wb = zuma_abi_widget_bias();
    if (!board || IsBadReadPtr(board + wb, 0x100u)) return NULL;

    const void *active_hm  = *(const void **)(board + 0x74u + wb);
    const void *staging_hm = *(const void **)(board + 0x78u + wb);
    const uint8_t *desc = NULL;
    if (hole_mgr == active_hm)       desc = *(const uint8_t **)(board + 0xF8u + wb);
    else if (hole_mgr == staging_hm) desc = *(const uint8_t **)(board + 0xFCu + wb);
    if (!desc || IsBadReadPtr(desc, 0x90)) return NULL;
    return desc;
}

static int resolve_level_webp(HMODULE hZwl, const char *req, char *out_path, size_t cap)
{
    if (!hZwl || !req || !*req) return 0;
    static ZwlResolvePathFn s_fnRes = NULL;
    static HMODULE s_fnResMod = NULL;
    if (s_fnResMod != hZwl) {
        s_fnResMod = hZwl;
        s_fnRes = (ZwlResolvePathFn)(uintptr_t)GetProcAddress(hZwl, "ZWL_ResolvePath");
        if (!s_fnRes) s_fnRes = (ZwlResolvePathFn)(uintptr_t)GetProcAddress(hZwl, "ZWL_ResolvePath@24");
    }
    if (!s_fnRes) return 0;
    int is_webp = 0;
    if (s_fnRes(req, out_path, cap, &is_webp, NULL, 0) && is_webp) {
        return 1;
    }
    return 0;
}

static int find_sprite_webp_in_leveldesc(
    HMODULE hZwl, const uint8_t *level_desc, int pri, int x, int y,
    const char *cur_level_id, char *out_path, size_t cap)
{
    if (!hZwl || !level_desc || IsBadReadPtr(level_desc, 0x88)) return 0;
    const uint8_t *head = *(const uint8_t * const *)(level_desc + 0x80);
    if (!head || IsBadReadPtr(head, 8)) return 0;
    const uint8_t *node = *(const uint8_t * const *)head;
    for (int guard = 0; node && node != head && guard < 128; guard++) {
        if (IsBadReadPtr(node, 0x3C)) break;
        int spri = *(const int *)(node + 0x24);
        int sx   = *(const int *)(node + 0x28);
        int sy   = *(const int *)(node + 0x2C);
        int clean_spri = spri & 0xFFFF;
        if ((clean_spri == pri || (pri == 20 && clean_spri > 20)) && sx == x && sy == y) {
            char img_name[260];
            if (zhu_read_msvc_string(node + 0x08, img_name, sizeof(img_name))) {
                if (resolve_level_webp(hZwl, img_name, out_path, cap)) return 1;
                if (cur_level_id && cur_level_id[0]) {
                    char prefixed[300];
                    if (zhu_zcp_resolve_asset(cur_level_id, img_name, prefixed, (int)sizeof(prefixed))) {
                        if (resolve_level_webp(hZwl, prefixed, out_path, cap)) return 1;
                    }
                    snprintf(prefixed, sizeof(prefixed), "levels/%s/%s", cur_level_id, img_name);
                    prefixed[sizeof(prefixed) - 1] = 0;
                    if (resolve_level_webp(hZwl, prefixed, out_path, cap)) return 1;
                }
            }
        }
        node = *(const uint8_t * const *)node;
    }
    return 0;
}

/* ------------------------------ Universal DrawScreen & Demand Hooks ------------------------------ */

static ZHU_Hook s_hk_drawscreen;
static ZHU_Hook s_hk_draw_xy;
static ZHU_Hook s_hk_draw_src;
static ZHU_Hook s_hk_draw_dst_src;
static ZHU_Hook s_hk_draw_fxy;

static void __attribute__((thiscall)) hk_DrawImageXY(void *g, void *img, int x, int y)
{
    if (s_global_enabled && t_in_drawscreen > 0 && s_slot_img_count > 0) touch_drawn_image(img);
    ZwpDrawImgXYFn orig = (ZwpDrawImgXYFn)(uintptr_t)s_hk_draw_xy.trampoline;
    if (orig) orig(g, img, x, y);
}

static void __attribute__((thiscall)) hk_DrawImageSrc(void *g, void *img, int x, int y, const void *src)
{
    if (s_global_enabled && t_in_drawscreen > 0 && s_slot_img_count > 0) touch_drawn_image(img);
    ZwpDrawImgSrcFn orig = (ZwpDrawImgSrcFn)(uintptr_t)s_hk_draw_src.trampoline;
    if (orig) orig(g, img, x, y, src);
}

static void __attribute__((thiscall)) hk_DrawImageDstSrc(void *g, void *img, const void *dst, const void *src)
{
    if (s_global_enabled && t_in_drawscreen > 0 && s_slot_img_count > 0) touch_drawn_image(img);
    ZwpDrawImgDstSrcFn orig = (ZwpDrawImgDstSrcFn)(uintptr_t)s_hk_draw_dst_src.trampoline;
    if (orig) orig(g, img, dst, src);
}

static void __attribute__((thiscall)) hk_DrawImageFXY(void *g, void *img, float x, float y)
{
    if (s_global_enabled && t_in_drawscreen > 0 && s_slot_img_count > 0) touch_drawn_image(img);
    ZwpDrawImgFXYFn orig = (ZwpDrawImgFXYFn)(uintptr_t)s_hk_draw_fxy.trampoline;
    if (orig) orig(g, img, x, y);
}

static int s_webp_conf_loaded = 0;

static void load_initial_webp_conf(void)
{
    if (s_webp_conf_loaded) return;
    s_webp_conf_loaded = 1;
    char conf_path[MAX_PATH] = {0};
    zuma_conf_resolve_read(conf_path, sizeof(conf_path));
    if (conf_path[0]) {
        int val = (GetPrivateProfileIntA("ExtraOptions", "AnimatedWebP", 1, conf_path) != 0) ? 1 : 0;
        InterlockedExchange(&s_global_enabled, val);
        logf_("Init AnimatedWebP=%d from %s", val, conf_path);
    }
}

static void reset_slot_to_first_frame_locked(AnimSlot *s, DWORD now)
{
    if (!s || !s->dd_img || !s->path[0] || s->failed) return;
    uint8_t *img = (uint8_t *)s->dd_img;
    if (IsBadReadPtr(img, zhu_img_min_bytes())) return;

    int w = zhu_img_width(img);
    int h = zhu_img_height(img);
    uint32_t *bits = zhu_img_get_bits(img);
    if (!bits || w <= 0 || h <= 0) return;
    if (IsBadWritePtr(bits, (UINT_PTR)w * (UINT_PTR)h * 4u)) return;

    if (s->player) {
        if (wp_current_frame(s->player) != 0 || s->needs_frame0_reset || s->dirty || s->bits != bits) {
            int r = wp_set_frame_to_surface(s->player, 0, now, -1, bits, w, h, s->flatten, 1);
            if (r >= 0) {
                s->bits = bits;
                s->dirty = 0;
                s->last_blit_crc = calc_bits_crc(bits, w, h);
                sync_webp_surface_fast(s->dd_img, bits, w, h, s->flatten || !wp_has_alpha(s->player), s->ticks);
            }
        }
        s->needs_frame0_reset = 0;
    } else if (s->needs_frame0_reset) {
        int fw = 0, fh = 0;
        uint32_t fc = 0;
        uint32_t *pix = NULL;
        if (wp_decode_first_frame(s->path, &fw, &fh, &fc, NULL, &pix) && pix && fw > 0 && fh > 0) {
            if (s->flatten) {
                blit_flat(bits, w, h, pix, fw, fh);
            } else {
                blit_rgba(bits, w, h, pix, fw, fh);
            }
            s->bits = bits;
            s->dirty = 0;
            s->last_blit_crc = calc_bits_crc(bits, w, h);
            zhu_img_bits_changed(s->dd_img);
            s->needs_frame0_reset = 0;
        }
        if (pix) free(pix);
    }
}

void ZWP_API __cdecl ZWP_SetGlobalEnabled(int enabled)
{
    s_webp_conf_loaded = 1;
    LONG val = enabled ? 1 : 0;
    InterlockedExchange(&s_global_enabled, val);
    if (!val && g_cs_init) {
        DWORD now = GetTickCount();
        if (!now) now = 1;
        EnterCriticalSection(&g_cs);
        for (int i = 0; i < g_slot_count; i++) {
            reset_slot_to_first_frame_locked(&g_slots[i], now);
            if (g_slots[i].player) {
                reset_slot(&g_slots[i]);
            }
            g_slots[i].hibernated = 1;
        }
        LeaveCriticalSection(&g_cs);
        logf_("AnimatedWebP disabled -> all WebP slots reset to frame 0 and hibernated");
    } else if (val) {
        logf_("AnimatedWebP enabled -> slots resumed on demand");
    }
}

int ZWP_API __cdecl ZWP_IsGlobalEnabled(void)
{
    load_initial_webp_conf();
    return (int)s_global_enabled;
}

static __attribute__((used)) uint8_t __attribute__((thiscall)) hk_WidgetMgrDrawScreen(void *self);

__attribute__((naked)) static void hk_WidgetMgrDrawScreen_Steam(void)
{
    __asm__ __volatile__(
        "movl %%edi, %%ecx\n\t"
        "jmp %P0\n\t"
        :
        : "i"(hk_WidgetMgrDrawScreen)
    );
}

static __attribute__((used)) uint8_t __attribute__((thiscall)) hk_WidgetMgrDrawScreen(void *self)
{
    if (s_global_enabled) {
        HMODULE hZwl = ensure_loader_subscribed();
        if (hZwl && g_cs_init) {
            DWORD now = GetTickCount();
            if (!now) now = 1;
            EnterCriticalSection(&g_cs);
            for (int i = 0; i < g_slot_count; i++) {
                AnimSlot *s = &g_slots[i];
                if (!s->from_loader) continue;
                if (s->paused) {
                    /* Externally driven (e.g. zumatransition.dll hybrid time-warp): do not auto-tick or hibernate */
                    continue;
                }
                if (s->last_drawn_ms == 0) {
                    /* Preloaded off-screen image not yet drawn: keep hibernated (0 decoder RAM/CPU) */
                    if (s->player) {
                        reset_slot(s);
                        s->hibernated = 1;
                    }
                    continue;
                }
                DWORD age = now - s->last_drawn_ms;
                if (age <= 200u) {
                    tick_single_slot(s, now);
                } else if (s->player && age > 600u) {
                    logf_("Hibernating off-screen WebP: %s (img=%p)", s->path, s->dd_img);
                    reset_slot(s);
                    s->hibernated = 1;
                }
            }
            LeaveCriticalSection(&g_cs);
        }
    }

    t_in_drawscreen++;
    DrawScreenFn orig = (DrawScreenFn)(uintptr_t)s_hk_drawscreen.trampoline;
    uint8_t ret = 0;
    if (orig) {
        ret = zuma_abi_is_steam()
            ? zhu_call_wm_drawscreen((void *)(uintptr_t)orig, self)
            : orig(self);
    }
    t_in_drawscreen--;
    return ret;
}

/* ------------------------------ Exports Called by .anim Cave / Blends ------------------------------ */

int ZWP_API __cdecl ZWP_IsActive(void)
{
    return 1;
}

void ZWP_API __cdecl ZWP_NotifyDrawn(void *dd_img)
{
    touch_drawn_image(dd_img);
}

static void normalize_slot_stem(const char *in, char *out, size_t cap)
{
    if (!in || !out || cap == 0) return;
    snprintf(out, cap, "%s", in);
    out[cap - 1] = 0;
    for (size_t i = 0; out[i]; i++) {
        if (out[i] == '\\') out[i] = '/';
    }
    char *slash = strrchr(out, '/');
    char *dot = strrchr(slash ? slash : out, '.');
    if (dot && dot != (slash ? slash + 1 : out)) *dot = 0;
}

static int slot_matches_stem(const AnimSlot *s, const char *req_norm)
{
    if (!s || !s->path[0] || !req_norm || !req_norm[0]) return 0;
    char slot_norm[300];
    normalize_slot_stem(s->path, slot_norm, sizeof(slot_norm));
    if (_stricmp(slot_norm, req_norm) == 0) return 1;

    const char *slot_base = strrchr(slot_norm, '/');
    slot_base = slot_base ? (slot_base + 1) : slot_norm;
    const char *req_base = strrchr(req_norm, '/');
    req_base = req_base ? (req_base + 1) : req_norm;

    /* If caller passed a bare stem (no '/'), match basename directly */
    if (!strchr(req_norm, '/')) {
        return _stricmp(slot_base, req_norm) == 0;
    }
    /* Match images/<x> against imagescustomres/<x> seamlessly */
    const char *s_rel = slot_norm;
    if (_strnicmp(s_rel, "imagescustomres/", 16) == 0) s_rel += 16;
    else if (_strnicmp(s_rel, "images/", 7) == 0) s_rel += 7;
    const char *r_rel = req_norm;
    if (_strnicmp(r_rel, "imagescustomres/", 16) == 0) r_rel += 16;
    else if (_strnicmp(r_rel, "images/", 7) == 0) r_rel += 7;
    if (_stricmp(s_rel, r_rel) == 0) return 1;
    return _stricmp(slot_base, req_base) == 0;
}

static AnimSlot *find_slot_by_stem_locked(const char *stem)
{
    if (!stem || !stem[0]) return NULL;
    char norm[300];
    normalize_slot_stem(stem, norm, sizeof(norm));
    AnimSlot *fallback = NULL;
    for (int i = 0; i < g_slot_count; i++) {
        AnimSlot *s = &g_slots[i];
        if (!s->dd_img || s->failed) continue;
        if (!slot_matches_stem(s, norm)) continue;
        if (s->player) return s; /* Prefer live playing slot */
        if (!fallback) fallback = s;
    }
    return fallback;
}

int ZWP_API __cdecl ZWP_GetSlotInfo(const char *stem, uint32_t *out_cur_frame, uint32_t *out_total_frames, void **out_dd_img)
{
    if (out_cur_frame) *out_cur_frame = 0;
    if (out_total_frames) *out_total_frames = 0;
    if (out_dd_img) *out_dd_img = NULL;
    if (!stem || !stem[0] || !g_cs_init) return 0;

    int found = 0;
    EnterCriticalSection(&g_cs);
    AnimSlot *s = find_slot_by_stem_locked(stem);
    if (s) {
        found = 1;
        if (out_dd_img) *out_dd_img = s->dd_img;
        if (s->player) {
            if (out_cur_frame) *out_cur_frame = wp_current_frame(s->player);
            if (out_total_frames) *out_total_frames = wp_frame_count(s->player);
        } else {
            if (out_cur_frame) *out_cur_frame = 0;
            if (out_total_frames) *out_total_frames = s->known_frames;
        }
    }
    LeaveCriticalSection(&g_cs);
    return found;
}

int ZWP_API __cdecl ZWP_SetSlotFrame(const char *stem, uint32_t frame_idx, int prefetch_next)
{
    if (!stem || !stem[0] || !g_cs_init) return 0;
    DWORD now = GetTickCount();
    if (!now) now = 1;

    int ok = 0;
    EnterCriticalSection(&g_cs);
    AnimSlot *s = find_slot_by_stem_locked(stem);
    if (s && s->dd_img && !IsBadReadPtr(s->dd_img, zhu_img_min_bytes())) {
        uint8_t *img = (uint8_t *)s->dd_img;
        int w = zhu_img_width(img);
        int h = zhu_img_height(img);
        uint32_t *bits = zhu_img_get_bits(img);
        if (bits && w > 0 && h > 0 && !IsBadWritePtr(bits, (UINT_PTR)w * (UINT_PTR)h * 4u)) {
            if (!s->player) {
                WebpPlayer *np = wp_open_ex(s->path, 0);
                if (np && wp_frame_count(np) > 1) {
                    s->player = np;
                    s->dirty = 1;
                    s->hibernated = 0;
                    s->known_frames = wp_frame_count(np);
                    s->resolved_at = now;
                } else {
                    if (np) wp_close(np);
                    s->failed = 1;
                    rebuild_fast_filter_locked();
                }
            }
            if (s->player) {
                int force = (s->bits != bits || s->dirty) ? 1 : 0;
                int r = wp_set_frame_to_surface(s->player, frame_idx, now, prefetch_next,
                                                bits, w, h, s->flatten, force);
                if (r >= 0) {
                    if (r > 0) {
                        s->bits = bits;
                        s->dirty = 0;
                        s->last_blit_crc = calc_bits_crc(bits, w, h);
                        sync_webp_surface_fast(s->dd_img, bits, w, h, s->flatten || !wp_has_alpha(s->player), s->ticks);
                        s->needs_frame0_reset = (wp_current_frame(s->player) != 0) ? 1 : 0;
                    }
                    s->last_drawn_ms = now;
                    ok = 1;
                }
            }
        }
    }
    LeaveCriticalSection(&g_cs);
    return ok;
}

int ZWP_API __cdecl ZWP_SetSlotPaused(const char *stem, int paused)
{
    if (!stem || !stem[0] || !g_cs_init) return 0;
    DWORD now = GetTickCount();
    if (!now) now = 1;
    int found = 0;
    EnterCriticalSection(&g_cs);
    AnimSlot *s = find_slot_by_stem_locked(stem);
    if (s) {
        s->paused = paused ? 1 : 0;
        if (!s->paused) {
            s->last_drawn_ms = now;
            if (s->player) {
                /* Re-anchor timer cleanly to current frame so 1.0x resumes with zero skip */
                wp_set_frame(s->player, wp_current_frame(s->player), now, -1);
            }
        }
        found = 1;
    }
    LeaveCriticalSection(&g_cs);
    return found;
}

void ZWP_API __cdecl ZWP_PreDraw(void *level_ptr, void *dd_image)
{
    if (!s_global_enabled) return;
    HMODULE hZwl = ensure_loader_subscribed();
    if (!hZwl || !dd_image || IsBadReadPtr(dd_image, 0x20)) return;
    ensure_cs();

    const uint8_t *level_desc = get_level_desc_for_holemgr(level_ptr);
    char cur_level_id[64] = {0};
    if (level_desc) {
        zhu_read_msvc_string(level_desc + 0x04, cur_level_id, sizeof(cur_level_id));
        if (cur_level_id[0]) {
            invalidate_holemgr_slots_if_changed(level_ptr, cur_level_id);
        }
    }

    char bg_str[260] = {0};
    if (level_desc) {
        zhu_read_msvc_string(level_desc + 0x3C, bg_str, sizeof(bg_str));
    }

    char expected_webp[300] = {0};
    int cache_hit = 0;
    for (int i = 0; i < MAX_BG_RESOLVE_CACHE; i++) {
        BgResolveCache *bc = &s_bg_cache[i];
        if (bc->level_ptr == level_ptr && bc->dd_image == dd_image &&
            strcmp(bc->level_id, cur_level_id) == 0 && strcmp(bc->bg_str, bg_str) == 0) {
            cache_hit = 1;
            if (!bc->has_webp) return;
            snprintf(expected_webp, sizeof(expected_webp), "%s", bc->webp_path);
            expected_webp[sizeof(expected_webp) - 1] = 0;
            break;
        }
    }

    if (!cache_hit) {
        if (bg_str[0]) {
            if (!resolve_level_webp(hZwl, bg_str, expected_webp, sizeof(expected_webp)) && cur_level_id[0]) {
                char prefixed[300];
                if (!zhu_zcp_resolve_asset(cur_level_id, bg_str, prefixed, (int)sizeof(prefixed)) ||
                    !resolve_level_webp(hZwl, prefixed, expected_webp, sizeof(expected_webp))) {
                    snprintf(prefixed, sizeof(prefixed), "levels/%s/%s", cur_level_id, bg_str);
                    prefixed[sizeof(prefixed) - 1] = 0;
                    resolve_level_webp(hZwl, prefixed, expected_webp, sizeof(expected_webp));
                }
            }
        }
        EnterCriticalSection(&g_cs);
        int slot = s_bg_cache_cursor;
        s_bg_cache_cursor = (s_bg_cache_cursor + 1) % MAX_BG_RESOLVE_CACHE;
        BgResolveCache *bc = &s_bg_cache[slot];
        bc->level_ptr = level_ptr;
        bc->dd_image = dd_image;
        snprintf(bc->level_id, sizeof(bc->level_id), "%s", cur_level_id);
        snprintf(bc->bg_str, sizeof(bc->bg_str), "%s", bg_str);
        bc->has_webp = expected_webp[0] ? 1 : 0;
        if (bc->has_webp) {
            snprintf(bc->webp_path, sizeof(bc->webp_path), "%s", expected_webp);
        } else {
            bc->webp_path[0] = 0;
        }
        LeaveCriticalSection(&g_cs);
    }

    if (!expected_webp[0]) {
        /* This stage's BG is not a .webp: ensure any stale BG slot on (level_ptr, dd_image) is closed */
        EnterCriticalSection(&g_cs);
        int idx = find_slot_index_locked(dd_image, level_ptr);
        if (idx >= 0) {
            reset_slot(&g_slots[idx]);
            g_slots[idx].path[0] = 0;
            g_slots[idx].needs_frame0_reset = 0;
        }
        LeaveCriticalSection(&g_cs);
        return;
    }

    DWORD now = GetTickCount();
    if (!now) now = 1;
    EnterCriticalSection(&g_cs);
    AnimSlot *s = upsert_slot_locked(dd_image, level_ptr, expected_webp, 1 /* flatten opaque canvas */, 0);
    if (s) {
        s->last_drawn_ms = now;
        if (cur_level_id[0]) {
            snprintf(s->level_id, sizeof(s->level_id), "%s", cur_level_id);
            s->level_id[sizeof(s->level_id) - 1] = 0;
        }
        tick_single_slot(s, now);
    }
    LeaveCriticalSection(&g_cs);
}

static ZprGetListFn     s_zprGetList  = NULL;
static ZprGetPriRangeFn s_zprGetRange = NULL;

static int is_non_webp_cached(const void *simg, const void *level_desc)
{
    int cnt = s_non_webp_count;
    for (int i = 0; i < cnt && i < MAX_NON_WEBP_SPRITES; i++) {
        if (s_non_webp_sprites[i].img == simg && s_non_webp_sprites[i].desc == level_desc) {
            return 1;
        }
    }
    return 0;
}

static void record_non_webp_cached_locked(const void *simg, const void *level_desc)
{
    if (is_non_webp_cached(simg, level_desc)) return;
    int idx;
    if (s_non_webp_count < MAX_NON_WEBP_SPRITES) {
        idx = s_non_webp_count++;
    } else {
        idx = s_non_webp_cursor;
        s_non_webp_cursor = (s_non_webp_cursor + 1) % MAX_NON_WEBP_SPRITES;
    }
    s_non_webp_sprites[idx].img = simg;
    s_non_webp_sprites[idx].desc = level_desc;
}

static void animate_list(HMODULE hZwl, const uint8_t *head, int pri, void *level_ptr, const uint8_t *level_desc, const char *cur_level_id, DWORD now)
{
    if (!head || IsBadReadPtr(head, 8)) return;
    const uint8_t *node = *(const uint8_t * const *)head;
    for (int guard = 0; node && node != head && guard < 256; guard++) {
        if (IsBadReadPtr(node, 0x20)) break;
        void *simg = *(void * const *)(node + 0x1C);
        if (simg) {
            /* Lockless fast check: skip sprites already proven non-WebP for this level_desc */
            int tracked = 0;
            int tcnt = s_slot_img_count;
            for (int i = 0; i < tcnt && i < MAX_FAST_TRACK; i++) {
                if (s_slot_imgs[i] == simg) { tracked = 1; break; }
            }
            if (!tracked && is_non_webp_cached(simg, level_desc)) {
                node = *(const uint8_t * const *)node;
                continue;
            }

            /* If loader already registered this DDImage*, DrawScreen ticks it cleanly once per frame.
             * Mark last_drawn_ms = now so active sprites stay awake while off-screen preloaded levels stay hibernated. */
            int already_loader_managed = 0;
            EnterCriticalSection(&g_cs);
            int idx = find_slot_index_locked(simg, NULL);
            if (idx >= 0 && g_slots[idx].from_loader) {
                already_loader_managed = 1;
            }
            LeaveCriticalSection(&g_cs);

            if (!already_loader_managed && level_desc) {
                int x = *(const int *)(node + 0x0C);
                int y = *(const int *)(node + 0x10);
                char hint_webp[300] = {0};
                if (find_sprite_webp_in_leveldesc(hZwl, level_desc, pri, x, y, cur_level_id, hint_webp, sizeof(hint_webp))) {
                    EnterCriticalSection(&g_cs);
                    AnimSlot *s = upsert_slot_locked(simg, level_ptr, hint_webp, 0, 0);
                    if (s) {
                        s->last_drawn_ms = now ? now : 1;
                        tick_single_slot(s, now);
                    }
                    LeaveCriticalSection(&g_cs);
                } else {
                    EnterCriticalSection(&g_cs);
                    record_non_webp_cached_locked(simg, level_desc);
                    LeaveCriticalSection(&g_cs);
                }
            }
        }
        node = *(const uint8_t * const *)node;
    }
}

void ZWP_API __cdecl ZWP_AnimateSprites(void *level_ptr)
{
    if (!s_global_enabled) return;
    HMODULE hZwl = ensure_loader_subscribed();
    if (!hZwl || !level_ptr) return;
    ensure_cs();

    const uint8_t *level_desc = get_level_desc_for_holemgr(level_ptr);
    char cur_level_id[64] = {0};
    if (level_desc) {
        zhu_read_msvc_string(level_desc + 0x04, cur_level_id, sizeof(cur_level_id));
        if (cur_level_id[0]) {
            invalidate_holemgr_slots_if_changed(level_ptr, cur_level_id);
        }
    }

    const uint8_t *lv = (const uint8_t *)level_ptr;
    if (IsBadReadPtr(lv, 8 + LEVEL_SPRITE_LAYERS * 12)) return;

    DWORD now = GetTickCount();
    for (int k = 0; k < LEVEL_SPRITE_LAYERS; k++) {
        const uint8_t *head = *(const uint8_t * const *)(lv + 8 + k * 12);
        animate_list(hZwl, head, k, level_ptr, level_desc, cur_level_id, now);
    }

    HMODULE hZpr = GetModuleHandleA("zumapriority.dll");
    if (hZpr) {
        if (!s_zprGetList) {
            s_zprGetList = (ZprGetListFn)(uintptr_t)GetProcAddress(hZpr, "ZPR_GetList");
            if (!s_zprGetList) s_zprGetList = (ZprGetListFn)(uintptr_t)GetProcAddress(hZpr, "ZPR_GetList@8");
        }
        if (!s_zprGetRange) {
            s_zprGetRange = (ZprGetPriRangeFn)(uintptr_t)GetProcAddress(hZpr, "ZPR_GetPriRange");
            if (!s_zprGetRange) s_zprGetRange = (ZprGetPriRangeFn)(uintptr_t)GetProcAddress(hZpr, "ZPR_GetPriRange@8");
        }
        if (s_zprGetList && s_zprGetRange) {
            int lo = 0, hi = 0;
            s_zprGetRange(&lo, &hi);
            for (int p = lo; p <= hi; p++) {
                const uint8_t *L = (const uint8_t *)s_zprGetList((void *)lv, p);
                if (L && !IsBadReadPtr(L, 8)) {
                    const uint8_t *head = *(const uint8_t * const *)(L + 4);
                    animate_list(hZwl, head, p, level_ptr, level_desc, cur_level_id, now);
                }
            }
        }
    }
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID r)
{
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hinst);
        ensure_cs();
        load_initial_webp_conf();
        void *p_ds = zhu_get_widgetmgr_drawscreen(logf_);
        if (p_ds) {
            int vc80 = zuma_abi_is_vc80();
            int is_stm = zuma_abi_is_steam();
            zhu_install_trampoline(&s_hk_drawscreen, p_ds, vc80 ? 7 : 5,
                                   is_stm ? (void *)(uintptr_t)hk_WidgetMgrDrawScreen_Steam
                                          : (void *)(uintptr_t)hk_WidgetMgrDrawScreen,
                                   "WidgetManager::DrawScreen", logf_);
        }
        const ZHU_GraphicsFns *gf = zhu_get_graphics_fns(logf_);
        if (gf->draw_xy)      zhu_install_trampoline(&s_hk_draw_xy,      gf->draw_xy,      6, (void *)(uintptr_t)hk_DrawImageXY,     "Graphics::DrawImage(xy)", logf_);
        if (gf->draw_src)     zhu_install_trampoline(&s_hk_draw_src,     gf->draw_src,     6, (void *)(uintptr_t)hk_DrawImageSrc,    "Graphics::DrawImage(srcRect)", logf_);
        if (gf->draw_dst_src) zhu_install_trampoline(&s_hk_draw_dst_src, gf->draw_dst_src, 6, (void *)(uintptr_t)hk_DrawImageDstSrc, "Graphics::DrawImage(dst,src)", logf_);
        if (gf->draw_fxy)     zhu_install_trampoline(&s_hk_draw_fxy,     gf->draw_fxy,     6, (void *)(uintptr_t)hk_DrawImageFXY,    "Graphics::DrawImageF(xy)", logf_);
        ensure_loader_subscribed();
        logf_("zumawebpplayer.dll loaded (Universal Streaming + Demand-Driven WebP Engine active)");
    } else if (reason == DLL_PROCESS_DETACH) {
        HMODULE hZwl = GetModuleHandleA("zumawebploader.dll");
        if (hZwl && s_subscribed) {
            ZwlUnsubscribeFn fnUnsub = (ZwlUnsubscribeFn)(uintptr_t)GetProcAddress(hZwl, "ZWL_Unsubscribe");
            if (!fnUnsub) fnUnsub = (ZwlUnsubscribeFn)(uintptr_t)GetProcAddress(hZwl, "ZWL_Unsubscribe@8");
            if (fnUnsub) fnUnsub(on_loader_event, NULL);
        }
        if (r == NULL) {
            zhu_uninstall_trampoline(&s_hk_draw_fxy);
            zhu_uninstall_trampoline(&s_hk_draw_dst_src);
            zhu_uninstall_trampoline(&s_hk_draw_src);
            zhu_uninstall_trampoline(&s_hk_draw_xy);
            zhu_uninstall_trampoline(&s_hk_drawscreen);
        }
        if (g_cs_init) {
            EnterCriticalSection(&g_cs);
            for (int i = 0; i < g_slot_count; i++) reset_slot(&g_slots[i]);
            free(g_slots);
            g_slots = NULL;
            g_slot_count = g_slot_cap = 0;
            s_slot_img_count = 0;
            LeaveCriticalSection(&g_cs);
        }
    }
    return TRUE;
}
