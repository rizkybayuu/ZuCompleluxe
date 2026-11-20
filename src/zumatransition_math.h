/* zumatransition_math.h - Pure Hybrid Time-Warp & Checkpoint Sync Math
 *
 * Shared between zumatransition.dll and standalone unit tests.
 */
#ifndef ZUMATRANSITION_MATH_H
#define ZUMATRANSITION_MATH_H

#include <stdint.h>
#include <math.h>

typedef enum ZtrWarpMode {
    ZTR_WARP_FRONT_WEIGHTED = 0, /* C2 smooth, front-weighted beta bump (tuned for Blender Quintic cameras) */
    ZTR_WARP_QUINTIC        = 1, /* Symmetric C2 quintic smoothstep */
    ZTR_WARP_HERMITE        = 2, /* Symmetric C1 cubic Hermite smoothstep (lowest peak speed) */
    ZTR_WARP_LINEAR         = 3  /* Uniform speed across G + D */
} ZtrWarpMode;

typedef struct ZtrPlan {
    uint32_t start_frame;    /* Source panel frame when trigger fired (0..loop-1) */
    uint32_t checkpoint;     /* Next aligned checkpoint C (0, 30, 60, 90, 120, ...) */
    uint32_t gap_frames;     /* G: frames to advance source panel before camera move starts */
    uint32_t clip_frames;    /* D: frames in transition camera clip */
    uint32_t loop_frames;    /* Source panel loop length (e.g. 148) */
    uint32_t dst_loop_frames;/* Target panel loop length (e.g. 151) */
    uint32_t landing_frame;  /* Target panel frame upon landing: (C + D) % dst_loop */
    uint32_t total_virtual;  /* L = G + D */
    double   fps;            /* Authoring framerate (e.g. 30.0) */
    double   total_sec;      /* Total playback wall-clock duration T_sec */
    double   n_ref;          /* Reference frames at 1.0x over T_sec (= fps * T_sec) */
    double   surplus;        /* Delta = L - n_ref >= 0 */
    ZtrWarpMode warp_mode;
} ZtrPlan;

static inline void ztr_compute_plan(
    uint32_t src_frame,
    uint32_t interval,
    uint32_t clip_frames,
    uint32_t loop_frames,
    uint32_t dst_loop_frames,
    double   fps,
    double   adaptive_sec_per_gap,
    ZtrWarpMode warp_mode,
    ZtrPlan *out)
{
    if (!out) return;
    if (fps < 1.0) fps = 30.0;
    if (clip_frames < 1u) clip_frames = 1u;
    if (loop_frames < 1u) loop_frames = 150u;
    if (dst_loop_frames < 1u) dst_loop_frames = loop_frames;
    if (adaptive_sec_per_gap < 0.0) adaptive_sec_per_gap = 0.0;

    uint32_t t = src_frame % loop_frames;
    uint32_t C = 0;
    uint32_t G = 0;

    if (interval > 0u) {
        /* Reject trailing stub checkpoints less than half an interval before wrap (e.g. C=150 on 151-frame loop) */
        uint32_t valid_limit = (loop_frames >= interval) ? (loop_frames - (interval / 2u)) : 1u;
        uint32_t rem = t % interval;
        if (rem == 0u && t < valid_limit) {
            C = t;
            G = 0u;
        } else {
            uint32_t next_c = (rem == 0u) ? (t + interval) : (t + (interval - rem));
            if (next_c >= valid_limit) {
                C = 0u;
                G = (t == 0u) ? 0u : (loop_frames - t);
            } else {
                C = next_c;
                G = next_c - t;
            }
        }
    }

    uint32_t L = G + clip_frames;
    double base_sec = (double)clip_frames / fps;
    double T_sec = base_sec + adaptive_sec_per_gap * (double)G;
    double max_sec = (double)L / fps; /* Never run slower than 1.0x */
    if (T_sec > max_sec) T_sec = max_sec;
    if (T_sec < 0.05) T_sec = 0.05;

    double n_ref = fps * T_sec;
    double surplus = (double)L - n_ref;
    if (surplus < 0.0) surplus = 0.0;

    out->start_frame     = t;
    out->checkpoint      = C;
    out->gap_frames      = G;
    out->clip_frames     = clip_frames;
    out->loop_frames     = loop_frames;
    out->dst_loop_frames = dst_loop_frames;
    out->landing_frame   = (interval > 0u) ? ((C + clip_frames) % dst_loop_frames) : (clip_frames % dst_loop_frames);
    out->total_virtual   = L;
    out->fps             = fps;
    out->total_sec       = T_sec;
    out->n_ref           = n_ref;
    out->surplus         = surplus;
    out->warp_mode       = warp_mode;
}

/* Evaluate continuous virtual frame position s(u) in [0, L] for normalized time u in [0, 1].
 * Guarantees:
 *   - s(0) = 0, s(1) = L
 *   - Strictly monotonic (s'(u) >= n_ref > 0 everywhere)
 *   - For front_weighted / quintic / hermite:
 *       instantaneous playback speed v(0) = 1.0x and v(1) = 1.0x!
 *   - When G == 0 (surplus == 0): exact linear 1.0x: s(u) = D * u.
 */
static inline double ztr_eval_warp_pos(const ZtrPlan *plan, double u)
{
    if (!plan) return 0.0;
    if (u <= 0.0) return 0.0;
    if (u >= 1.0) return (double)plan->total_virtual;
    if (plan->surplus <= 1e-9 || plan->warp_mode == ZTR_WARP_LINEAR) {
        return (double)plan->total_virtual * u;
    }

    double f = u;
    double u2 = u * u;
    double u3 = u2 * u;
    switch (plan->warp_mode) {
        case ZTR_WARP_FRONT_WEIGHTED:
            /* Integral of 60 * x^2 * (1-x)^3 dx = u^3 * (20 - 45u + 36u^2 - 10u^3)
             * Peaks at u = 0.40, C2 smooth (f'(0)=f'(1)=f''(0)=f''(1)=0). */
            f = u3 * (20.0 - 45.0 * u + 36.0 * u2 - 10.0 * u3);
            break;
        case ZTR_WARP_QUINTIC:
            /* Integral of 30 * x^2 * (1-x)^2 dx = u^3 * (10 - 15u + 6u^2)
             * Peaks at u = 0.50, C2 smooth. */
            f = u3 * (10.0 - 15.0 * u + 6.0 * u2);
            break;
        case ZTR_WARP_HERMITE:
            /* Integral of 6 * x * (1-x) dx = u^2 * (3 - 2u)
             * Peaks at u = 0.50, C1 smooth, lowest peak velocity. */
            f = u2 * (3.0 - 2.0 * u);
            break;
        default:
            f = u;
            break;
    }

    double s = plan->n_ref * u + plan->surplus * f;
    if (s < 0.0) s = 0.0;
    if (s > (double)plan->total_virtual) s = (double)plan->total_virtual;
    return s;
}

/* Instantaneous playback speed multiplier relative to 1.0x (fps frames/sec). */
static inline double ztr_eval_warp_speed(const ZtrPlan *plan, double u)
{
    if (!plan || plan->n_ref <= 1e-9) return 1.0;
    if (u < 0.0) u = 0.0;
    if (u > 1.0) u = 1.0;
    if (plan->surplus <= 1e-9) return 1.0;
    if (plan->warp_mode == ZTR_WARP_LINEAR) {
        return (double)plan->total_virtual / plan->n_ref;
    }

    double df = 1.0;
    double om = 1.0 - u;
    switch (plan->warp_mode) {
        case ZTR_WARP_FRONT_WEIGHTED:
            df = 60.0 * u * u * om * om * om;
            break;
        case ZTR_WARP_QUINTIC:
            df = 30.0 * u * u * om * om;
            break;
        case ZTR_WARP_HERMITE:
            df = 6.0 * u * om;
            break;
        default:
            df = 1.0;
            break;
    }
    return 1.0 + (plan->surplus / plan->n_ref) * df;
}

/* Map normalized time u in [0, 1) to nearest virtual frame index in [0, L-1]. */
static inline uint32_t ztr_eval_nearest_frame(const ZtrPlan *plan, double u)
{
    if (!plan || plan->total_virtual == 0u) return 0u;
    double s = ztr_eval_warp_pos(plan, u);
    long idx = (long)floor(s + 0.5);
    if (idx < 0) idx = 0;
    if ((uint32_t)idx >= plan->total_virtual) idx = (long)(plan->total_virtual - 1u);
    return (uint32_t)idx;
}

#endif /* ZUMATRANSITION_MATH_H */
