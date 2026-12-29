/* zumawebploader.h - Universal WebP & Hierarchy Image Loader for Zuma Deluxe
 *
 * Priority hierarchy across ALL game assets (levels/, images/, imagescustomres/):
 *   .webp -> .png -> .jpg -> .gif
 * Enforces directory precedence (imagescustomres/ checked across all extensions
 * before falling back to images/) and protects native RGBA WebP alpha against
 * legacy _alpha.gif / alphagrid overrides.
 */
#ifndef ZUMAWEBPLOADER_H
#define ZUMAWEBPLOADER_H

#include <stdint.h>
#include <stddef.h>

#define ZWL_API_VERSION 1

#ifdef ZWL_BUILD
#  define ZWL_API __declspec(dllexport)
#else
#  define ZWL_API __declspec(dllimport)
#endif

typedef struct ZWL_ImageInfo {
    const void *dd_img;
    char        req_name[260];
    char        canon_stem[260];
    char        resolved_path[300];
    int         is_webp;
    int         frame_count;
    int         width;
    int         height;
} ZWL_ImageInfo;

#define ZWL_EVT_LOADED    1
#define ZWL_EVT_DESTROYED 2

typedef void (__stdcall *ZWL_EventCallback)(int event_type, const ZWL_ImageInfo *info, void *userdata);

#ifdef __cplusplus
extern "C" {
#endif

int    ZWL_API __cdecl   ZWL_IsActive(void);
void * ZWL_API __cdecl   ZWL_LoadImage(const uint8_t *msvc_str, char allow_alpha);
int    ZWL_API __stdcall ZWL_ResolvePath(const char *req_name, char *out_path, size_t cap, int *out_is_webp, char *out_canon_stem, size_t stem_cap);
int    ZWL_API __stdcall ZWL_QueryByImage(const void *dd_img, ZWL_ImageInfo *out_info);
int    ZWL_API __stdcall ZWL_Subscribe(ZWL_EventCallback cb, void *userdata);
void   ZWL_API __stdcall ZWL_Unsubscribe(ZWL_EventCallback cb, void *userdata);
void   ZWL_API __cdecl   ZWL_PushBypassCustomres(void);
void   ZWL_API __cdecl   ZWL_PopBypassCustomres(void);

#ifdef __cplusplus
}
#endif

#endif /* ZUMAWEBPLOADER_H */
