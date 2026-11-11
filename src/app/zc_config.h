#ifndef ZC_CONFIG_H
#define ZC_CONFIG_H

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif

#include <windows.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    ZC_THEME_PREF_LIGHT = 0,
    ZC_THEME_PREF_DARK = 1,
    ZC_THEME_PREF_SYSTEM = 2
} zc_theme_pref_t;

typedef enum {
    ZC_AUTO_UPDATE_DISABLED = 0,
    ZC_AUTO_UPDATE_ASK = 1,
    ZC_AUTO_UPDATE_SILENT = 2
} zc_auto_update_mode_t;

extern zc_theme_pref_t g_zc_theme_pref;
extern zc_auto_update_mode_t g_zc_auto_update_mode;

bool is_system_dark_mode(void);
void update_window_theme_attributes(HWND hwnd, bool is_dark);
void apply_control_dark_mode(HWND hwnd_ctrl, bool is_dark);
void load_zc_config(bool is_lite);
void save_zc_config(bool is_lite);
void apply_zc_theme_preference(HWND hwnd, zc_theme_pref_t pref);
void toggle_zc_theme(HWND hwnd);

#ifdef __cplusplus
}
#endif

#endif /* ZC_CONFIG_H */
