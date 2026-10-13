#include "zumawebp_player.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <webp/demux.h>

#define MIN_FRAME_MS   10   /* frame berdurasi 0 diperlakukan minimal 10 ms agar tidak loop tak hingga */
#define MAX_DECODE_PER_UPDATE 16

struct WebpPlayer {
    uint8_t         *file;       /* WebPAnimDecoder TIDAK menyalin data, buffer harus tetap hidup */
    size_t           file_size;
    WebPAnimDecoder *dec;
    int              w, h;
    uint32_t         frames;
    int              have;       /* sudah ada frame saat ini */
    const uint8_t   *cur;        /* canvas BGRA milik decoder */
    int              cur_end;    /* timestamp akhir frame saat ini (ms, relatif awal loop) */
    uint32_t         base_ms;    /* now_ms saat loop saat ini dimulai */
    int              started;
    int              reported;   /* frame saat ini sudah dilaporkan sebagai "berubah" */
};

static char g_err[200] = "";
const char *wp_last_error(void) { return g_err[0] ? g_err : "(tidak ada info)"; }
#define FAIL(...) (snprintf(g_err, sizeof g_err, __VA_ARGS__), (void)0)

WebpPlayer *wp_open(const char *path)
{
    g_err[0] = 0;
    FILE *f = fopen(path, "rb");
    if (!f) { FAIL("fopen gagal: %s", path); return NULL; }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 12 || sz > 256L * 1024 * 1024) { FAIL("ukuran file tidak wajar: %ld", sz); fclose(f); return NULL; }

    WebpPlayer *p = (WebpPlayer *)calloc(1, sizeof(*p));
    if (!p) { fclose(f); return NULL; }
    p->file = (uint8_t *)malloc((size_t)sz);
    if (!p->file || fread(p->file, 1, (size_t)sz, f) != (size_t)sz) { FAIL("malloc/fread gagal (%ld byte)", sz); fclose(f); wp_close(p); return NULL; }
    fclose(f);
    p->file_size = (size_t)sz;

    WebPAnimDecoderOptions opt;
    if (!WebPAnimDecoderOptionsInit(&opt)) { wp_close(p); return NULL; }
    opt.color_mode  = MODE_BGRA;   /* byte B,G,R,A  == uint32 0xAARRGGBB little-endian, non-premultiplied */
    opt.use_threads = 0;

    WebPData data = { p->file, p->file_size };
    p->dec = WebPAnimDecoderNew(&data, &opt);
    if (!p->dec) { FAIL("WebPAnimDecoderNew gagal (bukan WebP valid / korup / fitur tak didukung)"); wp_close(p); return NULL; }

    WebPAnimInfo info;
    if (!WebPAnimDecoderGetInfo(p->dec, &info) || info.canvas_width == 0 || info.canvas_height == 0 || info.frame_count == 0) {
        FAIL("info animasi tidak valid (canvas/frame 0)"); wp_close(p); return NULL;
    }
    p->w = (int)info.canvas_width;
    p->h = (int)info.canvas_height;
    p->frames = info.frame_count;
    return p;
}

void wp_close(WebpPlayer *p)
{
    if (!p) return;
    if (p->dec) WebPAnimDecoderDelete(p->dec);
    free(p->file);
    free(p);
}

int      wp_width(const WebpPlayer *p)       { return p->w; }
int      wp_height(const WebpPlayer *p)      { return p->h; }
uint32_t wp_frame_count(const WebpPlayer *p) { return p->frames; }
const uint32_t *wp_pixels(const WebpPlayer *p) { return p->have ? (const uint32_t *)p->cur : NULL; }

/* Decode frame berikutnya. Return 1 jika berhasil. */
static int next_frame(WebpPlayer *p)
{
    uint8_t *buf = NULL;
    int ts = 0;
    if (!WebPAnimDecoderHasMoreFrames(p->dec)) return 0;
    if (!WebPAnimDecoderGetNext(p->dec, &buf, &ts)) return 0;
    int prev_end = p->have ? p->cur_end : 0;
    if (ts < prev_end + MIN_FRAME_MS) ts = prev_end + MIN_FRAME_MS;
    p->cur = buf;
    p->cur_end = ts;
    p->have = 1;
    return 1;
}

int wp_update(WebpPlayer *p, uint32_t now_ms)
{
    int changed = 0;
    if (!p->started) {
        p->started = 1;
        p->base_ms = now_ms;
        if (!next_frame(p)) return 0;
        changed = 1;
    }

    for (int guard = 0; guard < MAX_DECODE_PER_UPDATE; guard++) {
        uint32_t t = now_ms - p->base_ms;                 /* unsigned: aman terhadap wrap GetTickCount */
        if ((int)t < p->cur_end) break;                   /* masih di frame saat ini */

        if (WebPAnimDecoderHasMoreFrames(p->dec)) {
            if (!next_frame(p)) break;
            changed = 1;
        } else {
            /* loop selesai: panjang loop = cur_end. Lompati loop utuh yang terlewat (mis. setelah pause). */
            uint32_t L = (uint32_t)p->cur_end;
            uint32_t loops = (t / L);
            if (loops < 1) loops = 1;
            p->base_ms += loops * L;
            WebPAnimDecoderReset(p->dec);
            p->have = 0;
            p->cur_end = 0;
            if (!next_frame(p)) break;
            changed = 1;
        }
    }
    return changed;
}
