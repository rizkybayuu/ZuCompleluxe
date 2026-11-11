#include "zc_config.h"
#include "zc_clay_ui.h"
#include <shlobj.h>
#include <dwmapi.h>
#include <uxtheme.h>
#include <stdio.h>
#include <stdlib.h>

zc_theme_pref_t g_zc_theme_pref = ZC_THEME_PREF_SYSTEM;
zc_auto_update_mode_t g_zc_auto_update_mode = ZC_AUTO_UPDATE_ASK;

typedef enum {
    AppMode_Default = 0,
    AppMode_AllowDark = 1,
    AppMode_ForceDark = 2,
    AppMode_ForceLight = 3,
    AppMode_Max = 4
} PreferredAppMode;

typedef PreferredAppMode(WINAPI *pfnSetPreferredAppMode)(PreferredAppMode appMode);
typedef void(WINAPI *pfnFlushMenuThemes)(void);

bool is_system_dark_mode(void) {
    HKEY hKey;
    DWORD value = 1;
    DWORD size = sizeof(value);
    if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        RegQueryValueExA(hKey, "AppsUseLightTheme", NULL, NULL, (LPBYTE)&value, &size);
        RegCloseKey(hKey);
    }
    return (value == 0);
}

void update_window_theme_attributes(HWND hwnd, bool is_dark) {
    if (!hwnd || !IsWindow(hwnd)) return;
    static bool s_updating_attr = false;
    if (s_updating_attr) return;
    s_updating_attr = true;

    BOOL dwm_dark = is_dark ? TRUE : FALSE;
    DwmSetWindowAttribute(hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dwm_dark, sizeof(dwm_dark));
    DwmSetWindowAttribute(hwnd, 19 /* DWMWA_USE_IMMERSIVE_DARK_MODE_BEFORE_20H1 */, &dwm_dark, sizeof(dwm_dark));

    /* Small clean rounded corners and borders (Exact parity with ZuPather) */
    COLORREF border_col = is_dark ? RGB(55, 65, 82) : RGB(180, 190, 205);
    DwmSetWindowAttribute(hwnd, 34 /* DWMWA_BORDER_COLOR */, &border_col, sizeof(border_col));
    DWORD corner_pref = 3; /* DWMWCP_ROUNDSMALL */
    DwmSetWindowAttribute(hwnd, 33 /* DWMWA_WINDOW_CORNER_PREFERENCE */, &corner_pref, sizeof(corner_pref));

    HMODULE hUxTheme = GetModuleHandleA("uxtheme.dll");
    if (!hUxTheme) hUxTheme = LoadLibraryA("uxtheme.dll");
    if (hUxTheme) {
        typedef BOOL (WINAPI *pfnAllowDarkModeForWindow)(HWND, BOOL);
        pfnAllowDarkModeForWindow pAllowDarkModeForWindow = (pfnAllowDarkModeForWindow)(void*)GetProcAddress(hUxTheme, MAKEINTRESOURCEA(133));
        if (pAllowDarkModeForWindow) {
            pAllowDarkModeForWindow(hwnd, dwm_dark);
        }

        pfnSetPreferredAppMode pSetPreferredAppMode = (pfnSetPreferredAppMode)(void*)GetProcAddress(hUxTheme, MAKEINTRESOURCEA(135));
        pfnFlushMenuThemes pFlushMenuThemes = (pfnFlushMenuThemes)(void*)GetProcAddress(hUxTheme, MAKEINTRESOURCEA(136));
        if (pSetPreferredAppMode) {
            pSetPreferredAppMode(is_dark ? AppMode_ForceDark : AppMode_ForceLight);
        }
        if (pFlushMenuThemes) {
            pFlushMenuThemes();
        }
    }

    DrawMenuBar(hwnd);
    s_updating_attr = false;
}

void apply_control_dark_mode(HWND hwnd_ctrl, bool is_dark) {
    if (!hwnd_ctrl || !IsWindow(hwnd_ctrl)) return;
    BOOL dwm_dark = is_dark ? TRUE : FALSE;
    DwmSetWindowAttribute(hwnd_ctrl, 20, &dwm_dark, sizeof(dwm_dark));
    DwmSetWindowAttribute(hwnd_ctrl, 19, &dwm_dark, sizeof(dwm_dark));

    HMODULE hUxTheme = GetModuleHandleA("uxtheme.dll");
    if (!hUxTheme) hUxTheme = LoadLibraryA("uxtheme.dll");
    if (hUxTheme) {
        typedef BOOL (WINAPI *pfnAllowDarkModeForWindow)(HWND, BOOL);
        pfnAllowDarkModeForWindow pAllowDarkModeForWindow = (pfnAllowDarkModeForWindow)(void*)GetProcAddress(hUxTheme, MAKEINTRESOURCEA(133));
        if (pAllowDarkModeForWindow) {
            pAllowDarkModeForWindow(hwnd_ctrl, dwm_dark);
        }
    }
    SetWindowTheme(hwnd_ctrl, is_dark ? L"DarkMode_Explorer" : L"Explorer", NULL);
}

static void get_config_ini_path(bool is_lite, char *out_path, size_t sz) {
    char appdata[MAX_PATH];
    const char *folder_name = is_lite ? "ZuCompleluxe-lite" : "ZuCompleluxe";
    if (SUCCEEDED(SHGetFolderPathA(NULL, CSIDL_APPDATA, NULL, 0, appdata))) {
        char dir[MAX_PATH];
        snprintf(dir, sizeof(dir), "%s\\%s", appdata, folder_name);
        CreateDirectoryA(dir, NULL);
        snprintf(out_path, sz, "%s\\%s\\config.ini", appdata, folder_name);
    } else {
        snprintf(out_path, sz, "config.ini");
    }
}

void load_zc_config(bool is_lite) {
    char ini_path[MAX_PATH] = {0};
    get_config_ini_path(is_lite, ini_path, sizeof(ini_path));

    char theme_buf[32] = {0};
    GetPrivateProfileStringA("Preferences", "Theme", "system", theme_buf, sizeof(theme_buf), ini_path);
    if (_stricmp(theme_buf, "dark") == 0) {
        g_zc_theme_pref = ZC_THEME_PREF_DARK;
    } else if (_stricmp(theme_buf, "light") == 0) {
        g_zc_theme_pref = ZC_THEME_PREF_LIGHT;
    } else {
        g_zc_theme_pref = ZC_THEME_PREF_SYSTEM;
    }

    g_zc_auto_update_mode = (zc_auto_update_mode_t)GetPrivateProfileIntA("Preferences", "AutoUpdateMode", (int)ZC_AUTO_UPDATE_ASK, ini_path);
    if (g_zc_auto_update_mode < 0 || g_zc_auto_update_mode > 2) {
        g_zc_auto_update_mode = ZC_AUTO_UPDATE_ASK;
    }

    char last_dir[MAX_PATH] = {0};
    GetPrivateProfileStringA("Zuma", "RootDir", "", last_dir, sizeof(last_dir), ini_path);
    if (last_dir[0] && GetFileAttributesA(last_dir) != INVALID_FILE_ATTRIBUTES) {
        strncpy(g_ui_state.zuma_dir, last_dir, sizeof(g_ui_state.zuma_dir) - 1);
    }

    int saved_w = GetPrivateProfileIntA("Zuma", "Width", 0, ini_path);
    int saved_h = GetPrivateProfileIntA("Zuma", "Height", 0, ini_path);
    if (saved_w >= 480 && saved_h >= 320) {
        g_ui_state.custom_w = saved_w;
        g_ui_state.custom_h = saved_h;
        if (saved_w == 640 && saved_h == 480) g_ui_state.res_preset = ZC_RES_PRESET_640x480;
        else if (saved_w == 1200 && saved_h == 675) g_ui_state.res_preset = ZC_RES_PRESET_1200x675;
        else g_ui_state.res_preset = ZC_RES_PRESET_CUSTOM;
    }

    g_ui_state.full_game_mode = (GetPrivateProfileIntA("Zuma", "FullGameMode", 0, ini_path) != 0);
}

void save_zc_config(bool is_lite) {
    char ini_path[MAX_PATH] = {0};
    get_config_ini_path(is_lite, ini_path, sizeof(ini_path));

    const char *pref_str = "system";
    if (g_zc_theme_pref == ZC_THEME_PREF_DARK) pref_str = "dark";
    else if (g_zc_theme_pref == ZC_THEME_PREF_LIGHT) pref_str = "light";

    WritePrivateProfileStringA("Preferences", "Theme", pref_str, ini_path);

    char auto_upd_buf[16];
    snprintf(auto_upd_buf, sizeof(auto_upd_buf), "%d", (int)g_zc_auto_update_mode);
    WritePrivateProfileStringA("Preferences", "AutoUpdateMode", auto_upd_buf, ini_path);

    if (g_ui_state.zuma_dir[0]) {
        WritePrivateProfileStringA("Zuma", "RootDir", g_ui_state.zuma_dir, ini_path);
    }

    char num_buf[32];
    snprintf(num_buf, sizeof(num_buf), "%d", g_ui_state.custom_w);
    WritePrivateProfileStringA("Zuma", "Width", num_buf, ini_path);
    snprintf(num_buf, sizeof(num_buf), "%d", g_ui_state.custom_h);
    WritePrivateProfileStringA("Zuma", "Height", num_buf, ini_path);

    WritePrivateProfileStringA("Zuma", "FullGameMode", g_ui_state.full_game_mode ? "1" : "0", ini_path);

    WritePrivateProfileStringA(NULL, NULL, NULL, ini_path); /* Flush cache to disk */
}

void apply_zc_theme_preference(HWND hwnd, zc_theme_pref_t pref) {
    static bool s_applying_theme = false;
    if (s_applying_theme) return;
    s_applying_theme = true;

    g_zc_theme_pref = pref;
    bool is_dark = false;
    if (pref == ZC_THEME_PREF_SYSTEM) {
        is_dark = is_system_dark_mode();
    } else {
        is_dark = (pref == ZC_THEME_PREF_DARK);
    }

    zc_ui_set_theme(is_dark ? ZC_THEME_DARK : ZC_THEME_LIGHT);

    if (hwnd && IsWindow(hwnd)) {
        update_window_theme_attributes(hwnd, is_dark);
        InvalidateRect(hwnd, NULL, FALSE);
    }

    s_applying_theme = false;
}

void toggle_zc_theme(HWND hwnd) {
    bool curr_dark = (g_ui_state.theme == ZC_THEME_DARK);
    apply_zc_theme_preference(hwnd, curr_dark ? ZC_THEME_PREF_LIGHT : ZC_THEME_PREF_DARK);
}
