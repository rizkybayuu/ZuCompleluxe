/* zumawebp_player.h - Time-based animated WebP player (portable, independent of windows.h). */
#ifndef WEBP_PLAYER_H
#define WEBP_PLAYER_H
#include <stdint.h>

typedef struct WebpPlayer WebpPlayer;

/* Open file. Returns NULL on failure (file not found / not WebP / invalid animation). */
WebpPlayer *wp_open(const char *path);
void        wp_close(WebpPlayer *p);
/* Reason for last wp_open failure (for logging). */
const char *wp_last_error(void);

int         wp_width(const WebpPlayer *p);
int         wp_height(const WebpPlayer *p);
uint32_t    wp_frame_count(const WebpPlayer *p);

/* Advance to time now_ms (any monotonic clock, e.g. GetTickCount()).
 * Returns 1 if displayed frame changed since previous call (or if this is the first call), else 0.
 * Animation loops indefinitely. */
int         wp_update(WebpPlayer *p, uint32_t now_ms);

/* Current frame pixels: w*h uint32 format 0xAARRGGBB (BGRA byte-order little-endian).
 * Valid until next wp_update call. NULL if no frame yet. */
const uint32_t *wp_pixels(const WebpPlayer *p);

#endif
