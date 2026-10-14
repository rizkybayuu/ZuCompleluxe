#include "zumawebp_player.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <webp/demux.h>

#define MIN_FRAME_MS   10   /* frames with duration 0 are treated as min 10 ms to prevent infinite loops */
#define MAX_DECODE_PER_UPDATE 16

struct WebpPlayer {
    uint8_t         *file;       /* WebPAnimDecoder DOES NOT copy data; buffer must remain alive */
    size_t           file_size;
    WebPAnimDecoder *dec;
    int              w, h;
    uint32_t         frames;
    int              have;       /* currently holds a valid frame */
    const uint8_t   *cur;        /* BGRA canvas owned by decoder */
    int              cur_end;    /* end timestamp of current frame (ms, relative to loop start) */
    uint32_t         base_ms;    /* now_ms when current loop began */
    int              started;
    int              reported;   /* current frame already reported as "changed" */
};

static char g_err[200] = "";
const char *wp_last_error(void) { return g_err[0] ? g_err : "(no info)"; }
#define FAIL(...) (snprintf(g_err, sizeof g_err, __VA_ARGS__), (void)0)

WebpPlayer *wp_open(const char *path)
{
    g_err[0] = 0;
    FILE *f = fopen(path, "rb");
    if (!f) { FAIL("fopen failed: %s", path); return NULL; }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 12 || sz > 256L * 1024 * 1024) { FAIL("unreasonable file size: %ld", sz); fclose(f); return NULL; }

    WebpPlayer *p = (WebpPlayer *)calloc(1, sizeof(*p));
    if (!p) { fclose(f); return NULL; }
    p->file = (uint8_t *)malloc((size_t)sz);
    if (!p->file || fread(p->file, 1, (size_t)sz, f) != (size_t)sz) { FAIL("malloc/fread failed (%ld bytes)", sz); fclose(f); wp_close(p); return NULL; }
    fclose(f);
    p->file_size = (size_t)sz;

    WebPAnimDecoderOptions opt;
    if (!WebPAnimDecoderOptionsInit(&opt)) { wp_close(p); return NULL; }
    opt.color_mode  = MODE_BGRA;   /* byte B,G,R,A  == uint32 0xAARRGGBB little-endian, non-premultiplied */
    opt.use_threads = 0;

    WebPData data = { p->file, p->file_size };
    p->dec = WebPAnimDecoderNew(&data, &opt);
    if (!p->dec) { FAIL("WebPAnimDecoderNew failed (invalid WebP / corrupt / unsupported features)"); wp_close(p); return NULL; }

    WebPAnimInfo info;
    if (!WebPAnimDecoderGetInfo(p->dec, &info) || info.canvas_width == 0 || info.canvas_height == 0 || info.frame_count == 0) {
        FAIL("invalid animation info (canvas/frame count is 0)"); wp_close(p); return NULL;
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

/* Decode next frame. Returns 1 on success. */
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
        uint32_t t = now_ms - p->base_ms;                 /* unsigned: safe against GetTickCount wraparound */
        if ((int)t < p->cur_end) break;                   /* still within current frame */

        if (WebPAnimDecoderHasMoreFrames(p->dec)) {
            if (!next_frame(p)) break;
            changed = 1;
        } else {
            /* loop complete: loop duration = cur_end. Skip entire missed loops (e.g. after pause). */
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
