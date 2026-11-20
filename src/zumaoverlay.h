/* zumaoverlay.h - Companion Multi-Layer Stacked Overlay Engine for Zuma Deluxe
 *
 * Searches <image>_overlay (or _overlay1), plus stacked <image>_overlay2,
 * _overlay3, ... for ANY game image, loading via game image hierarchy and
 * applying 33 Affinity blend modes configured in properties/overlay.xml via
 * zumablends.dll.
 */
#ifndef ZUMAOVERLAY_H
#define ZUMAOVERLAY_H

#ifdef ZOV_BUILD
#  define ZOV_API __declspec(dllexport)
#else
#  define ZOV_API __declspec(dllimport)
#endif

#ifdef __cplusplus
extern "C" {
#endif

int  ZOV_API __cdecl   ZOV_IsActive(void);
void ZOV_API __stdcall ZOV_DrawAttached(void *g, void *parent_img, int x, int y, const void *dst_rect, const void *src_rect);

#ifdef __cplusplus
}
#endif

#endif /* ZUMAOVERLAY_H */
