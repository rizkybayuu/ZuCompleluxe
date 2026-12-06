/* zumawebp_player.h - Streaming + Async Animated WebP player. */
#ifndef WEBP_PLAYER_H
#define WEBP_PLAYER_H
#include <stdint.h>

typedef struct WebpPlayer WebpPlayer;

/* Decode only frame 0 of a WebP file directly into a caller-allocated buffer
 * using lightweight RIFF chunk streaming (zero full-file malloc, zero demuxer heap).
 * If alloc_fn is NULL, uses stdlib malloc().
 * Returns 1 on success, 0 on failure. */
int         wp_decode_first_frame(const char *path,
                                  int *out_w, int *out_h, uint32_t *out_frames,
                                  void *(*alloc_fn)(unsigned bytes),
                                  uint32_t **out_pixels);

/* Open file with streaming RIFF index + background decode thread (for frames > 1).
 * When need_front_copy == 0, omits internal front_pixels buffer and writes directly
 * to caller surfaces via wp_consume_ready_to_surface() / wp_set_frame_to_surface().
 * Returns NULL on failure. */
WebpPlayer *wp_open(const char *path);
WebpPlayer *wp_open_ex(const char *path, int need_front_copy);
void        wp_close(WebpPlayer *p);
/* Reason for last failure (for logging). */
const char *wp_last_error(void);

int         wp_width(const WebpPlayer *p);
int         wp_height(const WebpPlayer *p);
int         wp_has_alpha(const WebpPlayer *p);
int         wp_is_due(const WebpPlayer *p, uint32_t now_ms);
uint32_t    wp_frame_count(const WebpPlayer *p);
uint32_t    wp_current_frame(const WebpPlayer *p);
uint32_t    wp_frame_duration_ms(const WebpPlayer *p, uint32_t idx);
int         wp_is_standalone_frame(const WebpPlayer *p, uint32_t idx);

/* Advance to time now_ms (any monotonic clock, e.g. GetTickCount()).
 * Non-blocking when animated (picks up pre-decoded frame from worker thread).
 * Returns 1 if displayed frame changed since previous call (or first call), else 0. */
int         wp_update(WebpPlayer *p, uint32_t now_ms);

/* Direct-to-surface consume with ZuPather-style catch-up frame skipping (works with need_front_copy == 0 or 1).
 * Returns 1 if dst was updated with a new frame, else 0. */
int         wp_consume_ready_to_surface(WebpPlayer *p, uint32_t now_ms,
                                        uint32_t *dst, int dst_w, int dst_h, int flatten);

/* Direct-to-surface seek/set-frame (safe when need_front_copy == 0). */
int         wp_set_frame_to_surface(WebpPlayer *p, uint32_t target_idx, uint32_t now_ms,
                                    int prefetch_next, uint32_t *dst, int dst_w, int dst_h,
                                    int flatten, int force_copy);

/* Jump directly to target_idx (modulo frame_count) with fast keyframe/incremental decode.
 * If now_ms != 0, resynchronizes the loop timer so subsequent wp_update() calls continue
 * seamlessly at 1.0x from target_idx.
 * prefetch_next >= 0 hints the next frame index for background worker lookahead (-1 = target+1).
 * Returns 1 if pixels updated, 0 if already on target_idx, -1 on decode error. */
int         wp_set_frame(WebpPlayer *p, uint32_t target_idx, uint32_t now_ms, int prefetch_next);

/* Current frame pixels: w*h uint32 format 0xAARRGGBB (BGRA byte-order little-endian).
 * Front buffer owned by main thread between wp_update/wp_set_frame calls. NULL if no frame yet. */
const uint32_t *wp_pixels(const WebpPlayer *p);

#endif
