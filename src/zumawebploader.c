/* zumawebploader.c - Universal WebP & Hierarchy Image Loader for Zuma Deluxe
 *
 * Replaces zumawebpbg/zumawebpsprite loading with a unified universal loader:
 *   - Supports ALL game images: levels/, images/, imagescustomres/, UI, cutouts, sprites
 *   - Extension fallback hierarchy: .webp -> .png -> .jpg -> .gif
 *   - Directory precedence: imagescustomres/ (all extensions) BEFORE images/
 *   - Protects native RGBA .webp alpha from legacy _alpha.gif / alphagrid overwrite
 *   - Dynamic DDImage* registry & event subscription for zumawebpplayer / zumaoverlay
 *   - 100% AOB resolution (zero hardcoded virtual addresses)
 */
#define ZWL_BUILD
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0501
#endif
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include "zumawebploader.h"
#include "zumawebp_player.h"
#include "zuma_abi.h"
#include "zuma_conf_path.h"
#include "zuma_hook_util.h"

typedef void *(__cdecl *ZWL_GameNewFn)(unsigned);
typedef void  (__attribute__((thiscall)) *ZWL_ImageCtorFn)(void *self);
typedef void *(__attribute__((thiscall)) *ZWL_SexyGetImgFn)(void *self, void *msvc_str);
typedef void *(__attribute__((thiscall)) *ZWL_SexyGetImgFn80)(void *self, void *msvc_str, int look_for_alpha);
typedef uint8_t (__attribute__((thiscall)) *ZWL_DoLoadImgFn)(void *self, void *img_res);
typedef void  (__attribute__((thiscall)) *ZWL_DDImgDtorFn)(void *self);

/* ------------------------------ Logging ------------------------------ */

static int s_log_count = 0;
static DWORD g_zwl_tls_bypass_customres = TLS_OUT_OF_INDEXES;

void ZWL_API __cdecl ZWL_PushBypassCustomres(void)
{
    if (g_zwl_tls_bypass_customres == TLS_OUT_OF_INDEXES) {
        DWORD slot = TlsAlloc();
        if (slot != TLS_OUT_OF_INDEXES) {
            if (InterlockedCompareExchange((volatile LONG *)&g_zwl_tls_bypass_customres, (LONG)slot, (LONG)TLS_OUT_OF_INDEXES) != (LONG)TLS_OUT_OF_INDEXES) {
                TlsFree(slot);
            }
        }
    }
    if (g_zwl_tls_bypass_customres != TLS_OUT_OF_INDEXES) {
        uintptr_t depth = (uintptr_t)TlsGetValue(g_zwl_tls_bypass_customres);
        TlsSetValue(g_zwl_tls_bypass_customres, (LPVOID)(depth + 1u));
    }
}

void ZWL_API __cdecl ZWL_PopBypassCustomres(void)
{
    if (g_zwl_tls_bypass_customres != TLS_OUT_OF_INDEXES) {
        uintptr_t depth = (uintptr_t)TlsGetValue(g_zwl_tls_bypass_customres);
        if (depth > 0u) {
            TlsSetValue(g_zwl_tls_bypass_customres, (LPVOID)(depth - 1u));
        }
    }
}

static void logf_(const char *fmt, ...)
{
    if (s_log_count >= 120) return;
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
    fprintf(f, "[%8lu][WebPLoader] ", (unsigned long)GetTickCount());
    va_list ap; va_start(ap, fmt); vfprintf(f, fmt, ap); va_end(ap);
    fputc('\n', f);
    fflush(f);
    fclose(f);
}

/* ------------------------------ Path & Hierarchy Resolver ------------------------------ */

static int file_exists(const char *p)
{
    if (!p || !*p) return 0;
    DWORD a = GetFileAttributesA(p);
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

static const char *const k_exts[] = { ".webp", ".png", ".jpg", ".jpeg", ".gif" };
#define NUM_EXTS 5

static int is_webp_ext(const char *path)
{
    if (!path) return 0;
    size_t n = strlen(path);
    return (n >= 5 && _strnicmp(path + n - 5, ".webp", 5) == 0);
}

static void strip_ext(const char *in, char *out, size_t cap)
{
    snprintf(out, cap, "%s", in ? in : "");
    out[cap - 1] = 0;
    for (size_t i = 0; out[i]; i++) {
        if (out[i] == '\\') out[i] = '/';
    }
    char *slash = strrchr(out, '/');
    char *dot = strrchr(slash ? slash : out, '.');
    if (dot && dot != (slash ? slash + 1 : out)) {
        *dot = 0;
    }
}

static int probe_stem_exts(const char *stem, char *out_path, size_t cap, int *out_is_webp)
{
    char cand[340];
    for (int i = 0; i < NUM_EXTS; i++) {
        snprintf(cand, sizeof(cand), "%s%s", stem, k_exts[i]);
        cand[sizeof(cand) - 1] = 0;
        if (file_exists(cand)) {
            snprintf(out_path, cap, "%s", cand);
            out_path[cap - 1] = 0;
            if (out_is_webp) *out_is_webp = (i == 0);
            return 1;
        }
    }
    return 0;
}

int ZWL_API __stdcall ZWL_ResolvePath(
    const char *req_name, char *out_path, size_t cap,
    int *out_is_webp, char *out_canon_stem, size_t stem_cap)
{
    if (out_path && cap > 0) out_path[0] = 0;
    if (out_is_webp) *out_is_webp = 0;
    if (out_canon_stem && stem_cap > 0) out_canon_stem[0] = 0;
    if (!req_name || !*req_name || !out_path || cap == 0) return 0;

    char norm[300];
    size_t i;
    for (i = 0; req_name[i] && i < sizeof(norm) - 1; i++) {
        norm[i] = (req_name[i] == '\\') ? '/' : req_name[i];
    }
    norm[i] = 0;

    /* Strip leading ./ if present */
    const char *p = norm;
    while (p[0] == '.' && p[1] == '/') p += 2;

    char stem[300];
    strip_ext(p, stem, sizeof(stem));

    /* Canonicalize stem (imagescustomres/foo -> images/foo for overlay matching) */
    if (out_canon_stem && stem_cap > 0) {
        if (_strnicmp(stem, "imagescustomres/", 16) == 0) {
            snprintf(out_canon_stem, stem_cap, "images/%s", stem + 16);
        } else {
            snprintf(out_canon_stem, stem_cap, "%s", stem);
        }
        out_canon_stem[stem_cap - 1] = 0;
    }

    int bypass_customres = (g_zwl_tls_bypass_customres != TLS_OUT_OF_INDEXES &&
                            TlsGetValue(g_zwl_tls_bypass_customres) != NULL);
    int customres_active = (!bypass_customres && GetModuleHandleA("zumareshandler.dll") != NULL);

    /* 1. If explicit file exists with .webp suffix, accept directly unless imagescustomres has an override */
    if (customres_active && _strnicmp(stem, "images/", 7) == 0) {
        char custom_stem[320];
        snprintf(custom_stem, sizeof(custom_stem), "imagescustomres/%s", stem + 7);
        custom_stem[sizeof(custom_stem) - 1] = 0;
        if (probe_stem_exts(custom_stem, out_path, cap, out_is_webp)) {
            return 1;
        }
    }

    /* 2. Check requested stem directly across .webp -> .png -> .jpg -> .gif */
    if (probe_stem_exts(stem, out_path, cap, out_is_webp)) {
        return 1;
    }

    /* 3. Exact filename passed (e.g. non-standard extension or explicit .webp) */
    if (file_exists(p)) {
        snprintf(out_path, cap, "%s", p);
        out_path[cap - 1] = 0;
        if (out_is_webp) *out_is_webp = is_webp_ext(p);
        return 1;
    }

    /* 4. If bare stem without slash, prefer active level dir, then levels/<stem> and levels/<dir>/<stem> */
    if (!strchr(stem, '/')) {
        char lev_stem[320];
        void **app_ptr = zhu_get_app_ptr(logf_);
        if (app_ptr && !IsBadReadPtr(app_ptr, sizeof(void *)) && *app_ptr) {
            uint8_t *board = zhu_app_board(*app_ptr);
            uint32_t wb = zuma_abi_widget_bias();
            if (board && !IsBadReadPtr(board + wb, 0x104u)) {
                const void *descs[2] = { *(const void **)(board + 0xF8u + wb), *(const void **)(board + 0xFCu + wb) };
                    for (int di = 0; di < 2; di++) {
                        const uint8_t *desc = (const uint8_t *)descs[di];
                        char active_id[64] = {0};
                        if (desc && !IsBadReadPtr(desc, 0x30) &&
                            zhu_read_msvc_string(desc + 0x04, active_id, sizeof(active_id))) {
                            if (!zhu_zcp_resolve_asset(active_id, stem, lev_stem, (int)sizeof(lev_stem))) {
                                snprintf(lev_stem, sizeof(lev_stem), "levels/%s/%s", active_id, stem);
                                lev_stem[sizeof(lev_stem) - 1] = 0;
                            }
                            if (probe_stem_exts(lev_stem, out_path, cap, out_is_webp)) {
                                if (out_canon_stem && stem_cap > 0) {
                                    snprintf(out_canon_stem, stem_cap, "%s", lev_stem);
                                    out_canon_stem[stem_cap - 1] = 0;
                                }
                                return 1;
                            }
                    }
                }
            }
        }

        snprintf(lev_stem, sizeof(lev_stem), "levels/%s", stem);
        lev_stem[sizeof(lev_stem) - 1] = 0;
        if (probe_stem_exts(lev_stem, out_path, cap, out_is_webp)) {
            if (out_canon_stem && stem_cap > 0) {
                snprintf(out_canon_stem, stem_cap, "%s", lev_stem);
                out_canon_stem[stem_cap - 1] = 0;
            }
            return 1;
        }

        WIN32_FIND_DATAA fd;
        HANDLE h = FindFirstFileA("levels/*", &fd);
        if (h != INVALID_HANDLE_VALUE) {
            do {
                if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != '.') {
                    snprintf(lev_stem, sizeof(lev_stem), "levels/%s/%s", fd.cFileName, stem);
                    lev_stem[sizeof(lev_stem) - 1] = 0;
                    if (probe_stem_exts(lev_stem, out_path, cap, out_is_webp)) {
                        if (out_canon_stem && stem_cap > 0) {
                            snprintf(out_canon_stem, stem_cap, "%s", lev_stem);
                            out_canon_stem[stem_cap - 1] = 0;
                        }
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

/* ------------------------------ Dynamic Registry & Subscribers ------------------------------ */

typedef struct RegistryNode {
    ZWL_ImageInfo info;
    struct RegistryNode *next;
} RegistryNode;

#define HASH_BUCKETS 1024
static RegistryNode *g_buckets[HASH_BUCKETS];
static CRITICAL_SECTION g_cs;
static int g_cs_init = 0;

typedef struct SubscriberEntry {
    ZWL_EventCallback cb;
    void *userdata;
} SubscriberEntry;

#define MAX_SUBSCRIBERS 16
static SubscriberEntry g_subs[MAX_SUBSCRIBERS];
static int g_num_subs = 0;

static void ensure_cs(void)
{
    if (!g_cs_init) {
        InitializeCriticalSection(&g_cs);
        g_cs_init = 1;
    }
}

static inline size_t hash_ptr(const void *p)
{
    uintptr_t v = (uintptr_t)p;
    v ^= (v >> 4);
    v *= 0x9E3779B1u;
    return (size_t)((v >> 3) & (HASH_BUCKETS - 1));
}

static void notify_subscribers_snapshot(int evt, const ZWL_ImageInfo *info)
{
    SubscriberEntry snap[MAX_SUBSCRIBERS];
    int count = 0;
    EnterCriticalSection(&g_cs);
    count = g_num_subs;
    if (count > MAX_SUBSCRIBERS) count = MAX_SUBSCRIBERS;
    if (count > 0) memcpy(snap, g_subs, (size_t)count * sizeof(SubscriberEntry));
    LeaveCriticalSection(&g_cs);

    for (int i = 0; i < count; i++) {
        if (snap[i].cb) snap[i].cb(evt, info, snap[i].userdata);
    }
}

static void registry_upsert(const ZWL_ImageInfo *info)
{
    if (!info || !info->dd_img) return;
    ensure_cs();
    size_t b = hash_ptr(info->dd_img);

    EnterCriticalSection(&g_cs);
    RegistryNode *n = g_buckets[b];
    while (n) {
        if (n->info.dd_img == info->dd_img) {
            n->info = *info;
            LeaveCriticalSection(&g_cs);
            notify_subscribers_snapshot(ZWL_EVT_LOADED, info);
            return;
        }
        n = n->next;
    }
    n = (RegistryNode *)calloc(1, sizeof(RegistryNode));
    if (n) {
        n->info = *info;
        n->next = g_buckets[b];
        g_buckets[b] = n;
    }
    LeaveCriticalSection(&g_cs);
    notify_subscribers_snapshot(ZWL_EVT_LOADED, info);
}

static void registry_remove(const void *dd_img)
{
    if (!dd_img || !g_cs_init) return;
    ZWL_ImageInfo removed;
    int found = 0;
    size_t b = hash_ptr(dd_img);

    EnterCriticalSection(&g_cs);
    RegistryNode **pp = &g_buckets[b];
    while (*pp) {
        RegistryNode *cur = *pp;
        if (cur->info.dd_img == dd_img) {
            removed = cur->info;
            *pp = cur->next;
            free(cur);
            found = 1;
            break;
        }
        pp = &cur->next;
    }
    LeaveCriticalSection(&g_cs);

    if (found) {
        notify_subscribers_snapshot(ZWL_EVT_DESTROYED, &removed);
    }
}

int ZWL_API __stdcall ZWL_QueryByImage(const void *dd_img, ZWL_ImageInfo *out_info)
{
    if (!dd_img || !g_cs_init) return 0;
    size_t b = hash_ptr(dd_img);
    int ok = 0;
    EnterCriticalSection(&g_cs);
    RegistryNode *n = g_buckets[b];
    while (n) {
        if (n->info.dd_img == dd_img) {
            if (out_info) *out_info = n->info;
            ok = 1;
            break;
        }
        n = n->next;
    }
    LeaveCriticalSection(&g_cs);
    return ok;
}

int ZWL_API __stdcall ZWL_Subscribe(ZWL_EventCallback cb, void *userdata)
{
    if (!cb) return 0;
    ensure_cs();

    /* Collect snapshot of existing loaded items to replay cleanly outside lock */
    ZWL_ImageInfo *replay = NULL;
    int replay_cnt = 0;
    int replay_cap = 0;

    EnterCriticalSection(&g_cs);
    for (int i = 0; i < g_num_subs; i++) {
        if (g_subs[i].cb == cb && g_subs[i].userdata == userdata) {
            LeaveCriticalSection(&g_cs);
            return 1;
        }
    }
    if (g_num_subs < MAX_SUBSCRIBERS) {
        g_subs[g_num_subs].cb = cb;
        g_subs[g_num_subs].userdata = userdata;
        g_num_subs++;
    }
    for (int b = 0; b < HASH_BUCKETS; b++) {
        for (RegistryNode *n = g_buckets[b]; n; n = n->next) {
            if (replay_cnt >= replay_cap) {
                int new_cap = replay_cap ? replay_cap * 2 : 128;
                ZWL_ImageInfo *tmp = (ZWL_ImageInfo *)realloc(replay, (size_t)new_cap * sizeof(ZWL_ImageInfo));
                if (!tmp) break;
                replay = tmp;
                replay_cap = new_cap;
            }
            if (replay_cnt < replay_cap) {
                replay[replay_cnt++] = n->info;
            }
        }
    }
    LeaveCriticalSection(&g_cs);

    if (replay) {
        for (int i = 0; i < replay_cnt; i++) {
            cb(ZWL_EVT_LOADED, &replay[i], userdata);
        }
        free(replay);
    }
    return 1;
}

void ZWL_API __stdcall ZWL_Unsubscribe(ZWL_EventCallback cb, void *userdata)
{
    if (!cb || !g_cs_init) return;
    EnterCriticalSection(&g_cs);
    for (int i = 0; i < g_num_subs; i++) {
        if (g_subs[i].cb == cb && g_subs[i].userdata == userdata) {
            for (int j = i + 1; j < g_num_subs; j++) g_subs[j - 1] = g_subs[j];
            g_num_subs--;
            break;
        }
    }
    LeaveCriticalSection(&g_cs);
}

/* ------------------------------ TLS Last Load Tracker ------------------------------ */

typedef struct LastLoadMeta {
    int  valid;
    int  attempted;
    char req_name[260];
    char canon_stem[260];
    char resolved_path[300];
    int  is_webp;
    int  frame_count;
    int  width;
    int  height;
} LastLoadMeta;

#define MAX_LOAD_DEPTH 8
#define MAX_LOAD_THREADS 4
typedef struct LoadThreadSlot {
    volatile LONG tid;
    LastLoadMeta  stack[MAX_LOAD_DEPTH];
    int           depth;
} LoadThreadSlot;

static LoadThreadSlot s_load_slots[MAX_LOAD_THREADS];

static LoadThreadSlot *zwl_load_slot(int create)
{
    LONG tid = (LONG)GetCurrentThreadId();
    if (!tid) tid = 1;
    for (int i = 0; i < MAX_LOAD_THREADS; i++) {
        if (s_load_slots[i].tid == tid) return &s_load_slots[i];
    }
    if (!create) return NULL;
    for (int i = 0; i < MAX_LOAD_THREADS; i++) {
        if (InterlockedCompareExchange(&s_load_slots[i].tid, tid, 0) == 0) {
            s_load_slots[i].depth = 0;
            return &s_load_slots[i];
        }
    }
    return &s_load_slots[0];
}

static void zwl_load_slot_maybe_release(LoadThreadSlot *slot)
{
    if (slot && slot != &s_load_slots[0] && slot->depth <= 0) {
        slot->depth = 0;
        InterlockedExchange(&slot->tid, 0);
    }
}

/* ------------------------------ Exports & Hooks ------------------------------ */

int ZWL_API __cdecl ZWL_IsActive(void)
{
    return 1;
}

void * ZWL_API __cdecl ZWL_LoadImage(const uint8_t *msvc_str, char allow_alpha)
{
    (void)allow_alpha;
    char req[260] = {0};
    if (!zhu_read_msvc_string(msvc_str, req, sizeof(req))) return NULL;

    char path[300] = {0};
    char canon_stem[260] = {0};
    int is_webp = 0;
    int found = ZWL_ResolvePath(req, path, sizeof(path), &is_webp, canon_stem, sizeof(canon_stem));

    LoadThreadSlot *ts = zwl_load_slot(0);
    if (ts && ts->depth > 0 && ts->depth <= MAX_LOAD_DEPTH) {
        LastLoadMeta *m = &ts->stack[ts->depth - 1];
        if (!m->attempted) {
            m->attempted = 1;
            if (found) {
                m->valid = 1;
                snprintf(m->req_name, sizeof(m->req_name), "%s", req);
                snprintf(m->canon_stem, sizeof(m->canon_stem), "%s", canon_stem);
                snprintf(m->resolved_path, sizeof(m->resolved_path), "%s", path);
                m->is_webp = is_webp;
                m->frame_count = 1;
                m->width = 0;
                m->height = 0;
            }
        }
    }

    /* Non-WebP (.png/.jpg/.gif) falls back cleanly to Zuma ImageLib::GetImage
     * (with PNG->JPG->GIF hierarchy and zumareshandler CreateFileA redirection). */
    if (!found || !is_webp) {
        return NULL;
    }

    ZWL_GameNewFn fnNew = (ZWL_GameNewFn)(uintptr_t)zhu_get_operator_new(logf_);
    ZWL_ImageCtorFn fnCtor = (ZWL_ImageCtorFn)(uintptr_t)zhu_get_imagelib_ctor(logf_);
    if (!fnNew || !fnCtor) {
        logf_("ZWL_LoadImage ERROR: missing AOB operator new=%p ctor=%p", fnNew, fnCtor);
        return NULL;
    }

    int w = 0, h = 0;
    uint32_t frame_cnt = 0;
    uint32_t *pix = NULL;
    if (!wp_decode_first_frame(path, &w, &h, &frame_cnt, fnNew, &pix) || !pix || w <= 0 || h <= 0) {
        logf_("ZWL_LoadImage FAIL %s: %s", path, wp_last_error());
        return NULL;
    }
    int frames = (int)frame_cnt;

    uint32_t *img = (uint32_t *)fnNew(0x10);
    if (!img) {
        return NULL;
    }
    fnCtor(img);
    img[1] = (uint32_t)w;
    img[2] = (uint32_t)h;
    img[3] = (uint32_t)(uintptr_t)pix;

    if (ts && ts->depth > 0 && ts->depth <= MAX_LOAD_DEPTH) {
        LastLoadMeta *m = &ts->stack[ts->depth - 1];
        if (m->valid && _stricmp(m->req_name, req) == 0) {
            m->frame_count = frames > 0 ? frames : 1;
            m->width = w;
            m->height = h;
        }
    }

    logf_("Loaded WebP '%s' -> '%s' %dx%d frames=%d", req, path, w, h, frames);
    return img;
}

static ZHU_Hook s_hk_sexy_getimg;
static ZHU_Hook s_hk_do_loadimg;
static ZHU_Hook s_hk_dd_dtor;

static void *zwl_record_sexy_getimage_result(const char *req, void *dd_img, int pushed)
{
    LastLoadMeta meta = {0};
    if (pushed) {
        LoadThreadSlot *ts = zwl_load_slot(0);
        if (ts && ts->depth > 0) {
            ts->depth--;
            meta = ts->stack[ts->depth];
            zwl_load_slot_maybe_release(ts);
        }
    }

    if (dd_img && !IsBadReadPtr(dd_img, zhu_img_min_bytes())) {
        ZWL_ImageInfo info;
        memset(&info, 0, sizeof(info));
        info.dd_img = dd_img;
        info.width  = zhu_img_width(dd_img);
        info.height = zhu_img_height(dd_img);
        if (meta.valid) {
            snprintf(info.req_name, sizeof(info.req_name), "%s", meta.req_name);
            snprintf(info.canon_stem, sizeof(info.canon_stem), "%s", meta.canon_stem);
            snprintf(info.resolved_path, sizeof(info.resolved_path), "%s", meta.resolved_path);
            info.is_webp = meta.is_webp;
            info.frame_count = meta.frame_count;
        } else if (req[0]) {
            snprintf(info.req_name, sizeof(info.req_name), "%s", req);
            ZWL_ResolvePath(req, info.resolved_path, sizeof(info.resolved_path),
                            &info.is_webp, info.canon_stem, sizeof(info.canon_stem));
            info.frame_count = 1;
        }
        registry_upsert(&info);
    }

    return dd_img;
}

static void * __attribute__((thiscall)) hk_SexyGetImage(void *self, void *msvc_str)
{
    char req[260] = {0};
    zhu_read_msvc_string(msvc_str, req, sizeof(req));

    int pushed = 0;
    {
        LoadThreadSlot *ts = zwl_load_slot(1);
        if (ts && ts->depth < MAX_LOAD_DEPTH) {
            memset(&ts->stack[ts->depth], 0, sizeof(LastLoadMeta));
            ts->depth++;
            pushed = 1;
        }
    }

    ZWL_SexyGetImgFn orig = (ZWL_SexyGetImgFn)(uintptr_t)s_hk_sexy_getimg.trampoline;
    void *dd_img = orig(self, msvc_str);
    return zwl_record_sexy_getimage_result(req, dd_img, pushed);
}

static void * __attribute__((thiscall)) hk_SexyGetImage_VC80(void *self, void *msvc_str, int look_for_alpha)
{
    char req[260] = {0};
    zhu_read_msvc_string(msvc_str, req, sizeof(req));

    int pushed = 0;
    {
        LoadThreadSlot *ts = zwl_load_slot(1);
        if (ts && ts->depth < MAX_LOAD_DEPTH) {
            memset(&ts->stack[ts->depth], 0, sizeof(LastLoadMeta));
            ts->depth++;
            pushed = 1;
        }
    }

    ZWL_SexyGetImgFn80 orig = (ZWL_SexyGetImgFn80)(uintptr_t)s_hk_sexy_getimg.trampoline;
    void *dd_img = orig(self, msvc_str, look_for_alpha);
    return zwl_record_sexy_getimage_result(req, dd_img, pushed);
}

static int zwl_png_has_alpha(const char *path)
{
    if (!path || !*path) return 0;
    size_t n = strlen(path);
    if (n < 4 || _strnicmp(path + n - 4, ".png", 4) != 0) return 0;
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    uint8_t hdr[33];
    if (fread(hdr, 1, 33, f) < 33) { fclose(f); return 0; }
    static const uint8_t png_sig[8] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };
    if (memcmp(hdr, png_sig, 8) != 0 || memcmp(hdr + 12, "IHDR", 4) != 0) {
        fclose(f);
        return 0;
    }
    uint8_t ctype = hdr[25];
    if (ctype == 4 || ctype == 6) {
        fclose(f);
        return 1;
    }
    if (ctype == 0 || ctype == 2 || ctype == 3) {
        for (int i = 0; i < 64; i++) {
            uint8_t ch[8];
            if (fread(ch, 1, 8, f) < 8) break;
            uint32_t clen = ((uint32_t)ch[0] << 24) | ((uint32_t)ch[1] << 16) |
                            ((uint32_t)ch[2] << 8)  | (uint32_t)ch[3];
            if (memcmp(ch + 4, "tRNS", 4) == 0) { fclose(f); return 1; }
            if (memcmp(ch + 4, "IDAT", 4) == 0 || memcmp(ch + 4, "IEND", 4) == 0) break;
            if (clen > 64 * 1024 * 1024 || fseek(f, (long)(clen + 4), SEEK_CUR) != 0) break;
        }
    }
    fclose(f);
    return 0;
}

static uint8_t __attribute__((thiscall)) hk_DoLoadImage(void *self, void *item)
{
    int vc80 = zuma_abi_is_vc80();
    size_t item_min = vc80 ? 0xACu : 0x8Cu;
    if (!item || IsBadReadPtr(item, item_min)) {
        ZWL_DoLoadImgFn orig = (ZWL_DoLoadImgFn)(uintptr_t)s_hk_do_loadimg.trampoline;
        return orig(self, item);
    }

    char req[260] = {0};
    zhu_read_msvc_string((const uint8_t *)item + (vc80 ? 0x40u : 0x20u), req, sizeof(req));

    char resolved_pre[300] = {0};
    char canon_pre[260] = {0};
    int is_webp_pre = 0;
    if (req[0]) {
        ZWL_ResolvePath(req, resolved_pre, sizeof(resolved_pre), &is_webp_pre, canon_pre, sizeof(canon_pre));
    }

    /* Native RGBA WebP/PNG protection: suppress mAlphaFile / mAlphaGridFile so legacy _alpha.gif
     * cannot mismatch dimensions or clobber native alpha channel. */
    uint32_t *p_alpha_size     = (uint32_t *)((uint8_t *)item + (vc80 ? 0x8Cu : 0x58u));
    uint32_t *p_alphagrid_size = (uint32_t *)((uint8_t *)item + (vc80 ? 0xA8u : 0x74u));
    uint32_t saved_alpha = *p_alpha_size;
    uint32_t saved_grid  = *p_alphagrid_size;
    int suppressed_alpha = 0;
    if ((is_webp_pre || zwl_png_has_alpha(resolved_pre)) && (saved_alpha != 0 || saved_grid != 0)) {
        *p_alpha_size = 0;
        *p_alphagrid_size = 0;
        suppressed_alpha = 1;
    }

    int pushed = 0;
    {
        LoadThreadSlot *ts = zwl_load_slot(1);
        if (ts && ts->depth < MAX_LOAD_DEPTH) {
            memset(&ts->stack[ts->depth], 0, sizeof(LastLoadMeta));
            ts->depth++;
            pushed = 1;
        }
    }

    ZWL_DoLoadImgFn orig = (ZWL_DoLoadImgFn)(uintptr_t)s_hk_do_loadimg.trampoline;
    uint8_t ok = orig(self, item);

    if (suppressed_alpha) {
        *p_alpha_size = saved_alpha;
        *p_alphagrid_size = saved_grid;
    }

    LastLoadMeta meta = {0};
    if (pushed) {
        LoadThreadSlot *ts = zwl_load_slot(0);
        if (ts && ts->depth > 0) {
            ts->depth--;
            meta = ts->stack[ts->depth];
            zwl_load_slot_maybe_release(ts);
        }
    }

    void *dd_img = zhu_imgres_get_ddimage(item);
    if ((ok & 0xFF) != 0 && dd_img && !IsBadReadPtr(dd_img, zhu_img_min_bytes())) {
        ZWL_ImageInfo info;
        memset(&info, 0, sizeof(info));
        info.dd_img = dd_img;
        info.width  = zhu_img_width(dd_img);
        info.height = zhu_img_height(dd_img);
        if (meta.valid) {
            snprintf(info.req_name, sizeof(info.req_name), "%s", meta.req_name);
            snprintf(info.canon_stem, sizeof(info.canon_stem), "%s", meta.canon_stem);
            snprintf(info.resolved_path, sizeof(info.resolved_path), "%s", meta.resolved_path);
            info.is_webp = meta.is_webp;
            info.frame_count = meta.frame_count;
        } else {
            snprintf(info.req_name, sizeof(info.req_name), "%s", req);
            snprintf(info.canon_stem, sizeof(info.canon_stem), "%s", canon_pre);
            snprintf(info.resolved_path, sizeof(info.resolved_path), "%s", resolved_pre);
            info.is_webp = is_webp_pre;
            info.frame_count = 1;
        }
        registry_upsert(&info);
    }

    return ok;
}

static void __attribute__((thiscall)) hk_DDImageDtor(void *self)
{
    if (self) registry_remove(self);
    ZWL_DDImgDtorFn orig = (ZWL_DDImgDtorFn)(uintptr_t)s_hk_dd_dtor.trampoline;
    if (orig) orig(self);
}

static void install_hooks(void)
{
    ensure_cs();
    void *p_sexy_gi = zhu_get_sexy_get_image(logf_);
    void *p_doload  = zhu_get_resmgr_doloadimage(logf_);
    void *p_dd_dtor = NULL;
    zhu_get_ddimage_dtor_and_vtbl(&p_dd_dtor, NULL, logf_);
    zhu_get_operator_new(logf_);
    zhu_get_imagelib_ctor(logf_);

    void *sexy_detour = zuma_abi_is_vc80()
        ? (void *)(uintptr_t)hk_SexyGetImage_VC80
        : (void *)(uintptr_t)hk_SexyGetImage;
    if (p_sexy_gi) zhu_install_trampoline(&s_hk_sexy_getimg, p_sexy_gi, 5, sexy_detour, "SexyAppBase::GetImage", logf_);
    if (p_doload)  zhu_install_trampoline(&s_hk_do_loadimg,  p_doload,  5, (void *)(uintptr_t)hk_DoLoadImage,   "ResourceManager::DoLoadImage", logf_);
    if (p_dd_dtor) zhu_install_trampoline(&s_hk_dd_dtor,     p_dd_dtor, 5, (void *)(uintptr_t)hk_DDImageDtor,   "DDImage::~DDImage", logf_);
}

static void uninstall_hooks(void)
{
    zhu_uninstall_trampoline(&s_hk_dd_dtor);
    zhu_uninstall_trampoline(&s_hk_do_loadimg);
    zhu_uninstall_trampoline(&s_hk_sexy_getimg);
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID r)
{
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hinst);
        if (g_zwl_tls_bypass_customres == TLS_OUT_OF_INDEXES) {
            g_zwl_tls_bypass_customres = TlsAlloc();
        }
        install_hooks();
        logf_("zumawebploader.dll loaded (Universal .webp->.png->.jpg->.gif Loader active)");
    } else if (reason == DLL_PROCESS_DETACH) {
        if (r == NULL) {
            uninstall_hooks();
            if (g_zwl_tls_bypass_customres != TLS_OUT_OF_INDEXES) {
                TlsFree(g_zwl_tls_bypass_customres);
                g_zwl_tls_bypass_customres = TLS_OUT_OF_INDEXES;
            }
        }
    }
    return TRUE;
}
