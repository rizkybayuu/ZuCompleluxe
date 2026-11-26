#ifndef ZC_PATCHER_CLAY_APP_H
#define ZC_PATCHER_CLAY_APP_H

#include "zc_comp_metas.h"
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*zc_action_callback_fn)(void);

typedef enum {
    ZC_THEME_DARK = 0,
    ZC_THEME_LIGHT = 1
} zc_theme_mode_t;

typedef enum {
    ZC_RES_640x480 = 0,
    ZC_RES_1200x675 = 1,
    ZC_RES_CUSTOM = 2
} zc_res_preset_t;

typedef enum {
    ZC_OPEN_MENU_NONE = 0,
    ZC_OPEN_MENU_FILE,
    ZC_OPEN_MENU_VIEW,
    ZC_OPEN_MENU_SETTINGS,
    ZC_OPEN_MENU_HELP
} zc_open_menu_t;

typedef enum {
    ZC_DROPDOWN_NONE = 0,
    ZC_DROPDOWN_RES,
    ZC_DROPDOWN_SPHERES
} zc_dropdown_t;

typedef enum {
    ZC_MODAL_NONE = 0,
    ZC_MODAL_PREFERENCES,
    ZC_MODAL_PRESETS,
    ZC_MODAL_SHORTCUTS,
    ZC_MODAL_ABOUT,
    ZC_MODAL_GITHUB,
    ZC_MODAL_GITLAB,
    ZC_MODAL_UPDATES,
    ZC_MODAL_COFFEE
} zc_modal_t;

typedef enum {
    ZC_TEXT_TARGET_NONE = 0,
    ZC_TEXT_TARGET_DIR = 1,
    ZC_TEXT_TARGET_RES_W = 2,
    ZC_TEXT_TARGET_RES_H = 3,
    ZC_TEXT_TARGET_PRESET_NAME = 4,
    ZC_TEXT_TARGET_APP_NAME = 5
} zc_text_target_t;

/* Bridge callbacks invoked cleanly inside PatcherActivity / JNI */
typedef struct {
    void (*on_browse_folder)(void);
    void (*on_request_text_edit)(int target_id, const char *title, const char *initial_value, bool numeric_only);
    void (*on_start_patch)(void);
    void (*on_start_restore)(void);
    void (*on_launch_game)(void);
    void (*on_request_permissions)(void);
    void (*on_open_url)(const char *url);
    void (*on_exit_app)(void);
} zc_patcher_host_cbs_t;

void zc_patcher_app_init(bool is_lite, const char *config_dir, const char *default_dir,
                         const zc_patcher_host_cbs_t *cbs);
void zc_patcher_app_set_permissions(bool has_all_files, bool has_install_unknown);
void zc_patcher_app_set_folder(const char *dir_path);
void zc_patcher_app_apply_text_edit(int target_id, const char *text);
void zc_patcher_app_set_busy(bool busy, const char *status_text);
void zc_patcher_app_set_status(int led_kind, const char *status_text); /* 0=neutral, 1=green, 2=blue, 3=red */
void zc_patcher_app_log(const char *line);
void zc_patcher_app_clear_log(void);

/* Snapshot current patch options for background worker */
bool zc_patcher_app_is_full_game_mode(void);
void zc_patcher_app_get_app_name(char *out_name, size_t out_sz);
void zc_patcher_app_sync_target_conf(void);
void zc_patcher_app_get_patch_params(
    char *out_dir, size_t dir_sz,
    bool *out_is_lite,
    bool *out_full_game_mode,
    bool *out_official_spheres,
    int  *out_w,
    int  *out_h,
    bool out_comp_checked[ZC_COMP_COUNT]
);

/* Touch / pointer input in physical surface pixels */
void zc_patcher_app_on_touch(int action, float px_x, float px_y); /* action: 0=down, 1=up, 2=move, 3=cancel */
void zc_patcher_app_on_scroll(float px_x, float px_y, float dx, float dy);
bool zc_patcher_app_on_back_pressed(void);

/* Render one frame via zc_clay_gles */
void zc_patcher_app_draw_frame(float dt_sec);

#ifdef __cplusplus
}
#endif

#endif /* ZC_PATCHER_CLAY_APP_H */
