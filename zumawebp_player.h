/* webp_player.h - pemutar animated WebP berbasis waktu (portable, tanpa windows.h). */
#ifndef WEBP_PLAYER_H
#define WEBP_PLAYER_H
#include <stdint.h>

typedef struct WebpPlayer WebpPlayer;

/* Buka file. Return NULL jika gagal (file tidak ada / bukan WebP / bukan animasi valid). */
WebpPlayer *wp_open(const char *path);
void        wp_close(WebpPlayer *p);
/* Alasan kegagalan wp_open terakhir (untuk log). */
const char *wp_last_error(void);

int         wp_width(const WebpPlayer *p);
int         wp_height(const WebpPlayer *p);
uint32_t    wp_frame_count(const WebpPlayer *p);

/* Majukan ke waktu now_ms (jam monotonik apa pun, mis. GetTickCount()).
 * Return 1 jika frame yang tampil berubah sejak panggilan sebelumnya (atau ini panggilan pertama), else 0.
 * Animasi di-loop tanpa henti. */
int         wp_update(WebpPlayer *p, uint32_t now_ms);

/* Piksel frame saat ini: w*h uint32 format 0xAARRGGBB (BGRA byte-order little-endian).
 * Valid sampai wp_update berikutnya. NULL jika belum ada frame. */
const uint32_t *wp_pixels(const WebpPlayer *p);

#endif
