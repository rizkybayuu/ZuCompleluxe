/* zumatransition.c - Animated WebP Screen Transition Engine for Zuma Deluxe
 *
 * Modular hybrid sidecar DLL (Full Edition):
 *   - Reads declarative routes from properties/transitions.xml (hot-reloaded on change)
 *   - Intercepts ZumaApp screen switchers (ShowMainMenu, ShowAdventureScreen,
 *     ShowGauntletScreen, ShowMoreGames) via 100% AOB trampoline hooks
 *   - Suppresses PopCap's horizontal WidgetMover slide ONLY for active WebP transitions
 *     while cleanly removing old screens via WidgetMover::Remove (zero widget leaks)
 *   - Drives Hybrid Time-Warp playback (smooth C1/C2 velocity curve starting & landing
 *     at 1.0x) with nearest-frame mapping on Zuma's 60-100Hz loop
 *   - Synchronizes looping source/target panel WebPs via zumawebpplayer.dll
 *   - Supports packed 150-frame multi-checkpoint WebPs, split <stem>_CCC.webp clips,
 *     and single-clip transitions
 *   - Automatically falls back to instant vanilla PopCap transitions when no .webp
 *     asset exists on disk for a route (0 ms overhead)
 */
#define ZTR_BUILD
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
#include "zumatransition.h"
#include "zumatransition_math.h"
#include "zumawebp_player.h"
#include "zuma_hook_util.h"
#include "zuma_conf_path.h"

__declspec(dllexport) __attribute__((noinline, regparm(3))) void *ZT_FindUniquePattern(
    const char *pattern, const char *name, ZHU_LogFn log_fn)
{
    return zhu_find_unique_pattern(pattern, name, log_fn);
}

#define MAX_TRANSITION_RULES 64

typedef enum ZtrPanel {
    PANEL_NONE = 0,
    PANEL_LOADING,
    PANEL_MAINMENU,
    PANEL_ADVENTURE,
    PANEL_GAUNTLET,
    PANEL_MOREGAMES
} ZtrPanel;

typedef enum ZtrAssetMode {
    ZTR_MODE_AUTO = 0,
    ZTR_MODE_PACKED,
    ZTR_MODE_SPLIT,
    ZTR_MODE_SINGLE
} ZtrAssetMode;

typedef enum ZtrState {
    TR_IDLE = 0,
    TR_ACTIVE,
    TR_FADE_OUT
} ZtrState;

typedef enum ZtrDeferredAction {
    DEF_NONE = 0,
    DEF_SHOW_MAINMENU,
    DEF_SHOW_ADVENTURE,
    DEF_SHOW_GAUNTLET,
    DEF_SHOW_MOREGAMES
} ZtrDeferredAction;

typedef struct ZtrRect {
    int x, y, w, h;
} ZtrRect;

/* PopCap function pointer typedefs (verified x86 thiscall / cdecl ABIs) */
typedef void    (__attribute__((thiscall)) *ShowMainMenuFn)(void *app);
typedef void    (__attribute__((thiscall)) *ShowAdventureFn)(void *app, uint8_t check_saved, uint8_t show_door);
typedef void    (__attribute__((thiscall)) *ShowGauntletFn)(void *app, uint8_t check_saved);
typedef void    (__attribute__((thiscall)) *ShowMoreGamesFn)(void *app);
typedef uint8_t (__attribute__((thiscall)) *CheckSavedGameFn)(void *app, uint8_t show_dialog);
typedef void    (__attribute__((thiscall)) *MoverMoveFn)(void *mover, void *widget, int sx, int sy, int ex, int ey, uint8_t del_when_done);
typedef void    (__attribute__((thiscall)) *MoverRemoveFn)(void *mover, void *widget);
typedef uint8_t (__attribute__((thiscall)) *DrawScreenFn)(void *wm);
typedef uint8_t (__attribute__((thiscall)) *MouseDownFn)(void *wm, int x, int y, int btn_click_count);
typedef void   *(__attribute__((thiscall)) *GraphicsCtorFn)(void *g, void *dest_img);
typedef void    (__attribute__((thiscall)) *DrawImgXYFn)(void *g, void *img, int x, int y);
typedef void    (__attribute__((thiscall)) *DrawImgDstSrcFn)(void *g, void *img, const ZtrRect *dst, const ZtrRect *src);
typedef void   *(__cdecl *OpNewFn)(size_t bytes);
typedef void   *(__attribute__((thiscall)) *DDImageCtorFn)(void *self, void *dd_iface);

/* zumawebpplayer.dll dynamic interop */
typedef int (__cdecl *ZwpGetSlotInfoFn)(const char *stem, uint32_t *out_cur, uint32_t *out_total, void **out_dd_img);
typedef int (__cdecl *ZwpSetSlotFrameFn)(const char *stem, uint32_t frame_idx, int prefetch_next);
typedef int (__cdecl *ZwpSetSlotPausedFn)(const char *stem, int paused);

/* ------------------------------ Logging ------------------------------ */

static int s_log_count = 0;

static void logf_(const char *fmt, ...)
{
    if (s_log_count >= 160) return;
    char logpath[MAX_PATH];
    DWORD len = GetModuleFileNameA(NULL, logpath, MAX_PATH);
    FILE *f = NULL;
    if (len > 0 && len < MAX_PATH) {
        char *slash = strrchr(logpath, '\\');
        if (slash && (size_t)(slash + 1 - logpath) + sizeof("zumatest.log") <= MAX_PATH) {
            strcpy(slash + 1, "zumatest.log");
            if (GetFileAttributesA(logpath) != INVALID_FILE_ATTRIBUTES) f = fopen(logpath, "a");
        }
    }
    if (!f && GetFileAttributesA("zumatest.log") != INVALID_FILE_ATTRIBUTES) {
        f = fopen("zumatest.log", "a");
    }
    if (!f) return;
    s_log_count++;
    fprintf(f, "[%8lu][ZTR] ", (unsigned long)GetTickCount());
    va_list ap; va_start(ap, fmt); vfprintf(f, fmt, ap); va_end(ap);
    fputc('\n', f);
    fflush(f);
    fclose(f);
}

/* ------------------------------ Panel Metadata ------------------------------ */

static ZtrPanel parse_panel_name(const char *s)
{
    if (!s || !*s) return PANEL_NONE;
    if (_stricmp(s, "loading") == 0 || _stricmp(s, "loadingscreen") == 0) return PANEL_LOADING;
    if (_stricmp(s, "mainmenu") == 0 || _stricmp(s, "menu") == 0) return PANEL_MAINMENU;
    if (_stricmp(s, "adventure") == 0 || _stricmp(s, "adventurescreen") == 0) return PANEL_ADVENTURE;
    if (_stricmp(s, "gauntlet") == 0 || _stricmp(s, "gauntletscreen") == 0) return PANEL_GAUNTLET;
    if (_stricmp(s, "moregames") == 0 || _stricmp(s, "moregamesscreen") == 0) return PANEL_MOREGAMES;
    return PANEL_NONE;
}

static const char *panel_name(ZtrPanel p)
{
    switch (p) {
        case PANEL_LOADING:   return "loading";
        case PANEL_MAINMENU:  return "mainmenu";
        case PANEL_ADVENTURE: return "adventure";
        case PANEL_GAUNTLET:  return "gauntlet";
        case PANEL_MOREGAMES: return "moregames";
        default:              return "none";
    }
}

static const char *panel_default_stem(ZtrPanel p, int alt)
{
    switch (p) {
        case PANEL_LOADING:   return alt ? NULL : "loadingscreen";
        case PANEL_MAINMENU:  return alt ? "mmsky" : "mmscreen";
        case PANEL_ADVENTURE: return alt ? "advsky" : "advback";
        case PANEL_GAUNTLET:  return alt ? "gauntsky" : "gauntscreen";
        case PANEL_MOREGAMES: return alt ? NULL : "moregamesscreen";
        default:              return NULL;
    }
}

/* Detect currently active UI screen from verified ZumaApp pointers:
 * VC70 (1.0.0.1):
 *   +0x5E4 = Board*
 *   +0x5E8 = MainMenu*
 *   +0x5EC = GauntletScreen*
 *   +0x5F0 = AdventureScreen*
 *   +0x5F8 = MoreGamesScreen*
 *   +0x5FC = LoadingScreen*
 * VC80 (Steam ab=0x154, PopCap Direct ab=0x15C):
 *   +0x5D8+ab = Board*
 *   +0x5DC+ab = MainMenu*
 *   +0x5E0+ab = GauntletScreen*
 *   +0x5E4+ab = AdventureScreen*
 *   +0x5E8+ab = HelpScreen*
 *   +0x5EC+ab = MoreGamesScreen*
 *   +0x5F0+ab = LoadingScreen*
 */
static ZtrPanel detect_active_panel(void *app)
{
    const int vc80 = zuma_abi_is_vc80();
    const uint32_t ab = zuma_abi_app_bias();
    if (!app || IsBadReadPtr(app, vc80 ? 0x770u : 0x608u)) return PANEL_NONE;
    const uint8_t *a = (const uint8_t *)app;
    if (vc80) {
        if (*(void * const *)(a + 0x5F0u + ab) != NULL) return PANEL_LOADING;
        if (*(void * const *)(a + 0x5DCu + ab) != NULL) return PANEL_MAINMENU;
        if (*(void * const *)(a + 0x5E4u + ab) != NULL) return PANEL_ADVENTURE;
        if (*(void * const *)(a + 0x5E0u + ab) != NULL) return PANEL_GAUNTLET;
        if (*(void * const *)(a + 0x5ECu + ab) != NULL) return PANEL_MOREGAMES;
        return PANEL_NONE;
    }
    if (*(void * const *)(a + 0x5FC) != NULL) return PANEL_LOADING;
    if (*(void * const *)(a + 0x5E8) != NULL) return PANEL_MAINMENU;
    if (*(void * const *)(a + 0x5F0) != NULL) return PANEL_ADVENTURE;
    if (*(void * const *)(a + 0x5EC) != NULL) return PANEL_GAUNTLET;
    if (*(void * const *)(a + 0x5F8) != NULL) return PANEL_MOREGAMES;
    return PANEL_NONE;
}

/* ------------------------------ properties/transitions.xml Parser ------------------------------ */

typedef struct TransitionRule {
    ZtrPanel     from;
    ZtrPanel     to;
    char         src[260];
    char         from_image[128];
    char         to_image[128];
    ZtrAssetMode mode;
    uint32_t     checkpoints;
    uint32_t     duration;
    uint32_t     loop_frames;
    double       fps;
    ZtrWarpMode  warp;
    double       adaptive;
    int          fade_ui_ms;
    int          enabled;
    /* Lightweight negative existence cache to avoid hitting disk repeatedly when assets aren't ready */
    DWORD        neg_check_ms;
} TransitionRule;

static TransitionRule g_rules[MAX_TRANSITION_RULES];
static int            g_num_rules = 0;
static FILETIME       g_xml_mtime = {0, 0};
static int            g_xml_checked = 0;
static DWORD          g_xml_last_poll_ms = 0;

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

static ZtrAssetMode parse_mode(const char *s)
{
    if (!s || !*s) return ZTR_MODE_AUTO;
    if (_stricmp(s, "packed") == 0) return ZTR_MODE_PACKED;
    if (_stricmp(s, "split") == 0)  return ZTR_MODE_SPLIT;
    if (_stricmp(s, "single") == 0) return ZTR_MODE_SINGLE;
    return ZTR_MODE_AUTO;
}

static ZtrWarpMode parse_warp(const char *s)
{
    if (!s || !*s) return ZTR_WARP_FRONT_WEIGHTED;
    if (_stricmp(s, "quintic") == 0) return ZTR_WARP_QUINTIC;
    if (_stricmp(s, "hermite") == 0 || _stricmp(s, "cubic") == 0) return ZTR_WARP_HERMITE;
    if (_stricmp(s, "linear") == 0) return ZTR_WARP_LINEAR;
    return ZTR_WARP_FRONT_WEIGHTED;
}

static int resolve_rel_game_path(const char *rel, char *out, size_t cap)
{
    if (!rel || !rel[0] || !out || cap < 8) return 0;
    DWORD attr = GetFileAttributesA(rel);
    if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
        snprintf(out, cap, "%s", rel);
        out[cap - 1] = 0;
        return 1;
    }
    char gdir[MAX_PATH];
    if (zuma_get_game_dir(gdir, sizeof(gdir)) && gdir[0]) {
        char cand[MAX_PATH * 2];
        snprintf(cand, sizeof(cand), "%s/%s", gdir, rel);
        cand[sizeof(cand) - 1] = 0;
        attr = GetFileAttributesA(cand);
        if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
            snprintf(out, cap, "%s", cand);
            out[cap - 1] = 0;
            return 1;
        }
    }
    return 0;
}

static void reload_transitions_xml_if_needed(int force)
{
    DWORD now = GetTickCount();
    if (!force && g_xml_checked && (now - g_xml_last_poll_ms) < 1000u) {
        return;
    }
    g_xml_last_poll_ms = now;

    char xml_path[MAX_PATH * 2];
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (!resolve_rel_game_path("properties/transitions.xml", xml_path, sizeof(xml_path)) ||
        !GetFileAttributesExA(xml_path, GetFileExInfoStandard, &fad)) {
        if (!g_xml_checked) {
            g_xml_checked = 1;
            g_num_rules = 0;
            logf_("properties/transitions.xml not found (inactive until created)");
        }
        return;
    }

    if (!force && g_xml_checked &&
        fad.ftLastWriteTime.dwLowDateTime == g_xml_mtime.dwLowDateTime &&
        fad.ftLastWriteTime.dwHighDateTime == g_xml_mtime.dwHighDateTime) {
        return;
    }

    g_xml_checked = 1;
    g_xml_mtime = fad.ftLastWriteTime;
    g_num_rules = 0;

    FILE *f = fopen(xml_path, "rb");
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
    while (*p && g_num_rules < MAX_TRANSITION_RULES) {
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

        if (_strnicmp(tag + 1, "Transition ", 11) == 0 || _strnicmp(tag + 1, "Transition\t", 11) == 0 ||
            _strnicmp(tag + 1, "Transition\r", 11) == 0 || _strnicmp(tag + 1, "Transition\n", 11) == 0) {
            TransitionRule r;
            memset(&r, 0, sizeof(r));
            r.mode        = ZTR_MODE_AUTO;
            r.checkpoints = 30;
            r.duration    = 30;
            r.loop_frames = 150;
            r.fps         = 30.0;
            r.warp        = ZTR_WARP_FRONT_WEIGHTED;
            r.adaptive    = 0.01;
            r.fade_ui_ms  = 120;
            r.enabled     = 1;

            char tmp[260];
            if (parse_xml_attr(tag + 11, tag_end, "from", tmp, sizeof(tmp))) r.from = parse_panel_name(tmp);
            if (parse_xml_attr(tag + 11, tag_end, "to", tmp, sizeof(tmp)))   r.to   = parse_panel_name(tmp);
            parse_xml_attr(tag + 11, tag_end, "src", r.src, sizeof(r.src));
            parse_xml_attr(tag + 11, tag_end, "from_image", r.from_image, sizeof(r.from_image));
            parse_xml_attr(tag + 11, tag_end, "to_image", r.to_image, sizeof(r.to_image));
            if (parse_xml_attr(tag + 11, tag_end, "mode", tmp, sizeof(tmp))) r.mode = parse_mode(tmp);
            if (parse_xml_attr(tag + 11, tag_end, "checkpoints", tmp, sizeof(tmp))) {
                int v = atoi(tmp);
                r.checkpoints = (v >= 0) ? (uint32_t)v : 30u;
            }
            if (parse_xml_attr(tag + 11, tag_end, "duration", tmp, sizeof(tmp))) {
                int v = atoi(tmp);
                if (v >= 1 && v <= 1000) r.duration = (uint32_t)v;
            }
            if (parse_xml_attr(tag + 11, tag_end, "loop", tmp, sizeof(tmp))) {
                int v = atoi(tmp);
                if (v >= 1 && v <= 10000) r.loop_frames = (uint32_t)v;
            }
            if (parse_xml_attr(tag + 11, tag_end, "fps", tmp, sizeof(tmp))) {
                double v = atof(tmp);
                if (v >= 1.0 && v <= 240.0) r.fps = v;
            }
            if (parse_xml_attr(tag + 11, tag_end, "warp", tmp, sizeof(tmp))) r.warp = parse_warp(tmp);
            if (parse_xml_attr(tag + 11, tag_end, "adaptive", tmp, sizeof(tmp))) {
                double v = atof(tmp);
                if (v >= 0.0 && v <= 1.0) r.adaptive = v;
            }
            if (parse_xml_attr(tag + 11, tag_end, "fade_ui_ms", tmp, sizeof(tmp))) {
                int v = atoi(tmp);
                r.fade_ui_ms = (v >= 0 && v <= 2000) ? v : 120;
            }
            if (parse_xml_attr(tag + 11, tag_end, "enabled", tmp, sizeof(tmp))) {
                r.enabled = (atoi(tmp) != 0);
            }

            if (r.from != PANEL_NONE && r.to != PANEL_NONE && r.src[0]) {
                g_rules[g_num_rules++] = r;
            }
        }
        p = tag_end + 1;
    }

    free(buf);
    logf_("Loaded %d transition rules from properties/transitions.xml", g_num_rules);
}

static TransitionRule *find_rule(ZtrPanel from, ZtrPanel to)
{
    reload_transitions_xml_if_needed(0);
    for (int i = 0; i < g_num_rules; i++) {
        if (g_rules[i].enabled && g_rules[i].from == from && g_rules[i].to == to) {
            return &g_rules[i];
        }
    }
    return NULL;
}

/* ------------------------------ zumawebpplayer.dll Dynamic Interop ------------------------------ */

static int zwp_get_slot_info(const char *stem, uint32_t *out_cur, uint32_t *out_total, void **out_img)
{
    if (!stem || !stem[0]) return 0;
    HMODULE h = GetModuleHandleA("zumawebpplayer.dll");
    if (!h) return 0;
    ZwpGetSlotInfoFn fn = (ZwpGetSlotInfoFn)(uintptr_t)GetProcAddress(h, "ZWP_GetSlotInfo");
    if (!fn) return 0;
    return fn(stem, out_cur, out_total, out_img);
}

static int zwp_set_slot_frame(const char *stem, uint32_t frame_idx, int prefetch_next)
{
    if (!stem || !stem[0]) return 0;
    HMODULE h = GetModuleHandleA("zumawebpplayer.dll");
    if (!h) return 0;
    ZwpSetSlotFrameFn fn = (ZwpSetSlotFrameFn)(uintptr_t)GetProcAddress(h, "ZWP_SetSlotFrame");
    if (!fn) return 0;
    return fn(stem, frame_idx, prefetch_next);
}

static int zwp_set_slot_paused(const char *stem, int paused)
{
    if (!stem || !stem[0]) return 0;
    HMODULE h = GetModuleHandleA("zumawebpplayer.dll");
    if (!h) return 0;
    ZwpSetSlotPausedFn fn = (ZwpSetSlotPausedFn)(uintptr_t)GetProcAddress(h, "ZWP_SetSlotPaused");
    if (!fn) return 0;
    return fn(stem, paused);
}

static void resolve_panel_stem(ZtrPanel panel, const char *override_stem, char *out, size_t cap,
                               uint32_t *out_cur, uint32_t *out_total)
{
    if (out && cap) out[0] = 0;
    if (out_cur) *out_cur = 0;
    if (out_total) *out_total = 0;

    if (override_stem && override_stem[0]) {
        if (out && cap) { snprintf(out, cap, "%s", override_stem); out[cap - 1] = 0; }
        zwp_get_slot_info(override_stem, out_cur, out_total, NULL);
        return;
    }

    const char *primary = panel_default_stem(panel, 0);
    if (primary && zwp_get_slot_info(primary, out_cur, out_total, NULL)) {
        if (out && cap) { snprintf(out, cap, "%s", primary); out[cap - 1] = 0; }
        return;
    }
    const char *alt = panel_default_stem(panel, 1);
    if (alt && zwp_get_slot_info(alt, out_cur, out_total, NULL)) {
        if (out && cap) { snprintf(out, cap, "%s", alt); out[cap - 1] = 0; }
        return;
    }
    if (primary && out && cap) { snprintf(out, cap, "%s", primary); out[cap - 1] = 0; }
}

/* ------------------------------ Asset Path Discovery ------------------------------ */

static void build_stem_without_ext(const char *src, char *out, size_t cap)
{
    snprintf(out, cap, "%s", src);
    out[cap - 1] = 0;
    for (size_t i = 0; out[i]; i++) {
        if (out[i] == '\\') out[i] = '/';
    }
    char *sl = strrchr(out, '/');
    char *dot = strrchr(sl ? sl : out, '.');
    if (dot && dot != (sl ? sl + 1 : out)) *dot = 0;
}

static int try_locate_for_base(const char *base_stem, ZtrAssetMode mode, uint32_t checkpoint,
                               char *out_path, size_t cap, int *out_is_split)
{
    char cand[320];
    *out_is_split = 0;

    if (mode == ZTR_MODE_SPLIT || mode == ZTR_MODE_AUTO) {
        static const char *const k_split_fmts[4] = {
            "%s_%03u.webp", "%s_%u.webp", "%s%03u.webp", "%s%u.webp"
        };
        for (int i = 0; i < 4; i++) {
            snprintf(cand, sizeof(cand), k_split_fmts[i], base_stem, (unsigned)checkpoint);
            if (resolve_rel_game_path(cand, out_path, cap)) {
                *out_is_split = 1;
                return 1;
            }
        }
    }

    if (mode != ZTR_MODE_SPLIT) {
        snprintf(cand, sizeof(cand), "%s.webp", base_stem);
        if (resolve_rel_game_path(cand, out_path, cap)) {
            *out_is_split = 0;
            return 1;
        }
    }
    return 0;
}

/* Resolves transition asset path, checking configured folder first then imagescustomres/ <-> images/ fallback */
static int resolve_transition_asset(const TransitionRule *rule, uint32_t checkpoint,
                                    char *out_path, size_t cap, int *out_is_split)
{
    char stem[280];
    build_stem_without_ext(rule->src, stem, sizeof(stem));
    if (try_locate_for_base(stem, rule->mode, checkpoint, out_path, cap, out_is_split)) {
        return 1;
    }

    /* Fallback between imagescustomres/ and images/ */
    char alt_stem[280];
    if (_strnicmp(stem, "imagescustomres/", 16) == 0) {
        snprintf(alt_stem, sizeof(alt_stem), "images/%s", stem + 16);
        if (try_locate_for_base(alt_stem, rule->mode, checkpoint, out_path, cap, out_is_split)) {
            return 1;
        }
    } else if (_strnicmp(stem, "images/", 7) == 0) {
        snprintf(alt_stem, sizeof(alt_stem), "imagescustomres/%s", stem + 7);
        if (try_locate_for_base(alt_stem, rule->mode, checkpoint, out_path, cap, out_is_split)) {
            return 1;
        }
    }
    return 0;
}

/* ------------------------------ Hooks & PopCap Function Pointers ------------------------------ */

static ZHU_Hook s_hk_show_mainmenu;
static ZHU_Hook s_hk_show_adventure;
static ZHU_Hook s_hk_show_gauntlet;
static ZHU_Hook s_hk_show_moregames;
static ZHU_Hook s_hk_mover_move;
static ZHU_Hook s_hk_drawscreen;
static ZHU_Hook s_hk_mousedown;

static CheckSavedGameFn s_fn_check_saved   = NULL;
static MoverRemoveFn    s_fn_mover_remove  = NULL;
static GraphicsCtorFn   s_fn_graphics_ctor = NULL;
static OpNewFn          s_fn_op_new        = NULL;
static DDImageCtorFn    s_fn_dd_ctor       = NULL;
static const ZHU_GraphicsFns *s_gf         = NULL;

/* ------------------------------ Active Transition State ------------------------------ */

typedef struct ActiveTransition {
    ZtrState          state;
    ZtrPanel          from_panel;
    ZtrPanel          to_panel;
    ZtrDeferredAction deferred_action;
    void             *deferred_app;
    uint8_t           deferred_arg1;
    uint8_t           deferred_arg2;

    char              from_stem[128];
    char              to_stem[128];
    int               src_paused;
    int               dst_prewarmed;

    ZtrPlan           plan;
    uint32_t          slice_offset;
    int               fade_ui_ms;

    WebpPlayer       *player;
    void             *surface;      /* Reusable PopCap DDImage* sized to transition WebP */
    int               surf_w;
    int               surf_h;
    int               surf_has_frame;

    LARGE_INTEGER     qpc_freq;
    LARGE_INTEGER     start_qpc;
    LARGE_INTEGER     camera_enter_qpc;
    int               camera_entered;
    LARGE_INTEGER     fade_start_qpc;
} ActiveTransition;

static ActiveTransition g_tr;
static volatile int     g_suppress_mover     = 0;
static volatile int     g_in_deferred_switch = 0;

/* ------------------------------ DDImage Surface & Drawing Helpers ------------------------------ */

static int ensure_surface(void *app, int w, int h)
{
    if (!app || w <= 0 || h <= 0) return 0;
    if (g_tr.surface && g_tr.surf_w == w && g_tr.surf_h == h) return 1;

    if (g_tr.surface) {
        /* Destroy old surface safely via scalar deleting destructor vtable[0](1) */
        void **vt = *(void ***)g_tr.surface;
        if (vt && !IsBadReadPtr(vt, sizeof(void *))) {
            typedef void (__attribute__((thiscall)) *ScalarDtorFn)(void *, int);
            ScalarDtorFn dtor = (ScalarDtorFn)vt[0];
            if (dtor && !IsBadCodePtr((FARPROC)(uintptr_t)dtor)) dtor(g_tr.surface, 1);
        }
        g_tr.surface = NULL;
        g_tr.surf_w = g_tr.surf_h = 0;
    }

    if (!s_fn_op_new || !s_fn_dd_ctor) return 0;
    void *dd_iface = zhu_app_dd_iface(app);
    if (!dd_iface) return 0;

    void *raw = s_fn_op_new(zuma_abi_is_vc80() ? 0xE0u : 0xC0u);
    if (!raw) return 0;
    void *img = s_fn_dd_ctor(raw, dd_iface);
    if (!img) return 0;

    void **vt = *(void ***)img;
    const int create_slot = zuma_abi_is_vc80() ? 30 : 21;
    if (!vt || IsBadReadPtr(vt, (size_t)(create_slot + 1) * sizeof(void *))) return 0;
    typedef void (__attribute__((thiscall)) *CreateFn)(void *, int, int);
    CreateFn fn_create = (CreateFn)vt[create_slot]; /* MemoryImage/DDImage::Create(w, h) */
    if (!fn_create || IsBadCodePtr((FARPROC)(uintptr_t)fn_create)) return 0;
    fn_create(img, w, h);

    g_tr.surface = img;
    g_tr.surf_w  = w;
    g_tr.surf_h  = h;
    return 1;
}

__declspec(dllexport) void * const ZT_HookAddrs[2] = { (void *)&g_tr.player, (void *)&g_tr.surface };

__declspec(dllexport) __attribute__((noinline)) void ZT_UploadPlayerToSurface(void)
{
    if (!g_tr.player || !g_tr.surface) return;
    const uint32_t *src = wp_pixels(g_tr.player);
    if (!src) return;

    int w = zhu_img_width(g_tr.surface);
    int h = zhu_img_height(g_tr.surface);
    int sw = wp_width(g_tr.player);
    int sh = wp_height(g_tr.player);
    uint32_t *bits = zhu_img_get_bits(g_tr.surface);
    if (!bits || w <= 0 || h <= 0 || sw <= 0 || sh <= 0) return;

    int cw = (sw < w) ? sw : w;
    int ch = (sh < h) ? sh : h;
    for (int y = 0; y < ch; y++) {
        const uint32_t *srow = src + (size_t)y * (size_t)sw;
        uint32_t *drow = bits + (size_t)y * (size_t)w;
        for (int x = 0; x < cw; x++) {
            drow[x] = srow[x] | 0xFF000000u; /* Force opaque alpha so full-frame blit never punches holes */
        }
    }
    zhu_img_bits_changed(g_tr.surface);
    g_tr.surf_has_frame = 1;
}

static void mark_all_widgets_dirty(void *wm)
{
    const int vc80 = zuma_abi_is_vc80();
    if (!wm || IsBadReadPtr(wm, vc80 ? 0x68u : 0x40u)) return;
    uint32_t *head = *(uint32_t **)((uint8_t *)wm + (vc80 ? 0x08u : 0x34u));
    if (!head || IsBadReadPtr(head, 12)) return;
    const uint32_t dirty_off = vc80 ? 0x2Cu : 0x18u;
    uint32_t *node = (uint32_t *)(uintptr_t)head[0];
    for (int guard = 0; node && node != head && guard < 256; guard++) {
        if (IsBadReadPtr(node, 12)) break;
        uint8_t *w = (uint8_t *)(uintptr_t)node[2];
        if (w && !IsBadWritePtr(w + dirty_off, 1)) {
            w[dirty_off] = 1; /* Widget::mDirty = true */
        }
        node = (uint32_t *)(uintptr_t)node[0];
    }
}

static void draw_surface_to_wm(void *wm, void *surface, int alpha)
{
    if (!wm || !surface || !s_fn_graphics_ctor || !s_gf) return;
    if (alpha <= 0) return;
    if (alpha > 255) alpha = 255;

    const int vc80 = zuma_abi_is_vc80();
    void *mImage = *(void **)((uint8_t *)wm + (vc80 ? 0x60u : 0x10u));
    int dst_w = zhu_img_width(mImage);
    int dst_h = zhu_img_height(mImage);
    if (!mImage || dst_w <= 0 || dst_h <= 0) return;

    uint8_t g_buf[0x80];
    memset(g_buf, 0, sizeof(g_buf));
    s_fn_graphics_ctor(g_buf, mImage);

    int is_dd = zhu_is_ddimage(mImage, logf_);
    uint8_t began_3d = 0;
    const int check3d_slot = vc80 ? 47 : 34;
    const int end3d_slot = vc80 ? 48 : 35;
    if (is_dd) {
        void **vt = *(void ***)mImage;
        if (vt && !IsBadReadPtr(vt, (size_t)(end3d_slot + 1) * sizeof(void *))) {
            typedef uint8_t (__attribute__((thiscall)) *Check3DFn)(void *);
            Check3DFn fn_check3d = (Check3DFn)vt[check3d_slot];
            if (fn_check3d && !IsBadCodePtr((FARPROC)(uintptr_t)fn_check3d)) {
                began_3d = fn_check3d(mImage);
            }
        }
    }

    if (alpha < 255) {
        uint8_t *gcol = g_buf + (vc80 ? 0x30u : 0x20u);
        *(int *)(gcol + 0x00) = 255;
        *(int *)(gcol + 0x04) = 255;
        *(int *)(gcol + 0x08) = 255;
        *(int *)(gcol + 0x0C) = alpha;
        *(uint8_t *)(g_buf + 0x48) = 1; /* mColorizeImages = true */
    } else {
        *(uint8_t *)(g_buf + 0x48) = 0;
    }
    *(uint8_t *)(g_buf + 0x49) = 0; /* mFastStretch = false (bilinear stretch if needed) */

    int src_w = zhu_img_width(surface);
    int src_h = zhu_img_height(surface);
    if (src_w == dst_w && src_h == dst_h && s_gf->draw_xy) {
        ((DrawImgXYFn)(uintptr_t)s_gf->draw_xy)(g_buf, surface, 0, 0);
    } else if (s_gf->draw_dst_src) {
        ZtrRect dst_r = { 0, 0, dst_w, dst_h };
        ZtrRect src_r = { 0, 0, src_w, src_h };
        ((DrawImgDstSrcFn)(uintptr_t)s_gf->draw_dst_src)(g_buf, surface, &dst_r, &src_r);
    }

    if (is_dd && began_3d) {
        void **vt = *(void ***)mImage;
        if (vt && !IsBadReadPtr(vt, (size_t)(end3d_slot + 1) * sizeof(void *))) {
            typedef void (__attribute__((thiscall)) *End3DFn)(void *);
            End3DFn fn_end3d = (End3DFn)vt[end3d_slot];
            if (fn_end3d && !IsBadCodePtr((FARPROC)(uintptr_t)fn_end3d)) {
                fn_end3d(mImage);
            }
        }
    }
    if (vc80) {
        void **gvt = *(void ***)g_buf;
        if (gvt && !IsBadReadPtr(gvt, sizeof(void *)) && gvt[0]) {
            typedef void (__attribute__((thiscall)) *GfxDtorFn)(void *, int);
            ((GfxDtorFn)gvt[0])(g_buf, 0);
        }
    }
}

/* ------------------------------ Transition Lifecycle ------------------------------ */

static void cleanup_active_player(void)
{
    if (g_tr.src_paused && g_tr.from_stem[0]) {
        zwp_set_slot_paused(g_tr.from_stem, 0);
        g_tr.src_paused = 0;
    }
    if (g_tr.dst_prewarmed && g_tr.to_stem[0]) {
        zwp_set_slot_paused(g_tr.to_stem, 0);
        g_tr.dst_prewarmed = 0;
    }
    if (g_tr.player) {
        wp_close(g_tr.player);
        g_tr.player = NULL;
    }
}

static void execute_deferred_switch(void)
{
    ZtrDeferredAction act = g_tr.deferred_action;
    void *app = g_tr.deferred_app;
    uint8_t a1 = g_tr.deferred_arg1;
    uint8_t a2 = g_tr.deferred_arg2;
    g_tr.deferred_action = DEF_NONE;
    g_tr.deferred_app = NULL;
    if (!app || act == DEF_NONE) return;

    g_suppress_mover = 1;
    g_in_deferred_switch = 1;
    switch (act) {
        case DEF_SHOW_MAINMENU: {
            ShowMainMenuFn orig = (ShowMainMenuFn)(uintptr_t)s_hk_show_mainmenu.trampoline;
            if (orig) orig(app);
            break;
        }
        case DEF_SHOW_ADVENTURE: {
            ShowAdventureFn orig = (ShowAdventureFn)(uintptr_t)s_hk_show_adventure.trampoline;
            if (orig) orig(app, a1, a2);
            break;
        }
        case DEF_SHOW_GAUNTLET: {
            ShowGauntletFn orig = (ShowGauntletFn)(uintptr_t)s_hk_show_gauntlet.trampoline;
            if (orig) orig(app, a1);
            break;
        }
        case DEF_SHOW_MOREGAMES: {
            ShowMoreGamesFn orig = (ShowMoreGamesFn)(uintptr_t)s_hk_show_moregames.trampoline;
            if (orig) orig(app);
            break;
        }
        default:
            break;
    }
    g_in_deferred_switch = 0;
    g_suppress_mover = 0;
}

static int is_webp_globally_enabled(void)
{
    typedef int (__cdecl *ZwpIsGlobalEnabledFn)(void);
    HMODULE hZwp = GetModuleHandleA("zumawebpplayer.dll");
    if (!hZwp) return 1;
    ZwpIsGlobalEnabledFn fn = (ZwpIsGlobalEnabledFn)(uintptr_t)GetProcAddress(hZwp, "ZWP_IsGlobalEnabled");
    if (!fn) fn = (ZwpIsGlobalEnabledFn)(uintptr_t)GetProcAddress(hZwp, "ZWP_IsGlobalEnabled@0");
    return fn ? (fn() != 0) : 1;
}

static int try_begin_transition(void *app, ZtrPanel to_panel, ZtrDeferredAction act, uint8_t arg1, uint8_t arg2)
{
    if (!app || g_in_deferred_switch) return 0;
    if (!is_webp_globally_enabled()) return 0;

    /* If we were only finishing the brief 2D UI fade-out dissolve, cancel it cleanly to accept new switch */
    if (g_tr.state == TR_FADE_OUT) {
        g_tr.state = TR_IDLE;
    }
    if (g_tr.state == TR_ACTIVE) {
        /* Already mid-transition: swallow duplicate trigger */
        return 1;
    }

    ZtrPanel from_panel = detect_active_panel(app);
    if (from_panel == PANEL_NONE || from_panel == to_panel) return 0;

    TransitionRule *rule = find_rule(from_panel, to_panel);
    if (!rule) return 0;

    /* Fast negative cache (re-checks every 2 seconds in case user dropped new .webp files while running) */
    DWORD now_ms = GetTickCount();
    if (rule->neg_check_ms != 0 && (now_ms - rule->neg_check_ms) < 2000u) {
        return 0;
    }

    /* Query source looping WebP phase (if animated) */
    char from_stem[128] = {0};
    char to_stem[128]   = {0};
    uint32_t src_cur = 0, src_total = 0;
    uint32_t dst_cur = 0, dst_total = 0;
    resolve_panel_stem(from_panel, rule->from_image, from_stem, sizeof(from_stem), &src_cur, &src_total);
    resolve_panel_stem(to_panel,   rule->to_image,   to_stem,   sizeof(to_stem),   &dst_cur, &dst_total);

    uint32_t loop_frames = (src_total > 1u) ? src_total : rule->loop_frames;
    uint32_t dst_loop    = (dst_total > 1u) ? dst_total : loop_frames;
    uint32_t interval    = (rule->mode == ZTR_MODE_SINGLE) ? 0u : rule->checkpoints;
    if (src_total <= 1u) {
        /* Source panel is static (not an animated WebP): start directly at checkpoint 0 with G=0 */
        src_cur = 0u;
    }

    uint32_t eff_src = src_cur;
    uint32_t eff_int = interval;

    ZtrPlan plan;
    ztr_compute_plan(eff_src, eff_int, rule->duration, loop_frames, dst_loop,
                     rule->fps, rule->adaptive, rule->warp, &plan);

    char asset_path[320] = {0};
    int is_split = 0;
    if (!resolve_transition_asset(rule, plan.checkpoint, asset_path, sizeof(asset_path), &is_split)) {
        /* If checkpoint > 0 split file is missing, also try checkpoint 0 fallback */
        if (plan.checkpoint == 0u || !resolve_transition_asset(rule, 0u, asset_path, sizeof(asset_path), &is_split)) {
            rule->neg_check_ms = now_ms ? now_ms : 1u;
            return 0;
        }
        /* Recompute plan for single/checkpoint-0 fallback */
        eff_src = 0u;
        eff_int = 0u;
        ztr_compute_plan(eff_src, eff_int, rule->duration, loop_frames, dst_loop,
                         rule->fps, rule->adaptive, rule->warp, &plan);
    }
    rule->neg_check_ms = 0;

    WebpPlayer *player = wp_open(asset_path);
    if (!player) {
        logf_("Failed to open transition WebP '%s': %s", asset_path, wp_last_error());
        rule->neg_check_ms = now_ms ? now_ms : 1u;
        return 0;
    }

    uint32_t file_frames = wp_frame_count(player);
    if (file_frames < 2u) {
        logf_("Transition WebP '%s' has <2 frames (%u); falling back to instant switch", asset_path, (unsigned)file_frames);
        wp_close(player);
        rule->neg_check_ms = now_ms ? now_ms : 1u;
        return 0;
    }

    uint32_t slice_offset = 0;
    uint32_t actual_clip  = rule->duration;
    if (!is_split && rule->mode != ZTR_MODE_SINGLE && eff_int > 0u &&
        file_frames >= plan.checkpoint + rule->duration) {
        /* Packed multi-checkpoint WebP (e.g. 150 frames = 5 x 30-frame clips) */
        slice_offset = plan.checkpoint;
        actual_clip  = rule->duration;
    } else {
        /* Split checkpoint file or single standalone clip */
        slice_offset = 0u;
        if (actual_clip > file_frames) actual_clip = file_frames;
        if (!is_split && rule->mode != ZTR_MODE_SPLIT && file_frames < plan.checkpoint + rule->duration) {
            /* Single clip shorter than packed layout: skip gap catch-up cleanly */
            eff_src = 0u;
            eff_int = 0u;
            ztr_compute_plan(eff_src, eff_int, actual_clip, loop_frames, dst_loop,
                             rule->fps, rule->adaptive, rule->warp, &plan);
        }
    }

    if (actual_clip != plan.clip_frames) {
        ztr_compute_plan(eff_src, eff_int, actual_clip, loop_frames, dst_loop,
                         rule->fps, rule->adaptive, rule->warp, &plan);
    }

    if (!ensure_surface(app, wp_width(player), wp_height(player))) {
        logf_("Failed creating DDImage surface (%dx%d) for transition", wp_width(player), wp_height(player));
        wp_close(player);
        return 0;
    }

    /* Pre-seek slice start frame immediately so first camera frame has 0 decode latency */
    wp_set_frame(player, slice_offset, 0, -1);

    g_tr.state           = TR_ACTIVE;
    g_tr.from_panel      = from_panel;
    g_tr.to_panel        = to_panel;
    g_tr.deferred_action = act;
    g_tr.deferred_app    = app;
    g_tr.deferred_arg1   = arg1;
    g_tr.deferred_arg2   = arg2;
    snprintf(g_tr.from_stem, sizeof(g_tr.from_stem), "%s", from_stem);
    snprintf(g_tr.to_stem,   sizeof(g_tr.to_stem),   "%s", to_stem);
    g_tr.plan            = plan;
    g_tr.slice_offset    = slice_offset;
    g_tr.fade_ui_ms      = rule->fade_ui_ms;
    g_tr.player          = player;
    g_tr.surf_has_frame  = 0;
    g_tr.camera_entered  = 0;
    g_tr.src_paused      = 0;
    g_tr.dst_prewarmed   = 0;

    if (from_stem[0] && src_total > 1u) {
        g_tr.src_paused = zwp_set_slot_paused(from_stem, 1);
    }

    QueryPerformanceFrequency(&g_tr.qpc_freq);
    QueryPerformanceCounter(&g_tr.start_qpc);

    logf_("Transition %s -> %s: asset='%s' (%dx%d, %u frames, slice=%u+%u) src_f=%u -> C=%u (G=%u, T=%.2fs, land=%u)",
          panel_name(from_panel), panel_name(to_panel), asset_path,
          wp_width(player), wp_height(player), (unsigned)file_frames,
          (unsigned)slice_offset, (unsigned)plan.clip_frames,
          (unsigned)plan.start_frame, (unsigned)plan.checkpoint,
          (unsigned)plan.gap_frames, plan.total_sec, (unsigned)plan.landing_frame);
    return 1;
}

/* ------------------------------ Hook Detours ------------------------------ */

static void __attribute__((thiscall)) hk_ShowMainMenu(void *app)
{
    if (try_begin_transition(app, PANEL_MAINMENU, DEF_SHOW_MAINMENU, 0, 0)) {
        return;
    }
    ShowMainMenuFn orig = (ShowMainMenuFn)(uintptr_t)s_hk_show_mainmenu.trampoline;
    if (orig) orig(app);
}

static void __attribute__((thiscall)) hk_ShowAdventureScreen(void *app, uint8_t check_saved, uint8_t show_door)
{
    if (!g_in_deferred_switch && g_tr.state != TR_ACTIVE) {
        /* Preserve vanilla "Resume Saved Game?" prompt before triggering any transition */
        const uint32_t g_off = zuma_abi_is_vc80() ? (0x665u + zuma_abi_app_bias()) : 0x664u;
        if (check_saved && s_fn_check_saved && app && !IsBadWritePtr((uint8_t *)app + g_off, 1)) {
            *(uint8_t *)((uint8_t *)app + g_off) = 0; /* Adventure mode flag */
            if (s_fn_check_saved(app, 1) != 0) {
                return; /* Dialog opened; user's button press will invoke ShowAdventureScreen(app, 0, ...) */
            }
            check_saved = 0; /* Already verified no saved game */
        }
        if (try_begin_transition(app, PANEL_ADVENTURE, DEF_SHOW_ADVENTURE, check_saved, show_door)) {
            return;
        }
    } else if (g_tr.state == TR_ACTIVE && !g_in_deferred_switch) {
        return;
    }

    ShowAdventureFn orig = (ShowAdventureFn)(uintptr_t)s_hk_show_adventure.trampoline;
    if (orig) orig(app, check_saved, show_door);
}

static void __attribute__((thiscall)) hk_ShowGauntletScreen(void *app, uint8_t check_saved)
{
    if (!g_in_deferred_switch && g_tr.state != TR_ACTIVE) {
        const uint32_t g_off = zuma_abi_is_vc80() ? (0x665u + zuma_abi_app_bias()) : 0x664u;
        if (check_saved && s_fn_check_saved && app && !IsBadWritePtr((uint8_t *)app + g_off, 1)) {
            *(uint8_t *)((uint8_t *)app + g_off) = 1; /* Gauntlet mode flag */
            if (s_fn_check_saved(app, 1) != 0) {
                return;
            }
            check_saved = 0;
        }
        if (try_begin_transition(app, PANEL_GAUNTLET, DEF_SHOW_GAUNTLET, check_saved, 0)) {
            return;
        }
    } else if (g_tr.state == TR_ACTIVE && !g_in_deferred_switch) {
        return;
    }

    ShowGauntletFn orig = (ShowGauntletFn)(uintptr_t)s_hk_show_gauntlet.trampoline;
    if (orig) orig(app, check_saved);
}

static void __attribute__((thiscall)) hk_ShowMoreGames(void *app)
{
    if (try_begin_transition(app, PANEL_MOREGAMES, DEF_SHOW_MOREGAMES, 0, 0)) {
        return;
    }
    ShowMoreGamesFn orig = (ShowMoreGamesFn)(uintptr_t)s_hk_show_moregames.trampoline;
    if (orig) orig(app);
}

static void __attribute__((thiscall)) hk_MoverMove(void *mover, void *widget, int sx, int sy, int ex, int ey, uint8_t del_when_done)
{
    if (g_suppress_mover && widget) {
        if (del_when_done) {
            /* Cleanly remove & safe-delete old screen without PopCap's horizontal slide-out */
            if (s_fn_mover_remove) {
                s_fn_mover_remove(mover, widget);
                return;
            }
        } else {
            /* Snap newly created screen directly to final destination (ex, ey) = (0, 0) */
            void **vt = *(void ***)widget;
            const int move_slot = zuma_abi_is_vc80() ? 41 : 14;
            if (vt && !IsBadReadPtr(vt, (size_t)(move_slot + 1) * sizeof(void *))) {
                typedef void (__attribute__((thiscall)) *MoveFn)(void *, int, int);
                MoveFn fn_move = (MoveFn)vt[move_slot]; /* Widget::Move(x, y) */
                if (fn_move && !IsBadCodePtr((FARPROC)(uintptr_t)fn_move)) {
                    fn_move(widget, ex, ey);
                    return;
                }
            }
        }
    }
    MoverMoveFn orig = (MoverMoveFn)(uintptr_t)s_hk_mover_move.trampoline;
    if (orig) orig(mover, widget, sx, sy, ex, ey, del_when_done);
}

static uint8_t __attribute__((thiscall)) hk_MouseDown(void *wm, int x, int y, int btn_click_count)
{
    if (g_tr.state == TR_ACTIVE) {
        /* Swallow clicks cleanly while camera transition is in flight */
        return 1;
    }
    MouseDownFn orig = (MouseDownFn)(uintptr_t)s_hk_mousedown.trampoline;
    return orig ? orig(wm, x, y, btn_click_count) : 0;
}

static __attribute__((used)) int __stdcall ztr_is_active_tr(void)
{
    return (g_tr.state == TR_ACTIVE) ? 1 : 0;
}

static void *s_md_tramp_addr = NULL;

__attribute__((naked)) static void hk_MouseDown_Steam(void)
{
    __asm__ __volatile__(
        "pushl %%eax\n\t"
        "pushl %%ecx\n\t"
        "pushl %%edx\n\t"
        "call %P0\n\t"
        "testl %%eax, %%eax\n\t"
        "popl %%edx\n\t"
        "popl %%ecx\n\t"
        "popl %%eax\n\t"
        "jz 1f\n\t"
        "movb $1, %%al\n\t"
        "ret $4\n\t"
        "1:\n\t"
        "jmp *%1\n\t"
        :
        : "i"(ztr_is_active_tr), "m"(s_md_tramp_addr)
    );
}

static uint8_t call_orig_drawscreen(DrawScreenFn orig, void *wm)
{
    if (!orig) return 0;
    if (zuma_abi_is_steam()) return zhu_call_wm_drawscreen((void *)(uintptr_t)orig, wm);
    return orig(wm);
}

static __attribute__((used)) uint8_t __attribute__((thiscall)) hk_DrawScreen(void *wm);

__attribute__((naked)) static void hk_DrawScreen_Steam(void)
{
    __asm__ __volatile__(
        "movl %%edi, %%ecx\n\t"
        "jmp %P0\n\t"
        :
        : "i"(hk_DrawScreen)
    );
}

static __attribute__((used)) uint8_t __attribute__((thiscall)) hk_DrawScreen(void *wm)
{
    DrawScreenFn orig = (DrawScreenFn)(uintptr_t)s_hk_drawscreen.trampoline;
    if (g_tr.state == TR_IDLE) {
        return call_orig_drawscreen(orig, wm);
    }

    LARGE_INTEGER now_qpc;
    QueryPerformanceCounter(&now_qpc);
    double inv_freq = (g_tr.qpc_freq.QuadPart > 0) ? (1.0 / (double)g_tr.qpc_freq.QuadPart) : 0.0;

    if (g_tr.state == TR_FADE_OUT) {
        double fade_ms = (double)(now_qpc.QuadPart - g_tr.fade_start_qpc.QuadPart) * inv_freq * 1000.0;
        if (fade_ms >= (double)g_tr.fade_ui_ms || !g_tr.surface || !g_tr.surf_has_frame) {
            g_tr.state = TR_IDLE;
            mark_all_widgets_dirty(wm);
            return call_orig_drawscreen(orig, wm);
        }
        int alpha = 255 - (int)(255.0 * (fade_ms / (double)g_tr.fade_ui_ms));
        if (alpha < 0) alpha = 0;
        mark_all_widgets_dirty(wm);
        call_orig_drawscreen(orig, wm);
        draw_surface_to_wm(wm, g_tr.surface, alpha);
        return 1;
    }

    /* g_tr.state == TR_ACTIVE */
    double elapsed_sec = (double)(now_qpc.QuadPart - g_tr.start_qpc.QuadPart) * inv_freq;
    double u = (g_tr.plan.total_sec > 0.0) ? (elapsed_sec / g_tr.plan.total_sec) : 1.0;

    if (u < 1.0 && g_tr.player) {
        uint32_t vidx = ztr_eval_nearest_frame(&g_tr.plan, u);
        uint32_t loop_f = (g_tr.plan.loop_frames > 0u) ? g_tr.plan.loop_frames : 150u;

        if (vidx < g_tr.plan.gap_frames) {
            /* Phase A: Smooth hybrid acceleration on source panel toward checkpoint C */
            uint32_t src_frame = (g_tr.plan.start_frame + vidx) % loop_f;
            uint32_t next_vidx = ztr_eval_nearest_frame(&g_tr.plan, u + (1.0 / 60.0) / g_tr.plan.total_sec);
            int next_hint = (next_vidx < g_tr.plan.gap_frames)
                            ? (int)((g_tr.plan.start_frame + next_vidx) % loop_f)
                            : (int)g_tr.plan.checkpoint;
            if (g_tr.from_stem[0]) {
                zwp_set_slot_frame(g_tr.from_stem, src_frame, next_hint);
            }
            mark_all_widgets_dirty(wm);
            call_orig_drawscreen(orig, wm);
            return 1;
        }

        /* Phase B: Camera motion WebP playback [slice_offset .. slice_offset + clip_frames - 1] */
        if (!g_tr.camera_entered) {
            g_tr.camera_entered = 1;
            g_tr.camera_enter_qpc = now_qpc;
            if (g_tr.from_stem[0] && g_tr.plan.gap_frames > 0u) {
                zwp_set_slot_frame(g_tr.from_stem, g_tr.plan.checkpoint, -1);
            }
        }

        uint32_t clip_local = vidx - g_tr.plan.gap_frames;
        if (clip_local >= g_tr.plan.clip_frames) clip_local = g_tr.plan.clip_frames - 1u;
        uint32_t file_frame = g_tr.slice_offset + clip_local;
        int next_hint = (clip_local + 1u < g_tr.plan.clip_frames) ? (int)(file_frame + 1u) : -1;

        int updated = wp_set_frame(g_tr.player, file_frame, 0, next_hint);
        if (updated > 0 || !g_tr.surf_has_frame) {
            ZT_UploadPlayerToSurface();
        }

        /* Pre-warm destination WebP slot shortly before landing so u=1.0 has zero hitch */
        if (!g_tr.dst_prewarmed && u >= 0.80 && g_tr.to_stem[0]) {
            g_tr.dst_prewarmed = 1;
            zwp_set_slot_paused(g_tr.to_stem, 1);
            zwp_set_slot_frame(g_tr.to_stem, g_tr.plan.landing_frame, -1);
        }

        int alpha = 255;
        if (g_tr.fade_ui_ms > 0) {
            double cam_ms = (double)(now_qpc.QuadPart - g_tr.camera_enter_qpc.QuadPart) * inv_freq * 1000.0;
            if (cam_ms < (double)g_tr.fade_ui_ms) {
                alpha = (int)(255.0 * (cam_ms / (double)g_tr.fade_ui_ms));
                if (alpha < 0) alpha = 0;
                if (alpha > 255) alpha = 255;
            }
        }

        if (alpha < 255) {
            mark_all_widgets_dirty(wm);
            call_orig_drawscreen(orig, wm);
            draw_surface_to_wm(wm, g_tr.surface, alpha);
        } else {
            draw_surface_to_wm(wm, g_tr.surface, 255);
        }
        return 1;
    }

    /* Landing (u >= 1.0): guarantee final transition frame on surface, perform deferred switch, sync target WebP */
    if (g_tr.player) {
        uint32_t last_frame = g_tr.slice_offset + g_tr.plan.clip_frames - 1u;
        if (wp_set_frame(g_tr.player, last_frame, 0, -1) > 0 || !g_tr.surf_has_frame) {
            ZT_UploadPlayerToSurface();
        }
    }

    if (g_tr.src_paused && g_tr.from_stem[0]) {
        zwp_set_slot_paused(g_tr.from_stem, 0);
        g_tr.src_paused = 0;
    }

    execute_deferred_switch();

    if (g_tr.to_stem[0]) {
        uint32_t live_dst_total = 0u;
        zwp_get_slot_info(g_tr.to_stem, NULL, &live_dst_total, NULL);
        uint32_t land_f = (live_dst_total > 1u)
                          ? ((g_tr.plan.checkpoint + g_tr.plan.clip_frames) % live_dst_total)
                          : g_tr.plan.landing_frame;
        zwp_set_slot_frame(g_tr.to_stem, land_f, -1);
        zwp_set_slot_paused(g_tr.to_stem, 0);
        g_tr.dst_prewarmed = 0;
    }

    /* Release WebP decoder & buffers immediately (0 residual decoder RAM) */
    if (g_tr.player) {
        wp_close(g_tr.player);
        g_tr.player = NULL;
    }

    if (g_tr.fade_ui_ms > 0 && g_tr.surface && g_tr.surf_has_frame) {
        g_tr.state = TR_FADE_OUT;
        g_tr.fade_start_qpc = now_qpc;
        mark_all_widgets_dirty(wm);
        call_orig_drawscreen(orig, wm);
        draw_surface_to_wm(wm, g_tr.surface, 255);
        return 1;
    }

    g_tr.state = TR_IDLE;
    mark_all_widgets_dirty(wm);
    return call_orig_drawscreen(orig, wm);
}

/* ------------------------------ Exports ------------------------------ */

int ZTR_API __cdecl ZTR_IsActive(void)
{
    return 1;
}

int ZTR_API __cdecl ZTR_IsTransitioning(void)
{
    return (g_tr.state != TR_IDLE) ? 1 : 0;
}

/* ------------------------------ DllMain ------------------------------ */

static void install_hooks(void)
{
    const int vc80 = zuma_abi_is_vc80();
    const int is_stm = zuma_abi_is_steam();

    s_fn_op_new = (OpNewFn)(uintptr_t)zhu_get_operator_new(logf_);
    s_fn_dd_ctor = (DDImageCtorFn)(uintptr_t)zhu_get_ddimage_ctor(logf_);
    s_gf = zhu_get_graphics_fns(logf_);

    s_fn_graphics_ctor = (GraphicsCtorFn)(uintptr_t)ZT_FindUniquePattern(
        vc80
        ? "6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 51 53 56 57 A1 ?? ?? ?? ?? 33 C4 50 8D 44 24 14 64 A3 00 00 00 00 8B F1 89 74 24 10 33 DB 8D ?? 30"
        : "55 8B EC 8B 45 08 8B D1 53 33 DB C7 02 ?? ?? ?? ?? 89 42 04 89 5A 08 89 5A 0C 56 57 8D 4A 20",
        "Graphics::Graphics(Image*)", logf_);

    s_fn_mover_remove = (MoverRemoveFn)(uintptr_t)ZT_FindUniquePattern(
        vc80
        ? "55 8B EC 56 8B 75 08 85 F6 74 2E 8D 45 08 50 83 C1 04 E8 ?? ?? ?? ?? 83 7E 10 00"
        : "55 8B EC 56 8B 75 08 85 F6 74 25 8D 45 08 50 83 C1 04 E8 ?? ?? ?? ?? 8B 4E 24 85 C9 74 06 56 E8",
        "WidgetMover::RemoveWidget", logf_);

    void *p_ds = zhu_get_widgetmgr_drawscreen(logf_);
    if (p_ds) {
        zhu_install_trampoline(&s_hk_drawscreen, p_ds, vc80 ? 7 : 5,
                               is_stm ? (void *)(uintptr_t)hk_DrawScreen_Steam : (void *)(uintptr_t)hk_DrawScreen,
                               "WidgetManager::DrawScreen", logf_);
    }

    if (is_stm) {
        void *p_md = ZT_FindUniquePattern(
            "51 85 DB 55 8B 6C 24 0C 56 57 8B F9 8B F0",
            "WidgetManager::MouseDown", logf_);
        if (p_md) {
            if (zhu_install_trampoline(&s_hk_mousedown, p_md, 8,
                                       (void *)(uintptr_t)hk_MouseDown_Steam,
                                       "WidgetManager::MouseDown", logf_)) {
                s_md_tramp_addr = s_hk_mousedown.trampoline;
            }
        }
    } else {
        void *p_md = ZT_FindUniquePattern(
            vc80
            ? "53 8B 5C 24 10 85 DB 56 8B F1 8B 46 28 57"
            : "55 8B EC 53 56 57 8B F1 FF 15 ?? ?? ?? ?? 8B 5D 0C 8B 7D 08 53 57 8B CE 89 86 64 01 00 00",
            "WidgetManager::MouseDown", logf_);
        if (p_md) {
            zhu_install_trampoline(&s_hk_mousedown, p_md, vc80 ? 5 : 6,
                                   (void *)(uintptr_t)hk_MouseDown, "WidgetManager::MouseDown", logf_);
        }
    }

    void *p_mover = ZT_FindUniquePattern(
        vc80
        ? "55 8B EC 83 EC 3C 8B 45 E0 8A 55 F4 53 56 57 8B 7D 08 89 45 C8 8D 45 C4"
        : "55 8B EC 83 EC 24 8B 45 E0 8A 55 F4 53 56 8B 75 08 57 89 45 E0 8D 45 DC 33 FF",
        "WidgetMover::MoveWidget", logf_);
    if (p_mover) {
        zhu_install_trampoline(&s_hk_mover_move, p_mover, 6,
                               (void *)(uintptr_t)hk_MoverMove, "WidgetMover::MoveWidget", logf_);
    }

    void *p_mm = ZT_FindUniquePattern(
        vc80
        ? "55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 51 56 57 A1 ?? ?? ?? ?? 33 C5 50 8D 45 F4 64 A3 00 00 00 00 8B F1 8B 86 ?? 07 00 00 33 FF 3B C7"
        : "55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 64 89 25 00 00 00 00 51 56 8B F1 8B 86 EC 05 00 00 57 33 FF 3B C7",
        "ZumaApp::ShowMainMenu", logf_);
    if (p_mm) {
        zhu_install_trampoline(&s_hk_show_mainmenu, p_mm, 5,
                               (void *)(uintptr_t)hk_ShowMainMenu, "ZumaApp::ShowMainMenu", logf_);
    }

    void *p_adv = ZT_FindUniquePattern(
        vc80
        ? "55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 51 56 A1 ?? ?? ?? ?? 33 C5 50 8D 45 F4 64 A3 00 00 00 00 8B F1 80 7D 08 00 C6 86 ?? 07 00 00 00"
        : "55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 64 89 25 00 00 00 00 51 8A 45 08 84 C0 56 8B F1 C6 86 64 06 00 00 00",
        "ZumaApp::ShowAdventureScreen", logf_);
    if (p_adv) {
        /* Resolve CheckSavedGame dynamically from relative call inside ShowAdventureScreen */
        const uint8_t *cs = zhu_find_pattern_in_range((const uint8_t *)p_adv + 0x20, 0x30, "6A 01 E8 ?? ?? ?? ??");
        if (cs) {
            int32_t rel = 0;
            memcpy(&rel, cs + 3, 4);
            s_fn_check_saved = (CheckSavedGameFn)(uintptr_t)(cs + 7 + rel);
            logf_("AOB 'ZumaApp::CheckSavedGame' resolved -> %p", (void *)(uintptr_t)s_fn_check_saved);
        }
        zhu_install_trampoline(&s_hk_show_adventure, p_adv, 5,
                               (void *)(uintptr_t)hk_ShowAdventureScreen, "ZumaApp::ShowAdventureScreen", logf_);
    }

    void *p_gaunt = ZT_FindUniquePattern(
        vc80
        ? "55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 53 56 A1 ?? ?? ?? ?? 33 C5 50 8D 45 F4 64 A3 00 00 00 00 8B F1 80 7D 08 00 C6 86 ?? 07 00 00 01"
        : "55 8B EC 64 A1 00 00 00 00 6A FF 68 ?? ?? ?? ?? 50 8A 45 08 84 C0 64 89 25 00 00 00 00 53 56 8B F1 C6 86 64 06 00 00 01",
        "ZumaApp::ShowGauntletScreen", logf_);
    if (p_gaunt) {
        zhu_install_trampoline(&s_hk_show_gauntlet, p_gaunt, vc80 ? 5 : 9,
                               (void *)(uintptr_t)hk_ShowGauntletScreen, "ZumaApp::ShowGauntletScreen", logf_);
    }

    void *p_mg = ZT_FindUniquePattern(
        vc80
        ? "55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 83 EC 7C A1 ?? ?? ?? ?? 33 C5 89 45 F0 53 56 57 50 8D 45 F4 64 A3 00 00 00 00 6A 0D 8B F1 33 DB BF 0F 00 00 00"
        : "55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 64 89 25 00 00 00 00 83 EC 5C A1 ?? ?? ?? ?? 33 45 04 53 56 89 45 F0",
        "ZumaApp::ShowMoreGames", logf_);
    if (p_mg) {
        zhu_install_trampoline(&s_hk_show_moregames, p_mg, 5,
                               (void *)(uintptr_t)hk_ShowMoreGames, "ZumaApp::ShowMoreGames", logf_);
    }
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID r)
{
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hinst);
        memset(&g_tr, 0, sizeof(g_tr));
        install_hooks();
        reload_transitions_xml_if_needed(1);
        logf_("zumatransition.dll loaded (Hybrid Time-Warp Screen Transition Engine active)");
    } else if (reason == DLL_PROCESS_DETACH) {
        cleanup_active_player();
        if (r == NULL) {
            zhu_uninstall_trampoline(&s_hk_show_moregames);
            zhu_uninstall_trampoline(&s_hk_show_gauntlet);
            zhu_uninstall_trampoline(&s_hk_show_adventure);
            zhu_uninstall_trampoline(&s_hk_show_mainmenu);
            zhu_uninstall_trampoline(&s_hk_mover_move);
            zhu_uninstall_trampoline(&s_hk_mousedown);
            zhu_uninstall_trampoline(&s_hk_drawscreen);
        }
    }
    return TRUE;
}
