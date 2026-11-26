#include "zc_patcher_clay_app.h"
#include "zc_clay_gles.h"
#include "zc_android_pe_patcher.h"

#include <ctype.h>
#include <dirent.h>
#include <math.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#define MAX_LOG_LINES 512
#define MAX_LOG_LEN   320
#define MAX_PRESETS   24

typedef struct {
    char name[64];
    int  width;
    int  height;
    int  res_preset;
    bool official_spheres;
    bool comp_checked[ZC_COMP_COUNT];
} zc_preset_t;

typedef struct {
    Clay_Color workspace_bg;
    Clay_Color card_bg;
    Clay_Color card_border;
    Clay_Color bar_bg;
    Clay_Color bar_border;
    Clay_Color btn_bg;
    Clay_Color btn_bg_pressed;
    Clay_Color btn_border;
    Clay_Color btn_text;
    Clay_Color text_primary;
    Clay_Color text_secondary;
    Clay_Color text_accent_blue;
    Clay_Color text_accent_green;
    Clay_Color text_accent_red;
    Clay_Color text_accent_amber;
    Clay_Color text_dim;
} zc_palette_t;

/* Exact Windows ZuCompleluxe dark & light palettes */
static const zc_palette_t s_dark = {
    .workspace_bg      = { 28,  31,  37,  255 },
    .card_bg           = { 28,  32,  40,  255 },
    .card_border       = { 55,  62,  75,  255 },
    .bar_bg            = { 22,  24,  28,  255 },
    .bar_border        = { 44,  48,  56,  255 },
    .btn_bg            = { 36,  40,  48,  255 },
    .btn_bg_pressed    = { 20,  22,  27,  255 },
    .btn_border        = { 62,  69,  82,  255 },
    .btn_text          = { 222, 226, 235, 255 },
    .text_primary      = { 222, 226, 235, 255 },
    .text_secondary    = { 160, 168, 182, 255 },
    .text_accent_blue  = { 97,  175, 239, 255 },
    .text_accent_green = { 152, 195, 121, 255 },
    .text_accent_red   = { 224, 108, 117, 255 },
    .text_accent_amber = { 229, 192, 123, 255 },
    .text_dim          = { 110, 118, 132, 255 }
};

static const zc_palette_t s_light = {
    .workspace_bg      = { 238, 240, 244, 255 },
    .card_bg           = { 255, 255, 255, 255 },
    .card_border       = { 215, 220, 230, 255 },
    .bar_bg            = { 225, 228, 234, 255 },
    .bar_border        = { 180, 185, 195, 255 },
    .btn_bg            = { 255, 255, 255, 255 },
    .btn_bg_pressed    = { 218, 222, 230, 255 },
    .btn_border        = { 175, 182, 194, 255 },
    .btn_text          = { 32,  36,  44,  255 },
    .text_primary      = { 32,  36,  44,  255 },
    .text_secondary    = { 85,  92,  105, 255 },
    .text_accent_blue  = { 24,  90,  175, 255 },
    .text_accent_green = { 22,  125, 50,  255 },
    .text_accent_red   = { 185, 45,  40,  255 },
    .text_accent_amber = { 175, 110, 10,  255 },
    .text_dim          = { 115, 122, 135, 255 }
};

static pthread_mutex_t s_lock = PTHREAD_MUTEX_INITIALIZER;

typedef struct {
    bool is_lite;
    bool initialized;
    char config_dir[512];
    char dir_path[512];
    char app_name[64];

    zc_theme_mode_t theme;
    bool full_game_mode;
    zc_res_preset_t res_preset;
    int  custom_w;
    int  custom_h;
    bool official_spheres;
    bool comp_checked[ZC_COMP_COUNT];
    int  selected_comp_idx;

    /* Patch-Only snapshot across Full-Game toggles */
    bool has_snap;
    int  snap_w;
    int  snap_h;
    zc_res_preset_t snap_res_preset;
    bool snap_official_spheres;
    bool snap_comp_checked[ZC_COMP_COUNT];

    /* Preferences & auto-update */
    bool pref_remember_config;
    bool pref_auto_scroll;
    bool pref_auto_apply_preset;
    int  auto_update_mode; /* 0=Off, 1=Always Ask, 2=Automatic */

    zc_preset_t presets[MAX_PRESETS];
    int  preset_count;
    int  selected_preset;

    /* Folder inspection */
    zc_android_dir_status_t dir_status;
    bool has_all_files_perm;
    bool has_install_perm;

    /* Menus / Dropdowns / Modals */
    zc_open_menu_t open_menu;
    zc_dropdown_t  open_dropdown;
    zc_modal_t     open_modal;
    bool show_view_theme_sub;
    bool show_help_autoupd_sub;

    /* Logs */
    char logs[MAX_LOG_LINES][MAX_LOG_LEN];
    int  log_count;

    /* Status & Busy */
    bool busy;
    int  status_led; /* 0=neutral, 1=green, 2=blue, 3=red */
    char status_text[160];

    /* Scroll offsets */
    float comp_scroll_y;
    float comp_content_h;
    float comp_view_h;
    float console_scroll_y;
    float console_content_h;
    float console_view_h;
    float root_scroll_y;
    float root_content_h;
    float root_view_h;
    bool  scroll_console_to_bottom;

    /* Touch tracking */
    bool  pointer_down;
    bool  dragging;
    float down_lx;
    float down_ly;
    float last_lx;
    float last_ly;
    int   drag_target; /* 0=none, 1=root, 2=comp_box, 3=console_box */
    bool  has_pending_click;
    float click_lx;
    float click_ly;

    /* Frame formatting scratch strings (valid for 1 Clay build pass) */
    char str_res_display[128];
    char str_w[16];
    char str_h[16];
    char str_tooltip[320];
    char str_perm_banner[160];

    zc_patcher_host_cbs_t cbs;
} zc_app_state_t;

typedef enum {
    ZC_ACT_NONE = 0,
    ZC_ACT_BROWSE,
    ZC_ACT_TEXT_EDIT,
    ZC_ACT_PATCH,
    ZC_ACT_RESTORE,
    ZC_ACT_LAUNCH,
    ZC_ACT_PERMS,
    ZC_ACT_OPEN_URL,
    ZC_ACT_EXIT
} zc_act_kind_t;

typedef struct {
    zc_act_kind_t kind;
    int  target_id;
    char title[64];
    char init_val[512];
    bool numeric;
    char url[256];
} zc_pending_action_t;

static zc_app_state_t s_ui;

static Clay_String cs(const char *s) {
    if (!s) return (Clay_String){ .length = 0, .chars = "" };
    return (Clay_String){ .length = (int32_t)strlen(s), .chars = s };
}

static const zc_palette_t *pal(void) {
    return (s_ui.theme == ZC_THEME_DARK) ? &s_dark : &s_light;
}

static bool is_comp_omitted(int idx) {
    if (idx < 0 || idx >= ZC_COMP_COUNT) return false;
    if (s_ui.is_lite && g_comp_metas[idx].omitted_in_lite) return true;
    if (s_ui.custom_w == 640 && s_ui.custom_h == 480 && g_comp_metas[idx].category == 3) return true;
    return false;
}

static void sanitize_omitted_components(void) {
    for (int i = 0; i < ZC_COMP_COUNT; ++i) {
        if (is_comp_omitted(i)) {
            s_ui.comp_checked[i] = false;
        }
    }
}

static Clay_Color comp_type_color(zc_comp_type_t type, bool omitted, bool dark) {
    if (omitted) {
        return dark ? (Clay_Color){120, 130, 145, 255} : (Clay_Color){140, 148, 160, 255};
    }
    switch (type) {
        case ZC_COMP_TYPE_CORE:
            return dark ? (Clay_Color){56, 152, 255, 255} : (Clay_Color){24, 110, 210, 255};
        case ZC_COMP_TYPE_DEPENDENT_CRITICAL:
            return dark ? (Clay_Color){245, 140, 30, 255} : (Clay_Color){220, 110, 10, 255};
        case ZC_COMP_TYPE_DEPENDENT_VISUAL:
            return dark ? (Clay_Color){235, 195, 35, 255} : (Clay_Color){200, 160, 10, 255};
        case ZC_COMP_TYPE_OPTIONAL:
        default:
            return dark ? (Clay_Color){46, 194, 126, 255} : (Clay_Color){30, 150, 90, 255};
    }
}

static void log_unlocked(const char *line) {
    if (!line || !*line) return;
    if (s_ui.log_count >= MAX_LOG_LINES) {
        memmove(s_ui.logs[0], s_ui.logs[1], sizeof(s_ui.logs[0]) * (MAX_LOG_LINES - 1));
        s_ui.log_count = MAX_LOG_LINES - 1;
    }
    snprintf(s_ui.logs[s_ui.log_count], MAX_LOG_LEN, "%s", line);
    s_ui.log_count++;
    if (s_ui.pref_auto_scroll) {
        s_ui.scroll_console_to_bottom = true;
    }
}

static const struct {
    int         comp_idx;
    const char *dll_name;
} k_zc_sidecar_inf_map[] = {
    {   1, "zumaextracolor.dll"  },
    {   2, "zumaextrapath.dll"   },
    {   3, "zumapriority.dll"    },
    {   4, "zumacustommap.dll"   },
    {   5, "zumacplxcredit.dll"  },
    {   6, "zumatestingkit.dll"  },
    {   7, "zumadisplay.dll"     },
    {   8, "zumareshandler.dll"  },
    {   9, "zumapathattr.dll"    },
    {  10, "zumawebploader.dll"  },
    {  11, "zumawebpplayer.dll"  },
    { 130, "zumaoverlay.dll"     },
    { 131, "zumablends.dll"      },
    { 133, "zumatransition.dll"  },
    { 135, "zumaextraoption.dll" },
    { 136, "zumacolorblind.dll"  }
};

static bool dir_exists_unlocked(const char *path) {
    if (!path || !path[0]) return false;
    struct stat st;
    return (stat(path, &st) == 0 && S_ISDIR(st.st_mode));
}

static bool resolve_ci_child(const char *parent, const char *name, char *out_path, size_t cap) {
    if (!parent || !parent[0] || !name || !name[0] || !out_path || cap == 0) return false;
    DIR *d = opendir(parent);
    if (d) {
        struct dirent *ent;
        while ((ent = readdir(d)) != NULL) {
            if (strcasecmp(ent->d_name, name) == 0) {
                snprintf(out_path, cap, "%s/%s", parent, ent->d_name);
                closedir(d);
                return true;
            }
        }
        closedir(d);
    }
    snprintf(out_path, cap, "%s/%s", parent, name);
    return false;
}

static void resolve_conf_inf_path(const char *base_dir, bool ensure_dirs, char *out_path, size_t cap) {
    if (!out_path || cap == 0) return;
    out_path[0] = '\0';
    if (!base_dir || !base_dir[0]) return;
    if (ensure_dirs) mkdir(base_dir, 0755);

    char prop_dir[600] = {0};
    resolve_ci_child(base_dir, "properties", prop_dir, sizeof(prop_dir));
    if (ensure_dirs) mkdir(prop_dir, 0755);

    resolve_ci_child(prop_dir, "zucomplexconf.inf", out_path, cap);
}

static void encode_comp_mask_str(const bool comp[ZC_COMP_COUNT], char out[ZC_COMP_COUNT + 1]) {
    for (int i = 0; i < ZC_COMP_COUNT; ++i) {
        out[i] = comp[i] ? '1' : '0';
    }
    out[ZC_COMP_COUNT] = '\0';
}

static bool decode_comp_mask_str(const char *bits, bool comp[ZC_COMP_COUNT]) {
    if (!bits) return false;
    size_t len = strlen(bits);
    if (len < 124 || len > ZC_COMP_COUNT) return false;
    for (size_t i = 0; i < len; ++i) {
        if (bits[i] != '0' && bits[i] != '1') return false;
    }
    for (size_t i = 0; i < len; ++i) {
        comp[i] = (bits[i] == '1');
    }
    return true;
}

static void sync_parent_dep_assets(bool comp[ZC_COMP_COUNT]) {
    for (int c = 0; c < ZC_COMP_COUNT; ++c) {
        int p = g_comp_metas[c].parent_idx;
        if (p >= 0 && p < ZC_COMP_COUNT) {
            comp[c] = comp[p];
        }
    }
}

static bool is_managed_inf_section(const char *sec, bool manage_patcher, bool manage_sidecars) {
    if (!sec || !sec[0]) return false;
    if (manage_sidecars && strcasecmp(sec, "Sidecars") == 0) return true;
    if (manage_patcher) {
        if (strcasecmp(sec, "Preferences") == 0 ||
            strcasecmp(sec, "Zuma") == 0 ||
            strcasecmp(sec, "PatchOnly") == 0 ||
            strcasecmp(sec, "Presets") == 0 ||
            strncasecmp(sec, "Preset_", 7) == 0) {
            return true;
        }
    }
    return false;
}

static void write_zucomplex_inf(const char *inf_path, bool write_patcher, bool write_sidecars,
                                const bool sidecars_comp[ZC_COMP_COUNT]) {
    if (!inf_path || !inf_path[0]) return;

    /* Preserve any external sections (e.g., [ExtraOptions] from in-game sidecars) */
    const int MAX_PRESERVE = 512;
    char (*kept)[1024] = calloc((size_t)MAX_PRESERVE, 1024);
    int kept_cnt = 0;
    if (kept) {
        FILE *rf = fopen(inf_path, "rb");
        if (rf) {
            char raw[1024];
            bool skip_sec = false;
            while (fgets(raw, sizeof(raw), rf)) {
                size_t l = strlen(raw);
                while (l > 0 && (raw[l - 1] == '\n' || raw[l - 1] == '\r')) raw[--l] = '\0';
                char *tr = raw;
                while (*tr == ' ' || *tr == '\t') tr++;
                if (tr[0] == '[') {
                    char *rb = strchr(tr, ']');
                    if (rb) {
                        char sec[64] = {0};
                        size_t sl = (size_t)(rb - (tr + 1));
                        if (sl >= sizeof(sec)) sl = sizeof(sec) - 1;
                        memcpy(sec, tr + 1, sl);
                        sec[sl] = '\0';
                        skip_sec = is_managed_inf_section(sec, write_patcher, write_sidecars);
                    }
                }
                if (!skip_sec && kept_cnt < MAX_PRESERVE) {
                    snprintf(kept[kept_cnt++], 1024, "%s", raw);
                }
            }
            fclose(rf);
        }
    }

    FILE *wf = fopen(inf_path, "wb");
    if (!wf) {
        free(kept);
        return;
    }

    while (kept_cnt > 0 && kept[kept_cnt - 1][0] == '\0') kept_cnt--;
    for (int i = 0; i < kept_cnt; ++i) {
        fprintf(wf, "%s\n", kept[i]);
    }
    if (kept_cnt > 0) fprintf(wf, "\n");
    free(kept);

    if (write_patcher) {
        char comp_mask[ZC_COMP_COUNT + 1];
        encode_comp_mask_str(s_ui.comp_checked, comp_mask);

        const bool *po_comp = s_ui.full_game_mode && s_ui.has_snap ? s_ui.snap_comp_checked : s_ui.comp_checked;
        int po_w = s_ui.full_game_mode && s_ui.has_snap ? s_ui.snap_w : s_ui.custom_w;
        int po_h = s_ui.full_game_mode && s_ui.has_snap ? s_ui.snap_h : s_ui.custom_h;
        int po_rp = (int)(s_ui.full_game_mode && s_ui.has_snap ? s_ui.snap_res_preset : s_ui.res_preset);
        bool po_sph = s_ui.full_game_mode && s_ui.has_snap ? s_ui.snap_official_spheres : s_ui.official_spheres;
        char po_mask[ZC_COMP_COUNT + 1];
        encode_comp_mask_str(po_comp, po_mask);

        fprintf(wf, "[Preferences]\n");
        fprintf(wf, "Theme=%s\n", (s_ui.theme == ZC_THEME_LIGHT) ? "light" : "dark");
        fprintf(wf, "RememberConfig=%d\n", s_ui.pref_remember_config ? 1 : 0);
        fprintf(wf, "AutoScrollConsole=%d\n", s_ui.pref_auto_scroll ? 1 : 0);
        fprintf(wf, "AutoApplyPreset=%d\n", s_ui.pref_auto_apply_preset ? 1 : 0);
        fprintf(wf, "AutoUpdateMode=%d\n\n", s_ui.auto_update_mode);

        fprintf(wf, "[Zuma]\n");
        fprintf(wf, "RootDir=%s\n", s_ui.dir_path);
        fprintf(wf, "AppName=%s\n", s_ui.app_name[0] ? s_ui.app_name : "Zuma Deluxe");
        fprintf(wf, "FullGameMode=%d\n", s_ui.full_game_mode ? 1 : 0);
        fprintf(wf, "Width=%d\n", s_ui.custom_w);
        fprintf(wf, "Height=%d\n", s_ui.custom_h);
        fprintf(wf, "ResPreset=%d\n", (int)s_ui.res_preset);
        fprintf(wf, "OfficialSpheres=%d\n", s_ui.official_spheres ? 1 : 0);
        fprintf(wf, "CompMask=%s\n\n", comp_mask);

        fprintf(wf, "[PatchOnly]\n");
        fprintf(wf, "Width=%d\n", po_w);
        fprintf(wf, "Height=%d\n", po_h);
        fprintf(wf, "ResPreset=%d\n", po_rp);
        fprintf(wf, "OfficialSpheres=%d\n", po_sph ? 1 : 0);
        fprintf(wf, "CompMask=%s\n\n", po_mask);

        fprintf(wf, "[Presets]\n");
        fprintf(wf, "Count=%d\n\n", s_ui.preset_count);
        for (int p = 0; p < s_ui.preset_count; ++p) {
            char pm[ZC_COMP_COUNT + 1];
            encode_comp_mask_str(s_ui.presets[p].comp_checked, pm);
            fprintf(wf, "[Preset_%d]\n", p);
            fprintf(wf, "Name=%s\n", s_ui.presets[p].name);
            fprintf(wf, "Width=%d\n", s_ui.presets[p].width);
            fprintf(wf, "Height=%d\n", s_ui.presets[p].height);
            fprintf(wf, "ResPreset=%d\n", s_ui.presets[p].res_preset);
            fprintf(wf, "OfficialSpheres=%d\n", s_ui.presets[p].official_spheres ? 1 : 0);
            fprintf(wf, "CompMask=%s\n\n", pm);
        }
    }

    if (write_sidecars && sidecars_comp) {
        fprintf(wf, "[Sidecars]\n");
        for (size_t i = 0; i < sizeof(k_zc_sidecar_inf_map) / sizeof(k_zc_sidecar_inf_map[0]); ++i) {
            int idx = k_zc_sidecar_inf_map[i].comp_idx;
            if (idx >= 0 && idx < ZC_COMP_COUNT) {
                fprintf(wf, "%s=%d\n", k_zc_sidecar_inf_map[i].dll_name, sidecars_comp[idx] ? 1 : 0);
            }
        }
    }
    fclose(wf);
}

static bool pull_sidecars_from_inf(const char *inf_path, bool comp[ZC_COMP_COUNT]) {
    if (!inf_path || !inf_path[0] || !comp) return false;
    FILE *f = fopen(inf_path, "rb");
    if (!f) return false;
    char line[512];
    bool in_sidecars = false;
    bool changed = false;
    while (fgets(line, sizeof(line), f)) {
        size_t l = strlen(line);
        while (l > 0 && (line[l - 1] == '\n' || line[l - 1] == '\r')) line[--l] = '\0';
        char *tr = line;
        while (*tr == ' ' || *tr == '\t') tr++;
        if (!tr[0] || tr[0] == ';' || tr[0] == '#') continue;
        if (tr[0] == '[') {
            char *rb = strchr(tr, ']');
            if (rb) {
                char sec[64] = {0};
                size_t sl = (size_t)(rb - (tr + 1));
                if (sl >= sizeof(sec)) sl = sizeof(sec) - 1;
                memcpy(sec, tr + 1, sl);
                in_sidecars = (strcasecmp(sec, "Sidecars") == 0);
            }
            continue;
        }
        if (!in_sidecars) continue;
        char *eq = strchr(tr, '=');
        if (!eq) continue;
        *eq = '\0';
        char *k = tr;
        char *ke = eq;
        while (ke > k && (ke[-1] == ' ' || ke[-1] == '\t')) *(--ke) = '\0';
        char *v = eq + 1;
        while (*v == ' ' || *v == '\t') v++;
        int val = atoi(v);
        if (val != 0 && val != 1) continue;

        for (size_t i = 0; i < sizeof(k_zc_sidecar_inf_map) / sizeof(k_zc_sidecar_inf_map[0]); ++i) {
            if (strcasecmp(k, k_zc_sidecar_inf_map[i].dll_name) == 0 ||
                (k_zc_sidecar_inf_map[i].comp_idx == 136 && strcasecmp(k, "zumablindcolor.dll") == 0)) {
                int idx = k_zc_sidecar_inf_map[i].comp_idx;
                if (!is_comp_omitted(idx)) {
                    comp[idx] = (val != 0);
                    changed = true;
                }
                break;
            }
        }
    }
    fclose(f);
    if (changed) {
        sync_parent_dep_assets(comp);
    }
    return changed;
}

static void pull_sidecars_from_dir_unlocked(const char *zuma_dir) {
    if (!zuma_dir || !zuma_dir[0]) return;
    char target_inf[640] = {0};
    resolve_conf_inf_path(zuma_dir, false, target_inf, sizeof(target_inf));
    if (pull_sidecars_from_inf(target_inf, s_ui.comp_checked)) {
        if (!s_ui.full_game_mode) {
            memcpy(s_ui.snap_comp_checked, s_ui.comp_checked, sizeof(s_ui.comp_checked));
        }
    }
}

static void push_sidecars_to_dir_unlocked(const char *zuma_dir, const bool comp[ZC_COMP_COUNT]) {
    if (!zuma_dir || !zuma_dir[0] || !comp || !dir_exists_unlocked(zuma_dir)) return;
    char target_inf[640] = {0};
    resolve_conf_inf_path(zuma_dir, true, target_inf, sizeof(target_inf));
    write_zucomplex_inf(target_inf, false, true, comp);
}

static void save_config_unlocked(void) {
    if (!s_ui.config_dir[0] || !s_ui.pref_remember_config) return;
    char inf_path[640] = {0};
    resolve_conf_inf_path(s_ui.config_dir, true, inf_path, sizeof(inf_path));
    write_zucomplex_inf(inf_path, true, true, s_ui.comp_checked);
    if (s_ui.dir_status.valid && s_ui.dir_path[0] && strcmp(s_ui.dir_path, s_ui.config_dir) != 0) {
        push_sidecars_to_dir_unlocked(s_ui.dir_path, s_ui.comp_checked);
    }
}

static void load_legacy_cfg_unlocked(const char *cfg_path) {
    FILE *f = fopen(cfg_path, "rb");
    if (!f) return;
    char line[640];
    while (fgets(line, sizeof(line), f)) {
        size_t l = strlen(line);
        while (l > 0 && (line[l - 1] == '\n' || line[l - 1] == '\r')) line[--l] = '\0';
        if (strncmp(line, "dir=", 4) == 0 && line[4]) {
            if (dir_exists_unlocked(line + 4)) {
                snprintf(s_ui.dir_path, sizeof(s_ui.dir_path), "%s", line + 4);
            }
        } else if (strncmp(line, "app_name=", 9) == 0 && line[9]) {
            snprintf(s_ui.app_name, sizeof(s_ui.app_name), "%s", line + 9);
        } else if (strncmp(line, "theme=", 6) == 0) {
            s_ui.theme = atoi(line + 6) ? ZC_THEME_LIGHT : ZC_THEME_DARK;
        } else if (strncmp(line, "full_game=", 10) == 0) {
            s_ui.full_game_mode = (atoi(line + 10) != 0);
        } else if (strncmp(line, "res_preset=", 11) == 0) {
            int rp = atoi(line + 11);
            if (rp >= 0 && rp <= 2) s_ui.res_preset = (zc_res_preset_t)rp;
        } else if (strncmp(line, "custom_w=", 9) == 0) {
            int w = atoi(line + 9);
            if (w >= 480) s_ui.custom_w = w;
        } else if (strncmp(line, "custom_h=", 9) == 0) {
            int h = atoi(line + 9);
            if (h >= 320) s_ui.custom_h = h;
        } else if (strncmp(line, "official_spheres=", 17) == 0) {
            s_ui.official_spheres = (atoi(line + 17) != 0);
        } else if (strncmp(line, "remember=", 9) == 0) {
            s_ui.pref_remember_config = (atoi(line + 9) != 0);
        } else if (strncmp(line, "auto_scroll=", 12) == 0) {
            s_ui.pref_auto_scroll = (atoi(line + 12) != 0);
        } else if (strncmp(line, "auto_preset=", 12) == 0) {
            s_ui.pref_auto_apply_preset = (atoi(line + 12) != 0);
        } else if (strncmp(line, "auto_update=", 12) == 0) {
            int am = atoi(line + 12);
            if (am >= 0 && am <= 2) s_ui.auto_update_mode = am;
        } else if (strncmp(line, "comp=", 5) == 0) {
            decode_comp_mask_str(line + 5, s_ui.comp_checked);
        } else if (strncmp(line, "preset_count=", 13) == 0) {
            int pc = atoi(line + 13);
            if (pc >= 0 && pc <= MAX_PRESETS) s_ui.preset_count = pc;
        } else if (strncmp(line, "preset_", 7) == 0) {
            int idx = atoi(line + 7);
            char *eq = strchr(line, '=');
            if (idx >= 0 && idx < MAX_PRESETS && eq) {
                char *p = eq + 1;
                char *f1 = strchr(p, '|');
                char *f2 = f1 ? strchr(f1 + 1, '|') : NULL;
                char *f3 = f2 ? strchr(f2 + 1, '|') : NULL;
                char *f4 = f3 ? strchr(f3 + 1, '|') : NULL;
                char *f5 = f4 ? strchr(f4 + 1, '|') : NULL;
                if (f1 && f2 && f3 && f4 && f5) {
                    *f1 = *f2 = *f3 = *f4 = *f5 = '\0';
                    snprintf(s_ui.presets[idx].name, sizeof(s_ui.presets[idx].name), "%s", p);
                    s_ui.presets[idx].width = atoi(f1 + 1);
                    s_ui.presets[idx].height = atoi(f2 + 1);
                    s_ui.presets[idx].res_preset = atoi(f3 + 1);
                    s_ui.presets[idx].official_spheres = (atoi(f4 + 1) != 0);
                    decode_comp_mask_str(f5 + 1, s_ui.presets[idx].comp_checked);
                }
            }
        }
    }
    fclose(f);
}

static void load_config_unlocked(void) {
    if (!s_ui.config_dir[0]) return;
    char inf_path[640] = {0};
    resolve_conf_inf_path(s_ui.config_dir, false, inf_path, sizeof(inf_path));
    FILE *f = fopen(inf_path, "rb");
    if (!f) {
        char legacy_path[640] = {0};
        snprintf(legacy_path, sizeof(legacy_path), "%s/zucompleluxe_%s.cfg",
                 s_ui.config_dir, s_ui.is_lite ? "lite" : "full");
        FILE *lf = fopen(legacy_path, "rb");
        if (lf) {
            fclose(lf);
            load_legacy_cfg_unlocked(legacy_path);
            save_config_unlocked();
        }
        return;
    }

    char line[768];
    char cur_sec[64] = {0};
    while (fgets(line, sizeof(line), f)) {
        size_t l = strlen(line);
        while (l > 0 && (line[l - 1] == '\n' || line[l - 1] == '\r')) line[--l] = '\0';
        char *tr = line;
        while (*tr == ' ' || *tr == '\t') tr++;
        if (!tr[0] || tr[0] == ';' || tr[0] == '#') continue;
        if (tr[0] == '[') {
            char *rb = strchr(tr, ']');
            if (rb) {
                size_t sl = (size_t)(rb - (tr + 1));
                if (sl >= sizeof(cur_sec)) sl = sizeof(cur_sec) - 1;
                memcpy(cur_sec, tr + 1, sl);
                cur_sec[sl] = '\0';
            }
            continue;
        }
        char *eq = strchr(tr, '=');
        if (!eq) continue;
        *eq = '\0';
        char *k = tr;
        char *ke = eq;
        while (ke > k && (ke[-1] == ' ' || ke[-1] == '\t')) *(--ke) = '\0';
        char *v = eq + 1;
        while (*v == ' ' || *v == '\t') v++;

        if (strcasecmp(cur_sec, "Preferences") == 0) {
            if (strcasecmp(k, "Theme") == 0) s_ui.theme = (strcasecmp(v, "light") == 0) ? ZC_THEME_LIGHT : ZC_THEME_DARK;
            else if (strcasecmp(k, "RememberConfig") == 0) s_ui.pref_remember_config = (atoi(v) != 0);
            else if (strcasecmp(k, "AutoScrollConsole") == 0) s_ui.pref_auto_scroll = (atoi(v) != 0);
            else if (strcasecmp(k, "AutoApplyPreset") == 0) s_ui.pref_auto_apply_preset = (atoi(v) != 0);
            else if (strcasecmp(k, "AutoUpdateMode") == 0) {
                int am = atoi(v);
                if (am >= 0 && am <= 2) s_ui.auto_update_mode = am;
            }
        } else if (strcasecmp(cur_sec, "Zuma") == 0) {
            if (strcasecmp(k, "RootDir") == 0 && v[0]) {
                if (dir_exists_unlocked(v)) snprintf(s_ui.dir_path, sizeof(s_ui.dir_path), "%s", v);
            } else if (strcasecmp(k, "AppName") == 0 && v[0]) {
                snprintf(s_ui.app_name, sizeof(s_ui.app_name), "%s", v);
            } else if (strcasecmp(k, "FullGameMode") == 0) {
                s_ui.full_game_mode = (atoi(v) != 0);
            } else if (strcasecmp(k, "Width") == 0) {
                int w = atoi(v);
                if (w >= 480) s_ui.custom_w = w;
            } else if (strcasecmp(k, "Height") == 0) {
                int h = atoi(v);
                if (h >= 320) s_ui.custom_h = h;
            } else if (strcasecmp(k, "ResPreset") == 0) {
                int rp = atoi(v);
                if (rp >= 0 && rp <= 2) s_ui.res_preset = (zc_res_preset_t)rp;
            } else if (strcasecmp(k, "OfficialSpheres") == 0) {
                s_ui.official_spheres = (atoi(v) != 0);
            } else if (strcasecmp(k, "CompMask") == 0) {
                decode_comp_mask_str(v, s_ui.comp_checked);
            }
        } else if (strcasecmp(cur_sec, "PatchOnly") == 0) {
            s_ui.has_snap = true;
            if (strcasecmp(k, "Width") == 0) { int w = atoi(v); if (w >= 480) s_ui.snap_w = w; }
            else if (strcasecmp(k, "Height") == 0) { int h = atoi(v); if (h >= 320) s_ui.snap_h = h; }
            else if (strcasecmp(k, "ResPreset") == 0) {
                int rp = atoi(v);
                if (rp >= 0 && rp <= 2) s_ui.snap_res_preset = (zc_res_preset_t)rp;
            } else if (strcasecmp(k, "OfficialSpheres") == 0) {
                s_ui.snap_official_spheres = (atoi(v) != 0);
            } else if (strcasecmp(k, "CompMask") == 0) {
                decode_comp_mask_str(v, s_ui.snap_comp_checked);
            }
        } else if (strcasecmp(cur_sec, "Presets") == 0) {
            if (strcasecmp(k, "Count") == 0) {
                int pc = atoi(v);
                if (pc >= 0 && pc <= MAX_PRESETS) s_ui.preset_count = pc;
            }
        } else if (strncasecmp(cur_sec, "Preset_", 7) == 0) {
            int idx = atoi(cur_sec + 7);
            if (idx >= 0 && idx < MAX_PRESETS) {
                if (strcasecmp(k, "Name") == 0) snprintf(s_ui.presets[idx].name, sizeof(s_ui.presets[idx].name), "%s", v);
                else if (strcasecmp(k, "Width") == 0) s_ui.presets[idx].width = atoi(v);
                else if (strcasecmp(k, "Height") == 0) s_ui.presets[idx].height = atoi(v);
                else if (strcasecmp(k, "ResPreset") == 0) s_ui.presets[idx].res_preset = atoi(v);
                else if (strcasecmp(k, "OfficialSpheres") == 0) s_ui.presets[idx].official_spheres = (atoi(v) != 0);
                else if (strcasecmp(k, "CompMask") == 0) decode_comp_mask_str(v, s_ui.presets[idx].comp_checked);
            }
        }
    }
    fclose(f);
    pull_sidecars_from_inf(inf_path, s_ui.comp_checked);
}

static void refresh_folder_unlocked(void) {
    zc_android_inspect_zuma_dir(s_ui.dir_path, &s_ui.dir_status);
    if (!s_ui.dir_status.valid) {
        s_ui.status_led = 3;
        snprintf(s_ui.status_text, sizeof(s_ui.status_text),
                 "Invalid target - Please select a valid Zuma Deluxe folder");
    } else if (s_ui.dir_status.is_patched) {
        s_ui.status_led = 1;
        snprintf(s_ui.status_text, sizeof(s_ui.status_text),
                 "Ready - ZuCompleluxe patch is active");
    } else {
        s_ui.status_led = 2;
        snprintf(s_ui.status_text, sizeof(s_ui.status_text),
                 "Ready - Clean Zuma Deluxe installation detected");
    }
}

static void snapshot_patch_only_unlocked(void) {
    s_ui.has_snap = true;
    s_ui.snap_w = s_ui.custom_w;
    s_ui.snap_h = s_ui.custom_h;
    s_ui.snap_res_preset = s_ui.res_preset;
    s_ui.snap_official_spheres = s_ui.official_spheres;
    memcpy(s_ui.snap_comp_checked, s_ui.comp_checked, sizeof(s_ui.comp_checked));
}

static void restore_patch_only_unlocked(void) {
    if (!s_ui.has_snap) return;
    s_ui.custom_w = s_ui.snap_w;
    s_ui.custom_h = s_ui.snap_h;
    s_ui.res_preset = s_ui.snap_res_preset;
    s_ui.official_spheres = s_ui.snap_official_spheres;
    memcpy(s_ui.comp_checked, s_ui.snap_comp_checked, sizeof(s_ui.comp_checked));
}

static void switch_mode_unlocked(bool to_full_game) {
    if (to_full_game == s_ui.full_game_mode) return;
    s_ui.open_dropdown = ZC_DROPDOWN_NONE;
    if (to_full_game) {
        snapshot_patch_only_unlocked();
        s_ui.full_game_mode = true;
        s_ui.res_preset = ZC_RES_1200x675;
        s_ui.custom_w = 1200;
        s_ui.custom_h = 675;
        s_ui.official_spheres = true;
        for (int i = 0; i < ZC_COMP_COUNT; ++i) s_ui.comp_checked[i] = true;
        sanitize_omitted_components();
        save_config_unlocked();
        log_unlocked("[MODE] Switched to Full-Game Mode (Standard complete package).");
    } else {
        s_ui.full_game_mode = false;
        restore_patch_only_unlocked();
        sanitize_omitted_components();
        save_config_unlocked();
        log_unlocked("[MODE] Switched to Patch-Only Mode (Fully customizable components).");
    }
}

void zc_patcher_app_init(bool is_lite, const char *config_dir, const char *default_dir,
                         const zc_patcher_host_cbs_t *cbs) {
    pthread_mutex_lock(&s_lock);
    memset(&s_ui, 0, sizeof(s_ui));
    s_ui.is_lite = is_lite;
    s_ui.theme = ZC_THEME_DARK;
    s_ui.full_game_mode = false;
    s_ui.res_preset = ZC_RES_640x480;
    s_ui.custom_w = 640;
    s_ui.custom_h = 480;
    s_ui.official_spheres = true;
    s_ui.selected_comp_idx = -1;
    s_ui.selected_preset = -1;
    s_ui.pref_remember_config = true;
    s_ui.pref_auto_scroll = true;
    s_ui.auto_update_mode = 1;
    for (int i = 0; i < ZC_COMP_COUNT; ++i) {
        s_ui.comp_checked[i] = true;
    }
    snapshot_patch_only_unlocked();
    if (config_dir) snprintf(s_ui.config_dir, sizeof(s_ui.config_dir), "%s", config_dir);
    if (default_dir) snprintf(s_ui.dir_path, sizeof(s_ui.dir_path), "%s", default_dir);
    snprintf(s_ui.app_name, sizeof(s_ui.app_name), "Zuma Deluxe");
    if (cbs) s_ui.cbs = *cbs;

    load_config_unlocked();
    refresh_folder_unlocked();
    if (s_ui.dir_status.valid) {
        pull_sidecars_from_dir_unlocked(s_ui.dir_path);
    }
    if (s_ui.full_game_mode) {
        s_ui.res_preset = ZC_RES_1200x675;
        s_ui.custom_w = 1200;
        s_ui.custom_h = 675;
        s_ui.official_spheres = true;
        for (int i = 0; i < ZC_COMP_COUNT; ++i) s_ui.comp_checked[i] = true;
    } else if (!s_ui.has_snap) {
        snapshot_patch_only_unlocked();
    }
    sanitize_omitted_components();

    log_unlocked(is_lite
                 ? "ZuCompleluxe Lite v0.8 initialized."
                 : "ZuCompleluxe v0.8 initialized.");
    if (s_ui.dir_status.valid) {
        char msg[300];
        snprintf(msg, sizeof(msg), "[SCAN] Valid Zuma folder: %s (%s, %s).",
                 s_ui.dir_status.exe_name,
                 s_ui.dir_status.is_patched ? "Patched" : "Vanilla",
                 s_ui.dir_status.has_backup ? "Backup verified" : "No backup yet");
        log_unlocked(msg);
    } else {
        log_unlocked("[WARN] Grant All Files Access and select a valid Zuma Deluxe folder.");
    }
    s_ui.initialized = true;
    pthread_mutex_unlock(&s_lock);
}

void zc_patcher_app_set_permissions(bool has_all_files, bool has_install_unknown) {
    pthread_mutex_lock(&s_lock);
    bool gained = (!s_ui.has_all_files_perm && has_all_files);
    s_ui.has_all_files_perm = has_all_files;
    s_ui.has_install_perm = has_install_unknown;
    if (gained) {
        refresh_folder_unlocked();
        if (s_ui.dir_status.valid) {
            pull_sidecars_from_dir_unlocked(s_ui.dir_path);
            sanitize_omitted_components();
        }
    }
    pthread_mutex_unlock(&s_lock);
}

void zc_patcher_app_set_folder(const char *dir_path) {
    if (!dir_path || !*dir_path) return;
    pthread_mutex_lock(&s_lock);
    snprintf(s_ui.dir_path, sizeof(s_ui.dir_path), "%s", dir_path);
    refresh_folder_unlocked();
    if (s_ui.dir_status.valid) {
        pull_sidecars_from_dir_unlocked(s_ui.dir_path);
        sanitize_omitted_components();
    }
    save_config_unlocked();
    char msg[320];
    snprintf(msg, sizeof(msg), "[SCAN] Selected folder: %s (%s)",
             s_ui.dir_path, s_ui.dir_status.valid ? "Valid Zuma Deluxe" : "Invalid folder");
    log_unlocked(msg);
    pthread_mutex_unlock(&s_lock);
}

void zc_patcher_app_sync_target_conf(void) {
    pthread_mutex_lock(&s_lock);
    push_sidecars_to_dir_unlocked(s_ui.dir_path, s_ui.comp_checked);
    pthread_mutex_unlock(&s_lock);
}

void zc_patcher_app_apply_text_edit(int target_id, const char *text) {
    if (!text) return;
    pthread_mutex_lock(&s_lock);
    if (target_id == ZC_TEXT_TARGET_DIR) {
        snprintf(s_ui.dir_path, sizeof(s_ui.dir_path), "%s", text);
        refresh_folder_unlocked();
        if (s_ui.dir_status.valid) {
            pull_sidecars_from_dir_unlocked(s_ui.dir_path);
            sanitize_omitted_components();
        }
        save_config_unlocked();
    } else if (target_id == ZC_TEXT_TARGET_RES_W && !s_ui.full_game_mode) {
        int w = atoi(text);
        if (w < 480) w = 480;
        if (w > 7680) w = 7680;
        s_ui.custom_w = w;
        if (s_ui.custom_w == 640 && s_ui.custom_h == 480) s_ui.res_preset = ZC_RES_640x480;
        else if (s_ui.custom_w == 1200 && s_ui.custom_h == 675) s_ui.res_preset = ZC_RES_1200x675;
        else s_ui.res_preset = ZC_RES_CUSTOM;
        sanitize_omitted_components();
        save_config_unlocked();
    } else if (target_id == ZC_TEXT_TARGET_RES_H && !s_ui.full_game_mode) {
        int h = atoi(text);
        if (h < 320) h = 320;
        if (h > 4320) h = 4320;
        s_ui.custom_h = h;
        if (s_ui.custom_w == 640 && s_ui.custom_h == 480) s_ui.res_preset = ZC_RES_640x480;
        else if (s_ui.custom_w == 1200 && s_ui.custom_h == 675) s_ui.res_preset = ZC_RES_1200x675;
        else s_ui.res_preset = ZC_RES_CUSTOM;
        sanitize_omitted_components();
        save_config_unlocked();
    } else if (target_id == ZC_TEXT_TARGET_PRESET_NAME && *text) {
        if (s_ui.preset_count < MAX_PRESETS) {
            zc_preset_t *pr = &s_ui.presets[s_ui.preset_count++];
            snprintf(pr->name, sizeof(pr->name), "%s", text);
            pr->width = s_ui.custom_w;
            pr->height = s_ui.custom_h;
            pr->res_preset = (int)s_ui.res_preset;
            pr->official_spheres = s_ui.official_spheres;
            memcpy(pr->comp_checked, s_ui.comp_checked, sizeof(pr->comp_checked));
            save_config_unlocked();
            char msg[128];
            snprintf(msg, sizeof(msg), "[PRESET] Saved preset \"%s\" (%dx%d).", pr->name, pr->width, pr->height);
            log_unlocked(msg);
        }
    } else if (target_id == ZC_TEXT_TARGET_APP_NAME) {
        char buf[64];
        snprintf(buf, sizeof(buf), "%s", text);
        size_t start = 0;
        while (buf[start] == ' ' || buf[start] == '\t') start++;
        size_t len = strlen(buf + start);
        while (len > 0 && (buf[start + len - 1] == ' ' || buf[start + len - 1] == '\t')) len--;
        if (len == 0) {
            snprintf(s_ui.app_name, sizeof(s_ui.app_name), "Zuma Deluxe");
        } else {
            if (len > 48) len = 48;
            memcpy(s_ui.app_name, buf + start, len);
            s_ui.app_name[len] = '\0';
        }
        save_config_unlocked();
        char msg[128];
        snprintf(msg, sizeof(msg), "[APK] Runner APK name set to \"%s\".", s_ui.app_name);
        log_unlocked(msg);
    }
    pthread_mutex_unlock(&s_lock);
}

void zc_patcher_app_get_app_name(char *out_name, size_t out_sz) {
    if (!out_name || out_sz == 0) return;
    pthread_mutex_lock(&s_lock);
    snprintf(out_name, out_sz, "%s", s_ui.app_name[0] ? s_ui.app_name : "Zuma Deluxe");
    pthread_mutex_unlock(&s_lock);
}

void zc_patcher_app_set_busy(bool busy, const char *status_text) {
    pthread_mutex_lock(&s_lock);
    s_ui.busy = busy;
    if (status_text && *status_text) {
        snprintf(s_ui.status_text, sizeof(s_ui.status_text), "%s", status_text);
        s_ui.status_led = busy ? 2 : s_ui.status_led;
    }
    if (!busy) {
        zc_android_inspect_zuma_dir(s_ui.dir_path, &s_ui.dir_status);
    }
    pthread_mutex_unlock(&s_lock);
}

void zc_patcher_app_set_status(int led_kind, const char *status_text) {
    pthread_mutex_lock(&s_lock);
    s_ui.status_led = led_kind;
    if (status_text && *status_text) {
        snprintf(s_ui.status_text, sizeof(s_ui.status_text), "%s", status_text);
    }
    zc_android_inspect_zuma_dir(s_ui.dir_path, &s_ui.dir_status);
    pthread_mutex_unlock(&s_lock);
}

void zc_patcher_app_log(const char *line) {
    pthread_mutex_lock(&s_lock);
    log_unlocked(line);
    pthread_mutex_unlock(&s_lock);
}

void zc_patcher_app_clear_log(void) {
    pthread_mutex_lock(&s_lock);
    s_ui.log_count = 0;
    s_ui.console_scroll_y = 0.0f;
    pthread_mutex_unlock(&s_lock);
}

bool zc_patcher_app_is_full_game_mode(void) {
    pthread_mutex_lock(&s_lock);
    bool fg = s_ui.full_game_mode;
    pthread_mutex_unlock(&s_lock);
    return fg;
}

void zc_patcher_app_get_patch_params(
    char *out_dir, size_t dir_sz,
    bool *out_is_lite,
    bool *out_full_game_mode,
    bool *out_official_spheres,
    int  *out_w,
    int  *out_h,
    bool out_comp_checked[ZC_COMP_COUNT]
) {
    pthread_mutex_lock(&s_lock);
    if (out_dir && dir_sz > 0) snprintf(out_dir, dir_sz, "%s", s_ui.dir_path);
    if (out_is_lite) *out_is_lite = s_ui.is_lite;
    if (out_full_game_mode) *out_full_game_mode = s_ui.full_game_mode;
    if (out_official_spheres) *out_official_spheres = s_ui.official_spheres;
    if (out_w) *out_w = s_ui.custom_w;
    if (out_h) *out_h = s_ui.custom_h;
    if (out_comp_checked) memcpy(out_comp_checked, s_ui.comp_checked, sizeof(s_ui.comp_checked));
    pthread_mutex_unlock(&s_lock);
}

static bool pt_in_elem(Clay_ElementId id, float x, float y) {
    Clay_ElementData ed = Clay_GetElementData(id);
    if (!ed.found) return false;
    Clay_BoundingBox b = ed.boundingBox;
    return (x >= b.x && x <= b.x + b.width && y >= b.y && y <= b.y + b.height);
}

static bool pt_in_box(Clay_BoundingBox b, float x, float y) {
    return (b.width > 0.0f && b.height > 0.0f &&
            x >= b.x && x <= b.x + b.width && y >= b.y && y <= b.y + b.height);
}

static void clamp_scrolls_unlocked(void) {
    float max_c = s_ui.comp_content_h - s_ui.comp_view_h;
    if (max_c < 0.0f) max_c = 0.0f;
    if (s_ui.comp_scroll_y < 0.0f) s_ui.comp_scroll_y = 0.0f;
    if (s_ui.comp_scroll_y > max_c) s_ui.comp_scroll_y = max_c;

    float max_l = s_ui.console_content_h - s_ui.console_view_h;
    if (max_l < 0.0f) max_l = 0.0f;
    if (s_ui.scroll_console_to_bottom) {
        s_ui.console_scroll_y = max_l;
        s_ui.scroll_console_to_bottom = false;
    }
    if (s_ui.console_scroll_y < 0.0f) s_ui.console_scroll_y = 0.0f;
    if (s_ui.console_scroll_y > max_l) s_ui.console_scroll_y = max_l;

    float max_r = s_ui.root_content_h - s_ui.root_view_h;
    if (max_r < 0.0f) max_r = 0.0f;
    if (s_ui.root_scroll_y < 0.0f) s_ui.root_scroll_y = 0.0f;
    if (s_ui.root_scroll_y > max_r) s_ui.root_scroll_y = max_r;
}

void zc_patcher_app_on_touch(int action, float px_x, float px_y) {
    float sc = zc_clay_gles_ui_scale();
    if (sc <= 0.1f) sc = 1.0f;
    float lx = px_x / sc;
    float ly = px_y / sc;

    pthread_mutex_lock(&s_lock);
    if (action == 0) {
        s_ui.pointer_down = true;
        s_ui.dragging = false;
        s_ui.down_lx = lx;
        s_ui.down_ly = ly;
        s_ui.last_lx = lx;
        s_ui.last_ly = ly;
        s_ui.drag_target = 1;
        if (s_ui.open_modal == ZC_MODAL_NONE &&
            s_ui.open_menu == ZC_OPEN_MENU_NONE &&
            s_ui.open_dropdown == ZC_DROPDOWN_NONE) {
            if (pt_in_elem(CLAY_ID("ZCCompFrame"), lx, ly)) {
                s_ui.drag_target = 2;
            } else if (pt_in_elem(CLAY_ID("ZCConsoleFrame"), lx, ly)) {
                s_ui.drag_target = 3;
            }
        }
        Clay_SetPointerState((Clay_Vector2){ lx, ly }, true);
    } else if (action == 2) {
        float dx_tot = lx - s_ui.down_lx;
        float dy_tot = ly - s_ui.down_ly;
        if (fabsf(dx_tot) > 7.0f || fabsf(dy_tot) > 7.0f) {
            s_ui.dragging = true;
        }
        if (s_ui.dragging && s_ui.pointer_down) {
            float dy = ly - s_ui.last_ly;
            if (s_ui.drag_target == 2) {
                s_ui.comp_scroll_y -= dy;
            } else if (s_ui.drag_target == 3) {
                s_ui.console_scroll_y -= dy;
            } else if (s_ui.drag_target == 1) {
                s_ui.root_scroll_y -= dy;
            }
            clamp_scrolls_unlocked();
        }
        s_ui.last_lx = lx;
        s_ui.last_ly = ly;
        Clay_SetPointerState((Clay_Vector2){ lx, ly }, true);
    } else if (action == 1 || action == 3) {
        if (action == 1 && !s_ui.dragging) {
            s_ui.has_pending_click = true;
            s_ui.click_lx = lx;
            s_ui.click_ly = ly;
        }
        s_ui.pointer_down = false;
        s_ui.dragging = false;
        s_ui.drag_target = 0;
        Clay_SetPointerState((Clay_Vector2){ lx, ly }, false);
    }
    pthread_mutex_unlock(&s_lock);
}

void zc_patcher_app_on_scroll(float px_x, float px_y, float dx, float dy) {
    (void)dx;
    float sc = zc_clay_gles_ui_scale();
    if (sc <= 0.1f) sc = 1.0f;
    float lx = px_x / sc;
    float ly = px_y / sc;
    pthread_mutex_lock(&s_lock);
    if (pt_in_elem(CLAY_ID("ZCCompFrame"), lx, ly)) {
        s_ui.comp_scroll_y -= dy * 28.0f;
    } else if (pt_in_elem(CLAY_ID("ZCConsoleFrame"), lx, ly)) {
        s_ui.console_scroll_y -= dy * 28.0f;
    } else {
        s_ui.root_scroll_y -= dy * 28.0f;
    }
    clamp_scrolls_unlocked();
    pthread_mutex_unlock(&s_lock);
}

bool zc_patcher_app_on_back_pressed(void) {
    bool consumed = false;
    pthread_mutex_lock(&s_lock);
    if (s_ui.open_modal != ZC_MODAL_NONE) {
        s_ui.open_modal = ZC_MODAL_NONE;
        consumed = true;
    } else if (s_ui.open_menu != ZC_OPEN_MENU_NONE) {
        s_ui.open_menu = ZC_OPEN_MENU_NONE;
        consumed = true;
    } else if (s_ui.open_dropdown != ZC_DROPDOWN_NONE) {
        s_ui.open_dropdown = ZC_DROPDOWN_NONE;
        consumed = true;
    }
    pthread_mutex_unlock(&s_lock);
    return consumed;
}

static void set_act_simple(zc_pending_action_t *out, zc_act_kind_t k) {
    if (out) out->kind = k;
}

static void set_act_text_edit(zc_pending_action_t *out, int target_id,
                              const char *title, const char *init_val, bool numeric) {
    if (!out) return;
    out->kind = ZC_ACT_TEXT_EDIT;
    out->target_id = target_id;
    snprintf(out->title, sizeof(out->title), "%s", title ? title : "");
    snprintf(out->init_val, sizeof(out->init_val), "%s", init_val ? init_val : "");
    out->numeric = numeric;
}

static void dispatch_click_unlocked(float x, float y, zc_pending_action_t *out_act) {
    /* 1. Active Modal takes priority */
    if (s_ui.open_modal != ZC_MODAL_NONE) {
        if (pt_in_elem(CLAY_ID("ZCModalClose"), x, y)) {
            s_ui.open_modal = ZC_MODAL_NONE;
            save_config_unlocked();
            return;
        }
        if (s_ui.open_modal == ZC_MODAL_PREFERENCES) {
            if (pt_in_elem(CLAY_ID("ZCPrefRemember"), x, y)) {
                s_ui.pref_remember_config = !s_ui.pref_remember_config;
                save_config_unlocked();
                return;
            }
            if (pt_in_elem(CLAY_ID("ZCPrefAutoScroll"), x, y)) {
                s_ui.pref_auto_scroll = !s_ui.pref_auto_scroll;
                save_config_unlocked();
                return;
            }
            if (pt_in_elem(CLAY_ID("ZCPrefAutoPreset"), x, y)) {
                s_ui.pref_auto_apply_preset = !s_ui.pref_auto_apply_preset;
                save_config_unlocked();
                return;
            }
            if (pt_in_elem(CLAY_ID("ZCPrefThemeToggle"), x, y)) {
                s_ui.theme = (s_ui.theme == ZC_THEME_DARK) ? ZC_THEME_LIGHT : ZC_THEME_DARK;
                save_config_unlocked();
                return;
            }
        } else if (s_ui.open_modal == ZC_MODAL_PRESETS) {
            if (pt_in_elem(CLAY_ID("ZCPresetSaveBtn"), x, y)) {
                set_act_text_edit(out_act, ZC_TEXT_TARGET_PRESET_NAME,
                                  "Save Patch Preset", "Custom Preset", false);
                return;
            }
            for (int p = 0; p < s_ui.preset_count; ++p) {
                if (pt_in_elem(CLAY_IDI("ZCPresetLoad", p), x, y)) {
                    s_ui.full_game_mode = false;
                    s_ui.custom_w = s_ui.presets[p].width;
                    s_ui.custom_h = s_ui.presets[p].height;
                    s_ui.res_preset = (zc_res_preset_t)s_ui.presets[p].res_preset;
                    s_ui.official_spheres = s_ui.presets[p].official_spheres;
                    memcpy(s_ui.comp_checked, s_ui.presets[p].comp_checked, sizeof(s_ui.comp_checked));
                    sanitize_omitted_components();
                    save_config_unlocked();
                    s_ui.open_modal = ZC_MODAL_NONE;
                    char msg[128];
                    snprintf(msg, sizeof(msg), "[PRESET] Loaded preset \"%s\".", s_ui.presets[p].name);
                    log_unlocked(msg);
                    return;
                }
                if (pt_in_elem(CLAY_IDI("ZCPresetDel", p), x, y)) {
                    for (int k = p; k + 1 < s_ui.preset_count; ++k) {
                        s_ui.presets[k] = s_ui.presets[k + 1];
                    }
                    s_ui.preset_count--;
                    save_config_unlocked();
                    return;
                }
            }
        } else if (s_ui.open_modal == ZC_MODAL_COFFEE) {
            if (pt_in_elem(CLAY_ID("ZCCoffeeOpenBtn"), x, y)) {
                out_act->kind = ZC_ACT_OPEN_URL;
                snprintf(out_act->url, sizeof(out_act->url), "https://buymeacoffee.com/rizkybayuu");
                return;
            }
        }
        if (!pt_in_elem(CLAY_ID("ZCModalCard"), x, y)) {
            s_ui.open_modal = ZC_MODAL_NONE;
        }
        return;
    }

    /* 2. Open Menu Bar Dropdowns */
    if (s_ui.open_menu != ZC_OPEN_MENU_NONE) {
        if (s_ui.open_menu == ZC_OPEN_MENU_FILE) {
            if (pt_in_elem(CLAY_ID("ZCMFileBrowse"), x, y)) {
                s_ui.open_menu = ZC_OPEN_MENU_NONE;
                set_act_simple(out_act, ZC_ACT_BROWSE);
                return;
            }
            if (pt_in_elem(CLAY_ID("ZCMFilePatch"), x, y)) {
                s_ui.open_menu = ZC_OPEN_MENU_NONE;
                if (!s_ui.busy) set_act_simple(out_act, ZC_ACT_PATCH);
                return;
            }
            if (pt_in_elem(CLAY_ID("ZCMFileRestore"), x, y)) {
                s_ui.open_menu = ZC_OPEN_MENU_NONE;
                if (!s_ui.busy) set_act_simple(out_act, ZC_ACT_RESTORE);
                return;
            }
            if (pt_in_elem(CLAY_ID("ZCMFileLaunch"), x, y)) {
                s_ui.open_menu = ZC_OPEN_MENU_NONE;
                set_act_simple(out_act, ZC_ACT_LAUNCH);
                return;
            }
            if (pt_in_elem(CLAY_ID("ZCMFileExit"), x, y)) {
                s_ui.open_menu = ZC_OPEN_MENU_NONE;
                set_act_simple(out_act, ZC_ACT_EXIT);
                return;
            }
        } else if (s_ui.open_menu == ZC_OPEN_MENU_VIEW) {
            if (pt_in_elem(CLAY_ID("ZCMViewLight"), x, y)) {
                s_ui.theme = ZC_THEME_LIGHT;
                save_config_unlocked();
                s_ui.open_menu = ZC_OPEN_MENU_NONE;
                return;
            }
            if (pt_in_elem(CLAY_ID("ZCMViewDark"), x, y)) {
                s_ui.theme = ZC_THEME_DARK;
                save_config_unlocked();
                s_ui.open_menu = ZC_OPEN_MENU_NONE;
                return;
            }
            if (pt_in_elem(CLAY_ID("ZCMViewToggle"), x, y)) {
                s_ui.theme = (s_ui.theme == ZC_THEME_DARK) ? ZC_THEME_LIGHT : ZC_THEME_DARK;
                save_config_unlocked();
                s_ui.open_menu = ZC_OPEN_MENU_NONE;
                return;
            }
        } else if (s_ui.open_menu == ZC_OPEN_MENU_SETTINGS) {
            if (pt_in_elem(CLAY_ID("ZCMSetPrefs"), x, y)) {
                s_ui.open_menu = ZC_OPEN_MENU_NONE;
                s_ui.open_modal = ZC_MODAL_PREFERENCES;
                return;
            }
            if (pt_in_elem(CLAY_ID("ZCMSetPresets"), x, y)) {
                s_ui.open_menu = ZC_OPEN_MENU_NONE;
                s_ui.open_modal = ZC_MODAL_PRESETS;
                return;
            }
        } else if (s_ui.open_menu == ZC_OPEN_MENU_HELP) {
            if (pt_in_elem(CLAY_ID("ZCMHelpKeys"), x, y)) {
                s_ui.open_menu = ZC_OPEN_MENU_NONE;
                s_ui.open_modal = ZC_MODAL_SHORTCUTS;
                return;
            }
            if (!s_ui.is_lite && pt_in_elem(CLAY_ID("ZCMHelpGitHub"), x, y)) {
                s_ui.open_menu = ZC_OPEN_MENU_NONE;
                s_ui.open_modal = ZC_MODAL_GITHUB;
                return;
            }
            if (!s_ui.is_lite && pt_in_elem(CLAY_ID("ZCMHelpGitLab"), x, y)) {
                s_ui.open_menu = ZC_OPEN_MENU_NONE;
                s_ui.open_modal = ZC_MODAL_GITLAB;
                return;
            }
            if (pt_in_elem(CLAY_ID("ZCMHelpCheckUpd"), x, y)) {
                s_ui.open_menu = ZC_OPEN_MENU_NONE;
                s_ui.open_modal = ZC_MODAL_UPDATES;
                return;
            }
            if (pt_in_elem(CLAY_ID("ZCMHelpAutoOff"), x, y)) {
                s_ui.auto_update_mode = 0; save_config_unlocked(); return;
            }
            if (pt_in_elem(CLAY_ID("ZCMHelpAutoAsk"), x, y)) {
                s_ui.auto_update_mode = 1; save_config_unlocked(); return;
            }
            if (pt_in_elem(CLAY_ID("ZCMHelpAutoOn"), x, y)) {
                s_ui.auto_update_mode = 2; save_config_unlocked(); return;
            }
            if (pt_in_elem(CLAY_ID("ZCMHelpCoffee"), x, y)) {
                s_ui.open_menu = ZC_OPEN_MENU_NONE;
                s_ui.open_modal = ZC_MODAL_COFFEE;
                return;
            }
            if (pt_in_elem(CLAY_ID("ZCMHelpAbout"), x, y)) {
                s_ui.open_menu = ZC_OPEN_MENU_NONE;
                s_ui.open_modal = ZC_MODAL_ABOUT;
                return;
            }
        }
        /* Allow switching top menu tab directly */
        if (pt_in_elem(CLAY_ID("ZCMenuBtnFile"), x, y))     { s_ui.open_menu = (s_ui.open_menu == ZC_OPEN_MENU_FILE)     ? ZC_OPEN_MENU_NONE : ZC_OPEN_MENU_FILE;     return; }
        if (pt_in_elem(CLAY_ID("ZCMenuBtnView"), x, y))     { s_ui.open_menu = (s_ui.open_menu == ZC_OPEN_MENU_VIEW)     ? ZC_OPEN_MENU_NONE : ZC_OPEN_MENU_VIEW;     return; }
        if (pt_in_elem(CLAY_ID("ZCMenuBtnSettings"), x, y)) { s_ui.open_menu = (s_ui.open_menu == ZC_OPEN_MENU_SETTINGS) ? ZC_OPEN_MENU_NONE : ZC_OPEN_MENU_SETTINGS; return; }
        if (pt_in_elem(CLAY_ID("ZCMenuBtnHelp"), x, y))     { s_ui.open_menu = (s_ui.open_menu == ZC_OPEN_MENU_HELP)     ? ZC_OPEN_MENU_NONE : ZC_OPEN_MENU_HELP;     return; }

        s_ui.open_menu = ZC_OPEN_MENU_NONE;
        return;
    }

    /* 3. Open Resolution / Ball Spheres Dropdowns */
    if (s_ui.open_dropdown != ZC_DROPDOWN_NONE) {
        if (s_ui.open_dropdown == ZC_DROPDOWN_RES) {
            if (pt_in_elem(CLAY_ID("ZCDDRes0"), x, y)) {
                s_ui.res_preset = ZC_RES_640x480;
                s_ui.custom_w = 640; s_ui.custom_h = 480;
                sanitize_omitted_components();
                save_config_unlocked();
                s_ui.open_dropdown = ZC_DROPDOWN_NONE;
                return;
            }
            if (pt_in_elem(CLAY_ID("ZCDDRes1"), x, y)) {
                s_ui.res_preset = ZC_RES_1200x675;
                s_ui.custom_w = 1200; s_ui.custom_h = 675;
                sanitize_omitted_components();
                save_config_unlocked();
                s_ui.open_dropdown = ZC_DROPDOWN_NONE;
                return;
            }
            if (pt_in_elem(CLAY_ID("ZCDDRes2"), x, y)) {
                s_ui.res_preset = ZC_RES_CUSTOM;
                save_config_unlocked();
                s_ui.open_dropdown = ZC_DROPDOWN_NONE;
                return;
            }
        } else if (s_ui.open_dropdown == ZC_DROPDOWN_SPHERES) {
            if (pt_in_elem(CLAY_ID("ZCDDSph0"), x, y)) {
                s_ui.official_spheres = true;
                save_config_unlocked();
                s_ui.open_dropdown = ZC_DROPDOWN_NONE;
                return;
            }
            if (pt_in_elem(CLAY_ID("ZCDDSph1"), x, y)) {
                s_ui.official_spheres = false;
                save_config_unlocked();
                s_ui.open_dropdown = ZC_DROPDOWN_NONE;
                return;
            }
        }
        s_ui.open_dropdown = ZC_DROPDOWN_NONE;
        return;
    }

    /* 4. Top Menu Bar tabs */
    if (pt_in_elem(CLAY_ID("ZCMenuBtnFile"), x, y))     { s_ui.open_menu = ZC_OPEN_MENU_FILE;     return; }
    if (pt_in_elem(CLAY_ID("ZCMenuBtnView"), x, y))     { s_ui.open_menu = ZC_OPEN_MENU_VIEW;     return; }
    if (pt_in_elem(CLAY_ID("ZCMenuBtnSettings"), x, y)) { s_ui.open_menu = ZC_OPEN_MENU_SETTINGS; return; }
    if (pt_in_elem(CLAY_ID("ZCMenuBtnHelp"), x, y))     { s_ui.open_menu = ZC_OPEN_MENU_HELP;     return; }

    /* 5. Toolbar segmented switch & Theme button */
    if (pt_in_elem(CLAY_ID("ZCSegPatchOnly"), x, y)) {
        switch_mode_unlocked(false);
        return;
    }
    if (pt_in_elem(CLAY_ID("ZCSegFullGame"), x, y)) {
        switch_mode_unlocked(true);
        return;
    }
    if (pt_in_elem(CLAY_ID("ZCBtnTheme"), x, y)) {
        s_ui.theme = (s_ui.theme == ZC_THEME_DARK) ? ZC_THEME_LIGHT : ZC_THEME_DARK;
        save_config_unlocked();
        return;
    }

    /* 6. Android storage/install permission banner */
    if ((!s_ui.has_all_files_perm || !s_ui.has_install_perm) &&
        pt_in_elem(CLAY_ID("ZCBtnGrantPerm"), x, y)) {
        set_act_simple(out_act, ZC_ACT_PERMS);
        return;
    }

    /* 7. Config Card Controls */
    if (pt_in_elem(CLAY_ID("ZCBtnBrowse"), x, y)) {
        set_act_simple(out_act, ZC_ACT_BROWSE);
        return;
    }
    if (pt_in_elem(CLAY_ID("ZCInputDir"), x, y)) {
        set_act_text_edit(out_act, ZC_TEXT_TARGET_DIR,
                          "Game Folder Path", s_ui.dir_path, false);
        return;
    }
    if (pt_in_elem(CLAY_ID("ZCInputAppName"), x, y)) {
        set_act_text_edit(out_act, ZC_TEXT_TARGET_APP_NAME,
                          "Runner APK Name (Default: Zuma Deluxe)", s_ui.app_name, false);
        return;
    }
    if (strcmp(s_ui.app_name, "Zuma Deluxe") != 0 && pt_in_elem(CLAY_ID("ZCBtnAppNameReset"), x, y)) {
        snprintf(s_ui.app_name, sizeof(s_ui.app_name), "Zuma Deluxe");
        save_config_unlocked();
        log_unlocked("[APK] Runner APK name reset to default \"Zuma Deluxe\".");
        return;
    }
    if (!s_ui.full_game_mode) {
        if (pt_in_elem(CLAY_ID("ZCComboRes"), x, y)) {
            s_ui.open_dropdown = ZC_DROPDOWN_RES;
            return;
        }
        if (pt_in_elem(CLAY_ID("ZCInputW"), x, y)) {
            char buf[16];
            snprintf(buf, sizeof(buf), "%d", s_ui.custom_w);
            set_act_text_edit(out_act, ZC_TEXT_TARGET_RES_W, "Resolution Width (px)", buf, true);
            return;
        }
        if (pt_in_elem(CLAY_ID("ZCInputH"), x, y)) {
            char buf[16];
            snprintf(buf, sizeof(buf), "%d", s_ui.custom_h);
            set_act_text_edit(out_act, ZC_TEXT_TARGET_RES_H, "Resolution Height (px)", buf, true);
            return;
        }
        if (!s_ui.is_lite && pt_in_elem(CLAY_ID("ZCComboSpheres"), x, y)) {
            s_ui.open_dropdown = ZC_DROPDOWN_SPHERES;
            return;
        }
        if (pt_in_elem(CLAY_ID("ZCBtnCompCheckAll"), x, y)) {
            for (int i = 0; i < ZC_COMP_COUNT; ++i) {
                if (!is_comp_omitted(i)) s_ui.comp_checked[i] = true;
            }
            save_config_unlocked();
            return;
        }
        if (pt_in_elem(CLAY_ID("ZCBtnCompDeselAll"), x, y)) {
            for (int i = 0; i < ZC_COMP_COUNT; ++i) {
                if (!is_comp_omitted(i)) s_ui.comp_checked[i] = false;
            }
            save_config_unlocked();
            return;
        }
    }

    /* Checklist box hits (check clipped inside ZCCompBox) */
    Clay_ElementData comp_box = Clay_GetElementData(CLAY_ID("ZCCompBox"));
    if (comp_box.found && pt_in_box(comp_box.boundingBox, x, y)) {
        for (int c = 0; c < ZC_COMP_CAT_COUNT; ++c) {
            if (!s_ui.full_game_mode && pt_in_elem(CLAY_IDI("ZCCatAll", c), x, y)) {
                int idxs[ZC_COMP_COUNT];
                int n = zc_collect_cat_indices(s_comp_cats[c].cat_id, idxs);
                for (int k = 0; k < n; ++k) {
                    if (!is_comp_omitted(idxs[k])) s_ui.comp_checked[idxs[k]] = true;
                }
                save_config_unlocked();
                return;
            }
            if (!s_ui.full_game_mode && pt_in_elem(CLAY_IDI("ZCCatNone", c), x, y)) {
                int idxs[ZC_COMP_COUNT];
                int n = zc_collect_cat_indices(s_comp_cats[c].cat_id, idxs);
                for (int k = 0; k < n; ++k) {
                    if (!is_comp_omitted(idxs[k])) s_ui.comp_checked[idxs[k]] = false;
                }
                save_config_unlocked();
                return;
            }
        }
        for (int i = 0; i < ZC_COMP_COUNT; ++i) {
            if (pt_in_elem(CLAY_IDI("ZCCompItem", i), x, y)) {
                s_ui.selected_comp_idx = i;
                if (!s_ui.full_game_mode && !is_comp_omitted(i)) {
                    s_ui.comp_checked[i] = !s_ui.comp_checked[i];
                    save_config_unlocked();
                }
                return;
            }
        }
    }

    /* 8. Console Clear */
    if (pt_in_elem(CLAY_ID("ZCBtnClearLog"), x, y)) {
        s_ui.log_count = 0;
        s_ui.console_scroll_y = 0.0f;
        return;
    }

    /* 9. Footer Actions */
    if (!s_ui.busy && pt_in_elem(CLAY_ID("ZCBtnRestore"), x, y)) {
        set_act_simple(out_act, ZC_ACT_RESTORE);
        return;
    }
    if (pt_in_elem(CLAY_ID("ZCBtnLaunch"), x, y)) {
        set_act_simple(out_act, ZC_ACT_LAUNCH);
        return;
    }
    if (!s_ui.busy && pt_in_elem(CLAY_ID("ZCBtnPatch"), x, y)) {
        set_act_simple(out_act, ZC_ACT_PATCH);
        return;
    }
}

static void render_menu_item(Clay_ElementId id, const char *label, bool enabled, bool checked) {
    const zc_palette_t *th = pal();
    CLAY(id, {
        .layout = {
            .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(34) },
            .padding = { 12, 12, 0, 0 },
            .childAlignment = { .y = CLAY_ALIGN_Y_CENTER },
            .childGap = 8
        },
        .cornerRadius = CLAY_CORNER_RADIUS(4)
    }) {
        Clay_Color tc = !enabled ? th->text_dim : (checked ? th->text_accent_blue : th->text_primary);
        if (checked) {
            CLAY_TEXT(CLAY_STRING("*"), { .textColor = th->text_accent_blue, .fontSize = 13, .fontId = ZC_FONT_BOLD });
        }
        CLAY_TEXT(cs(label), { .textColor = tc, .fontSize = 13, .fontId = ZC_FONT_REGULAR });
    }
}

static Clay_Color log_line_color(const char *s, const zc_palette_t *th) {
    if (strstr(s, "[ERROR]") || strstr(s, "ERROR")) return th->text_accent_red;
    if (strstr(s, "[SUCCESS]") || strstr(s, "[OK]") || strstr(s, "[PASS]")) return th->text_accent_green;
    if (strstr(s, "[WARN]")) return th->text_accent_amber;
    if (strstr(s, "[PATCH]") || strstr(s, "[ANALYZE]") || strstr(s, "[BUILD]") ||
        strstr(s, "[VERIFY]") || strstr(s, "[APK]") || strstr(s, "[BACKUP]") || strstr(s, "[MODE]")) {
        return th->text_accent_blue;
    }
    return th->text_secondary;
}

static void build_config_card(bool portrait) {
    const zc_palette_t *th = pal();
    bool dark = (s_ui.theme == ZC_THEME_DARK);
    bool locked = s_ui.full_game_mode;

    if (locked) {
        snprintf(s_ui.str_res_display, sizeof(s_ui.str_res_display),
                 "1200x675 - Zuma Compleluxe (16:9 HD) [Locked]");
    } else if (s_ui.res_preset == ZC_RES_640x480) {
        snprintf(s_ui.str_res_display, sizeof(s_ui.str_res_display),
                 "1. Vanilla Default (640x480) [Default]");
    } else if (s_ui.res_preset == ZC_RES_1200x675) {
        snprintf(s_ui.str_res_display, sizeof(s_ui.str_res_display),
                 "2. Zuma Compleluxe Standard (1200x675)");
    } else {
        snprintf(s_ui.str_res_display, sizeof(s_ui.str_res_display),
                 "3. Custom Resolution (%d x %d)", s_ui.custom_w, s_ui.custom_h);
    }

    const char *sph_label = "Not Applicable (Lite Edition - 6 Vanilla Spheres)";
    bool sph_locked = s_ui.is_lite || locked;
    if (locked) {
        if (!s_ui.is_lite) {
            sph_label = "Zuma Compleluxe Standard Assets [Locked]";
        }
    } else if (!s_ui.is_lite) {
        sph_label = s_ui.official_spheres
            ? "1. Official Handcrafted Extra Spheres (High Quality GIF) [Default]"
            : "2. Legacy Algorithmic Color Transformation (Palette LUT GIF)";
    }

    snprintf(s_ui.str_w, sizeof(s_ui.str_w), "%d", s_ui.custom_w);
    snprintf(s_ui.str_h, sizeof(s_ui.str_h), "%d", s_ui.custom_h);

    const char *badge_lbl = !s_ui.dir_status.valid ? "INVALID"
                            : (s_ui.dir_status.is_patched ? "PATCHED" : "READY");
    Clay_Color badge_col = !s_ui.dir_status.valid ? th->text_accent_red
                           : (s_ui.dir_status.is_patched ? th->text_accent_blue : th->text_accent_green);

    const float row_h = portrait ? 34.0f : 28.0f;
    CLAY(CLAY_ID("ZCCardConfig"), {
        .layout = {
            .layoutDirection = CLAY_TOP_TO_BOTTOM,
            .sizing = portrait
                ? (Clay_Sizing){ CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(518) }
                : (Clay_Sizing){ CLAY_SIZING_PERCENT(0.55f), CLAY_SIZING_GROW(0) },
            .padding = portrait ? (Clay_Padding){ 12, 12, 10, 10 } : (Clay_Padding){ 10, 10, 8, 8 },
            .childGap = portrait ? 8 : 5
        },
        .backgroundColor = th->card_bg,
        .cornerRadius = CLAY_CORNER_RADIUS(8),
        .border = { .width = CLAY_BORDER_OUTSIDE(1), .color = th->card_border }
    }) {
        CLAY(CLAY_ID("ZCCfgHdrRow"), {
            .layout = {
                .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(22) },
                .childGap = 8,
                .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
            }
        }) {
            CLAY_TEXT(CLAY_STRING("PATCH CONFIGURATION"), {
                .textColor = th->text_accent_blue, .fontSize = 12, .fontId = ZC_FONT_BOLD
            });
            CLAY(CLAY_ID("ZCCfgHdrSp"), {
                .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(1) } }
            }) {}
            CLAY(CLAY_ID("ZCBadgeDir"), {
                .layout = {
                    .sizing = { CLAY_SIZING_FIT(58), CLAY_SIZING_FIXED(20) },
                    .padding = { 8, 8, 0, 0 },
                    .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER }
                },
                .backgroundColor = badge_col,
                .cornerRadius = CLAY_CORNER_RADIUS(4)
            }) {
                CLAY_TEXT(cs(badge_lbl), {
                    .textColor = (!s_ui.dir_status.valid || !dark)
                                     ? (Clay_Color){ 255, 255, 255, 255 }
                                     : (Clay_Color){ 12, 15, 20, 255 },
                    .fontSize = 10, .fontId = ZC_FONT_BOLD
                });
            }
        }

        /* Folder row */
        CLAY(CLAY_ID("ZCRowFolder"), {
            .layout = {
                .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(row_h) },
                .childGap = 6,
                .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
            }
        }) {
            CLAY(CLAY_ID("ZCInputDir"), {
                .layout = {
                    .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) },
                    .padding = { 8, 8, 0, 0 },
                    .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
                },
                .backgroundColor = th->bar_bg,
                .cornerRadius = CLAY_CORNER_RADIUS(5),
                .border = { .width = CLAY_BORDER_OUTSIDE(1), .color = th->btn_border },
                .clip = { .horizontal = true }
            }) {
                CLAY_TEXT(cs(s_ui.dir_path), {
                    .textColor = th->text_primary, .fontSize = 12, .fontId = ZC_FONT_MONO_REGULAR,
                    .wrapMode = CLAY_TEXT_WRAP_NONE
                });
            }
            CLAY(CLAY_ID("ZCBtnBrowse"), {
                .layout = {
                    .sizing = { CLAY_SIZING_FIT(78), CLAY_SIZING_GROW(0) },
                    .padding = { 10, 10, 0, 0 },
                    .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER }
                },
                .backgroundColor = th->btn_bg,
                .cornerRadius = CLAY_CORNER_RADIUS(5),
                .border = { .width = CLAY_BORDER_OUTSIDE(1), .color = th->btn_border }
            }) {
                CLAY_TEXT(CLAY_STRING("Browse..."), {
                    .textColor = th->btn_text, .fontSize = 12, .fontId = ZC_FONT_BOLD
                });
            }
        }

        /* Runner APK Name row (editable in both Full-Game and Patch-Only modes) */
        bool custom_app_name = (strcmp(s_ui.app_name, "Zuma Deluxe") != 0);
        CLAY(CLAY_ID("ZCRowAppName"), {
            .layout = {
                .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(row_h) },
                .childGap = 6,
                .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
            }
        }) {
            CLAY(CLAY_ID("ZCLblAppName"), {
                .layout = {
                    .sizing = { CLAY_SIZING_FIXED(82), CLAY_SIZING_GROW(0) },
                    .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
                }
            }) {
                CLAY_TEXT(CLAY_STRING("APK Name:"), {
                    .textColor = th->text_secondary, .fontSize = 12, .fontId = ZC_FONT_REGULAR
                });
            }
            CLAY(CLAY_ID("ZCInputAppName"), {
                .layout = {
                    .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) },
                    .padding = { 8, 8, 0, 0 },
                    .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
                },
                .backgroundColor = th->bar_bg,
                .cornerRadius = CLAY_CORNER_RADIUS(5),
                .border = { .width = CLAY_BORDER_OUTSIDE(1), .color = th->btn_border },
                .clip = { .horizontal = true }
            }) {
                CLAY_TEXT(cs(s_ui.app_name), {
                    .textColor = th->text_primary, .fontSize = 12, .fontId = ZC_FONT_MONO_REGULAR,
                    .wrapMode = CLAY_TEXT_WRAP_NONE
                });
            }
            if (custom_app_name) {
                CLAY(CLAY_ID("ZCBtnAppNameReset"), {
                    .layout = {
                        .sizing = { CLAY_SIZING_FIT(58), CLAY_SIZING_GROW(0) },
                        .padding = { 8, 8, 0, 0 },
                        .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER }
                    },
                    .backgroundColor = th->btn_bg,
                    .cornerRadius = CLAY_CORNER_RADIUS(5),
                    .border = { .width = CLAY_BORDER_OUTSIDE(1), .color = th->text_accent_blue }
                }) {
                    CLAY_TEXT(CLAY_STRING("Reset"), {
                        .textColor = th->text_accent_blue, .fontSize = 11, .fontId = ZC_FONT_BOLD
                    });
                }
            }
        }

        /* Resolution Row */
        CLAY(CLAY_ID("ZCRowRes"), {
            .layout = {
                .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(row_h) },
                .childGap = 6,
                .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
            }
        }) {
            CLAY(CLAY_ID("ZCLblRes"), {
                .layout = {
                    .sizing = { CLAY_SIZING_FIXED(82), CLAY_SIZING_GROW(0) },
                    .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
                }
            }) {
                CLAY_TEXT(CLAY_STRING("Resolution:"), {
                    .textColor = locked ? th->text_dim : th->text_secondary, .fontSize = 12, .fontId = ZC_FONT_REGULAR
                });
            }
            CLAY(CLAY_ID("ZCComboRes"), {
                .layout = {
                    .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) },
                    .padding = { 8, 8, 0, 0 },
                    .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
                },
                .backgroundColor = locked ? th->bar_bg : th->btn_bg,
                .cornerRadius = CLAY_CORNER_RADIUS(5),
                .border = { .width = CLAY_BORDER_OUTSIDE(1), .color = th->btn_border },
                .clip = { .horizontal = true }
            }) {
                CLAY_TEXT(cs(s_ui.str_res_display), {
                    .textColor = locked ? th->text_dim : th->text_primary, .fontSize = 12, .fontId = ZC_FONT_REGULAR,
                    .wrapMode = CLAY_TEXT_WRAP_NONE
                });
            }
            CLAY(CLAY_ID("ZCInputW"), {
                .layout = {
                    .sizing = { CLAY_SIZING_FIXED(48), CLAY_SIZING_GROW(0) },
                    .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER }
                },
                .backgroundColor = th->bar_bg,
                .cornerRadius = CLAY_CORNER_RADIUS(5),
                .border = { .width = CLAY_BORDER_OUTSIDE(1), .color = th->btn_border }
            }) {
                CLAY_TEXT(cs(s_ui.str_w), {
                    .textColor = locked ? th->text_dim : th->text_primary, .fontSize = 12, .fontId = ZC_FONT_MONO_REGULAR
                });
            }
            CLAY_TEXT(CLAY_STRING("x"), { .textColor = th->text_dim, .fontSize = 12, .fontId = ZC_FONT_REGULAR });
            CLAY(CLAY_ID("ZCInputH"), {
                .layout = {
                    .sizing = { CLAY_SIZING_FIXED(48), CLAY_SIZING_GROW(0) },
                    .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER }
                },
                .backgroundColor = th->bar_bg,
                .cornerRadius = CLAY_CORNER_RADIUS(5),
                .border = { .width = CLAY_BORDER_OUTSIDE(1), .color = th->btn_border }
            }) {
                CLAY_TEXT(cs(s_ui.str_h), {
                    .textColor = locked ? th->text_dim : th->text_primary, .fontSize = 12, .fontId = ZC_FONT_MONO_REGULAR
                });
            }
        }

        /* Ball Spheres Row */
        CLAY(CLAY_ID("ZCRowSpheres"), {
            .layout = {
                .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(row_h) },
                .childGap = 6,
                .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
            }
        }) {
            CLAY(CLAY_ID("ZCLblSpheres"), {
                .layout = {
                    .sizing = { CLAY_SIZING_FIXED(82), CLAY_SIZING_GROW(0) },
                    .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
                }
            }) {
                CLAY_TEXT(CLAY_STRING("Ball Spheres:"), {
                    .textColor = sph_locked ? th->text_dim : th->text_secondary,
                    .fontSize = 12, .fontId = ZC_FONT_REGULAR
                });
            }
            CLAY(CLAY_ID("ZCComboSpheres"), {
                .layout = {
                    .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) },
                    .padding = { 8, 8, 0, 0 },
                    .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
                },
                .backgroundColor = sph_locked ? th->bar_bg : th->btn_bg,
                .cornerRadius = CLAY_CORNER_RADIUS(5),
                .border = { .width = CLAY_BORDER_OUTSIDE(1), .color = th->btn_border },
                .clip = { .horizontal = true }
            }) {
                CLAY_TEXT(cs(sph_label), {
                    .textColor = sph_locked ? th->text_dim : th->text_primary,
                    .fontSize = 12, .fontId = ZC_FONT_REGULAR,
                    .wrapMode = CLAY_TEXT_WRAP_NONE
                });
            }
        }

        /* Component Header + Legend + Check All / Deselect All */
        CLAY(CLAY_ID("ZCRowCompHeader"), {
            .layout = {
                .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(portrait ? 28 : 24) },
                .childGap = 6,
                .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
            }
        }) {
            CLAY_TEXT(CLAY_STRING("Patch Components:"), {
                .textColor = th->text_secondary, .fontSize = 12, .fontId = ZC_FONT_BOLD
            });
            CLAY(CLAY_ID("ZCSpacerCH"), { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(1) } } }) {}
            CLAY(CLAY_ID("ZCBtnCompCheckAll"), {
                .layout = {
                    .sizing = { CLAY_SIZING_FIT(74), CLAY_SIZING_FIXED(portrait ? 26 : 22) },
                    .padding = { 8, 8, 0, 0 },
                    .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER }
                },
                .backgroundColor = locked ? th->bar_bg : th->btn_bg,
                .cornerRadius = CLAY_CORNER_RADIUS(4),
                .border = { .width = CLAY_BORDER_OUTSIDE(1), .color = th->btn_border }
            }) {
                CLAY_TEXT(CLAY_STRING("Check All"), {
                    .textColor = locked ? th->text_dim : th->btn_text, .fontSize = 11, .fontId = ZC_FONT_REGULAR
                });
            }
            CLAY(CLAY_ID("ZCBtnCompDeselAll"), {
                .layout = {
                    .sizing = { CLAY_SIZING_FIT(82), CLAY_SIZING_FIXED(portrait ? 26 : 22) },
                    .padding = { 8, 8, 0, 0 },
                    .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER }
                },
                .backgroundColor = locked ? th->bar_bg : th->btn_bg,
                .cornerRadius = CLAY_CORNER_RADIUS(4),
                .border = { .width = CLAY_BORDER_OUTSIDE(1), .color = th->btn_border }
            }) {
                CLAY_TEXT(CLAY_STRING("Deselect All"), {
                    .textColor = locked ? th->text_dim : th->btn_text, .fontSize = 11, .fontId = ZC_FONT_REGULAR
                });
            }
        }

        /* Color Legend Bar */
        CLAY(CLAY_ID("ZCRowLegend"), {
            .layout = {
                .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(18) },
                .childGap = 10,
                .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
            }
        }) {
            const char *leg_names[5] = { "Core", "Dependent", "Companion", "Optional", "Omitted" };
            Clay_Color leg_cols[5] = {
                comp_type_color(ZC_COMP_TYPE_CORE, false, dark),
                comp_type_color(ZC_COMP_TYPE_DEPENDENT_CRITICAL, false, dark),
                comp_type_color(ZC_COMP_TYPE_DEPENDENT_VISUAL, false, dark),
                comp_type_color(ZC_COMP_TYPE_OPTIONAL, false, dark),
                comp_type_color(ZC_COMP_TYPE_OPTIONAL, true, dark)
            };
            int leg_cnt = (s_ui.is_lite || (s_ui.custom_w == 640 && s_ui.custom_h == 480)) ? 5 : 4;
            for (int l = 0; l < leg_cnt; ++l) {
                CLAY(CLAY_IDI("ZCLeg", l), {
                    .layout = { .childGap = 4, .childAlignment = { .y = CLAY_ALIGN_Y_CENTER } }
                }) {
                    CLAY(CLAY_IDI("ZCLegDot", l), {
                        .layout = { .sizing = { CLAY_SIZING_FIXED(8), CLAY_SIZING_FIXED(8) } },
                        .backgroundColor = leg_cols[l],
                        .cornerRadius = CLAY_CORNER_RADIUS(2)
                    }) {}
                    CLAY_TEXT(cs(leg_names[l]), {
                        .textColor = th->text_dim, .fontSize = 10, .fontId = ZC_FONT_REGULAR
                    });
                }
            }
        }

        /* 140-item Scrollable Checklist (2-layer frame + clip container) */
        CLAY(CLAY_ID("ZCCompFrame"), {
            .layout = {
                .layoutDirection = CLAY_TOP_TO_BOTTOM,
                .sizing = { CLAY_SIZING_GROW(0), portrait ? CLAY_SIZING_GROW(120) : CLAY_SIZING_GROW(0) },
                .padding = { 6, 6, 6, 6 }
            },
            .backgroundColor = th->bar_bg,
            .cornerRadius = CLAY_CORNER_RADIUS(6),
            .border = { .width = CLAY_BORDER_OUTSIDE(1), .color = th->card_border }
        }) {
            CLAY(CLAY_ID("ZCCompBox"), {
                .layout = {
                    .layoutDirection = CLAY_TOP_TO_BOTTOM,
                    .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) },
                    .padding = { 0, 0, 0, 4 },
                    .childGap = 2
                },
                .clip = { .vertical = true, .childOffset = { 0, -s_ui.comp_scroll_y } }
            }) {
                for (int c = 0; c < ZC_COMP_CAT_COUNT; ++c) {
                    int idxs[ZC_COMP_COUNT];
                    int n = zc_collect_cat_indices(s_comp_cats[c].cat_id, idxs);
                    CLAY(CLAY_IDI("ZCCatHdr", c), {
                        .layout = {
                            .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(28) },
                            .padding = { 4, 4, 0, 0 },
                            .childAlignment = { .y = CLAY_ALIGN_Y_CENTER },
                            .childGap = 6
                        },
                        .backgroundColor = th->card_bg,
                        .cornerRadius = CLAY_CORNER_RADIUS(4)
                    }) {
                        CLAY_TEXT(cs(s_comp_cats[c].title), {
                            .textColor = th->text_accent_blue, .fontSize = 11, .fontId = ZC_FONT_BOLD
                        });
                        CLAY(CLAY_IDI("ZCCatSp", c), { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(1) } } }) {}
                        CLAY(CLAY_IDI("ZCCatAll", c), {
                            .layout = {
                                .sizing = { CLAY_SIZING_FIXED(42), CLAY_SIZING_FIXED(22) },
                                .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER }
                            },
                            .backgroundColor = locked ? th->bar_bg : th->btn_bg,
                            .cornerRadius = CLAY_CORNER_RADIUS(3),
                            .border = { .width = CLAY_BORDER_OUTSIDE(1), .color = th->btn_border }
                        }) {
                            CLAY_TEXT(CLAY_STRING("All"), { .textColor = locked ? th->text_dim : th->btn_text, .fontSize = 10, .fontId = ZC_FONT_REGULAR });
                        }
                        CLAY(CLAY_IDI("ZCCatNone", c), {
                            .layout = {
                                .sizing = { CLAY_SIZING_FIXED(42), CLAY_SIZING_FIXED(22) },
                                .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER }
                            },
                            .backgroundColor = locked ? th->bar_bg : th->btn_bg,
                            .cornerRadius = CLAY_CORNER_RADIUS(3),
                            .border = { .width = CLAY_BORDER_OUTSIDE(1), .color = th->btn_border }
                        }) {
                            CLAY_TEXT(CLAY_STRING("None"), { .textColor = locked ? th->text_dim : th->btn_text, .fontSize = 10, .fontId = ZC_FONT_REGULAR });
                        }
                    }

                    for (int k = 0; k < n; ++k) {
                        int idx = idxs[k];
                        bool omitted = is_comp_omitted(idx);
                        bool chk = omitted ? false : s_ui.comp_checked[idx];
                        Clay_Color accent = comp_type_color(g_comp_metas[idx].type, omitted, dark);
                        if (locked && !omitted) {
                            accent.r *= 0.6f; accent.g *= 0.6f; accent.b *= 0.6f;
                        }
                        bool is_sel = (s_ui.selected_comp_idx == idx);
                        CLAY(CLAY_IDI("ZCCompItem", idx), {
                            .layout = {
                                .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(26) },
                                .padding = { 6, 6, 0, 0 },
                                .childGap = 8,
                                .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
                            },
                            .backgroundColor = is_sel ? th->btn_bg : (Clay_Color){0, 0, 0, 0},
                            .cornerRadius = CLAY_CORNER_RADIUS(3)
                        }) {
                            CLAY(CLAY_IDI("ZCCb", idx), {
                                .layout = { .sizing = { CLAY_SIZING_FIXED(16), CLAY_SIZING_FIXED(16) } },
                                .backgroundColor = (omitted || !chk) ? th->card_bg : accent,
                                .cornerRadius = CLAY_CORNER_RADIUS(3),
                                .border = { .width = CLAY_BORDER_OUTSIDE(1), .color = (omitted || locked) ? th->btn_border : accent },
                                .custom = { .customData = omitted ? (void*)(uintptr_t)2 : (chk ? (void*)(uintptr_t)1 : NULL) }
                            }) {}
                            CLAY_TEXT(cs(g_comp_metas[idx].name), {
                                .textColor = (omitted || locked) ? th->text_dim : th->text_primary,
                                .fontSize = 12, .fontId = ZC_FONT_REGULAR
                            });
                            CLAY(CLAY_IDI("ZCCSp", idx), { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(1) } } }) {}
                            const char *rtag = omitted
                                ? ((s_ui.custom_w == 640 && s_ui.custom_h == 480 && g_comp_metas[idx].category == 3)
                                   ? "[Omitted (640x480)]" : "[Omitted in Lite]")
                                : g_comp_metas[idx].cat_name;
                            CLAY_TEXT(cs(rtag), {
                                .textColor = th->text_dim, .fontSize = 10, .fontId = ZC_FONT_MONO_REGULAR
                            });
                        }
                    }
                }
            }
        }

        /* Tooltip Detail Bar */
        Clay_Color tip_text_col = th->text_dim;
        if (s_ui.full_game_mode) {
            tip_text_col = th->text_accent_blue;
            snprintf(s_ui.str_tooltip, sizeof(s_ui.str_tooltip),
                     "Full-Game Mode Active: Standard Compleluxe configuration with bundled levels (1-1 to 2-3) is locked.");
        } else if (s_ui.selected_comp_idx >= 0 && s_ui.selected_comp_idx < ZC_COMP_COUNT) {
            int idx = s_ui.selected_comp_idx;
            tip_text_col = th->text_primary;
            if (s_ui.custom_w == 640 && s_ui.custom_h == 480 && g_comp_metas[idx].category == 3) {
                snprintf(s_ui.str_tooltip, sizeof(s_ui.str_tooltip),
                         "Omitted for 640x480 - imagescustomres/ is not needed because native images/ already match 640x480.");
            } else {
                snprintf(s_ui.str_tooltip, sizeof(s_ui.str_tooltip), "%s", g_comp_metas[idx].desc);
            }
        } else {
            snprintf(s_ui.str_tooltip, sizeof(s_ui.str_tooltip),
                     "Hover over any component for dependency requirements and safety advice.");
        }
        CLAY(CLAY_ID("ZCCompTooltip"), {
            .layout = {
                .sizing = { CLAY_SIZING_GROW(0), portrait ? CLAY_SIZING_FIT(32) : CLAY_SIZING_FIT(22) },
                .padding = portrait ? (Clay_Padding){ 8, 8, 5, 5 } : (Clay_Padding){ 8, 8, 3, 3 },
                .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
            },
            .backgroundColor = th->bar_bg,
            .cornerRadius = CLAY_CORNER_RADIUS(4),
            .border = { .width = CLAY_BORDER_OUTSIDE(1), .color = th->card_border }
        }) {
            CLAY_TEXT(cs(s_ui.str_tooltip), {
                .textColor = tip_text_col, .fontSize = 11, .fontId = ZC_FONT_REGULAR,
                .wrapMode = CLAY_TEXT_WRAP_WORDS
            });
        }
    }
}

static void build_console_card(bool portrait) {
    const zc_palette_t *th = pal();
    CLAY(CLAY_ID("ZCCardConsole"), {
        .layout = {
            .layoutDirection = CLAY_TOP_TO_BOTTOM,
            .sizing = portrait
                ? (Clay_Sizing){ CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(260) }
                : (Clay_Sizing){ CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) },
            .padding = { 12, 12, 10, 10 },
            .childGap = 8
        },
        .backgroundColor = th->card_bg,
        .cornerRadius = CLAY_CORNER_RADIUS(8),
        .border = { .width = CLAY_BORDER_OUTSIDE(1), .color = th->card_border }
    }) {
        CLAY(CLAY_ID("ZCConHdr"), {
            .layout = {
                .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(26) },
                .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
            }
        }) {
            CLAY_TEXT(CLAY_STRING("DIAGNOSTIC CONSOLE"), {
                .textColor = th->text_accent_blue, .fontSize = 12, .fontId = ZC_FONT_BOLD
            });
            CLAY(CLAY_ID("ZCConSp"), { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(1) } } }) {}
            CLAY(CLAY_ID("ZCBtnClearLog"), {
                .layout = {
                    .sizing = { CLAY_SIZING_FIXED(58), CLAY_SIZING_FIXED(26) },
                    .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER }
                },
                .backgroundColor = th->btn_bg,
                .cornerRadius = CLAY_CORNER_RADIUS(4),
                .border = { .width = CLAY_BORDER_OUTSIDE(1), .color = th->btn_border }
            }) {
                CLAY_TEXT(CLAY_STRING("Clear"), {
                    .textColor = th->btn_text, .fontSize = 11, .fontId = ZC_FONT_REGULAR
                });
            }
        }

        CLAY(CLAY_ID("ZCConsoleFrame"), {
            .layout = {
                .layoutDirection = CLAY_TOP_TO_BOTTOM,
                .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) },
                .padding = { 8, 8, 8, 8 }
            },
            .backgroundColor = th->bar_bg,
            .cornerRadius = CLAY_CORNER_RADIUS(6),
            .border = { .width = CLAY_BORDER_OUTSIDE(1), .color = th->card_border }
        }) {
            CLAY(CLAY_ID("ZCConsoleBox"), {
                .layout = {
                    .layoutDirection = CLAY_TOP_TO_BOTTOM,
                    .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) },
                    .padding = { 0, 0, 2, 6 },
                    .childGap = 3
                },
                .clip = { .vertical = true, .childOffset = { 0, -s_ui.console_scroll_y } }
            }) {
                for (int i = 0; i < s_ui.log_count; ++i) {
                    CLAY(CLAY_IDI("ZCLogLine", i), {
                        .layout = {
                            .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(0) }
                        }
                    }) {
                        CLAY_TEXT(cs(s_ui.logs[i]), {
                            .textColor = log_line_color(s_ui.logs[i], th),
                            .fontSize = 11, .fontId = ZC_FONT_MONO_REGULAR,
                            .wrapMode = CLAY_TEXT_WRAP_WORDS
                        });
                    }
                }
            }
        }
    }
}

static void build_floating_menus_and_modals(void) {
    const zc_palette_t *th = pal();

    /* Top Menu Dropdown Popup */
    if (s_ui.open_menu != ZC_OPEN_MENU_NONE) {
        Clay_ElementId anchor =
            (s_ui.open_menu == ZC_OPEN_MENU_FILE)     ? CLAY_ID("ZCMenuBtnFile") :
            (s_ui.open_menu == ZC_OPEN_MENU_VIEW)     ? CLAY_ID("ZCMenuBtnView") :
            (s_ui.open_menu == ZC_OPEN_MENU_SETTINGS) ? CLAY_ID("ZCMenuBtnSettings") :
                                                        CLAY_ID("ZCMenuBtnHelp");
        CLAY(CLAY_ID("ZCMenuPopup"), {
            .layout = {
                .layoutDirection = CLAY_TOP_TO_BOTTOM,
                .sizing = { CLAY_SIZING_FIXED(240), CLAY_SIZING_FIT(40) },
                .padding = { 6, 6, 6, 6 },
                .childGap = 2
            },
            .backgroundColor = th->card_bg,
            .cornerRadius = CLAY_CORNER_RADIUS(6),
            .border = { .width = CLAY_BORDER_OUTSIDE(1), .color = th->btn_border },
            .floating = {
                .attachTo = CLAY_ATTACH_TO_ELEMENT_WITH_ID,
                .parentId = anchor.id,
                .attachPoints = { .element = CLAY_ATTACH_POINT_LEFT_TOP, .parent = CLAY_ATTACH_POINT_LEFT_BOTTOM },
                .offset = { 0, 2 },
                .zIndex = 50
            }
        }) {
            if (s_ui.open_menu == ZC_OPEN_MENU_FILE) {
                render_menu_item(CLAY_ID("ZCMFileBrowse"),  "Select Game Folder...", true, false);
                render_menu_item(CLAY_ID("ZCMFilePatch"),   "Patch Zuma Deluxe", !s_ui.busy, false);
                render_menu_item(CLAY_ID("ZCMFileRestore"), "Restore Original", !s_ui.busy, false);
                render_menu_item(CLAY_ID("ZCMFileLaunch"),  "Launch Game", true, false);
                render_menu_item(CLAY_ID("ZCMFileExit"),    "Exit", true, false);
            } else if (s_ui.open_menu == ZC_OPEN_MENU_VIEW) {
                render_menu_item(CLAY_ID("ZCMViewLight"),  "Theme: Light Mode", true, s_ui.theme == ZC_THEME_LIGHT);
                render_menu_item(CLAY_ID("ZCMViewDark"),   "Theme: Dark Mode",  true, s_ui.theme == ZC_THEME_DARK);
                render_menu_item(CLAY_ID("ZCMViewToggle"), "Toggle Theme (Ctrl+T)", true, false);
            } else if (s_ui.open_menu == ZC_OPEN_MENU_SETTINGS) {
                render_menu_item(CLAY_ID("ZCMSetPrefs"),   "Preferences...", true, false);
                render_menu_item(CLAY_ID("ZCMSetPresets"), "Patch Presets...", true, false);
            } else if (s_ui.open_menu == ZC_OPEN_MENU_HELP) {
                render_menu_item(CLAY_ID("ZCMHelpKeys"),     "Keyboard Shortcuts...", true, false);
                if (!s_ui.is_lite) {
                    render_menu_item(CLAY_ID("ZCMHelpGitHub"), "Connect to GitHub...", true, false);
                    render_menu_item(CLAY_ID("ZCMHelpGitLab"), "Connect to GitLab...", true, false);
                }
                render_menu_item(CLAY_ID("ZCMHelpCheckUpd"), "Check for Updates...", true, false);
                render_menu_item(CLAY_ID("ZCMHelpAutoOff"),  "Auto-Update: Off", true, s_ui.auto_update_mode == 0);
                render_menu_item(CLAY_ID("ZCMHelpAutoAsk"),  "Auto-Update: Always Ask", true, s_ui.auto_update_mode == 1);
                render_menu_item(CLAY_ID("ZCMHelpAutoOn"),   "Auto-Update: Automatic", true, s_ui.auto_update_mode == 2);
                render_menu_item(CLAY_ID("ZCMHelpCoffee"),   "Buy Me a Coffee...", true, false);
                render_menu_item(CLAY_ID("ZCMHelpAbout"),
                                 s_ui.is_lite ? "About ZuCompleluxe Lite..." : "About ZuCompleluxe...",
                                 true, false);
            }
        }
    }

    /* Config Combo Dropdowns */
    float dd_w = zc_clay_gles_logical_w() - 24.0f;
    if (dd_w > 420.0f) dd_w = 420.0f;
    if (dd_w < 240.0f) dd_w = 240.0f;
    if (s_ui.open_dropdown == ZC_DROPDOWN_RES) {
        CLAY(CLAY_ID("ZCDropdownPopup"), {
            .layout = {
                .layoutDirection = CLAY_TOP_TO_BOTTOM,
                .sizing = { CLAY_SIZING_FIXED(dd_w), CLAY_SIZING_FIT(36) },
                .padding = { 6, 6, 6, 6 },
                .childGap = 2
            },
            .backgroundColor = th->card_bg,
            .cornerRadius = CLAY_CORNER_RADIUS(6),
            .border = { .width = CLAY_BORDER_OUTSIDE(1), .color = th->text_accent_blue },
            .floating = {
                .attachTo = CLAY_ATTACH_TO_ELEMENT_WITH_ID,
                .parentId = CLAY_ID("ZCComboRes").id,
                .attachPoints = { .element = CLAY_ATTACH_POINT_LEFT_TOP, .parent = CLAY_ATTACH_POINT_LEFT_BOTTOM },
                .offset = { 0, 2 },
                .zIndex = 60
            }
        }) {
            render_menu_item(CLAY_ID("ZCDDRes0"), "1. Vanilla Default (640x480) [Default]",   true, s_ui.res_preset == ZC_RES_640x480);
            render_menu_item(CLAY_ID("ZCDDRes1"), "2. Zuma Compleluxe Standard (1200x675)",      true, s_ui.res_preset == ZC_RES_1200x675);
            render_menu_item(CLAY_ID("ZCDDRes2"), "3. Custom Resolution (Manual W x H)",        true, s_ui.res_preset == ZC_RES_CUSTOM);
        }
    } else if (s_ui.open_dropdown == ZC_DROPDOWN_SPHERES && !s_ui.is_lite) {
        CLAY(CLAY_ID("ZCDropdownPopup"), {
            .layout = {
                .layoutDirection = CLAY_TOP_TO_BOTTOM,
                .sizing = { CLAY_SIZING_FIXED(dd_w), CLAY_SIZING_FIT(36) },
                .padding = { 6, 6, 6, 6 },
                .childGap = 2
            },
            .backgroundColor = th->card_bg,
            .cornerRadius = CLAY_CORNER_RADIUS(6),
            .border = { .width = CLAY_BORDER_OUTSIDE(1), .color = th->text_accent_blue },
            .floating = {
                .attachTo = CLAY_ATTACH_TO_ELEMENT_WITH_ID,
                .parentId = CLAY_ID("ZCComboSpheres").id,
                .attachPoints = { .element = CLAY_ATTACH_POINT_LEFT_TOP, .parent = CLAY_ATTACH_POINT_LEFT_BOTTOM },
                .offset = { 0, 2 },
                .zIndex = 60
            }
        }) {
            render_menu_item(CLAY_ID("ZCDDSph0"), "1. Official Handcrafted Extra Spheres (High Quality GIF) [Default]", true, s_ui.official_spheres);
            render_menu_item(CLAY_ID("ZCDDSph1"), "2. Legacy Algorithmic Color Transformation (Palette LUT GIF)",     true, !s_ui.official_spheres);
        }
    }

    /* Modals */
    if (s_ui.open_modal != ZC_MODAL_NONE) {
        CLAY(CLAY_ID("ZCModalOverlay"), {
            .layout = {
                .sizing = { CLAY_SIZING_FIXED(zc_clay_gles_logical_w()), CLAY_SIZING_FIXED(zc_clay_gles_logical_h()) },
                .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER }
            },
            .backgroundColor = { 0, 0, 0, 155 },
            .floating = {
                .attachTo = CLAY_ATTACH_TO_ROOT,
                .zIndex = 100
            }
        }) {
            CLAY(CLAY_ID("ZCModalCard"), {
                .layout = {
                    .layoutDirection = CLAY_TOP_TO_BOTTOM,
                    .sizing = { CLAY_SIZING_FIXED(380), CLAY_SIZING_FIT(180) },
                    .padding = { 18, 18, 16, 16 },
                    .childGap = 10
                },
                .backgroundColor = th->card_bg,
                .cornerRadius = CLAY_CORNER_RADIUS(10),
                .border = { .width = CLAY_BORDER_OUTSIDE(1), .color = th->text_accent_blue }
            }) {
                if (s_ui.open_modal == ZC_MODAL_PREFERENCES) {
                    CLAY_TEXT(CLAY_STRING("Preferences"), { .textColor = th->text_accent_blue, .fontSize = 16, .fontId = ZC_FONT_BOLD });
                    render_menu_item(CLAY_ID("ZCPrefRemember"),   "Remember Last Configuration", true, s_ui.pref_remember_config);
                    render_menu_item(CLAY_ID("ZCPrefAutoScroll"), "Auto-Scroll Diagnostic Console", true, s_ui.pref_auto_scroll);
                    render_menu_item(CLAY_ID("ZCPrefAutoPreset"), "Auto-Apply Preset on Startup", true, s_ui.pref_auto_apply_preset);
                    render_menu_item(CLAY_ID("ZCPrefThemeToggle"),
                                     s_ui.theme == ZC_THEME_DARK ? "Switch to Light Theme" : "Switch to Dark Theme", true, false);
                } else if (s_ui.open_modal == ZC_MODAL_PRESETS) {
                    CLAY_TEXT(CLAY_STRING("Patch Presets"), { .textColor = th->text_accent_blue, .fontSize = 16, .fontId = ZC_FONT_BOLD });
                    CLAY(CLAY_ID("ZCPresetSaveBtn"), {
                        .layout = {
                            .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(34) },
                            .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER }
                        },
                        .backgroundColor = th->btn_bg,
                        .cornerRadius = CLAY_CORNER_RADIUS(5),
                        .border = { .width = CLAY_BORDER_OUTSIDE(1), .color = th->text_accent_blue }
                    }) {
                        CLAY_TEXT(CLAY_STRING("+ Save Current Settings as Preset"), {
                            .textColor = th->text_accent_blue, .fontSize = 12, .fontId = ZC_FONT_BOLD
                        });
                    }
                    if (s_ui.preset_count == 0) {
                        CLAY_TEXT(CLAY_STRING("No saved presets yet."), { .textColor = th->text_dim, .fontSize = 12, .fontId = ZC_FONT_REGULAR });
                    }
                    for (int p = 0; p < s_ui.preset_count && p < 6; ++p) {
                        CLAY(CLAY_IDI("ZCPresetRow", p), {
                            .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(32) }, .childGap = 6 }
                        }) {
                            CLAY(CLAY_IDI("ZCPresetLoad", p), {
                                .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) }, .padding = { 8, 8, 0, 0 }, .childAlignment = { .y = CLAY_ALIGN_Y_CENTER } },
                                .backgroundColor = th->bar_bg, .cornerRadius = CLAY_CORNER_RADIUS(4),
                                .border = { .width = CLAY_BORDER_OUTSIDE(1), .color = th->btn_border }
                            }) {
                                CLAY_TEXT(cs(s_ui.presets[p].name), { .textColor = th->text_primary, .fontSize = 12, .fontId = ZC_FONT_REGULAR });
                            }
                            CLAY(CLAY_IDI("ZCPresetDel", p), {
                                .layout = { .sizing = { CLAY_SIZING_FIXED(58), CLAY_SIZING_GROW(0) }, .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER } },
                                .backgroundColor = th->btn_bg, .cornerRadius = CLAY_CORNER_RADIUS(4),
                                .border = { .width = CLAY_BORDER_OUTSIDE(1), .color = th->text_accent_red }
                            }) {
                                CLAY_TEXT(CLAY_STRING("Delete"), { .textColor = th->text_accent_red, .fontSize = 11, .fontId = ZC_FONT_REGULAR });
                            }
                        }
                    }
                } else if (s_ui.open_modal == ZC_MODAL_SHORTCUTS) {
                    CLAY_TEXT(CLAY_STRING("Keyboard Shortcuts"), { .textColor = th->text_accent_blue, .fontSize = 16, .fontId = ZC_FONT_BOLD });
                    CLAY_TEXT(CLAY_STRING("Ctrl+O  Select Zuma Deluxe Game Folder"), { .textColor = th->text_primary, .fontSize = 12, .fontId = ZC_FONT_MONO_REGULAR });
                    CLAY_TEXT(CLAY_STRING("Ctrl+P  Patch Zuma Deluxe & Build APK"), { .textColor = th->text_primary, .fontSize = 12, .fontId = ZC_FONT_MONO_REGULAR });
                    CLAY_TEXT(CLAY_STRING("Ctrl+R  Restore Original Zuma.exe"), { .textColor = th->text_primary, .fontSize = 12, .fontId = ZC_FONT_MONO_REGULAR });
                    CLAY_TEXT(CLAY_STRING("Ctrl+L  Launch Patched Zuma Deluxe"), { .textColor = th->text_primary, .fontSize = 12, .fontId = ZC_FONT_MONO_REGULAR });
                    CLAY_TEXT(CLAY_STRING("Ctrl+T  Toggle Dark / Light Theme"), { .textColor = th->text_primary, .fontSize = 12, .fontId = ZC_FONT_MONO_REGULAR });
                } else if (s_ui.open_modal == ZC_MODAL_ABOUT) {
                    CLAY_TEXT(cs(s_ui.is_lite ? "About ZuCompleluxe Lite" : "About ZuCompleluxe"),
                              { .textColor = th->text_accent_blue, .fontSize = 16, .fontId = ZC_FONT_BOLD });
                    CLAY_TEXT(CLAY_STRING("Version: v0.8 (Android Native C / Clay Edition)"),
                              { .textColor = th->text_primary, .fontSize = 12, .fontId = ZC_FONT_REGULAR });
                    CLAY_TEXT(CLAY_STRING("Applies the authentic Windows PE binary patcher directly to Zuma.exe, supports Affinity blend modes and Animated WebP modules, and builds + installs Zuma Deluxe.apk on Android."),
                              { .textColor = th->text_secondary, .fontSize = 12, .fontId = ZC_FONT_REGULAR, .wrapMode = CLAY_TEXT_WRAP_WORDS });
                } else if (s_ui.open_modal == ZC_MODAL_GITHUB || s_ui.open_modal == ZC_MODAL_GITLAB) {
                    bool is_gl = (s_ui.open_modal == ZC_MODAL_GITLAB);
                    CLAY_TEXT(cs(is_gl ? "Connect to GitLab" : "Connect to GitHub"),
                              { .textColor = th->text_accent_blue, .fontSize = 16, .fontId = ZC_FONT_BOLD });
                    CLAY_TEXT(CLAY_STRING("Repository sync uses HTTPS Releases API without accessing external system Git credentials."),
                              { .textColor = th->text_secondary, .fontSize = 12, .fontId = ZC_FONT_REGULAR, .wrapMode = CLAY_TEXT_WRAP_WORDS });
                } else if (s_ui.open_modal == ZC_MODAL_UPDATES) {
                    CLAY_TEXT(CLAY_STRING("Check for Updates"), { .textColor = th->text_accent_blue, .fontSize = 16, .fontId = ZC_FONT_BOLD });
                    CLAY_TEXT(CLAY_STRING("Current local build: v0.8 Android (PE Patcher + Clay UI)."),
                              { .textColor = th->text_primary, .fontSize = 12, .fontId = ZC_FONT_REGULAR, .wrapMode = CLAY_TEXT_WRAP_WORDS });
                } else if (s_ui.open_modal == ZC_MODAL_COFFEE) {
                    CLAY_TEXT(CLAY_STRING("Buy Me a Coffee"), { .textColor = th->text_accent_blue, .fontSize = 16, .fontId = ZC_FONT_BOLD });
                    CLAY_TEXT(CLAY_STRING("Support ongoing ZuCompleluxe development & maintenance!"),
                              { .textColor = th->text_secondary, .fontSize = 12, .fontId = ZC_FONT_REGULAR, .wrapMode = CLAY_TEXT_WRAP_WORDS });
                    CLAY(CLAY_ID("ZCCoffeeOpenBtn"), {
                        .layout = {
                            .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(34) },
                            .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER }
                        },
                        .backgroundColor = th->text_accent_blue,
                        .cornerRadius = CLAY_CORNER_RADIUS(5)
                    }) {
                        CLAY_TEXT(CLAY_STRING("Open Support Page"), { .textColor = {255,255,255,255}, .fontSize = 12, .fontId = ZC_FONT_BOLD });
                    }
                }

                CLAY(CLAY_ID("ZCModalClose"), {
                    .layout = {
                        .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(34) },
                        .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER }
                    },
                    .backgroundColor = th->btn_bg,
                    .cornerRadius = CLAY_CORNER_RADIUS(5),
                    .border = { .width = CLAY_BORDER_OUTSIDE(1), .color = th->btn_border }
                }) {
                    CLAY_TEXT(CLAY_STRING("Close"), { .textColor = th->btn_text, .fontSize = 12, .fontId = ZC_FONT_BOLD });
                }
            }
        }
    }
}

void zc_patcher_app_draw_frame(float dt_sec) {
    pthread_mutex_lock(&s_lock);
    if (!s_ui.initialized) {
        pthread_mutex_unlock(&s_lock);
        return;
    }

    const zc_palette_t *th = pal();
    if (!zc_clay_gles_begin_frame(th->workspace_bg.r / 255.0f,
                                  th->workspace_bg.g / 255.0f,
                                  th->workspace_bg.b / 255.0f)) {
        pthread_mutex_unlock(&s_lock);
        return;
    }

    float lw = zc_clay_gles_logical_w();
    float lh = zc_clay_gles_logical_h();
    bool portrait = (lw < lh * 0.92f) || (lw < 760.0f);

    Clay_BeginLayout();

    CLAY(CLAY_ID("ZCRoot"), {
        .layout = {
            .layoutDirection = CLAY_TOP_TO_BOTTOM,
            .sizing = { CLAY_SIZING_FIXED(lw), CLAY_SIZING_FIXED(lh) }
        },
        .backgroundColor = th->workspace_bg
    }) {
        /* 1. Top Menu Bar (File / View / Settings / Help) */
        CLAY(CLAY_ID("ZCMenuBar"), {
            .layout = {
                .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(34) },
                .padding = { 10, 10, 0, 0 },
                .childGap = 6,
                .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
            },
            .backgroundColor = th->bar_bg,
            .border = { .width = { .bottom = 1 }, .color = th->bar_border }
        }) {
            const char *m_lbls[4] = { "File", "View", "Settings", "Help" };
            Clay_ElementId m_ids[4] = {
                CLAY_ID("ZCMenuBtnFile"), CLAY_ID("ZCMenuBtnView"),
                CLAY_ID("ZCMenuBtnSettings"), CLAY_ID("ZCMenuBtnHelp")
            };
            for (int m = 0; m < 4; ++m) {
                bool active = ((int)s_ui.open_menu == m + 1);
                CLAY(m_ids[m], {
                    .layout = {
                        .sizing = { CLAY_SIZING_FIT(48), CLAY_SIZING_FIXED(26) },
                        .padding = { 10, 10, 0, 0 },
                        .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER }
                    },
                    .backgroundColor = active ? th->btn_bg : (Clay_Color){0,0,0,0},
                    .cornerRadius = CLAY_CORNER_RADIUS(4)
                }) {
                    CLAY_TEXT(cs(m_lbls[m]), {
                        .textColor = active ? th->text_accent_blue : th->text_primary,
                        .fontSize = 13, .fontId = ZC_FONT_REGULAR
                    });
                }
            }
        }

        /* 2. Sub-Toolbar: Segmented Switch (Patch-Only | Full-Game) + Theme Toggle */
        CLAY(CLAY_ID("ZCToolbar"), {
            .layout = {
                .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(42) },
                .padding = { 12, 12, 0, 0 },
                .childGap = 8,
                .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
            },
            .backgroundColor = th->bar_bg,
            .border = { .width = { .bottom = 1 }, .color = th->bar_border }
        }) {
            CLAY(CLAY_ID("ZCSegWrap"), {
                .layout = {
                    .sizing = { CLAY_SIZING_FIT(200), CLAY_SIZING_FIXED(32) },
                    .childGap = 2
                },
                .backgroundColor = th->workspace_bg,
                .cornerRadius = CLAY_CORNER_RADIUS(6),
                .border = { .width = CLAY_BORDER_OUTSIDE(1), .color = th->card_border }
            }) {
                bool p_on = !s_ui.full_game_mode;
                bool f_on = s_ui.full_game_mode;
                CLAY(CLAY_ID("ZCSegPatchOnly"), {
                    .layout = {
                        .sizing = { CLAY_SIZING_FIXED(104), CLAY_SIZING_GROW(0) },
                        .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER }
                    },
                    .backgroundColor = p_on ? th->card_bg : (Clay_Color){0,0,0,0},
                    .cornerRadius = CLAY_CORNER_RADIUS(5),
                    .border = p_on ? (Clay_BorderElementConfig){ .width = CLAY_BORDER_OUTSIDE(1), .color = th->text_accent_blue }
                                   : (Clay_BorderElementConfig){0}
                }) {
                    CLAY_TEXT(CLAY_STRING("Patch-Only"), {
                        .textColor = p_on ? th->text_accent_blue : th->text_secondary,
                        .fontSize = 12, .fontId = p_on ? ZC_FONT_BOLD : ZC_FONT_REGULAR
                    });
                }
                CLAY(CLAY_ID("ZCSegFullGame"), {
                    .layout = {
                        .sizing = { CLAY_SIZING_FIXED(104), CLAY_SIZING_GROW(0) },
                        .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER }
                    },
                    .backgroundColor = f_on ? th->card_bg : (Clay_Color){0,0,0,0},
                    .cornerRadius = CLAY_CORNER_RADIUS(5),
                    .border = f_on ? (Clay_BorderElementConfig){ .width = CLAY_BORDER_OUTSIDE(1), .color = th->text_accent_blue }
                                   : (Clay_BorderElementConfig){0}
                }) {
                    CLAY_TEXT(CLAY_STRING("Full-Game"), {
                        .textColor = f_on ? th->text_accent_blue : th->text_secondary,
                        .fontSize = 12, .fontId = f_on ? ZC_FONT_BOLD : ZC_FONT_REGULAR
                    });
                }
            }
            CLAY(CLAY_ID("ZCTbSp"), { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(1) } } }) {}
            CLAY(CLAY_ID("ZCBtnTheme"), {
                .layout = {
                    .sizing = { CLAY_SIZING_FIT(88), CLAY_SIZING_FIXED(32) },
                    .padding = { 10, 10, 0, 0 },
                    .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER }
                },
                .backgroundColor = th->btn_bg,
                .cornerRadius = CLAY_CORNER_RADIUS(5),
                .border = { .width = CLAY_BORDER_OUTSIDE(1), .color = th->btn_border }
            }) {
                CLAY_TEXT(cs(s_ui.theme == ZC_THEME_DARK ? "Light Theme" : "Dark Theme"), {
                    .textColor = th->btn_text, .fontSize = 12, .fontId = ZC_FONT_REGULAR
                });
            }
        }

        /* 3. Header Banner (Matches Windows ZuCompleluxe header) */
        CLAY(CLAY_ID("ZCHeader"), {
            .layout = {
                .layoutDirection = CLAY_TOP_TO_BOTTOM,
                .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(38) },
                .padding = { 12, 12, 6, 4 },
                .childGap = 2
            }
        }) {
            CLAY(CLAY_ID("ZCHdrTitleRow"), {
                .layout = {
                    .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(20) },
                    .childGap = 8,
                    .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
                }
            }) {
                CLAY_TEXT(cs(s_ui.is_lite ? "ZuCompleluxe Lite" : "ZuCompleluxe"), {
                    .textColor = th->text_primary, .fontSize = 15, .fontId = ZC_FONT_BOLD
                });
                CLAY(CLAY_ID("ZCVerBadge"), {
                    .layout = {
                        .sizing = { CLAY_SIZING_FIT(40), CLAY_SIZING_FIXED(18) },
                        .padding = { 6, 6, 0, 0 },
                        .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER }
                    },
                    .backgroundColor = th->btn_bg,
                    .cornerRadius = CLAY_CORNER_RADIUS(4),
                    .border = { .width = CLAY_BORDER_OUTSIDE(1), .color = th->card_border }
                }) {
                    CLAY_TEXT(CLAY_STRING("v0.8"), {
                        .textColor = th->text_accent_blue, .fontSize = 11, .fontId = ZC_FONT_MONO_BOLD
                    });
                }
            }
            CLAY_TEXT(CLAY_STRING("Zuma Deluxe Modding & Expansion Patcher"), {
                .textColor = th->text_secondary, .fontSize = 11, .fontId = ZC_FONT_REGULAR
            });
        }

        /* Permission Warning Bar if Android Files / Install Unknown Apps not yet granted */
        if (!s_ui.has_all_files_perm || !s_ui.has_install_perm) {
            snprintf(s_ui.str_perm_banner, sizeof(s_ui.str_perm_banner),
                     !s_ui.has_all_files_perm
                         ? "Storage access required: tap Grant Permissions to enable All Files Access."
                         : "Package install permission required: tap Grant Permissions for Install Unknown Apps.");
            CLAY(CLAY_ID("ZCPermBar"), {
                .layout = {
                    .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(34) },
                    .padding = { 12, 12, 4, 4 },
                    .childGap = 8,
                    .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
                },
                .backgroundColor = th->bar_bg
            }) {
                CLAY(CLAY_ID("ZCPermTxtWrap"), {
                    .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(0) } }
                }) {
                    CLAY_TEXT(cs(s_ui.str_perm_banner), {
                        .textColor = th->text_accent_amber, .fontSize = 11, .fontId = ZC_FONT_REGULAR,
                        .wrapMode = CLAY_TEXT_WRAP_WORDS
                    });
                }
                CLAY(CLAY_ID("ZCBtnGrantPerm"), {
                    .layout = {
                        .sizing = { CLAY_SIZING_FIT(128), CLAY_SIZING_FIXED(28) },
                        .padding = { 10, 10, 0, 0 },
                        .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER }
                    },
                    .backgroundColor = th->text_accent_amber,
                    .cornerRadius = CLAY_CORNER_RADIUS(4)
                }) {
                    CLAY_TEXT(CLAY_STRING("Grant Permissions"), {
                        .textColor = { 20, 22, 26, 255 }, .fontSize = 11, .fontId = ZC_FONT_BOLD
                    });
                }
            }
        }

        /* 4. Main Workspace (Scrollable vertically in Portrait; Side-by-Side in Landscape) */
        CLAY(CLAY_ID("ZCRootScroll"), {
            .layout = {
                .layoutDirection = portrait ? CLAY_TOP_TO_BOTTOM : CLAY_LEFT_TO_RIGHT,
                .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0) },
                .padding = { 12, 12, 6, 8 },
                .childGap = 10
            },
            .clip = { .vertical = portrait, .childOffset = { 0, portrait ? -s_ui.root_scroll_y : 0.0f } }
        }) {
            build_config_card(portrait);
            build_console_card(portrait);
        }

        /* 5. Footer Status + Action Buttons */
        Clay_Color led_col = (s_ui.status_led == 1) ? th->text_accent_green :
                             (s_ui.status_led == 2) ? th->text_accent_blue :
                             (s_ui.status_led == 3) ? th->text_accent_red : th->text_dim;
        CLAY(CLAY_ID("ZCFooter"), {
            .layout = {
                .layoutDirection = portrait ? CLAY_TOP_TO_BOTTOM : CLAY_LEFT_TO_RIGHT,
                .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(50) },
                .padding = { 12, 12, 8, 10 },
                .childGap = 8,
                .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
            },
            .backgroundColor = th->bar_bg,
            .border = { .width = { .top = 1 }, .color = th->bar_border }
        }) {
            CLAY(CLAY_ID("ZCStatusArea"), {
                .layout = {
                    .sizing = { portrait ? CLAY_SIZING_GROW(0) : CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(20) },
                    .childGap = 8,
                    .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
                }
            }) {
                CLAY(CLAY_ID("ZCStatusLed"), {
                    .layout = { .sizing = { CLAY_SIZING_FIXED(10), CLAY_SIZING_FIXED(10) } },
                    .backgroundColor = led_col,
                    .cornerRadius = CLAY_CORNER_RADIUS(5)
                }) {}
                CLAY_TEXT(cs(s_ui.status_text), {
                    .textColor = th->text_secondary, .fontSize = 12, .fontId = ZC_FONT_REGULAR,
                    .wrapMode = CLAY_TEXT_WRAP_WORDS
                });
            }

            CLAY(CLAY_ID("ZCFootBtns"), {
                .layout = {
                    .sizing = { portrait ? CLAY_SIZING_GROW(0) : CLAY_SIZING_FIT(380), CLAY_SIZING_FIXED(38) },
                    .childGap = 8,
                    .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }
                }
            }) {
                CLAY(CLAY_ID("ZCBtnRestore"), {
                    .layout = {
                        .sizing = { portrait ? CLAY_SIZING_GROW(0) : CLAY_SIZING_FIT(118), CLAY_SIZING_GROW(0) },
                        .padding = { 10, 10, 0, 0 },
                        .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER }
                    },
                    .backgroundColor = th->btn_bg,
                    .cornerRadius = CLAY_CORNER_RADIUS(6),
                    .border = { .width = CLAY_BORDER_OUTSIDE(1), .color = th->btn_border }
                }) {
                    CLAY_TEXT(CLAY_STRING("Restore Original"), {
                        .textColor = s_ui.busy ? th->text_dim : th->btn_text, .fontSize = 12, .fontId = ZC_FONT_REGULAR
                    });
                }
                CLAY(CLAY_ID("ZCBtnLaunch"), {
                    .layout = {
                        .sizing = { portrait ? CLAY_SIZING_GROW(0) : CLAY_SIZING_FIT(108), CLAY_SIZING_GROW(0) },
                        .padding = { 10, 10, 0, 0 },
                        .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER }
                    },
                    .backgroundColor = th->btn_bg,
                    .cornerRadius = CLAY_CORNER_RADIUS(6),
                    .border = { .width = CLAY_BORDER_OUTSIDE(1), .color = th->text_accent_green }
                }) {
                    CLAY_TEXT(CLAY_STRING("Launch Game"), {
                        .textColor = th->text_accent_green, .fontSize = 12, .fontId = ZC_FONT_BOLD
                    });
                }
                CLAY(CLAY_ID("ZCBtnPatch"), {
                    .layout = {
                        .sizing = { portrait ? CLAY_SIZING_GROW(0) : CLAY_SIZING_FIT(148), CLAY_SIZING_GROW(0) },
                        .padding = { 12, 12, 0, 0 },
                        .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER }
                    },
                    .backgroundColor = s_ui.busy ? th->btn_bg : th->text_accent_blue,
                    .cornerRadius = CLAY_CORNER_RADIUS(6)
                }) {
                    CLAY_TEXT(cs(s_ui.busy ? "Patching..." : "Patch Zuma Deluxe"), {
                        .textColor = s_ui.busy ? th->text_dim : (Clay_Color){ 18, 22, 28, 255 },
                        .fontSize = 12, .fontId = ZC_FONT_BOLD
                    });
                }
            }
        }
    }

    build_floating_menus_and_modals();

    Clay_RenderCommandArray cmds = Clay_EndLayout(dt_sec > 0.0f ? dt_sec : 0.016f);

    Clay_ScrollContainerData csd = Clay_GetScrollContainerData(CLAY_ID("ZCCompBox"));
    if (csd.found) {
        s_ui.comp_view_h    = csd.scrollContainerDimensions.height;
        s_ui.comp_content_h = csd.contentDimensions.height;
    }
    Clay_ScrollContainerData lsd = Clay_GetScrollContainerData(CLAY_ID("ZCConsoleBox"));
    if (lsd.found) {
        s_ui.console_view_h    = lsd.scrollContainerDimensions.height;
        s_ui.console_content_h = lsd.contentDimensions.height;
    }
    if (portrait) {
        Clay_ScrollContainerData rsd = Clay_GetScrollContainerData(CLAY_ID("ZCRootScroll"));
        if (rsd.found) {
            s_ui.root_view_h    = rsd.scrollContainerDimensions.height;
            s_ui.root_content_h = rsd.contentDimensions.height;
        }
    } else {
        s_ui.root_view_h    = 0.0f;
        s_ui.root_content_h = 0.0f;
        s_ui.root_scroll_y  = 0.0f;
    }
    clamp_scrolls_unlocked();

    zc_pending_action_t act;
    memset(&act, 0, sizeof(act));
    if (s_ui.has_pending_click) {
        s_ui.has_pending_click = false;
        dispatch_click_unlocked(s_ui.click_lx, s_ui.click_ly, &act);
    }

    zc_clay_gles_render_commands(cmds);
    zc_clay_gles_end_frame();
    zc_patcher_host_cbs_t cbs_copy = s_ui.cbs;
    pthread_mutex_unlock(&s_lock);

    /* Invoke host Android callbacks outside s_lock to prevent mutex self-deadlock / ANR */
    switch (act.kind) {
        case ZC_ACT_BROWSE:
            if (cbs_copy.on_browse_folder) cbs_copy.on_browse_folder();
            break;
        case ZC_ACT_TEXT_EDIT:
            if (cbs_copy.on_request_text_edit) {
                cbs_copy.on_request_text_edit(act.target_id, act.title, act.init_val, act.numeric);
            }
            break;
        case ZC_ACT_PATCH:
            if (cbs_copy.on_start_patch) cbs_copy.on_start_patch();
            break;
        case ZC_ACT_RESTORE:
            if (cbs_copy.on_start_restore) cbs_copy.on_start_restore();
            break;
        case ZC_ACT_LAUNCH:
            if (cbs_copy.on_launch_game) cbs_copy.on_launch_game();
            break;
        case ZC_ACT_PERMS:
            if (cbs_copy.on_request_permissions) cbs_copy.on_request_permissions();
            break;
        case ZC_ACT_OPEN_URL:
            if (cbs_copy.on_open_url) cbs_copy.on_open_url(act.url);
            break;
        case ZC_ACT_EXIT:
            if (cbs_copy.on_exit_app) cbs_copy.on_exit_app();
            break;
        default:
            break;
    }
}
