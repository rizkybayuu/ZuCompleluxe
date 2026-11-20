/* zumatransition.h - Animated WebP Screen Transition Engine for Zuma Deluxe
 *
 * Modular hybrid sidecar DLL (Full Edition):
 *   - Reads declarative routes from properties/transitions.xml
 *   - Intercepts ZumaApp screen switchers via 100% AOB trampoline hooks
 *   - Drives checkpoint-synchronized Hybrid Time-Warp playback (smooth C1/C2
 *     velocity curve starting and landing at 1.0x) with nearest-frame mapping
 *   - Syncs source/destination looping WebP slots via zumawebpplayer.dll
 *   - Automatically falls back to instant vanilla transitions when no .webp
 *     asset exists on disk for a route
 */
#ifndef ZUMATRANSITION_H
#define ZUMATRANSITION_H

#ifdef ZTR_BUILD
#  define ZTR_API __declspec(dllexport)
#else
#  define ZTR_API __declspec(dllimport)
#endif

#ifdef __cplusplus
extern "C" {
#endif

int ZTR_API __cdecl ZTR_IsActive(void);
int ZTR_API __cdecl ZTR_IsTransitioning(void);

#ifdef __cplusplus
}
#endif

#endif /* ZUMATRANSITION_H */
