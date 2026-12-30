#include "zumawebp_player.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(__i386__) || defined(__x86_64__)
#include <emmintrin.h>
#endif
#include <webp/decode.h>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#if defined(__GNUC__) && defined(__i386__)
#define ZC_ALIGN_STACK __attribute__((force_align_arg_pointer))
#else
#define ZC_ALIGN_STACK
#endif

#define MIN_FRAME_MS 16

typedef struct {
    uint32_t file_off;   /* file offset of ANMF frame payload (sub-chunks start, +16 past ANMF header) */
    uint32_t sub_len;    /* byte length of sub-chunks (csz - 16) */
    uint16_t x, y, w, h; /* frame rect on canvas */
    uint16_t dur_ms;
    uint8_t  dispose;    /* 1 = clear prev rect after display */
    uint8_t  no_blend;   /* 1 = overwrite, 0 = Porter-Duff over */
} WebpFrameEntry;

struct WebpPlayer {
    FILE           *fp;
    int             w, h;
    uint32_t        frames;
    uint32_t        bg_color;     /* canvas clear color (BGRA little-endian) */
    int             has_alpha;
    int             is_anim;

    WebpFrameEntry *entries;
    uint32_t        max_chunk_len;
    uint8_t        *chunk_buf;    /* reusable compressed chunk buffer (30-byte synthetic header + payload) */

    uint32_t       *front_pixels; /* w * h BGRA read by wp_pixels() */
    uint32_t       *work_canvas;  /* w * h BGRA running accumulation canvas (worker-owned when threaded) */
    uint32_t       *back_pixels;  /* w * h BGRA completed frame waiting for front handoff (allocated only if animated) */
    uint32_t       *scratch_tile; /* optional temp decode buffer for blend==0 frames */
    size_t          scratch_cap;

    int             have;
    uint32_t        cur_idx;      /* frame currently in front_pixels */
    int             cur_end;      /* end ms relative to base_ms */
    uint32_t        base_ms;
    int             started;

    /* Prev frame disposal tracking inside worker */
    uint32_t        decoded_idx;  /* index most recently rendered onto work_canvas */
    int             has_prev_disp;
    uint16_t        prev_x, prev_y, prev_w, prev_h;
    uint8_t         prev_dispose;

#ifdef _WIN32
    CRITICAL_SECTION cs;
    int              cs_init;
    HANDLE           hWakeEvent;
    HANDLE           hDoneEvent;
    HANDLE           hThread;
    volatile int     stop_flag;
    volatile int     back_ready;  /* 1 = back_pixels holds target_idx ready to swap into front */
    volatile int     decode_failed;
    volatile uint32_t target_idx; /* frame index worker should decode next into work_canvas -> back_pixels */
#endif
    int             direct_back;  /* 1 = all frames standalone; 2-buffer zero-copy front<->work swap (appended last for ABI) */
    int             no_front_copy;/* 1 = no front_pixels alloc; caller receives completed frames directly onto dst surface */
};

#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L && defined(__i386__)
_Static_assert(__builtin_offsetof(struct WebpPlayer, fp)            == 0x00u, "ABI fp offset");
_Static_assert(__builtin_offsetof(struct WebpPlayer, w)             == 0x04u, "ABI w offset");
_Static_assert(__builtin_offsetof(struct WebpPlayer, h)             == 0x08u, "ABI h offset");
_Static_assert(__builtin_offsetof(struct WebpPlayer, frames)        == 0x0Cu, "ABI frames offset");
_Static_assert(__builtin_offsetof(struct WebpPlayer, entries)       == 0x1Cu, "ABI entries offset");
_Static_assert(__builtin_offsetof(struct WebpPlayer, front_pixels)  == 0x28u, "ABI front_pixels offset");
_Static_assert(__builtin_offsetof(struct WebpPlayer, work_canvas)   == 0x2Cu, "ABI work_canvas offset");
_Static_assert(__builtin_offsetof(struct WebpPlayer, back_pixels)   == 0x30u, "ABI back_pixels offset");
_Static_assert(__builtin_offsetof(struct WebpPlayer, decoded_idx)   == 0x50u, "ABI decoded_idx offset");
_Static_assert(__builtin_offsetof(struct WebpPlayer, has_prev_disp) == 0x54u, "ABI has_prev_disp offset");
_Static_assert(__builtin_offsetof(struct WebpPlayer, prev_x)        == 0x58u, "ABI prev_x offset");
_Static_assert(__builtin_offsetof(struct WebpPlayer, prev_y)        == 0x5Au, "ABI prev_y offset");
_Static_assert(__builtin_offsetof(struct WebpPlayer, prev_w)        == 0x5Cu, "ABI prev_w offset");
_Static_assert(__builtin_offsetof(struct WebpPlayer, prev_h)        == 0x5Eu, "ABI prev_h offset");
_Static_assert(__builtin_offsetof(struct WebpPlayer, prev_dispose)  == 0x60u, "ABI prev_dispose offset");
#endif

static char g_err[200] = "";
const char *wp_last_error(void) { return g_err[0] ? g_err : "(no info)"; }
#define FAIL(...) (snprintf(g_err, sizeof g_err, __VA_ARGS__), (void)0)

static inline uint32_t rd_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static inline uint32_t rd_le24(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16);
}

static inline void wr_le32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v);
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static inline void wr_le24(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v);
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
}

static void fill_rect_bgra(uint32_t *canvas, int cw, int x, int y, int w, int h, uint32_t color)
{
    for (int row = 0; row < h; row++) {
        uint32_t *dst = canvas + (size_t)(y + row) * cw + x;
        if (color == 0) {
            memset(dst, 0, (size_t)w * 4);
        } else {
            for (int col = 0; col < w; col++) dst[col] = color;
        }
    }
}

static int has_sse2_wp(void)
{
    static int s_init = 0, s_has = 0;
    if (!s_init) {
        s_init = 1;
#ifdef _WIN32
        s_has = IsProcessorFeaturePresent(PF_XMMI64_INSTRUCTIONS_AVAILABLE) ? 1 : 0;
#elif defined(__SSE2__)
        s_has = 1;
#endif
    }
    return s_has;
}

static inline uint32_t wp_div255(uint32_t x)
{
    uint32_t t = x + 128u;
    return (t + (t >> 8)) >> 8;
}

static inline void blend_over_pixel_scalar(uint32_t *dst_px, uint32_t sp)
{
    uint32_t sa = sp >> 24;
    if (sa == 255) {
        *dst_px = sp;
    } else if (sa != 0) {
        uint32_t dp = *dst_px;
        uint32_t da = dp >> 24;
        if (da == 0) {
            *dst_px = sp;
        } else if (da == 255) {
            uint32_t inv_a = 255u - sa;
            uint32_t sr = (sp >> 16) & 0xFFu, sg = (sp >> 8) & 0xFFu, sb = sp & 0xFFu;
            uint32_t dr = (dp >> 16) & 0xFFu, dg = (dp >> 8) & 0xFFu, db = dp & 0xFFu;
            uint32_t r = wp_div255(sr * sa + dr * inv_a);
            uint32_t g = wp_div255(sg * sa + dg * inv_a);
            uint32_t b = wp_div255(sb * sa + db * inv_a);
            *dst_px = 0xFF000000u | (r << 16) | (g << 8) | b;
        } else {
            uint32_t inv_sa = 255u - sa;
            uint32_t da_scaled = wp_div255(da * inv_sa);
            uint32_t out_a = sa + da_scaled;
            if (out_a == 0) {
                *dst_px = 0;
            } else {
                uint32_t sr = (sp >> 16) & 0xFFu, sg = (sp >> 8) & 0xFFu, sb = sp & 0xFFu;
                uint32_t dr = (dp >> 16) & 0xFFu, dg = (dp >> 8) & 0xFFu, db = dp & 0xFFu;
                uint32_t half = out_a >> 1;
                uint32_t r = (sr * sa + dr * da_scaled + half) / out_a;
                uint32_t g = (sg * sa + dg * da_scaled + half) / out_a;
                uint32_t b = (sb * sa + db * da_scaled + half) / out_a;
                if (r > 255) r = 255;
                if (g > 255) g = 255;
                if (b > 255) b = 255;
                *dst_px = (out_a << 24) | (r << 16) | (g << 8) | b;
            }
        }
    }
}

static inline __attribute__((target("sse2"), always_inline)) __m128i wp_sse2_div255(__m128i x, __m128i c128)
{
    __m128i t = _mm_add_epi16(x, c128);
    return _mm_srli_epi16(_mm_add_epi16(t, _mm_srli_epi16(t, 8)), 8);
}

static __attribute__((target("sse2"))) ZC_ALIGN_STACK void blend_over_rect_sse2(
    uint32_t *canvas, int cw, int fx, int fy, int fw, int fh, const uint32_t *src)
{
    const __m128i zero   = _mm_setzero_si128();
    const __m128i ff     = _mm_set1_epi8(-1);
    const __m128i c128   = _mm_set1_epi16(128);
    const __m128i c255   = _mm_set1_epi16(255);
    const __m128i mask_a = _mm_set1_epi32((int)0xFF000000u);

    for (int row = 0; row < fh; row++) {
        uint32_t *dst_row = canvas + (size_t)(fy + row) * cw + fx;
        const uint32_t *src_row = src + (size_t)row * fw;
        int col = 0;
        for (; col + 4 <= fw; col += 4) {
            __m128i s4 = _mm_loadu_si128((const __m128i *)(src_row + col));
            int m0 = _mm_movemask_epi8(_mm_cmpeq_epi8(s4, zero)) & 0x8888;
            if (m0 == 0x8888) continue;

            int m255 = _mm_movemask_epi8(_mm_cmpeq_epi8(s4, ff)) & 0x8888;
            if (m255 == 0x8888) {
                _mm_storeu_si128((__m128i *)(dst_row + col), s4);
                continue;
            }
            if ((m0 | m255) == 0x8888) {
                __m128i d4 = _mm_loadu_si128((const __m128i *)(dst_row + col));
                __m128i keep = _mm_srai_epi32(s4, 31);
                _mm_storeu_si128((__m128i *)(dst_row + col), _mm_or_si128(_mm_and_si128(keep, s4), _mm_andnot_si128(keep, d4)));
                continue;
            }

            __m128i d4 = _mm_loadu_si128((const __m128i *)(dst_row + col));
            int md255 = _mm_movemask_epi8(_mm_cmpeq_epi8(d4, ff)) & 0x8888;
            if (md255 == 0x8888) {
                __m128i s_lo  = _mm_unpacklo_epi8(s4, zero);
                __m128i sa_lo = _mm_shufflehi_epi16(_mm_shufflelo_epi16(s_lo, _MM_SHUFFLE(3, 3, 3, 3)), _MM_SHUFFLE(3, 3, 3, 3));
                __m128i d_lo  = _mm_unpacklo_epi8(d4, zero);
                __m128i o_lo  = wp_sse2_div255(_mm_add_epi16(_mm_mullo_epi16(s_lo, sa_lo), _mm_mullo_epi16(d_lo, _mm_sub_epi16(c255, sa_lo))), c128);

                __m128i s_hi  = _mm_unpackhi_epi8(s4, zero);
                __m128i sa_hi = _mm_shufflehi_epi16(_mm_shufflelo_epi16(s_hi, _MM_SHUFFLE(3, 3, 3, 3)), _MM_SHUFFLE(3, 3, 3, 3));
                __m128i d_hi  = _mm_unpackhi_epi8(d4, zero);
                __m128i o_hi  = wp_sse2_div255(_mm_add_epi16(_mm_mullo_epi16(s_hi, sa_hi), _mm_mullo_epi16(d_hi, _mm_sub_epi16(c255, sa_hi))), c128);

                __m128i out4 = _mm_or_si128(_mm_packus_epi16(o_lo, o_hi), mask_a);
                _mm_storeu_si128((__m128i *)(dst_row + col), out4);
            } else {
                for (int k = 0; k < 4; k++) blend_over_pixel_scalar(&dst_row[col + k], src_row[col + k]);
            }
        }
        for (; col < fw; col++) blend_over_pixel_scalar(&dst_row[col], src_row[col]);
    }
}

/* Exact non-premultiplied Porter-Duff Src-Over blend matching libwebp WebPAnimDecoder */
static void blend_over_rect(uint32_t *canvas, int cw, int fx, int fy, int fw, int fh, const uint32_t *src)
{
    if (has_sse2_wp()) {
        blend_over_rect_sse2(canvas, cw, fx, fy, fw, fh, src);
        return;
    }
    for (int row = 0; row < fh; row++) {
        uint32_t *dst_row = canvas + (size_t)(fy + row) * cw + fx;
        const uint32_t *src_row = src + (size_t)row * fw;
        int col = 0;
        for (; col + 4 <= fw; ) {
            if (((src_row[col] | src_row[col + 1] | src_row[col + 2] | src_row[col + 3]) & 0xFF000000u) == 0) {
                col += 4;
                continue;
            }
            for (int k = 0; k < 4; k++, col++) {
                blend_over_pixel_scalar(&dst_row[col], src_row[col]);
            }
        }
        for (; col < fw; col++) {
            blend_over_pixel_scalar(&dst_row[col], src_row[col]);
        }
    }
}

/* Decode an ANMF payload's sub-chunks at buf[30 .. 30 + sub_len] into BGRA target. */
static int decode_subchunks_bgra(
    uint8_t *buf_with_30b_head, uint32_t sub_len, int fw, int fh,
    uint8_t *out_ptr, int out_stride_bytes, size_t out_buf_bytes)
{
    if (sub_len < 8) return 0;
    uint8_t *sub = buf_with_30b_head + 30;
    uint8_t *webp_ptr = buf_with_30b_head;
    size_t   webp_len = 0;

    if (memcmp(sub, "VP8 ", 4) == 0 || memcmp(sub, "VP8L", 4) == 0) {
        /* Raw VP8 / VP8L single chunk: 12-byte RIFF + WEBP container header suffices */
        webp_ptr = buf_with_30b_head + 18;
        memcpy(webp_ptr, "RIFF", 4);
        wr_le32(webp_ptr + 4, 4u + sub_len);
        memcpy(webp_ptr + 8, "WEBP", 4);
        webp_len = 12u + (size_t)sub_len;
    } else {
        /* ALPH + VP8 (or other VP8X sub-chunks): wrap with 30-byte RIFF + WEBP + VP8X */
        int has_alph = (memcmp(sub, "ALPH", 4) == 0);
        memcpy(buf_with_30b_head, "RIFF", 4);
        wr_le32(buf_with_30b_head + 4, 22u + sub_len);
        memcpy(buf_with_30b_head + 8, "WEBP", 4);
        memcpy(buf_with_30b_head + 12, "VP8X", 4);
        wr_le32(buf_with_30b_head + 16, 10u);
        buf_with_30b_head[20] = has_alph ? 0x10 : 0x00;
        buf_with_30b_head[21] = 0;
        buf_with_30b_head[22] = 0;
        buf_with_30b_head[23] = 0;
        wr_le24(buf_with_30b_head + 24, (uint32_t)(fw - 1));
        wr_le24(buf_with_30b_head + 27, (uint32_t)(fh - 1));
        webp_ptr = buf_with_30b_head;
        webp_len = 30u + (size_t)sub_len;
    }

    uint8_t *res = WebPDecodeBGRAInto(webp_ptr, webp_len, out_ptr, out_buf_bytes, out_stride_bytes);
    return (res != NULL);
}

/* Scan RIFF header & frame table without loading compressed frame payloads into RAM. */
static int scan_riff_index(
    FILE *f, long file_sz,
    int *out_w, int *out_h, uint32_t *out_frames, uint32_t *out_bg,
    int *out_has_alpha, int *out_is_anim,
    WebpFrameEntry **out_entries, uint32_t *out_max_chunk_len)
{
    uint8_t hdr[12];
    if (file_sz < 20) return 0;
    fseek(f, 0, SEEK_SET);
    if (fread(hdr, 1, 12, f) != 12) return 0;
    if (memcmp(hdr, "RIFF", 4) != 0 || memcmp(hdr + 8, "WEBP", 4) != 0) return 0;

    int cw = 0, ch = 0, has_alpha = 0, is_anim = 0;
    uint32_t bg = 0;
    uint32_t max_len = 0;

    WebpFrameEntry *entries = NULL;
    uint32_t count = 0, cap = 0;

    long pos = 12;
    while (pos + 8 <= file_sz) {
        uint8_t chdr[8];
        if (fseek(f, pos, SEEK_SET) != 0 || fread(chdr, 1, 8, f) != 8) break;
        uint32_t csz = rd_le32(chdr + 4);
        long payload_pos = pos + 8;
        if (payload_pos + (long)csz > file_sz) break;

        if (memcmp(chdr, "VP8X", 4) == 0 && csz >= 10) {
            uint8_t vp8x[10];
            if (fread(vp8x, 1, 10, f) != 10) break;
            is_anim   = (vp8x[0] & 0x02) != 0;
            has_alpha = (vp8x[0] & 0x10) != 0;
            cw = (int)(1u + rd_le24(vp8x + 4));
            ch = (int)(1u + rd_le24(vp8x + 7));
        } else if (memcmp(chdr, "ANIM", 4) == 0 && csz >= 6) {
            uint8_t anim[6];
            if (fread(anim, 1, 6, f) != 6) break;
            bg = rd_le32(anim);
        } else if (memcmp(chdr, "ANMF", 4) == 0 && csz > 16) {
            uint8_t anmf[16];
            if (fread(anmf, 1, 16, f) != 16) break;
            uint32_t sub_len = csz - 16u;
            uint16_t fx = (uint16_t)(rd_le24(anmf + 0) * 2u);
            uint16_t fy = (uint16_t)(rd_le24(anmf + 3) * 2u);
            uint16_t fw = (uint16_t)(1u + rd_le24(anmf + 6));
            uint16_t fh = (uint16_t)(1u + rd_le24(anmf + 9));
            uint32_t dur = rd_le24(anmf + 12);
            if (dur < MIN_FRAME_MS) dur = MIN_FRAME_MS;
            if (dur > 60000u) dur = 60000u;
            uint8_t flags = anmf[15];

            if (cw > 0 && ch > 0 && (int)fx + fw <= cw && (int)fy + fh <= ch && fw > 0 && fh > 0) {
                if (count >= cap) {
                    uint32_t ncap = cap ? cap * 2 : 128;
                    WebpFrameEntry *tmp = (WebpFrameEntry *)realloc(entries, (size_t)ncap * sizeof(WebpFrameEntry));
                    if (!tmp) { free(entries); return 0; }
                    entries = tmp;
                    cap = ncap;
                }
                WebpFrameEntry *e = &entries[count++];
                e->file_off = (uint32_t)(payload_pos + 16);
                e->sub_len  = sub_len;
                e->x = fx; e->y = fy; e->w = fw; e->h = fh;
                e->dur_ms   = (uint16_t)dur;
                e->dispose  = (uint8_t)(flags & 1u);
                e->no_blend = (uint8_t)((flags >> 1) & 1u);
                if (sub_len > max_len) max_len = sub_len;
            }
        } else if (!is_anim && count == 0 && (memcmp(chdr, "VP8 ", 4) == 0 || memcmp(chdr, "VP8L", 4) == 0)) {
            /* Single-frame WebP */
            if (cw == 0 || ch == 0) {
                uint8_t probe[64];
                size_t pn = (size_t)file_sz < sizeof(probe) ? (size_t)file_sz : sizeof(probe);
                fseek(f, 0, SEEK_SET);
                if (fread(probe, 1, pn, f) == pn) {
                    WebPGetInfo(probe, pn, &cw, &ch);
                }
            }
            if (cw > 0 && ch > 0) {
                entries = (WebpFrameEntry *)calloc(1, sizeof(WebpFrameEntry));
                if (!entries) return 0;
                entries[0].file_off = 0;
                entries[0].sub_len  = (uint32_t)file_sz;
                entries[0].x = 0; entries[0].y = 0;
                entries[0].w = (uint16_t)cw; entries[0].h = (uint16_t)ch;
                entries[0].dur_ms = 100;
                entries[0].dispose = 0;
                entries[0].no_blend = 1;
                count = 1;
                max_len = (uint32_t)file_sz;
            }
            break;
        }

        long step = 8L + (long)csz + (long)(csz & 1u);
        pos += step;
    }

    if (cw <= 0 || ch <= 0 || count == 0) {
        free(entries);
        return 0;
    }

    *out_w = cw;
    *out_h = ch;
    *out_frames = count;
    *out_bg = bg;
    *out_has_alpha = has_alpha;
    *out_is_anim = (count > 1) || is_anim;
    *out_entries = entries;
    *out_max_chunk_len = max_len;
    return 1;
}

#ifdef _WIN32
__declspec(dllexport) __attribute__((noinline, regparm(2)))
#endif
int ZWP_DecodeFrameOntoWork(WebpPlayer *p, uint32_t idx)
{
    if (!p || idx >= p->frames) return 0;
    const WebpFrameEntry *e = &p->entries[idx];

    if (p->frames == 1 && e->file_off == 0) {
        /* Whole static file at offset 0 */
        fseek(p->fp, 0, SEEK_SET);
        if (fread(p->chunk_buf, 1, e->sub_len, p->fp) != e->sub_len) return 0;
        uint8_t *ok = WebPDecodeBGRAInto(
            p->chunk_buf, e->sub_len,
            (uint8_t *)p->work_canvas, (size_t)p->w * p->h * 4u, p->w * 4);
        return ok != NULL;
    }

    /* Reset / dispose canvas cleanly before decoding frame idx */
    if (idx == 0) {
        uint32_t clear_col = 0; /* Frame 0 in WebPAnimDecoder starts from transparent canvas */
        fill_rect_bgra(p->work_canvas, p->w, 0, 0, p->w, p->h, clear_col);
        p->has_prev_disp = 0;
    } else if (p->has_prev_disp && p->prev_dispose == 1) {
        fill_rect_bgra(p->work_canvas, p->w,
                       p->prev_x, p->prev_y, p->prev_w, p->prev_h, 0);
    }

    if (fseek(p->fp, (long)e->file_off, SEEK_SET) != 0) return 0;
    if (fread(p->chunk_buf + 30, 1, e->sub_len, p->fp) != e->sub_len) return 0;

    int ok = 0;
    if (idx == 0 || e->no_blend == 1) {
        uint8_t *dst_ptr = (uint8_t *)(p->work_canvas + (size_t)e->y * p->w + e->x);
        size_t rem_bytes = ((size_t)(p->h - e->y) * p->w - e->x) * 4u;
        ok = decode_subchunks_bgra(
            p->chunk_buf, e->sub_len, e->w, e->h,
            dst_ptr, p->w * 4, rem_bytes);
    } else {
        size_t need = (size_t)e->w * (size_t)e->h * 4u;
        if (p->scratch_cap < need) {
            uint32_t *tmp = (uint32_t *)realloc(p->scratch_tile, need);
            if (!tmp) return 0;
            p->scratch_tile = tmp;
            p->scratch_cap = need;
        }
        ok = decode_subchunks_bgra(
            p->chunk_buf, e->sub_len, e->w, e->h,
            (uint8_t *)p->scratch_tile, e->w * 4, need);
        if (ok) {
            blend_over_rect(p->work_canvas, p->w, e->x, e->y, e->w, e->h, p->scratch_tile);
        }
    }

    if (ok) {
        p->decoded_idx = idx;
        p->has_prev_disp = 1;
        p->prev_x = e->x; p->prev_y = e->y; p->prev_w = e->w; p->prev_h = e->h;
        p->prev_dispose = e->dispose;
    }
    return ok;
}

int wp_is_standalone_frame(const WebpPlayer *p, uint32_t idx)
{
    if (!p || idx >= p->frames || !p->entries) return 0;
    if (idx == 0) return 1;
    const WebpFrameEntry *e = &p->entries[idx];
    int full_rect = (e->x == 0 && e->y == 0 && (int)e->w == p->w && (int)e->h == p->h);
    if (full_rect && (e->no_blend == 1 || !p->has_alpha)) return 1;
    const WebpFrameEntry *prev = &p->entries[idx - 1u];
    if (prev->dispose == 1 && prev->x == 0 && prev->y == 0 &&
        (int)prev->w == p->w && (int)prev->h == p->h) {
        return 1;
    }
    return 0;
}

static int decode_to_target_on_work(WebpPlayer *p, uint32_t want, int check_abort_target)
{
    if (!p || want >= p->frames) return 0;
    if (p->has_prev_disp && p->decoded_idx == want) return 1;

    if (wp_is_standalone_frame(p, want)) {
        const WebpFrameEntry *e = &p->entries[want];
        int full_overwrite = (e->x == 0 && e->y == 0 && (int)e->w == p->w && (int)e->h == p->h &&
                              (e->no_blend == 1 || !p->has_alpha));
        if (want > 0 && !full_overwrite) {
            fill_rect_bgra(p->work_canvas, p->w, 0, 0, p->w, p->h, 0);
        }
        p->has_prev_disp = 0;
        return ZWP_DecodeFrameOntoWork(p, want);
    }

    /* Find nearest standalone keyframe <= want */
    uint32_t kf = want;
    while (kf > 0 && !wp_is_standalone_frame(p, kf)) kf--;

    uint32_t start = kf;
    if (p->has_prev_disp && p->decoded_idx < want && p->decoded_idx >= kf) {
        /* Incremental forward step from current work_canvas state */
        start = p->decoded_idx + 1u;
    } else if (kf > 0) {
        const WebpFrameEntry *ek = &p->entries[kf];
        int full_overwrite = (ek->x == 0 && ek->y == 0 && (int)ek->w == p->w && (int)ek->h == p->h &&
                              (ek->no_blend == 1 || !p->has_alpha));
        if (!full_overwrite) {
            fill_rect_bgra(p->work_canvas, p->w, 0, 0, p->w, p->h, 0);
        }
        p->has_prev_disp = 0;
    }

    for (uint32_t i = start; i <= want; i++) {
#ifdef _WIN32
        if (p->stop_flag) return 0;
        if (check_abort_target && p->target_idx != want) return 0;
#else
        (void)check_abort_target;
#endif
        if (!ZWP_DecodeFrameOntoWork(p, i)) return 0;
    }
    return 1;
}

#ifdef _WIN32
__attribute__((noinline)) void __cdecl ZWP_CopyOrFlattenToDst(
    uint32_t *dst, int dw, int dh,
    const uint32_t *src, int sw, int sh,
    int flatten, int src_has_alpha);
static ZC_ALIGN_STACK DWORD WINAPI wp_worker_proc(LPVOID param)
{
    WebpPlayer *p = (WebpPlayer *)param;
    for (;;) {
        WaitForSingleObject(p->hWakeEvent, INFINITE);
        if (p->stop_flag) break;

        for (;;) {
            EnterCriticalSection(&p->cs);
            int stop = p->stop_flag;
            int ready = p->back_ready;
            uint32_t want = p->target_idx;
            LeaveCriticalSection(&p->cs);

            if (stop || ready) break;

            int ok = decode_to_target_on_work(p, want, 1);

#ifdef _WIN32
            if (ok && !p->stop_flag && p->back_pixels && (!p->direct_back || p->no_front_copy) &&
                p->target_idx == want && !p->back_ready) {
                ZWP_CopyOrFlattenToDst(p->back_pixels, p->w, p->h, p->work_canvas, p->w, p->h, 0, 0);
            }
#endif

            EnterCriticalSection(&p->cs);
            if (ok && !p->stop_flag && p->target_idx == want && !p->back_ready) {
                p->back_ready = 1;
                p->decode_failed = 0;
                if (p->hDoneEvent) SetEvent(p->hDoneEvent);
            } else if (!ok && !p->stop_flag && p->target_idx == want) {
                p->decode_failed = 1;
                if (p->hDoneEvent) SetEvent(p->hDoneEvent);
            }
            int more = (!p->stop_flag && !p->back_ready && !p->decode_failed);
            LeaveCriticalSection(&p->cs);

            if (!more) break;
        }
    }
    return 0;
}
#endif

int wp_decode_first_frame(
    const char *path,
    int *out_w, int *out_h, uint32_t *out_frames,
    void *(*alloc_fn)(unsigned bytes),
    uint32_t **out_pixels)
{
    g_err[0] = 0;
    if (!path || !out_pixels) { FAIL("bad args"); return 0; }
    *out_pixels = NULL;

    FILE *f = fopen(path, "rb");
    if (!f) { FAIL("fopen failed: %s", path); return 0; }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    if (sz <= 12 || sz > 256L * 1024 * 1024) {
        FAIL("unreasonable file size: %ld", sz);
        fclose(f);
        return 0;
    }

    uint8_t hdr[12];
    fseek(f, 0, SEEK_SET);
    if (fread(hdr, 1, 12, f) != 12 || memcmp(hdr, "RIFF", 4) != 0 || memcmp(hdr + 8, "WEBP", 4) != 0) {
        FAIL("not RIFF/WEBP: %s", path);
        fclose(f);
        return 0;
    }

    int cw = 0, ch = 0, is_anim = 0;
    uint32_t frames = 0;
    uint32_t first_off = 0, first_sub_len = 0;
    uint16_t fx = 0, fy = 0, fw = 0, fh = 0;
    int is_simple = 0;

    long pos = 12;
    while (pos + 8 <= sz) {
        uint8_t chdr[8];
        if (fseek(f, pos, SEEK_SET) != 0 || fread(chdr, 1, 8, f) != 8) break;
        uint32_t csz = rd_le32(chdr + 4);
        long payload_pos = pos + 8;
        if (payload_pos + (long)csz > sz) break;

        if (memcmp(chdr, "VP8X", 4) == 0 && csz >= 10) {
            uint8_t vp8x[10];
            if (fread(vp8x, 1, 10, f) != 10) break;
            is_anim = (vp8x[0] & 0x02) != 0;
            cw = (int)(1u + rd_le24(vp8x + 4));
            ch = (int)(1u + rd_le24(vp8x + 7));
        } else if (memcmp(chdr, "ANMF", 4) == 0 && csz > 16) {
            frames++;
            if (frames == 1) {
                uint8_t anmf[16];
                if (fread(anmf, 1, 16, f) != 16) break;
                fx = (uint16_t)(rd_le24(anmf + 0) * 2u);
                fy = (uint16_t)(rd_le24(anmf + 3) * 2u);
                fw = (uint16_t)(1u + rd_le24(anmf + 6));
                fh = (uint16_t)(1u + rd_le24(anmf + 9));
                first_off = (uint32_t)(payload_pos + 16);
                first_sub_len = csz - 16u;
            }
        } else if (!is_anim && frames == 0 && (memcmp(chdr, "VP8 ", 4) == 0 || memcmp(chdr, "VP8L", 4) == 0)) {
            is_simple = 1;
            frames = 1;
            if (cw == 0 || ch == 0) {
                uint8_t probe[64];
                size_t pn = (size_t)sz < sizeof(probe) ? (size_t)sz : sizeof(probe);
                fseek(f, 0, SEEK_SET);
                if (fread(probe, 1, pn, f) == pn) WebPGetInfo(probe, pn, &cw, &ch);
            }
            break;
        }
        pos += 8L + (long)csz + (long)(csz & 1u);
    }

    if (cw <= 0 || ch <= 0 || frames == 0) {
        FAIL("invalid webp header: %s", path);
        fclose(f);
        return 0;
    }

    size_t pix_bytes = (size_t)cw * (size_t)ch * 4u;
    uint32_t *pix = (uint32_t *)(alloc_fn ? alloc_fn((unsigned)pix_bytes) : malloc(pix_bytes));
    if (!pix) {
        FAIL("alloc failed (%u bytes)", (unsigned)pix_bytes);
        fclose(f);
        return 0;
    }

    int ok = 0;
    if (is_simple) {
        uint8_t *tmp = (uint8_t *)malloc((size_t)sz);
        if (tmp) {
            fseek(f, 0, SEEK_SET);
            if (fread(tmp, 1, (size_t)sz, f) == (size_t)sz) {
                ok = (WebPDecodeBGRAInto(tmp, (size_t)sz, (uint8_t *)pix, pix_bytes, cw * 4) != NULL);
            }
            free(tmp);
        }
    } else if (first_sub_len >= 8 && (int)fx + fw <= cw && (int)fy + fh <= ch && fw > 0 && fh > 0) {
        memset(pix, 0, pix_bytes);
        uint8_t *cbuf = (uint8_t *)malloc(30u + (size_t)first_sub_len);
        if (cbuf) {
            if (fseek(f, (long)first_off, SEEK_SET) == 0 &&
                fread(cbuf + 30, 1, first_sub_len, f) == first_sub_len) {
                uint8_t *dst_ptr = (uint8_t *)(pix + (size_t)fy * cw + fx);
                size_t rem_bytes = ((size_t)(ch - fy) * cw - fx) * 4u;
                ok = decode_subchunks_bgra(cbuf, first_sub_len, fw, fh, dst_ptr, cw * 4, rem_bytes);
            }
            free(cbuf);
        }
    }

    fclose(f);
    if (!ok) {
        if (!alloc_fn) free(pix);
        FAIL("first frame decode failed: %s", path);
        return 0;
    }

    if (out_w) *out_w = cw;
    if (out_h) *out_h = ch;
    if (out_frames) *out_frames = frames;
    *out_pixels = pix;
    return 1;
}

WebpPlayer *wp_open_ex(const char *path, int need_front_copy)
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
    p->fp = f;
    p->no_front_copy = need_front_copy ? 0 : 1;

    if (!scan_riff_index(f, sz, &p->w, &p->h, &p->frames, &p->bg_color,
                         &p->has_alpha, &p->is_anim, &p->entries, &p->max_chunk_len)) {
        FAIL("invalid WebP / corrupt header: %s", path);
        wp_close(p);
        return NULL;
    }

    int all_standalone = 1;
    if (p->frames > 1) {
        for (uint32_t i = 0; i < p->frames; i++) {
            if (!wp_is_standalone_frame(p, i)) {
                all_standalone = 0;
                break;
            }
        }
    }
    p->direct_back = all_standalone;

    size_t canvas_bytes = (size_t)p->w * (size_t)p->h * 4u;
    p->chunk_buf    = (uint8_t *)malloc(32u + (size_t)p->max_chunk_len);
    p->front_pixels = p->no_front_copy ? NULL : (uint32_t *)malloc(canvas_bytes);
    p->work_canvas  = (uint32_t *)malloc(canvas_bytes);
    p->back_pixels  = NULL;
    if (!p->chunk_buf || (!p->no_front_copy && !p->front_pixels) || !p->work_canvas) {
        FAIL("canvas alloc failed (%dx%d)", p->w, p->h);
        wp_close(p);
        return NULL;
    }

    /* Decode frame 0 immediately onto work_canvas so frame 0 has zero stall */
    if (!ZWP_DecodeFrameOntoWork(p, 0)) {
        FAIL("failed decoding frame 0: %s", path);
        wp_close(p);
        return NULL;
    }
    if (!p->no_front_copy) {
        if (p->direct_back) {
            uint32_t *tmp = p->front_pixels;
            p->front_pixels = p->work_canvas;
            p->work_canvas = tmp;
            p->has_prev_disp = 0;
        } else {
            memcpy(p->front_pixels, p->work_canvas, canvas_bytes);
        }
    }
    p->have = 1;
    p->cur_idx = 0;

    if (p->frames > 1) {
        if (!p->direct_back || p->no_front_copy) {
            p->back_pixels = (uint32_t *)malloc(canvas_bytes);
            if (!p->back_pixels) {
                FAIL("back buffer alloc failed");
                wp_close(p);
                return NULL;
            }
            if (p->no_front_copy) {
                memcpy(p->back_pixels, p->work_canvas, canvas_bytes);
            }
        }
#ifdef _WIN32
        InitializeCriticalSection(&p->cs);
        p->cs_init = 1;
        p->hWakeEvent = CreateEventA(NULL, FALSE, FALSE, NULL);
        p->hDoneEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
        p->target_idx = 1;
        p->back_ready = 0;
        p->decode_failed = 0;
        if (p->hWakeEvent) {
            p->hThread = CreateThread(NULL, 0, wp_worker_proc, p, 0, NULL);
            if (p->hThread && !p->no_front_copy) {
                SetEvent(p->hWakeEvent);
            }
        }
#endif
    } else {
        /* Static 1-frame WebP: close file handle & chunk buffer immediately */
        free(p->chunk_buf); p->chunk_buf = NULL;
        fclose(p->fp);      p->fp = NULL;
    }

    return p;
}

WebpPlayer *wp_open(const char *path)
{
    return wp_open_ex(path, 1);
}

void wp_close(WebpPlayer *p)
{
    if (!p) return;
#ifdef _WIN32
    if (p->hThread) {
        p->stop_flag = 1;
        if (p->hWakeEvent) SetEvent(p->hWakeEvent);
        WaitForSingleObject(p->hThread, 3000);
        CloseHandle(p->hThread);
        p->hThread = NULL;
    }
    if (p->hWakeEvent) { CloseHandle(p->hWakeEvent); p->hWakeEvent = NULL; }
    if (p->hDoneEvent) { CloseHandle(p->hDoneEvent); p->hDoneEvent = NULL; }
    if (p->cs_init)    { DeleteCriticalSection(&p->cs); p->cs_init = 0; }
#endif
    if (p->fp) fclose(p->fp);
    free(p->entries);
    free(p->chunk_buf);
    if (p->front_pixels && p->front_pixels != p->work_canvas) {
        free(p->front_pixels);
    }
    if (p->back_pixels && p->back_pixels != p->work_canvas && p->back_pixels != p->front_pixels) {
        free(p->back_pixels);
    }
    free(p->work_canvas);
    free(p->scratch_tile);
    free(p);
}

int      wp_width(const WebpPlayer *p)       { return p ? p->w : 0; }
int      wp_height(const WebpPlayer *p)      { return p ? p->h : 0; }
int      wp_has_alpha(const WebpPlayer *p)   { return p ? p->has_alpha : 0; }
int      wp_is_due(const WebpPlayer *p, uint32_t now_ms)
{
    if (!p || p->frames == 0) return 0;
    if (!p->started) return 1;
    if (p->frames <= 1) return 0;
    uint32_t t = now_ms - p->base_ms;
    return ((int)t >= p->cur_end) ? 1 : 0;
}
uint32_t wp_frame_count(const WebpPlayer *p) { return p ? p->frames : 0; }
uint32_t wp_current_frame(const WebpPlayer *p) { return p ? p->cur_idx : 0; }
uint32_t wp_frame_duration_ms(const WebpPlayer *p, uint32_t idx)
{
    if (!p || !p->entries || idx >= p->frames) return 0;
    return p->entries[idx].dur_ms;
}
const uint32_t *wp_pixels(const WebpPlayer *p) { return (p && p->have) ? p->front_pixels : NULL; }

static inline uint32_t wp_flat_pixel_scalar(uint32_t p)
{
    uint32_t a = p >> 24;
    if (a == 255u) return p;
    if (a == 0u)   return 0xFF000000u;
    uint32_t r = wp_div255(((p >> 16) & 0xFFu) * a);
    uint32_t g = wp_div255(((p >>  8) & 0xFFu) * a);
    uint32_t b = wp_div255(( p        & 0xFFu) * a);
    return 0xFF000000u | (r << 16) | (g << 8) | b;
}

#if defined(__i386__) || defined(__x86_64__)
static __attribute__((target("sse2"))) ZC_ALIGN_STACK void wp_flatten_to_dst_sse2(
    uint32_t *dst, int dw, const uint32_t *src, int sw,
    int copy_w, int copy_h, int src_has_alpha)
{
    const __m128i x_amask = _mm_set1_epi32((int)0xFF000000u);
    if (!src_has_alpha) {
        for (int y = 0; y < copy_h; y++) {
            const uint32_t *srow = src + (size_t)y * sw;
            uint32_t *drow = dst + (size_t)y * dw;
            int x = 0;
            for (; x + 4 <= copy_w; x += 4) {
                __m128i v = _mm_loadu_si128((const __m128i *)(srow + x));
                _mm_storeu_si128((__m128i *)(drow + x), _mm_or_si128(v, x_amask));
            }
            for (; x < copy_w; x++) drow[x] = srow[x] | 0xFF000000u;
            for (int px = copy_w; px < dw; px++) drow[px] = 0xFF000000u;
        }
    } else {
        const __m128i x_zero = _mm_setzero_si128();
        for (int y = 0; y < copy_h; y++) {
            const uint32_t *srow = src + (size_t)y * sw;
            uint32_t *drow = dst + (size_t)y * dw;
            int x = 0;
            for (; x + 4 <= copy_w; x += 4) {
                __m128i v = _mm_loadu_si128((const __m128i *)(srow + x));
                int m255 = _mm_movemask_epi8(_mm_cmpeq_epi8(v, x_amask)) & 0x8888;
                if (m255 == 0x8888) {
                    _mm_storeu_si128((__m128i *)(drow + x), v);
                    continue;
                }
                int m0 = _mm_movemask_epi8(_mm_cmpeq_epi8(v, x_zero)) & 0x8888;
                if (m0 == 0x8888) {
                    _mm_storeu_si128((__m128i *)(drow + x), x_amask);
                    continue;
                }
                for (int k = 0; k < 4; k++) drow[x + k] = wp_flat_pixel_scalar(srow[x + k]);
            }
            for (; x < copy_w; x++) drow[x] = wp_flat_pixel_scalar(srow[x]);
            for (int px = copy_w; px < dw; px++) drow[px] = 0xFF000000u;
        }
    }
}
#endif

__attribute__((noinline)) void __cdecl ZWP_CopyOrFlattenToDst(
    uint32_t *dst, int dw, int dh,
    const uint32_t *src, int sw, int sh,
    int flatten, int src_has_alpha)
{
    if (!dst || !src || dw <= 0 || dh <= 0 || sw <= 0 || sh <= 0) return;
    int copy_w = (sw < dw) ? sw : dw;
    int copy_h = (sh < dh) ? sh : dh;
    if (!flatten) {
        if (dw == sw && dh == sh) {
            memcpy(dst, src, (size_t)dw * (size_t)dh * sizeof(uint32_t));
            return;
        }
        for (int y = 0; y < copy_h; y++) {
            const uint32_t *srow = src + (size_t)y * sw;
            uint32_t *drow = dst + (size_t)y * dw;
            memcpy(drow, srow, (size_t)copy_w * sizeof(uint32_t));
            if (copy_w < dw) memset(drow + copy_w, 0, (size_t)(dw - copy_w) * sizeof(uint32_t));
        }
        for (int y = copy_h; y < dh; y++) {
            memset(dst + (size_t)y * dw, 0, (size_t)dw * sizeof(uint32_t));
        }
        return;
    }

#if defined(__i386__) || defined(__x86_64__)
    if (has_sse2_wp()) {
        wp_flatten_to_dst_sse2(dst, dw, src, sw, copy_w, copy_h, src_has_alpha);
    } else
#endif
    if (!src_has_alpha) {
        for (int y = 0; y < copy_h; y++) {
            const uint32_t *srow = src + (size_t)y * sw;
            uint32_t *drow = dst + (size_t)y * dw;
            for (int x = 0; x < copy_w; x++) drow[x] = srow[x] | 0xFF000000u;
            for (int px = copy_w; px < dw; px++) drow[px] = 0xFF000000u;
        }
    } else {
        for (int y = 0; y < copy_h; y++) {
            const uint32_t *srow = src + (size_t)y * sw;
            uint32_t *drow = dst + (size_t)y * dw;
            for (int x = 0; x < copy_w; x++) drow[x] = wp_flat_pixel_scalar(srow[x]);
            for (int px = copy_w; px < dw; px++) drow[px] = 0xFF000000u;
        }
    }
    for (int y = copy_h; y < dh; y++) {
        uint32_t *drow = dst + (size_t)y * dw;
        for (int x = 0; x < dw; x++) drow[x] = 0xFF000000u;
    }
}

static inline void wp_copy_or_flatten_to_dst(uint32_t *dst, int dw, int dh,
                                             const uint32_t *src, int sw, int sh,
                                             int flatten, int src_has_alpha)
{
    ZWP_CopyOrFlattenToDst(dst, dw, dh, src, sw, sh, flatten, src_has_alpha);
}

#ifdef _WIN32
static void wp_swap_front_and_back_locked(WebpPlayer *p)
{
    if (p->no_front_copy) return;
    uint32_t *tmp = p->front_pixels;
    if (p->direct_back) {
        p->front_pixels = p->work_canvas;
        p->work_canvas = tmp;
        p->has_prev_disp = 0;
    } else {
        p->front_pixels = p->back_pixels;
        p->back_pixels = tmp;
    }
}
#endif

static void wp_sync_timer_to_frame(WebpPlayer *p, uint32_t idx, uint32_t now_ms)
{
    if (!p || !p->entries || idx >= p->frames || now_ms == 0) return;
    uint32_t prefix_ms = 0;
    for (uint32_t i = 0; i < idx; i++) prefix_ms += (uint32_t)p->entries[i].dur_ms;
    p->started = 1;
    p->base_ms = now_ms - prefix_ms;
    p->cur_end = (int)(prefix_ms + (uint32_t)p->entries[idx].dur_ms);
}

int wp_set_frame(WebpPlayer *p, uint32_t target_idx, uint32_t now_ms, int prefetch_next)
{
    if (!p || p->frames == 0) return -1;
    target_idx %= p->frames;
#ifdef _WIN32
    uint32_t next_hint = (prefetch_next >= 0) ? ((uint32_t)prefetch_next % p->frames)
                                              : ((target_idx + 1u) % p->frames);
#else
    (void)prefetch_next;
#endif

    if (p->have && p->cur_idx == target_idx) {
        if (now_ms != 0) wp_sync_timer_to_frame(p, target_idx, now_ms);
#ifdef _WIN32
        if (p->hThread && p->frames > 1 && prefetch_next >= 0) {
            EnterCriticalSection(&p->cs);
            if (p->target_idx != next_hint) {
                p->target_idx = next_hint;
                p->back_ready = 0;
                p->decode_failed = 0;
                if (p->hDoneEvent) ResetEvent(p->hDoneEvent);
                SetEvent(p->hWakeEvent);
            }
            LeaveCriticalSection(&p->cs);
        }
#endif
        return 0;
    }

    if (p->frames <= 1) {
        if (now_ms != 0) wp_sync_timer_to_frame(p, 0, now_ms);
        return 0;
    }

#ifdef _WIN32
    if (p->hThread) {
        int swapped = 0;
        int need_wait = 0;
        EnterCriticalSection(&p->cs);
        if (p->back_ready && p->target_idx == target_idx) {
            wp_swap_front_and_back_locked(p);
            p->cur_idx = target_idx;
            p->have = 1;
            if (now_ms != 0) wp_sync_timer_to_frame(p, target_idx, now_ms);
            p->target_idx = next_hint;
            p->back_ready = 0;
            p->decode_failed = 0;
            if (p->hDoneEvent) ResetEvent(p->hDoneEvent);
            SetEvent(p->hWakeEvent);
            swapped = 1;
        } else {
            p->target_idx = target_idx;
            p->back_ready = 0;
            p->decode_failed = 0;
            if (p->hDoneEvent) ResetEvent(p->hDoneEvent);
            SetEvent(p->hWakeEvent);
            need_wait = 1;
        }
        LeaveCriticalSection(&p->cs);

        if (swapped) return 1;

        if (need_wait && p->hDoneEvent) {
            DWORD t0 = GetTickCount();
            for (;;) {
                WaitForSingleObject(p->hDoneEvent, 250);
                EnterCriticalSection(&p->cs);
                if (p->back_ready && p->target_idx == target_idx) {
                    wp_swap_front_and_back_locked(p);
                    p->cur_idx = target_idx;
                    p->have = 1;
                    if (now_ms != 0) wp_sync_timer_to_frame(p, target_idx, now_ms);
                    p->target_idx = next_hint;
                    p->back_ready = 0;
                    p->decode_failed = 0;
                    ResetEvent(p->hDoneEvent);
                    SetEvent(p->hWakeEvent);
                    LeaveCriticalSection(&p->cs);
                    return 1;
                }
                int failed = p->decode_failed || p->stop_flag;
                LeaveCriticalSection(&p->cs);
                if (failed) return -1;
                if (GetTickCount() - t0 > 3000u) return -1;
            }
        }
        return -1;
    }
#endif

    if (!decode_to_target_on_work(p, target_idx, 0)) return -1;
    if (p->no_front_copy) {
        if (p->back_pixels) ZWP_CopyOrFlattenToDst(p->back_pixels, p->w, p->h, p->work_canvas, p->w, p->h, 0, 0);
    } else if (p->front_pixels) {
        ZWP_CopyOrFlattenToDst(p->front_pixels, p->w, p->h, p->work_canvas, p->w, p->h, 0, 0);
    }
    p->cur_idx = target_idx;
    p->have = 1;
    if (now_ms != 0) wp_sync_timer_to_frame(p, target_idx, now_ms);
    return 1;
}

static uint32_t wp_advance_timer_catchup(WebpPlayer *p, uint32_t shown_idx, uint32_t now_ms)
{
    uint32_t t = now_ms - p->base_ms;
    p->cur_idx = shown_idx;
    if (shown_idx == 0u) {
        uint32_t L = (uint32_t)p->cur_end;
        uint32_t loops = L ? (t / L) : 1u;
        if (loops < 1u) loops = 1u;
        p->base_ms += loops * L;
        p->cur_end = (int)p->entries[0].dur_ms;
    } else {
        p->cur_end += (int)p->entries[shown_idx].dur_ms;
    }

    /* Catch-up frame skipping (matching ZuPather): skip intermediate frame slots if game/OS stalled,
     * and re-anchor cleanly if still behind after a full loop to prevent fast-forward bursts. */
    uint32_t catchup_idx = shown_idx;
    uint32_t steps = 0u;
    while ((int)(now_ms - p->base_ms) >= p->cur_end && steps < p->frames) {
        catchup_idx = (catchup_idx + 1u) % p->frames;
        if (catchup_idx == 0u) {
            p->base_ms += (uint32_t)p->cur_end;
            p->cur_end = (int)p->entries[0].dur_ms;
        } else {
            p->cur_end += (int)p->entries[catchup_idx].dur_ms;
        }
        steps++;
    }
    if ((int)(now_ms - p->base_ms) >= p->cur_end) {
        p->base_ms = now_ms;
        p->cur_end = (int)p->entries[catchup_idx].dur_ms;
    }
    return (catchup_idx + 1u) % p->frames;
}

int wp_consume_ready_to_surface(WebpPlayer *p, uint32_t now_ms,
                                uint32_t *dst, int dst_w, int dst_h, int flatten)
{
    if (!p || !dst || p->frames == 0) return 0;

    if (!p->started) {
        p->started = 1;
        p->base_ms = now_ms;
        p->cur_idx = 0;
        p->cur_end = (int)p->entries[0].dur_ms;
        const uint32_t *src = p->no_front_copy
                                  ? (p->back_pixels ? p->back_pixels : p->work_canvas)
                                  : p->front_pixels;
        wp_copy_or_flatten_to_dst(dst, dst_w, dst_h, src, p->w, p->h, flatten, p->has_alpha);
#ifdef _WIN32
        if (p->no_front_copy && p->hThread && p->hWakeEvent && p->frames > 1) {
            EnterCriticalSection(&p->cs);
            p->target_idx = 1;
            p->back_ready = 0;
            p->decode_failed = 0;
            if (p->hDoneEvent) ResetEvent(p->hDoneEvent);
            SetEvent(p->hWakeEvent);
            LeaveCriticalSection(&p->cs);
        }
#endif
        return 1;
    }

    if (p->frames <= 1) return 0;
    if ((int)(now_ms - p->base_ms) < p->cur_end) return 0;

#ifdef _WIN32
    if (p->hThread) {
        int updated = 0;
        EnterCriticalSection(&p->cs);
        if (p->back_ready && p->target_idx != p->cur_idx) {
            uint32_t shown = p->target_idx;
            const uint32_t *src;
            if (p->no_front_copy) {
                src = p->back_pixels;
            } else {
                wp_swap_front_and_back_locked(p);
                src = p->front_pixels;
            }
            if (src) {
                wp_copy_or_flatten_to_dst(dst, dst_w, dst_h, src, p->w, p->h, flatten, p->has_alpha);
                updated = 1;
            }
            p->target_idx = wp_advance_timer_catchup(p, shown, now_ms);
            p->back_ready = 0;
            p->decode_failed = 0;
            if (p->hDoneEvent) ResetEvent(p->hDoneEvent);
            SetEvent(p->hWakeEvent);
        }
        LeaveCriticalSection(&p->cs);
        return updated;
    }
#endif

    uint32_t nxt = (p->cur_idx + 1u) % p->frames;
    if (!decode_to_target_on_work(p, nxt, 0)) return 0;
    if (!p->no_front_copy && p->front_pixels) {
        memcpy(p->front_pixels, p->work_canvas, (size_t)p->w * (size_t)p->h * 4u);
    } else if (p->no_front_copy && p->back_pixels) {
        memcpy(p->back_pixels, p->work_canvas, (size_t)p->w * (size_t)p->h * 4u);
    }
    wp_copy_or_flatten_to_dst(dst, dst_w, dst_h, p->work_canvas, p->w, p->h, flatten, p->has_alpha);
    wp_advance_timer_catchup(p, nxt, now_ms);
    return 1;
}

int wp_set_frame_to_surface(WebpPlayer *p, uint32_t target_idx, uint32_t now_ms,
                            int prefetch_next, uint32_t *dst, int dst_w, int dst_h,
                            int flatten, int force_copy)
{
    if (!p || !dst || p->frames == 0) return -1;
    target_idx %= p->frames;
    int was_started = p->started;
    if (p->have && p->cur_idx == target_idx && (!force_copy || was_started)) {
        if (now_ms != 0) wp_sync_timer_to_frame(p, target_idx, now_ms);
        if (force_copy) {
            const uint32_t *src = p->no_front_copy
                                      ? (p->back_pixels ? p->back_pixels : p->work_canvas)
                                      : p->front_pixels;
            if (src) wp_copy_or_flatten_to_dst(dst, dst_w, dst_h, src, p->w, p->h, flatten, p->has_alpha);
        }
        if (force_copy) return 1;
        return 0;
    }
    int r = wp_set_frame(p, target_idx, now_ms, prefetch_next);
    if (r < 0) return -1;
    if (r > 0 || force_copy) {
        const uint32_t *src = NULL;
#ifdef _WIN32
        if (p->no_front_copy && p->hThread) EnterCriticalSection(&p->cs);
#endif
        src = p->no_front_copy
                  ? (p->back_pixels ? p->back_pixels : p->work_canvas)
                  : p->front_pixels;
        if (src) wp_copy_or_flatten_to_dst(dst, dst_w, dst_h, src, p->w, p->h, flatten, p->has_alpha);
#ifdef _WIN32
        if (p->no_front_copy && p->hThread) LeaveCriticalSection(&p->cs);
#endif
    }
    return (r > 0 || force_copy) ? 1 : 0;
}

int wp_update(WebpPlayer *p, uint32_t now_ms)
{
    if (!p || p->frames == 0) return 0;

    if (!p->started) {
        p->started = 1;
        p->base_ms = now_ms;
        p->cur_idx = 0;
        p->cur_end = (int)p->entries[0].dur_ms;
        return 1;
    }

    if (p->frames <= 1) return 0;

    uint32_t t = now_ms - p->base_ms;
    if ((int)t < p->cur_end) return 0;

#ifdef _WIN32
    if (p->hThread) {
        int swapped = 0;
        EnterCriticalSection(&p->cs);
        if (p->back_ready && p->target_idx != p->cur_idx) {
            uint32_t nxt = p->target_idx;
            wp_swap_front_and_back_locked(p);
            p->cur_idx = nxt;
            if (nxt == 0) {
                uint32_t L = (uint32_t)p->cur_end;
                uint32_t loops = L ? (t / L) : 1;
                if (loops < 1) loops = 1;
                p->base_ms += loops * L;
                p->cur_end = (int)p->entries[0].dur_ms;
            } else {
                p->cur_end += (int)p->entries[nxt].dur_ms;
                /* If frames were skipped due to long stall, advance timestamp safely without blocking */
                while ((int)(now_ms - p->base_ms) >= p->cur_end) {
                    p->base_ms += (uint32_t)p->entries[nxt].dur_ms;
                }
            }
            p->target_idx = (nxt + 1u) % p->frames;
            p->back_ready = 0;
            p->decode_failed = 0;
            if (p->hDoneEvent) ResetEvent(p->hDoneEvent);
            swapped = 1;
            SetEvent(p->hWakeEvent);
        }
        LeaveCriticalSection(&p->cs);
        return swapped;
    }
#endif

    /* Synchronous fallback (no worker thread) */
    uint32_t nxt = (p->cur_idx + 1u) % p->frames;
    if (!decode_to_target_on_work(p, nxt, 0)) return 0;
    memcpy(p->front_pixels, p->work_canvas, (size_t)p->w * (size_t)p->h * 4u);
    p->cur_idx = nxt;
    if (nxt == 0) {
        uint32_t L = (uint32_t)p->cur_end;
        uint32_t loops = L ? (t / L) : 1;
        if (loops < 1) loops = 1;
        p->base_ms += loops * L;
        p->cur_end = (int)p->entries[0].dur_ms;
    } else {
        p->cur_end += (int)p->entries[nxt].dur_ms;
    }
    return 1;
}

#ifdef _WIN32
/* ========================================================================= */
/* Windows XP Compatible Single-Threaded libwebp Worker Interface Override   */
/* Prevents libwebpdecoder.a(thread_utils.c.obj) from linking Vista+ APIs    */
/* (InitializeCriticalSectionEx / InitializeConditionVariable / etc.).       */
/* ========================================================================= */
typedef int (*ZC_WebPWorkerHook)(void *, void *);

typedef struct {
    void *impl_;
    int status_;
    ZC_WebPWorkerHook hook;
    void *data1;
    void *data2;
    int had_error;
} ZC_WebPWorker;

typedef struct {
    void (*Init)(ZC_WebPWorker *const worker);
    int  (*Reset)(ZC_WebPWorker *const worker);
    int  (*Sync)(ZC_WebPWorker *const worker);
    void (*Launch)(ZC_WebPWorker *const worker);
    void (*Execute)(ZC_WebPWorker *const worker);
    void (*End)(ZC_WebPWorker *const worker);
} ZC_WebPWorkerInterface;

static void zc_webp_worker_init(ZC_WebPWorker *const worker) {
    if (worker) {
        memset(worker, 0, sizeof(*worker));
    }
}

static int zc_webp_worker_sync(ZC_WebPWorker *const worker) {
    return worker ? !worker->had_error : 1;
}

static int zc_webp_worker_reset(ZC_WebPWorker *const worker) {
    if (!worker) return 0;
    worker->had_error = 0;
    worker->status_ = 1;
    return 1;
}

static void zc_webp_worker_execute(ZC_WebPWorker *const worker) {
    if (worker && worker->hook) {
        worker->had_error |= !worker->hook(worker->data1, worker->data2);
    }
}

static void zc_webp_worker_launch(ZC_WebPWorker *const worker) {
    zc_webp_worker_execute(worker);
}

static void zc_webp_worker_end(ZC_WebPWorker *const worker) {
    if (worker) {
        worker->status_ = 0;
    }
}

static ZC_WebPWorkerInterface s_zc_webp_worker_iface = {
    zc_webp_worker_init,
    zc_webp_worker_reset,
    zc_webp_worker_sync,
    zc_webp_worker_launch,
    zc_webp_worker_execute,
    zc_webp_worker_end
};

const ZC_WebPWorkerInterface *WebPGetWorkerInterface(void) {
    return &s_zc_webp_worker_iface;
}

int WebPSetWorkerInterface(const ZC_WebPWorkerInterface *const winterface) {
    if (!winterface || !winterface->Init || !winterface->Reset ||
        !winterface->Sync || !winterface->Launch || !winterface->Execute ||
        !winterface->End) {
        return 0;
    }
    s_zc_webp_worker_iface = *winterface;
    return 1;
}
#endif
