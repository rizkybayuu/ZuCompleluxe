/* zumawebpplayer.h - Universal Animated WebP Playback Engine for Zuma Deluxe
 *
 * Drives ALL multi-frame animated .webp assets detected across the game:
 *   - UI screens, menus, buttons, dialogs, and overlays (WidgetManager::DrawScreen AOB hook)
 *   - Level backgrounds (ZWP_PreDraw, opaque flat canvas)
 *   - Multi-layer sprites & cutouts 0..20 via zumapriority.dll (ZWP_AnimateSprites)
 */
#ifndef ZUMAWEBPPLAYER_H
#define ZUMAWEBPPLAYER_H
#include <stdint.h>

#ifdef ZWP_BUILD
#  define ZWP_API __declspec(dllexport)
#else
#  define ZWP_API __declspec(dllimport)
#endif

#ifdef __cplusplus
extern "C" {
#endif

int  ZWP_API __cdecl ZWP_IsActive(void);
void ZWP_API __cdecl ZWP_SetGlobalEnabled(int enabled);
int  ZWP_API __cdecl ZWP_IsGlobalEnabled(void);
void ZWP_API __cdecl ZWP_PreDraw(void *level_ptr, void *dd_image);
void ZWP_API __cdecl ZWP_AnimateSprites(void *level_ptr);
void ZWP_API __cdecl ZWP_NotifyDrawn(void *dd_img);

/* Frame-sync interop for zumatransition.dll (matches by image stem or basename, case-insensitive) */
int  ZWP_API __cdecl ZWP_GetSlotInfo(const char *stem, uint32_t *out_cur_frame, uint32_t *out_total_frames, void **out_dd_img);
int  ZWP_API __cdecl ZWP_SetSlotFrame(const char *stem, uint32_t frame_idx, int prefetch_next);
int  ZWP_API __cdecl ZWP_SetSlotPaused(const char *stem, int paused);

#ifdef __cplusplus
}
#endif

#endif /* ZUMAWEBPPLAYER_H */
