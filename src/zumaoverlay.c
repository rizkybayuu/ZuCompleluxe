/* zumaoverlay.c - Companion Multi-Layer Stacked Overlay Engine for Zuma Deluxe
 *
 * Modular hybrid DLL:
 *   - Discovers <image>_overlay or <image>_overlay1, plus stacked
 *     <image>_overlay2, <image>_overlay3, ... for ANY loaded image
 *   - Delegates actual image loading to SexyAppBase::GetImage (automatically
 *     using zumawebploader.dll's .webp->.png->.jpg->.gif + imagescustomres/ if active,
 *     or vanilla .png->.jpg->.gif if loader is disabled)
 *   - Reads properties/overlay.xml and blends layers using zumablends.dll's
 *     33 Affinity blend modes (falling back to Normal blend if zumablends.dll is off)
 *   - Subscribes to zumawebploader.dll OR falls back to independent AOB hooks if off
 *   - Copies parent draw position/rect via AOB hooks on Graphics::DrawImage*
 */
#define ZOV_BUILD
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0501
#endif
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <math.h>
#include "zumaoverlay.h"
#include "zumawebploader.h"
#include "zumablends.h"
#include "zuma_hook_util.h"
#include "zuma_conf_path.h"

#define MAX_OVERLAY_LAYERS 16
#define MAX_XML_RULES      256
#define HASH_BUCKETS       1024

typedef void *(__attribute__((thiscall)) *OV_SexyGetImgFn)(void *self, void *msvc_str);
typedef void *(__attribute__((thiscall)) *OV_SexyGetImgFn80)(void *self, void *msvc_str, int look_for_alpha);
typedef uint8_t (__attribute__((thiscall)) *OV_DoLoadImgFn)(void *self, void *img_res);
typedef void (__attribute__((thiscall)) *OV_DDImgDtorFn)(void *self);
typedef void (__attribute__((thiscall)) *OV_ScalarDtorFn)(void *self, int flags);
typedef uint8_t (__attribute__((thiscall)) *OV_DrawScreenFn)(void *self);
typedef void (__attribute__((thiscall)) *OV_DrawImgXYFn)(void *g, void *img, int x, int y);
typedef void (__attribute__((thiscall)) *OV_DrawImgSrcFn)(void *g, void *img, int x, int y, const ZBL_Rect *src);
typedef void (__attribute__((thiscall)) *OV_DrawImgDstSrcFn)(void *g, void *img, const ZBL_Rect *dst, const ZBL_Rect *src);
typedef void (__attribute__((thiscall)) *OV_DrawImgFXYFn)(void *g, void *img, float x, float y);

typedef int  (__stdcall *ZwlSubscribeFn)(ZWL_EventCallback cb, void *userdata);
typedef void (__stdcall *ZwlUnsubscribeFn)(ZWL_EventCallback cb, void *userdata);
typedef void (__stdcall *ZblBlendImageFn)(void *g, void *img, int x, int y, int blend_mode);
typedef void (__stdcall *ZblBlendImageRectFn)(void *g, void *img, const ZBL_Rect *dst, const ZBL_Rect *src, int blend_mode);
typedef int  (__stdcall *ZblParseBlendFn)(const char *name);

/* ------------------------------ Logging ------------------------------ */

static int s_log_count = 0;

static void logf_(const char *fmt, ...)
{
    if (s_log_count >= 120) return;
    char logpath[MAX_PATH];
    FILE *f = NULL;
    if (zuma_get_game_dir(logpath, MAX_PATH) &&
        strlen(logpath) + sizeof("\\zumatest.log") <= MAX_PATH) {
        strcat(logpath, "\\zumatest.log");
        if (GetFileAttributesA(logpath) != INVALID_FILE_ATTRIBUTES) f = fopen(logpath, "a");
    }
    if (!f && GetFileAttributesA("zumatest.log") != INVALID_FILE_ATTRIBUTES) {
        f = fopen("zumatest.log", "a");
    }
    if (!f) return;
    s_log_count++;
    fprintf(f, "[%8lu][Overlay] ", (unsigned long)GetTickCount());
    va_list ap; va_start(ap, fmt); vfprintf(f, fmt, ap); va_end(ap);
    fputc('\n', f);
    fflush(f);
    fclose(f);
}

/* ------------------------------ properties/overlay.xml Parser ------------------------------ */

typedef struct OverlayXmlRule {
    char name[128];
    char target[128];
    char level[64];
    char blend_str[48];
    int  layer; /* 0 = any / unspecified */
} OverlayXmlRule;

static OverlayXmlRule g_rules[MAX_XML_RULES];
static int g_num_rules = 0;
static FILETIME g_xml_mtime = {0, 0};
static int g_xml_checked = 0;

static void strip_ext_and_slash(const char *in, char *out, size_t cap)
{
    if (!in || !out || cap == 0) return;
    snprintf(out, cap, "%s", in);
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

static const char *base_stem_ptr(const char *stem)
{
    const char *sl = strrchr(stem, '/');
    return sl ? (sl + 1) : stem;
}

static int parse_xml_attr(const char *tag_start, const char *tag_end, const char *key, char *out, size_t cap)
{
    out[0] = 0;
    size_t klen = strlen(key);
    const char *p = tag_start;
    while (p < tag_end) {
        if ((p == tag_start || p[-1] == ' ' || p[-1] == '\t' || p[-1] == '\r' || p[-1] == '\n') &&
            _strnicmp(p, key, klen) == 0 && p[klen] == '=') {
            const char *v = p + klen + 1;
            if (v >= tag_end) break;
            char q = *v;
            if (q == '"' || q == '\'') {
                v++;
                const char *ve = (const char *)memchr(v, q, (size_t)(tag_end - v));
                if (ve) {
                    size_t n = (size_t)(ve - v);
                    if (n >= cap) n = cap - 1;
                    memcpy(out, v, n);
                    out[n] = 0;
                    return 1;
                }
            }
        }
        p++;
    }
    return 0;
}

static void reload_overlay_xml_if_needed(void)
{
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (!GetFileAttributesExA("properties/overlay.xml", GetFileExInfoStandard, &fad)) {
        if (!g_xml_checked) {
            g_xml_checked = 1;
            g_num_rules = 0;
        }
        return;
    }
    if (g_xml_checked &&
        fad.ftLastWriteTime.dwLowDateTime == g_xml_mtime.dwLowDateTime &&
        fad.ftLastWriteTime.dwHighDateTime == g_xml_mtime.dwHighDateTime) {
        return;
    }

    g_xml_checked = 1;
    g_xml_mtime = fad.ftLastWriteTime;
    g_num_rules = 0;

    FILE *f = fopen("properties/overlay.xml", "rb");
    if (!f) return;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0 || sz > 2 * 1024 * 1024) { fclose(f); return; }

    char *buf = (char *)malloc((size_t)sz + 1);
    if (!buf) { fclose(f); return; }
    fread(buf, 1, (size_t)sz, f);
    buf[sz] = 0;
    fclose(f);

    const char *p = buf;
    while (*p && g_num_rules < MAX_XML_RULES) {
        const char *tag = strchr(p, '<');
        if (!tag) break;
        if (strncmp(tag, "<!--", 4) == 0) {
            const char *end_c = strstr(tag + 4, "-->");
            if (!end_c) break;
            p = end_c + 3;
            continue;
        }
        const char *tag_end = strchr(tag + 1, '>');
        if (!tag_end) break;

        if (_strnicmp(tag + 1, "Overlay ", 8) == 0 || _strnicmp(tag + 1, "Overlay\t", 8) == 0 ||
            _strnicmp(tag + 1, "Overlay\r", 8) == 0 || _strnicmp(tag + 1, "Overlay\n", 8) == 0) {
            OverlayXmlRule rule;
            memset(&rule, 0, sizeof(rule));

            char raw_name[128] = {0}, raw_target[128] = {0}, layer_buf[16] = {0};
            if (!parse_xml_attr(tag + 8, tag_end, "name", raw_name, sizeof(raw_name))) {
                parse_xml_attr(tag + 8, tag_end, "image", raw_name, sizeof(raw_name));
            }
            parse_xml_attr(tag + 8, tag_end, "target", raw_target, sizeof(raw_target));
            parse_xml_attr(tag + 8, tag_end, "level", rule.level, sizeof(rule.level));
            parse_xml_attr(tag + 8, tag_end, "blend", rule.blend_str, sizeof(rule.blend_str));
            if (parse_xml_attr(tag + 8, tag_end, "layer", layer_buf, sizeof(layer_buf))) {
                rule.layer = atoi(layer_buf);
            }

            if (raw_name[0])   strip_ext_and_slash(raw_name, rule.name, sizeof(rule.name));
            if (raw_target[0]) strip_ext_and_slash(raw_target, rule.target, sizeof(rule.target));

            if ((rule.name[0] || rule.target[0]) && rule.blend_str[0]) {
                g_rules[g_num_rules++] = rule;
            }
        }
        p = tag_end + 1;
    }

    free(buf);
    logf_("Loaded %d rules from properties/overlay.xml", g_num_rules);
}

static int get_active_level_id(char *out, size_t cap)
{
    if (!out || cap == 0) return 0;
    out[0] = 0;
    void **app_ptr = zhu_get_app_ptr(logf_);
    if (!app_ptr || IsBadReadPtr(app_ptr, sizeof(void *)) || !*app_ptr) return 0;
    uint8_t *board = (uint8_t *)zhu_app_board(*app_ptr);
    uint32_t wb = zuma_abi_widget_bias();
    if (!board || IsBadReadPtr(board, 0x100u + wb)) return 0;
    const uint8_t *desc = *(const uint8_t **)(board + 0xF8u + wb);
    if (!desc || IsBadReadPtr(desc, 0x30)) return 0;
    return zhu_read_msvc_string(desc + 0x04, out, cap);
}

static int match_stem_or_base(const char *rule_s, const char *cand_stem)
{
    if (!rule_s[0] || !cand_stem[0]) return 0;
    if (_stricmp(rule_s, cand_stem) == 0) return 1;
    if (_stricmp(rule_s, base_stem_ptr(cand_stem)) == 0) return 1;
    if (_strnicmp(rule_s, "images/", 7) == 0 && _strnicmp(cand_stem, "imagescustomres/", 16) == 0) {
        if (_stricmp(rule_s + 7, cand_stem + 16) == 0) return 1;
    }
    return 0;
}

static int resolve_overlay_blend_mode(const char *parent_stem, const char *ov_stem, int layer_num)
{
    reload_overlay_xml_if_needed();
    if (g_num_rules == 0) return ZBL_BLEND_NORMAL;

    HMODULE hBlends = GetModuleHandleA("zumablends.dll");
    if (!hBlends) return ZBL_BLEND_NORMAL;
    ZblParseBlendFn fnParse = (ZblParseBlendFn)(uintptr_t)GetProcAddress(hBlends, "ZBL_ParseBlendName");
    if (!fnParse) fnParse = (ZblParseBlendFn)(uintptr_t)GetProcAddress(hBlends, "ZBL_ParseBlendName@4");
    if (!fnParse) return ZBL_BLEND_NORMAL;

    char active_level[64] = {0};
    get_active_level_id(active_level, sizeof(active_level));

    const char *best_blend = NULL;
    int best_score = 0;

    for (int i = 0; i < g_num_rules; i++) {
        const OverlayXmlRule *r = &g_rules[i];
        int score = 0;
        if (r->level[0]) {
            if (!active_level[0] || _stricmp(r->level, active_level) != 0) continue;
            score += 100;
        }
        int matched = 0;
        if (r->name[0] && match_stem_or_base(r->name, ov_stem)) {
            matched = 1;
            score += strchr(r->name, '/') ? 40 : 20;
        } else if (r->target[0] && match_stem_or_base(r->target, parent_stem)) {
            if (r->layer == 0 || r->layer == layer_num) {
                matched = 1;
                score += (r->layer == layer_num ? 30 : 10);
            }
        }
        if (matched && score > best_score) {
            best_score = score;
            best_blend = r->blend_str;
        }
    }

    return best_blend ? fnParse(best_blend) : ZBL_BLEND_NORMAL;
}

/* ------------------------------ Stem & File Helpers ------------------------------ */

static int file_exists(const char *p)
{
    DWORD a = GetFileAttributesA(p);
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

static int is_overlay_stem_name(const char *stem)
{
    if (!stem || !*stem) return 0;
    const char *base = base_stem_ptr(stem);
    size_t len = strlen(base);
    /* Match trailing "_overlay" or "_overlay<digits>" */
    size_t d = len;
    while (d > 0 && base[d - 1] >= '0' && base[d - 1] <= '9') d--;
    if (d >= 8 && _strnicmp(base + d - 8, "_overlay", 8) == 0) return 1;
    return 0;
}

static int any_overlay_file_exists_for_stem(const char *stem)
{
    char pattern[340];
    WIN32_FIND_DATAA fd;
    HANDLE h;

    snprintf(pattern, sizeof(pattern), "%s_overlay*.*", stem);
    pattern[sizeof(pattern) - 1] = 0;
    h = FindFirstFileA(pattern, &fd);
    if (h != INVALID_HANDLE_VALUE) { FindClose(h); return 1; }

    if (GetModuleHandleA("zumareshandler.dll") && _strnicmp(stem, "images/", 7) == 0) {
        snprintf(pattern, sizeof(pattern), "imagescustomres/%s_overlay*.*", stem + 7);
        pattern[sizeof(pattern) - 1] = 0;
        h = FindFirstFileA(pattern, &fd);
        if (h != INVALID_HANDLE_VALUE) { FindClose(h); return 1; }
    }
    return 0;
}

static int overlay_stem_has_asset(const char *ov_stem)
{
    static const char *const k_with_webp[] = { ".webp", ".png", ".jpg", ".jpeg", ".gif" };
    static const char *const k_no_webp[]   = { ".png", ".jpg", ".jpeg", ".gif" };
    int has_webp = (GetModuleHandleA("zumawebploader.dll") != NULL);
    const char *const *exts = has_webp ? k_with_webp : k_no_webp;
    int nexts = has_webp ? 5 : 4;
    int has_customres = (GetModuleHandleA("zumareshandler.dll") != NULL && _strnicmp(ov_stem, "images/", 7) == 0);

    char cand[340];
    if (has_customres) {
        for (int i = 0; i < nexts; i++) {
            snprintf(cand, sizeof(cand), "imagescustomres/%s%s", ov_stem + 7, exts[i]);
            cand[sizeof(cand) - 1] = 0;
            if (file_exists(cand)) return 1;
        }
    }
    for (int i = 0; i < nexts; i++) {
        snprintf(cand, sizeof(cand), "%s%s", ov_stem, exts[i]);
        cand[sizeof(cand) - 1] = 0;
        if (file_exists(cand)) return 1;
    }
    return 0;
}

/* ------------------------------ Parent / Child Overlay Registry ------------------------------ */

typedef struct OverlayLayer {
    void *ov_img;
    char  ov_stem[260];
    int   layer_num;
} OverlayLayer;

typedef struct OverlayEntry {
    void        *parent_img;
    char         parent_stem[260];
    int          count;
    OverlayLayer layers[MAX_OVERLAY_LAYERS];
    struct OverlayEntry *next;
} OverlayEntry;

typedef struct ChildImgNode {
    const void *img;
    struct ChildImgNode *next;
} ChildImgNode;

static OverlayEntry *g_parent_buckets[HASH_BUCKETS];
static ChildImgNode *g_child_buckets[HASH_BUCKETS];
static volatile LONG g_parent_bucket_cnt[HASH_BUCKETS];
static volatile LONG g_child_bucket_cnt[HASH_BUCKETS];
static volatile LONG g_total_parents = 0;
static volatile LONG g_total_children = 0;
static CRITICAL_SECTION g_cs;
static int g_cs_init = 0;

static int   t_overlay_loading  = 0;
static int   t_overlay_drawing  = 0;
static int   t_in_drawscreen    = 0;
static void *t_loadlevel_bg_dst = NULL;
static void *t_loadlevel_bg_src = NULL;

static void *s_captured_app = NULL;

static ZHU_Hook s_hk_drawscreen;
static ZHU_Hook s_hk_draw_xy;
static ZHU_Hook s_hk_draw_src;
static ZHU_Hook s_hk_draw_dst_src;
static ZHU_Hook s_hk_draw_fxy;
static ZHU_Hook s_hk_loadlevel_prep;
static ZHU_Hook s_hk_loadlevel_blit;
static ZHU_Hook s_hk_sexy_getimg;
static ZHU_Hook s_hk_do_loadimg;
static ZHU_Hook s_hk_dd_dtor;

static int s_using_standalone_loader_hooks = 0;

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

static void mark_child_overlay_locked(const void *img, int add)
{
    size_t b = hash_ptr(img);
    if (add) {
        for (ChildImgNode *c = g_child_buckets[b]; c; c = c->next) {
            if (c->img == img) return;
        }
        ChildImgNode *c = (ChildImgNode *)calloc(1, sizeof(ChildImgNode));
        if (c) {
            c->img = img;
            c->next = g_child_buckets[b];
            g_child_buckets[b] = c;
            InterlockedIncrement(&g_child_bucket_cnt[b]);
            InterlockedIncrement(&g_total_children);
        }
    } else {
        ChildImgNode **pp = &g_child_buckets[b];
        while (*pp) {
            ChildImgNode *cur = *pp;
            if (cur->img == img) {
                *pp = cur->next;
                InterlockedDecrement(&g_child_bucket_cnt[b]);
                InterlockedDecrement(&g_total_children);
                free(cur);
                return;
            }
            pp = &cur->next;
        }
    }
}

static int is_child_overlay(const void *img)
{
    if (!img || !g_cs_init) return 0;
    if (g_total_children == 0) return 0;
    size_t b = hash_ptr(img);
    if (g_child_bucket_cnt[b] == 0) return 0;
    int found = 0;
    EnterCriticalSection(&g_cs);
    for (ChildImgNode *c = g_child_buckets[b]; c; c = c->next) {
        if (c->img == img) { found = 1; break; }
    }
    LeaveCriticalSection(&g_cs);
    return found;
}

static void destroy_overlay_image_list(OverlayLayer *layers, int count)
{
    for (int i = 0; i < count; i++) {
        void *ov = layers[i].ov_img;
        if (!ov || IsBadReadPtr(ov, sizeof(void *))) continue;
        EnterCriticalSection(&g_cs);
        mark_child_overlay_locked(ov, 0);
        LeaveCriticalSection(&g_cs);
        void **vt = *(void ***)ov;
        if (vt && !IsBadReadPtr(vt, sizeof(void *))) {
            OV_ScalarDtorFn dtor = (OV_ScalarDtorFn)vt[0];
            if (dtor && !IsBadCodePtr((FARPROC)(uintptr_t)dtor)) {
                dtor(ov, 1);
            }
        }
    }
}

static void remove_parent_entry(const void *parent_img, int destroy_children)
{
    if (!parent_img || !g_cs_init) return;
    OverlayLayer to_free[MAX_OVERLAY_LAYERS];
    int free_cnt = 0;
    size_t b = hash_ptr(parent_img);

    EnterCriticalSection(&g_cs);
    OverlayEntry **pp = &g_parent_buckets[b];
    while (*pp) {
        OverlayEntry *cur = *pp;
        if (cur->parent_img == parent_img) {
            *pp = cur->next;
            InterlockedDecrement(&g_parent_bucket_cnt[b]);
            InterlockedDecrement(&g_total_parents);
            if (destroy_children && cur->count > 0) {
                free_cnt = cur->count;
                memcpy(to_free, cur->layers, (size_t)free_cnt * sizeof(OverlayLayer));
            } else {
                for (int i = 0; i < cur->count; i++) mark_child_overlay_locked(cur->layers[i].ov_img, 0);
            }
            free(cur);
            break;
        }
        pp = &cur->next;
    }
    LeaveCriticalSection(&g_cs);

    if (free_cnt > 0) destroy_overlay_image_list(to_free, free_cnt);
}

static void *get_app_instance(void)
{
    if (s_captured_app) return s_captured_app;
    void **p_app = zhu_get_app_ptr(logf_);
    if (p_app && !IsBadReadPtr(p_app, sizeof(void *)) && *p_app) {
        return *p_app;
    }
    return NULL;
}

static void *call_sexy_get_image(const char *stem_path)
{
    void *app = get_app_instance();
    void *fn = s_hk_sexy_getimg.installed ? s_hk_sexy_getimg.trampoline : zhu_get_sexy_get_image(logf_);
    if (!app || !fn) return NULL;

    ZHU_MsvcString ms;
    zhu_init_temp_msvc_string(&ms, stem_path);
    return zhu_call_sexy_get_image(fn, app, &ms, 1);
}

static void attach_overlays_for_parent(void *parent_img, const char *raw_stem)
{
    if (!parent_img || !raw_stem || !*raw_stem) return;
    if (t_overlay_loading > 0) return;

    char canon_stem[260];
    strip_ext_and_slash(raw_stem, canon_stem, sizeof(canon_stem));
    if (_strnicmp(canon_stem, "imagescustomres/", 16) == 0) {
        char tmp[260];
        snprintf(tmp, sizeof(tmp), "images/%s", canon_stem + 16);
        snprintf(canon_stem, sizeof(canon_stem), "%s", tmp);
    }
    if (!canon_stem[0] || is_overlay_stem_name(canon_stem)) return;

    /* Fast single-probe check before allocating or querying SexyAppBase::GetImage */
    if (!any_overlay_file_exists_for_stem(canon_stem)) {
        return;
    }

    OverlayLayer found_layers[MAX_OVERLAY_LAYERS];
    int found_cnt = 0;

    t_overlay_loading++;

    /* Layer 1 accepts both <stem>_overlay and <stem>_overlay1 */
    char ov_stem[280];
    snprintf(ov_stem, sizeof(ov_stem), "%s_overlay", canon_stem);
    ov_stem[sizeof(ov_stem) - 1] = 0;
    if (!overlay_stem_has_asset(ov_stem)) {
        snprintf(ov_stem, sizeof(ov_stem), "%s_overlay1", canon_stem);
        ov_stem[sizeof(ov_stem) - 1] = 0;
    }
    if (overlay_stem_has_asset(ov_stem)) {
        void *ov_img = call_sexy_get_image(ov_stem);
        if (ov_img) {
            found_layers[found_cnt].ov_img = ov_img;
            snprintf(found_layers[found_cnt].ov_stem, sizeof(found_layers[found_cnt].ov_stem), "%s", ov_stem);
            found_layers[found_cnt].layer_num = 1;
            found_cnt++;
        }
    }

    /* Stacked layers _overlay2, _overlay3, ... */
    for (int layer = 2; layer <= MAX_OVERLAY_LAYERS; layer++) {
        snprintf(ov_stem, sizeof(ov_stem), "%s_overlay%d", canon_stem, layer);
        ov_stem[sizeof(ov_stem) - 1] = 0;
        if (overlay_stem_has_asset(ov_stem)) {
            void *ov_img = call_sexy_get_image(ov_stem);
            if (ov_img) {
                found_layers[found_cnt].ov_img = ov_img;
                snprintf(found_layers[found_cnt].ov_stem, sizeof(found_layers[found_cnt].ov_stem), "%s", ov_stem);
                found_layers[found_cnt].layer_num = layer;
                found_cnt++;
            }
        }
    }

    t_overlay_loading--;

    if (found_cnt == 0) return;

    remove_parent_entry(parent_img, 1);

    ensure_cs();
    size_t b = hash_ptr(parent_img);
    OverlayEntry *e = (OverlayEntry *)calloc(1, sizeof(OverlayEntry));
    if (!e) {
        destroy_overlay_image_list(found_layers, found_cnt);
        return;
    }
    e->parent_img = parent_img;
    snprintf(e->parent_stem, sizeof(e->parent_stem), "%s", canon_stem);
    e->count = found_cnt;
    memcpy(e->layers, found_layers, (size_t)found_cnt * sizeof(OverlayLayer));

    EnterCriticalSection(&g_cs);
    for (int i = 0; i < found_cnt; i++) mark_child_overlay_locked(found_layers[i].ov_img, 1);
    e->next = g_parent_buckets[b];
    g_parent_buckets[b] = e;
    InterlockedIncrement(&g_parent_bucket_cnt[b]);
    InterlockedIncrement(&g_total_parents);
    LeaveCriticalSection(&g_cs);

    logf_("Attached %d overlay(s) onto '%s' (img=%p)", found_cnt, canon_stem, parent_img);
}

/* Transfers ownership of parent overlays onto HoleMgr mBgImage during LoadLevel blit */
static void transfer_overlays(void *src_parent, void *dst_parent)
{
    if (!src_parent || !dst_parent || src_parent == dst_parent || !g_cs_init) return;

    size_t bs = hash_ptr(src_parent);
    OverlayEntry *moved = NULL;

    EnterCriticalSection(&g_cs);
    OverlayEntry **pp = &g_parent_buckets[bs];
    while (*pp) {
        if ((*pp)->parent_img == src_parent) {
            moved = *pp;
            *pp = moved->next;
            InterlockedDecrement(&g_parent_bucket_cnt[bs]);
            InterlockedDecrement(&g_total_parents);
            break;
        }
        pp = &(*pp)->next;
    }
    LeaveCriticalSection(&g_cs);

    if (!moved) return;

    /* Free any previous overlays attached to dst_parent before re-attaching */
    remove_parent_entry(dst_parent, 1);

    moved->parent_img = dst_parent;
    size_t bd = hash_ptr(dst_parent);
    EnterCriticalSection(&g_cs);
    moved->next = g_parent_buckets[bd];
    g_parent_buckets[bd] = moved;
    InterlockedIncrement(&g_parent_bucket_cnt[bd]);
    InterlockedIncrement(&g_total_parents);
    LeaveCriticalSection(&g_cs);

    logf_("Propagated %d overlay(s) '%s' -> mBgImage (%p)", moved->count, moved->parent_stem, dst_parent);
}

static int snapshot_overlays_for(const void *parent_img, char *out_parent_stem, size_t stem_cap, OverlayLayer *out_layers, int max_out)
{
    if (!parent_img || !g_cs_init) return 0;
    if (g_total_parents == 0) return 0;
    size_t b = hash_ptr(parent_img);
    if (g_parent_bucket_cnt[b] == 0) return 0;
    int cnt = 0;

    EnterCriticalSection(&g_cs);
    for (OverlayEntry *e = g_parent_buckets[b]; e; e = e->next) {
        if (e->parent_img == parent_img) {
            if (out_parent_stem && stem_cap > 0) {
                snprintf(out_parent_stem, stem_cap, "%s", e->parent_stem);
                out_parent_stem[stem_cap - 1] = 0;
            }
            cnt = e->count;
            if (cnt > max_out) cnt = max_out;
            if (cnt > 0) memcpy(out_layers, e->layers, (size_t)cnt * sizeof(OverlayLayer));
            break;
        }
    }
    LeaveCriticalSection(&g_cs);
    return cnt;
}

/* ------------------------------ Overlay Draw Engine ------------------------------ */

static void draw_single_overlay_layer(
    void *g, void *parent_img, void *ov_img, int blend_mode,
    int mode_kind, int ix, int iy, float fx, float fy,
    const ZBL_Rect *dst_r, const ZBL_Rect *src_r)
{
    if (!g || !ov_img || IsBadReadPtr(ov_img, zhu_img_min_bytes())) return;
    int ov_w = zhu_img_width(ov_img);
    int ov_h = zhu_img_height(ov_img);
    if (ov_w <= 0 || ov_h <= 0) return;

    int par_ok = !IsBadReadPtr(parent_img, zhu_img_min_bytes());
    int par_w = par_ok ? zhu_img_width(parent_img) : ov_w;
    int par_h = par_ok ? zhu_img_height(parent_img) : ov_h;

    static HMODULE s_hBlends = NULL;
    static ZblBlendImageFn s_fnBlendImg = NULL;
    static ZblBlendImageRectFn s_fnBlendRect = NULL;

    ZblBlendImageFn fnBlendImg = NULL;
    ZblBlendImageRectFn fnBlendRect = NULL;
    if (blend_mode != ZBL_BLEND_NORMAL) {
        HMODULE hBlends = GetModuleHandleA("zumablends.dll");
        if (hBlends) {
            if (hBlends != s_hBlends) {
                s_hBlends = hBlends;
                s_fnBlendImg = (ZblBlendImageFn)(uintptr_t)GetProcAddress(hBlends, "ZBL_BlendImage");
                if (!s_fnBlendImg) s_fnBlendImg = (ZblBlendImageFn)(uintptr_t)GetProcAddress(hBlends, "ZBL_BlendImage@20");
                s_fnBlendRect = (ZblBlendImageRectFn)(uintptr_t)GetProcAddress(hBlends, "ZBL_BlendImageRect");
                if (!s_fnBlendRect) s_fnBlendRect = (ZblBlendImageRectFn)(uintptr_t)GetProcAddress(hBlends, "ZBL_BlendImageRect@20");
            }
            fnBlendImg = s_fnBlendImg;
            fnBlendRect = s_fnBlendRect;
        } else {
            s_hBlends = NULL;
            s_fnBlendImg = NULL;
            s_fnBlendRect = NULL;
        }
    }

    if (mode_kind == 0) { /* XY */
        if (fnBlendImg) {
            fnBlendImg(g, ov_img, ix, iy, blend_mode);
        } else {
            OV_DrawImgXYFn fn = (OV_DrawImgXYFn)(uintptr_t)s_hk_draw_xy.trampoline;
            if (fn) fn(g, ov_img, ix, iy);
        }
    } else if (mode_kind == 3) { /* FXY */
        if (fnBlendImg) {
            fnBlendImg(g, ov_img, (int)roundf(fx), (int)roundf(fy), blend_mode);
        } else {
            OV_DrawImgFXYFn fn = (OV_DrawImgFXYFn)(uintptr_t)s_hk_draw_fxy.trampoline;
            if (fn) fn(g, ov_img, fx, fy);
        }
    } else if (mode_kind == 1 && src_r) { /* XY + srcRect */
        ZBL_Rect sr = *src_r;
        if (sr.x < 0) { sr.w += sr.x; sr.x = 0; }
        if (sr.y < 0) { sr.h += sr.y; sr.y = 0; }
        if (sr.x + sr.w > ov_w) sr.w = ov_w - sr.x;
        if (sr.y + sr.h > ov_h) sr.h = ov_h - sr.y;
        if (sr.w <= 0 || sr.h <= 0) return;
        if (fnBlendRect) {
            ZBL_Rect dr = { ix, iy, sr.w, sr.h };
            fnBlendRect(g, ov_img, &dr, &sr, blend_mode);
        } else {
            OV_DrawImgSrcFn fn = (OV_DrawImgSrcFn)(uintptr_t)s_hk_draw_src.trampoline;
            if (fn) fn(g, ov_img, ix, iy, &sr);
        }
    } else if (mode_kind == 2 && dst_r) { /* dstRect + srcRect */
        ZBL_Rect sr;
        if (!src_r || (src_r->x == 0 && src_r->y == 0 && src_r->w == par_w && src_r->h == par_h)) {
            sr.x = 0; sr.y = 0; sr.w = ov_w; sr.h = ov_h;
        } else {
            sr = *src_r;
            if (par_w > 0 && par_h > 0 && (ov_w != par_w || ov_h != par_h)) {
                sr.x = (sr.x * ov_w) / par_w;
                sr.y = (sr.y * ov_h) / par_h;
                sr.w = (sr.w * ov_w) / par_w;
                sr.h = (sr.h * ov_h) / par_h;
            }
            if (sr.x < 0) { sr.w += sr.x; sr.x = 0; }
            if (sr.y < 0) { sr.h += sr.y; sr.y = 0; }
            if (sr.x + sr.w > ov_w) sr.w = ov_w - sr.x;
            if (sr.y + sr.h > ov_h) sr.h = ov_h - sr.y;
        }
        if (sr.w <= 0 || sr.h <= 0) return;
        if (fnBlendRect) {
            fnBlendRect(g, ov_img, dst_r, &sr, blend_mode);
        } else {
            OV_DrawImgDstSrcFn fn = (OV_DrawImgDstSrcFn)(uintptr_t)s_hk_draw_dst_src.trampoline;
            if (fn) fn(g, ov_img, dst_r, &sr);
        }
    }
}

static void draw_overlays_common(
    void *g, void *parent_img, int mode_kind,
    int ix, int iy, float fx, float fy,
    const ZBL_Rect *dst_r, const ZBL_Rect *src_r)
{
    if (!g || !parent_img || t_overlay_drawing > 0) return;
    if (g_total_parents == 0 && !t_loadlevel_bg_dst && s_hk_loadlevel_blit.installed) return;
    if (g_total_parents == 0 && t_in_drawscreen) return;

    int is_loadlevel_bg = 0;
    if (!t_in_drawscreen && mode_kind == 0 && ix == 0 && iy == 0 && t_loadlevel_bg_dst &&
        parent_img == t_loadlevel_bg_src) {
        void *dst_img = !IsBadReadPtr(g, 0x10) ? *(void **)((uint8_t *)g + 4) : NULL;
        if (dst_img && dst_img == t_loadlevel_bg_dst && dst_img != parent_img) {
            is_loadlevel_bg = 1;
        }
        t_loadlevel_bg_dst = NULL;
        t_loadlevel_bg_src = NULL;
    }

    if (is_child_overlay(parent_img)) return;
    if (g_total_parents == 0 || g_parent_bucket_cnt[hash_ptr(parent_img)] == 0) return;

    OverlayLayer layers[MAX_OVERLAY_LAYERS];
    char parent_stem[260];
    parent_stem[0] = '\0';
    int cnt = snapshot_overlays_for(parent_img, parent_stem, sizeof(parent_stem), layers, MAX_OVERLAY_LAYERS);
    if (cnt <= 0) return;

    /* Detect HoleMgr::LoadLevel temporary image blit onto offscreen mBgImage DDImage */
    if (is_loadlevel_bg) {
        void *dst_img = *(void **)((uint8_t *)g + 4);
        transfer_overlays(parent_img, dst_img);
        return;
    } else if (!s_hk_loadlevel_blit.installed && !t_in_drawscreen && mode_kind == 0 && ix == 0 && iy == 0 && !IsBadReadPtr(g, 0x10)) {
        void *dst_img = *(void **)((uint8_t *)g + 4);
        if (dst_img && dst_img != parent_img && zhu_is_ddimage(dst_img, logf_) &&
            !IsBadReadPtr(dst_img, zhu_img_min_bytes()) && !IsBadReadPtr(parent_img, zhu_img_min_bytes())) {
            int pw = zhu_img_width(parent_img);
            int ph = zhu_img_height(parent_img);
            int dw = zhu_img_width(dst_img);
            int dh = zhu_img_height(dst_img);
            if (pw == dw && ph == dh) {
                transfer_overlays(parent_img, dst_img);
                return;
            }
        }
    }

    t_overlay_drawing++;
    for (int i = 0; i < cnt; i++) {
        int blend = resolve_overlay_blend_mode(parent_stem, layers[i].ov_stem, layers[i].layer_num);
        draw_single_overlay_layer(g, parent_img, layers[i].ov_img, blend, mode_kind, ix, iy, fx, fy, dst_r, src_r);
    }
    t_overlay_drawing--;
}

/* ------------------------------ Graphics::DrawImage* Hooks ------------------------------ */

static void __attribute__((thiscall)) hk_DrawImageXY(void *g, void *img, int x, int y)
{
    OV_DrawImgXYFn orig = (OV_DrawImgXYFn)(uintptr_t)s_hk_draw_xy.trampoline;
    if (orig) orig(g, img, x, y);
    draw_overlays_common(g, img, 0, x, y, 0.0f, 0.0f, NULL, NULL);
}

static void __attribute__((thiscall)) hk_DrawImageSrc(void *g, void *img, int x, int y, const ZBL_Rect *src)
{
    OV_DrawImgSrcFn orig = (OV_DrawImgSrcFn)(uintptr_t)s_hk_draw_src.trampoline;
    if (orig) orig(g, img, x, y, src);
    draw_overlays_common(g, img, 1, x, y, 0.0f, 0.0f, NULL, src);
}

static void __attribute__((thiscall)) hk_DrawImageDstSrc(void *g, void *img, const ZBL_Rect *dst, const ZBL_Rect *src)
{
    OV_DrawImgDstSrcFn orig = (OV_DrawImgDstSrcFn)(uintptr_t)s_hk_draw_dst_src.trampoline;
    if (orig) orig(g, img, dst, src);
    draw_overlays_common(g, img, 2, 0, 0, 0.0f, 0.0f, dst, src);
}

static void __attribute__((thiscall)) hk_DrawImageFXY(void *g, void *img, float x, float y)
{
    OV_DrawImgFXYFn orig = (OV_DrawImgFXYFn)(uintptr_t)s_hk_draw_fxy.trampoline;
    if (orig) orig(g, img, x, y);
    draw_overlays_common(g, img, 3, 0, 0, x, y, NULL, NULL);
}

static uint8_t __attribute__((thiscall)) hk_WidgetMgrDrawScreen(void *self)
{
    t_in_drawscreen++;
    OV_DrawScreenFn orig = (OV_DrawScreenFn)(uintptr_t)s_hk_drawscreen.trampoline;
    uint8_t ret = orig ? orig(self) : 0;
    t_in_drawscreen--;
    return ret;
}

static void __stdcall ov_drawscreen_enter(void) { t_in_drawscreen++; }
static void __stdcall ov_drawscreen_leave(void) { t_in_drawscreen--; }
static void (__stdcall *s_fn_ds_enter)(void) = ov_drawscreen_enter;
static void (__stdcall *s_fn_ds_leave)(void) = ov_drawscreen_leave;

__attribute__((naked)) static void hk_WidgetMgrDrawScreen_Steam(void)
{
    __asm__ __volatile__(
        "pushl %%ecx\n\t"
        "pushl %%edx\n\t"
        "call *%[enter]\n\t"
        "popl %%edx\n\t"
        "popl %%ecx\n\t"
        "call *%[tramp]\n\t"
        "pushl %%eax\n\t"
        "call *%[leave]\n\t"
        "popl %%eax\n\t"
        "ret\n\t"
        :
        : [enter] "m" (s_fn_ds_enter),
          [leave] "m" (s_fn_ds_leave),
          [tramp] "m" (s_hk_drawscreen.trampoline)
        : "memory"
    );
}

static void __stdcall on_loadlevel_prepare(void *hm)
{
    t_loadlevel_bg_dst = NULL;
    t_loadlevel_bg_src = NULL;
    if (!hm || IsBadReadPtr((const uint8_t *)hm + 0x4C, sizeof(void *))) return;
    void *mbg = *(void * const *)((const uint8_t *)hm + 0x4C);
    if (mbg) remove_parent_entry(mbg, 1);
}

static void __stdcall on_loadlevel_bg_blit(void *hm, void *tmp_bg)
{
    t_loadlevel_bg_dst = NULL;
    t_loadlevel_bg_src = NULL;
    if (!hm || !tmp_bg || IsBadReadPtr((const uint8_t *)hm + 0x4C, sizeof(void *))) return;
    t_loadlevel_bg_dst = *(void * const *)((const uint8_t *)hm + 0x4C);
    t_loadlevel_bg_src = tmp_bg;
}

static void *s_fn_ll_prep = (void *)on_loadlevel_prepare;
static void *s_fn_ll_blit = (void *)on_loadlevel_bg_blit;

__attribute__((naked)) static void hk_LoadLevelPrepare(void)
{
    __asm__ __volatile__(
        "pushal\n\t"
        "pushfl\n\t"
        "pushl %%ebx\n\t"
        "call *%[fn]\n\t"
        "popfl\n\t"
        "popal\n\t"
        "jmp *%[tramp]\n\t"
        :
        : [fn] "m" (s_fn_ll_prep),
          [tramp] "m" (s_hk_loadlevel_prep.trampoline)
        : "memory"
    );
}

__attribute__((naked)) static void hk_LoadLevelPrepare_VC80(void)
{
    __asm__ __volatile__(
        "pushal\n\t"
        "pushfl\n\t"
        "pushl %%esi\n\t"
        "call *%[fn]\n\t"
        "popfl\n\t"
        "popal\n\t"
        "jmp *%[tramp]\n\t"
        :
        : [fn] "m" (s_fn_ll_prep),
          [tramp] "m" (s_hk_loadlevel_prep.trampoline)
        : "memory"
    );
}

__attribute__((naked)) static void hk_LoadLevelBgBlit(void)
{
    __asm__ __volatile__(
        "pushal\n\t"
        "pushfl\n\t"
        "pushl %%esi\n\t"
        "pushl %%ebx\n\t"
        "call *%[fn]\n\t"
        "popfl\n\t"
        "popal\n\t"
        "jmp *%[tramp]\n\t"
        :
        : [fn] "m" (s_fn_ll_blit),
          [tramp] "m" (s_hk_loadlevel_blit.trampoline)
        : "memory"
    );
}

__attribute__((naked)) static void hk_LoadLevelBgBlit_VC80(void)
{
    __asm__ __volatile__(
        "pushal\n\t"
        "pushfl\n\t"
        "pushl %%edi\n\t"
        "pushl %%esi\n\t"
        "call *%[fn]\n\t"
        "popfl\n\t"
        "popal\n\t"
        "jmp *%[tramp]\n\t"
        :
        : [fn] "m" (s_fn_ll_blit),
          [tramp] "m" (s_hk_loadlevel_blit.trampoline)
        : "memory"
    );
}

/* ------------------------------ Loader Integration / Standalone Hooks ------------------------------ */

static void __stdcall on_loader_event(int evt, const ZWL_ImageInfo *info, void *userdata)
{
    (void)userdata;
    if (!info || !info->dd_img) return;
    if (evt == ZWL_EVT_DESTROYED) {
        if (!is_child_overlay(info->dd_img)) {
            remove_parent_entry(info->dd_img, 1);
        }
        return;
    }
    if (evt == ZWL_EVT_LOADED) {
        if (info->canon_stem[0]) {
            attach_overlays_for_parent((void *)(uintptr_t)info->dd_img, info->canon_stem);
        } else if (info->req_name[0]) {
            attach_overlays_for_parent((void *)(uintptr_t)info->dd_img, info->req_name);
        }
    }
}

static void * __attribute__((thiscall)) hk_StandaloneGetImage(void *self, void *msvc_str)
{
    if (self && !s_captured_app) s_captured_app = self;
    char req[260] = {0};
    zhu_read_msvc_string(msvc_str, req, sizeof(req));
    OV_SexyGetImgFn orig = (OV_SexyGetImgFn)(uintptr_t)s_hk_sexy_getimg.trampoline;
    void *dd_img = orig ? orig(self, msvc_str) : NULL;
    if (dd_img && req[0]) {
        attach_overlays_for_parent(dd_img, req);
    }
    return dd_img;
}

static void * __attribute__((thiscall)) hk_StandaloneGetImage_VC80(void *self, void *msvc_str, int look_for_alpha)
{
    if (self && !s_captured_app) s_captured_app = self;
    char req[260] = {0};
    zhu_read_msvc_string(msvc_str, req, sizeof(req));
    OV_SexyGetImgFn80 orig = (OV_SexyGetImgFn80)(uintptr_t)s_hk_sexy_getimg.trampoline;
    void *dd_img = orig ? orig(self, msvc_str, look_for_alpha) : NULL;
    if (dd_img && req[0]) {
        attach_overlays_for_parent(dd_img, req);
    }
    return dd_img;
}

static uint8_t __attribute__((thiscall)) hk_StandaloneDoLoadImage(void *self, void *item)
{
    int vc80 = zuma_abi_is_vc80();
    char req[260] = {0};
    if (item && !IsBadReadPtr(item, vc80 ? 0xACu : 0x8Cu)) {
        zhu_read_msvc_string((const uint8_t *)item + (vc80 ? 0x40u : 0x20u), req, sizeof(req));
    }
    OV_DoLoadImgFn orig = (OV_DoLoadImgFn)(uintptr_t)s_hk_do_loadimg.trampoline;
    uint8_t ok = orig ? orig(self, item) : 0;
    if ((ok & 0xFF) != 0 && item && req[0]) {
        void *dd_img = zhu_imgres_get_ddimage(item);
        if (dd_img) attach_overlays_for_parent(dd_img, req);
    }
    return ok;
}

static void __attribute__((thiscall)) hk_StandaloneDDImageDtor(void *self)
{
    if (self && !is_child_overlay(self)) {
        remove_parent_entry(self, 1);
    }
    OV_DDImgDtorFn orig = (OV_DDImgDtorFn)(uintptr_t)s_hk_dd_dtor.trampoline;
    if (orig) orig(self);
}

/* ------------------------------ Public Exports & Lifecycle ------------------------------ */

int ZOV_API __cdecl ZOV_IsActive(void)
{
    return 1;
}

void ZOV_API __stdcall ZOV_DrawAttached(void *g, void *parent_img, int x, int y, const void *dst_rect, const void *src_rect)
{
    if (dst_rect) {
        draw_overlays_common(g, parent_img, 2, x, y, 0.0f, 0.0f, (const ZBL_Rect *)dst_rect, (const ZBL_Rect *)src_rect);
    } else if (src_rect) {
        draw_overlays_common(g, parent_img, 1, x, y, 0.0f, 0.0f, NULL, (const ZBL_Rect *)src_rect);
    } else {
        draw_overlays_common(g, parent_img, 0, x, y, 0.0f, 0.0f, NULL, NULL);
    }
}

static void install_hooks(void)
{
    ensure_cs();

    const ZumaAbiHeader *abi = zuma_get_abi();
    int vc80 = zuma_abi_is_vc80();
    int is_steam = (abi && abi->edition == ZUMA_ED_VC80_STEAM) ? 1 : 0;

    void *p_ds = zhu_get_widgetmgr_drawscreen(logf_);
    if (p_ds) {
        zhu_install_trampoline(&s_hk_drawscreen, p_ds, vc80 ? 7 : 5,
                               is_steam ? (void *)(uintptr_t)hk_WidgetMgrDrawScreen_Steam
                                        : (void *)(uintptr_t)hk_WidgetMgrDrawScreen,
                               "WidgetManager::DrawScreen", logf_);
    }

    if (vc80) {
        void *p_ll_prep = zhu_find_unique_pattern("8B 5D 08 83 7B 50 00 C7 45 FC 00 00 00 00 74", "HoleMgr::LoadLevelPrepare(VC80)", logf_);
        if (p_ll_prep) {
            zhu_install_trampoline(&s_hk_loadlevel_prep, p_ll_prep, 7, (void *)(uintptr_t)hk_LoadLevelPrepare_VC80, "HoleMgr::LoadLevelPrepare", logf_);
        }
        void *p_ll_blit = zhu_find_unique_pattern("6A 00 6A 00 57 8D 8D 44 FF FF FF C6 46 58 01 E8", "HoleMgr::LoadLevelBgBlit(VC80)", logf_);
        if (p_ll_blit) {
            zhu_install_trampoline(&s_hk_loadlevel_blit, p_ll_blit, 5, (void *)(uintptr_t)hk_LoadLevelBgBlit_VC80, "HoleMgr::LoadLevelBgBlit", logf_);
        }
    } else {
        void *p_ll_prep = zhu_find_unique_pattern("8B 7D 08 8B 47 50 85 C0 C7 45 FC 00 00 00 00 74", "HoleMgr::LoadLevelPrepare", logf_);
        if (p_ll_prep) {
            zhu_install_trampoline(&s_hk_loadlevel_prep, p_ll_prep, 6, (void *)(uintptr_t)hk_LoadLevelPrepare, "HoleMgr::LoadLevelPrepare", logf_);
        }
        void *p_ll_blit = zhu_find_unique_pattern("6A 00 6A 00 56 8D 8D 58 FF FF FF C6 43 58 01 E8", "HoleMgr::LoadLevelBgBlit", logf_);
        if (p_ll_blit) {
            zhu_install_trampoline(&s_hk_loadlevel_blit, p_ll_blit, 5, (void *)(uintptr_t)hk_LoadLevelBgBlit, "HoleMgr::LoadLevelBgBlit", logf_);
        }
    }

    const ZHU_GraphicsFns *gf = zhu_get_graphics_fns(logf_);
    if (gf->draw_xy)      zhu_install_trampoline(&s_hk_draw_xy,      gf->draw_xy,      6, (void *)(uintptr_t)hk_DrawImageXY,     "Graphics::DrawImage(xy)", logf_);
    if (gf->draw_src)     zhu_install_trampoline(&s_hk_draw_src,     gf->draw_src,     6, (void *)(uintptr_t)hk_DrawImageSrc,    "Graphics::DrawImage(srcRect)", logf_);
    if (gf->draw_dst_src) zhu_install_trampoline(&s_hk_draw_dst_src, gf->draw_dst_src, 6, (void *)(uintptr_t)hk_DrawImageDstSrc, "Graphics::DrawImage(dst,src)", logf_);
    if (gf->draw_fxy)     zhu_install_trampoline(&s_hk_draw_fxy,     gf->draw_fxy,     6, (void *)(uintptr_t)hk_DrawImageFXY,    "Graphics::DrawImageF(xy)", logf_);

    HMODULE hZwl = GetModuleHandleA("zumawebploader.dll");
    if (hZwl) {
        ZwlSubscribeFn fnSub = (ZwlSubscribeFn)(uintptr_t)GetProcAddress(hZwl, "ZWL_Subscribe");
        if (!fnSub) fnSub = (ZwlSubscribeFn)(uintptr_t)GetProcAddress(hZwl, "ZWL_Subscribe@8");
        if (fnSub && fnSub(on_loader_event, NULL)) {
            s_using_standalone_loader_hooks = 0;
            return;
        }
    }

    /* Standalone fallback when zumawebploader.dll is disabled */
    s_using_standalone_loader_hooks = 1;
    void *p_sexy_gi = zhu_get_sexy_get_image(logf_);
    void *p_doload  = zhu_get_resmgr_doloadimage(logf_);
    void *p_dd_dtor = NULL;
    zhu_get_ddimage_dtor_and_vtbl(&p_dd_dtor, NULL, logf_);

    if (p_sexy_gi) zhu_install_trampoline(&s_hk_sexy_getimg, p_sexy_gi, vc80 ? 7 : 9,
                                          vc80 ? (void *)(uintptr_t)hk_StandaloneGetImage_VC80
                                               : (void *)(uintptr_t)hk_StandaloneGetImage,
                                          "SexyAppBase::GetImage(standalone)", logf_);
    if (p_doload)  zhu_install_trampoline(&s_hk_do_loadimg,  p_doload,  5, (void *)(uintptr_t)hk_StandaloneDoLoadImage, "DoLoadImage(standalone)", logf_);
    if (p_dd_dtor) zhu_install_trampoline(&s_hk_dd_dtor,     p_dd_dtor, vc80 ? 7 : 5, (void *)(uintptr_t)hk_StandaloneDDImageDtor, "DDImage::~DDImage(standalone)", logf_);
}

static void uninstall_hooks(void)
{
    if (!s_using_standalone_loader_hooks) {
        HMODULE hZwl = GetModuleHandleA("zumawebploader.dll");
        if (hZwl) {
            ZwlUnsubscribeFn fnUnsub = (ZwlUnsubscribeFn)(uintptr_t)GetProcAddress(hZwl, "ZWL_Unsubscribe");
            if (!fnUnsub) fnUnsub = (ZwlUnsubscribeFn)(uintptr_t)GetProcAddress(hZwl, "ZWL_Unsubscribe@8");
            if (fnUnsub) fnUnsub(on_loader_event, NULL);
        }
    } else {
        zhu_uninstall_trampoline(&s_hk_dd_dtor);
        zhu_uninstall_trampoline(&s_hk_do_loadimg);
        zhu_uninstall_trampoline(&s_hk_sexy_getimg);
    }
    zhu_uninstall_trampoline(&s_hk_loadlevel_blit);
    zhu_uninstall_trampoline(&s_hk_loadlevel_prep);
    zhu_uninstall_trampoline(&s_hk_draw_fxy);
    zhu_uninstall_trampoline(&s_hk_draw_dst_src);
    zhu_uninstall_trampoline(&s_hk_draw_src);
    zhu_uninstall_trampoline(&s_hk_draw_xy);
    zhu_uninstall_trampoline(&s_hk_drawscreen);
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID r)
{
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hinst);
        install_hooks();
        logf_("zumaoverlay.dll loaded (Stacked _overlay / _overlay1..N Engine active)");
    } else if (reason == DLL_PROCESS_DETACH) {
        if (r == NULL) uninstall_hooks();
    }
    return TRUE;
}
