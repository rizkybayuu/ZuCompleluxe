#include "zc_native_runner.h"
#include "../common/zc_platform.h"

#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

extern void zc_x86_dump_profile(void);
extern void zc_blitter_dump_stats(void);

static ZcNativeRunner *g_dbg_runner = NULL;
static void on_sigsegv(int sig, siginfo_t *si, void *uc) {
    (void)uc;
    if (g_dbg_runner) {
        ZcWin32Native *s = &g_dbg_runner->shim;
        uint64_t faddr = (uint64_t)(uintptr_t)si->si_addr - (uint64_t)(uintptr_t)s->arena.base;
        fprintf(stderr, "SIGSEGV(%d) fault_guest_va=0x%llx si_addr=%p arena_base=%p api=%llu frames=%llu\n",
                sig, (unsigned long long)faddr, si->si_addr, (void *)s->arena.base,
                (unsigned long long)s->stats.total_api_calls,
                (unsigned long long)s->frames_presented);
        const ZcCpu *mc = &s->main_cpu;
        fprintf(stderr, "  [T0] EIP=0x%08x ESP=0x%08x EBP=0x%08x EAX=0x%08x EBX=0x%08x ECX=0x%08x EDX=0x%08x ESI=0x%08x EDI=0x%08x insns=%llu\n",
                mc->eip, mc->esp, mc->ebp, mc->eax, mc->ebx, mc->ecx, mc->edx, mc->esi, mc->edi,
                (unsigned long long)mc->insns_executed);
        for (uint32_t i = 1; i < ZC_MAX_NATIVE_THREADS; ++i) {
            if (s->threads[i].in_use) {
                const ZcCpu *wc = &s->threads[i].cpu;
                fprintf(stderr, "  [T%u tid=%u] EIP=0x%08x ESP=0x%08x EBP=0x%08x EAX=0x%08x EBX=0x%08x ECX=0x%08x EDX=0x%08x ESI=0x%08x EDI=0x%08x insns=%llu\n",
                        i, s->threads[i].tid, wc->eip, wc->esp, wc->ebp, wc->eax, wc->ebx, wc->ecx, wc->edx, wc->esi, wc->edi,
                        (unsigned long long)wc->insns_executed);
                if (wc->esp > 0x1000u && wc->esp < 0x7E000000u) {
                    fprintf(stderr, "    T%u stack:", i);
                    for (uint32_t k = 0; k < 10; ++k) {
                        uint32_t v = 0; memcpy(&v, s->arena.base + wc->esp + k * 4u, 4);
                        fprintf(stderr, " %08x", v);
                    }
                    fprintf(stderr, "\n    T%u bt:", i);
                    uint32_t bp = wc->ebp;
                    for (int d = 0; d < 8 && bp > 0x1000u && bp < 0x7E000000u; ++d) {
                        uint32_t next_bp = 0, ret = 0;
                        memcpy(&next_bp, s->arena.base + bp, 4);
                        memcpy(&ret, s->arena.base + bp + 4u, 4);
                        fprintf(stderr, " -> 0x%08x", ret);
                        if (next_bp <= bp) break;
                        bp = next_bp;
                    }
                    fprintf(stderr, "\n");
                }
                if (wc->edx >= 0x10000000u && wc->edx < 0x40000000u) {
                    fprintf(stderr, "    T%u [EDX-32..+32 @ 0x%08x]:", i, wc->edx);
                    for (int k = -8; k < 8; ++k) {
                        uint32_t v = 0; memcpy(&v, s->arena.base + (uint32_t)((int32_t)wc->edx + k * 4), 4);
                        fprintf(stderr, " %08x", v);
                    }
                    fprintf(stderr, "\n");
                }
                if (wc->ebx >= 0x10000000u && wc->ebx < 0x40000000u) {
                    fprintf(stderr, "    T%u [EBX-16..+32 @ 0x%08x]:", i, wc->ebx);
                    for (int k = -4; k < 8; ++k) {
                        uint32_t v = 0; memcpy(&v, s->arena.base + (uint32_t)((int32_t)wc->ebx + k * 4), 4);
                        fprintf(stderr, " %08x", v);
                    }
                    fprintf(stderr, "\n");
                }
                if (wc->esi >= 0x10000000u && wc->esi < 0x40000000u) {
                    fprintf(stderr, "    T%u [ESI-16..+64 @ 0x%08x]:", i, wc->esi);
                    for (int k = -4; k < 16; ++k) {
                        uint32_t v = 0; memcpy(&v, s->arena.base + (uint32_t)((int32_t)wc->esi + k * 4), 4);
                        fprintf(stderr, " %08x", v);
                    }
                    fprintf(stderr, "\n");
                }
            }
        }
        /* Scan 'ZCHP' bump blocks up to heap_cursor around 0x124b0000..0x124f0000 */
        fprintf(stderr, "  heap_cursor=0x%08x heap_mapped_end=0x%08x ZCHP near 0x124b0000..0x124f0000:\n",
                s->heap_cursor, s->heap_mapped_end);
        uint32_t p = 0x10000000u;
        uint32_t lim = s->heap_cursor;
        if (lim > 0x40000000u) lim = 0x40000000u;
        uint32_t guard = 0;
        while (p + 16u <= lim && guard++ < 500000u) {
            uint32_t sz = 0, magic = 0;
            memcpy(&sz, s->arena.base + p, 4);
            memcpy(&magic, s->arena.base + p + 4u, 4);
            if (magic != 0x5A434850u) {
                fprintf(stderr, "    [CORRUPT/END] at 0x%08x sz=0x%08x magic=0x%08x\n", p, sz, magic);
                break;
            }
            uint32_t blk_end = p + 16u + ((sz + 15u) & ~15u);
            if (blk_end >= 0x124b8000u && p <= 0x124ea000u) {
                fprintf(stderr, "    ZCHP hdr=0x%08x data=0x%08x size=0x%x end=0x%08x\n", p, p + 16u, sz, blk_end);
            }
            if (blk_end <= p) break;
            p = blk_end;
        }
    }
    zc_x86_dump_profile();
    _exit(139);
}

static int write_png_rgb(const char *path, const uint32_t *rgba, uint32_t w, uint32_t h) {
    /* Minimal uncompressed PNG writer? Actually PPM or use zlib if needed, wait: let's write PPM or PNG via zlib */
    FILE *fp = fopen(path, "wb");
    if (!fp) return -1;
    fprintf(fp, "P6\n%u %u\n255\n", w, h);
    for (uint32_t i = 0; i < w * h; ++i) {
        uint32_t p = rgba[i];
        uint8_t rgb[3] = { (uint8_t)(p & 0xFFu), (uint8_t)((p >> 8) & 0xFFu), (uint8_t)((p >> 16) & 0xFFu) };
        fwrite(rgb, 1, 3, fp);
    }
    fclose(fp);
    return 0;
}

typedef struct {
    int    x;
    int    y;
    double delay_sec;
    int    sent;
    int    is_middle;
    uint32_t key_vk;
} ClickStep;

typedef struct {
    ZcNativeRunner *runner;
    double          t0;
    ClickStep       steps[16];
    int             step_count;
    int             next_step;
    double          last_event_t;
    uint64_t        load_done_frame;
    volatile int    stop;
} ClickWatchCtx;

static void *click_watchdog_proc(void *arg) {
    ClickWatchCtx *cw = (ClickWatchCtx *)arg;
    double last_log = 0.0;
    int load_done = 0;
    while (!cw->stop) {
        usleep(100000); /* 100 ms */
        double dt = zc_time_now_sec() - cw->t0;
        ZcWin32Native *s = &cw->runner->shim;
        uint64_t fr = s->frames_presented;
        if (cw->step_count > 0 && cw->next_step < cw->step_count) {
            if (!load_done && s->threads[3].in_use && s->threads[3].finished) {
                load_done = 1;
                cw->load_done_frame = fr;
                cw->last_event_t = dt;
                fprintf(stderr, "[WATCH t=%.2fs] T3 loading finished at frames=%llu\n",
                        dt, (unsigned long long)fr);
            }
            if (load_done && fr >= cw->load_done_frame + 6u) {
                ClickStep *cs = &cw->steps[cw->next_step];
                if ((dt - cw->last_event_t) >= cs->delay_sec) {
                    if (cs->key_vk != 0u) {
                        fprintf(stderr, "[KEY#%d t=%.2fs] vk=0x%02x in_gameplay=%d frames=%llu\n",
                                cw->next_step, dt, cs->key_vk,
                                zc_native_runner_is_in_gameplay(cw->runner),
                                (unsigned long long)fr);
                        zc_native_runner_push_key(cw->runner, cs->key_vk, 1);
                        usleep(60000);
                        zc_native_runner_push_key(cw->runner, cs->key_vk, 0);
                    } else {
                        fprintf(stderr, "[%sCLICK#%d t=%.2fs] (%d, %d) frames=%llu\n",
                                cs->is_middle ? "M" : "", cw->next_step, dt,
                                cs->x, cs->y, (unsigned long long)fr);
                        zc_native_runner_push_mouse(cw->runner, cs->x, cs->y, 0x0200u, 0u);
                        usleep(40000);
                        if (cs->is_middle) {
                            zc_native_runner_push_mouse(cw->runner, cs->x, cs->y, 0x0207u, 0x0010u);
                            usleep(60000);
                            zc_native_runner_push_mouse(cw->runner, cs->x, cs->y, 0x0208u, 0u);
                        } else {
                            zc_native_runner_push_mouse(cw->runner, cs->x, cs->y, 0x0201u, 1u);
                            usleep(60000);
                            zc_native_runner_push_mouse(cw->runner, cs->x, cs->y, 0x0202u, 0u);
                        }
                    }
                    cs->sent = 1;
                    cw->next_step++;
                    cw->last_event_t = zc_time_now_sec() - cw->t0;
                }
            }
        }
        if (dt - last_log >= 2.0) {
            last_log = dt;
            fprintf(stderr, "[TICK t=%.2fs] frames=%llu insns=%llu api=%llu dlls=%u webp=%llu\n",
                    dt, (unsigned long long)fr,
                    (unsigned long long)s->main_cpu.insns_executed,
                    (unsigned long long)s->stats.total_api_calls,
                    s->loaded_dll_count,
                    (unsigned long long)s->webp_hijack_calls);
        }
    }
    return NULL;
}

int main(int argc, char **argv) {
    const char *exe_path = argc > 1 ? argv[1] : "./Zuma.exe";
    const char *game_root = argc > 2 ? argv[2] : ".";
    uint32_t target_frames = argc > 3 ? (uint32_t)atoi(argv[3]) : 4u;
    const char *out_ppm = argc > 4 ? argv[4] : "compat/android/build/tools/frame_native.ppm";
    int trace = argc > 5 ? atoi(argv[5]) : 0;

    ZcNativeRunner runner;
    g_dbg_runner = &runner;
    struct sigaction sa; memset(&sa, 0, sizeof(sa));
    sa.sa_sigaction = on_sigsegv; sa.sa_flags = SA_SIGINFO;
    sigaction(SIGSEGV, &sa, NULL);
    double t0 = zc_time_now_sec();
    int rc = zc_native_runner_init(&runner, exe_path, game_root, trace);
    if (rc != 0) {
        fprintf(stderr, "zc_native_runner_init failed: %d\n", rc);
        return 1;
    }
    runner.shim.stop_after_frames = target_frames;
    const char *env_lo = getenv("ZC_INTERP_LO");
    const char *env_hi = getenv("ZC_INTERP_HI");
    if (env_lo && env_hi) {
        uint32_t lo = (uint32_t)strtoul(env_lo, NULL, 0);
        uint32_t hi = (uint32_t)strtoul(env_hi, NULL, 0);
        if (hi > lo) {
            fprintf(stderr, "Forcing interpreter bisect range [0x%08x, 0x%08x)\n", lo, hi);
            zc_arena_mark_patched(&runner.shim.arena, lo, hi - lo);
        }
    }

    ClickWatchCtx cw;
    memset(&cw, 0, sizeof(cw));
    cw.runner = &runner;
    cw.t0 = t0;
    const char *script_env = getenv("ZC_CLICK_SCRIPT");
    if (script_env && script_env[0]) {
        char buf_s[512];
        snprintf(buf_s, sizeof(buf_s), "%s", script_env);
        char *tok = strtok(buf_s, ",");
        while (tok && cw.step_count < 16) {
            int cx = 0, cy = 0, is_mid = 0;
            uint32_t kv = 0u;
            double cd = 1.0;
            if (tok[0] == 'K' && tok[1] == ':' &&
                sscanf(tok + 2, "%u:%lf", &kv, &cd) >= 1 && kv > 0u) {
            } else if (tok[0] == 'M' && tok[1] == ':' &&
                sscanf(tok + 2, "%d:%d:%lf", &cx, &cy, &cd) >= 2) {
                is_mid = 1;
            } else if (sscanf(tok, "%d:%d:%lf", &cx, &cy, &cd) < 2) {
                tok = strtok(NULL, ",");
                continue;
            }
            cw.steps[cw.step_count].x = cx;
            cw.steps[cw.step_count].y = cy;
            cw.steps[cw.step_count].delay_sec = cd;
            cw.steps[cw.step_count].is_middle = is_mid;
            cw.steps[cw.step_count].key_vk = kv;
            cw.step_count++;
            tok = strtok(NULL, ",");
        }
        fprintf(stderr, "Loaded %d scripted click(s) from ZC_CLICK_SCRIPT\n", cw.step_count);
    } else {
        const char *click_env = getenv("ZC_CLICK_AFTER_LOAD");
        if (click_env && click_env[0]) {
            int cx = 0, cy = 0;
            if (sscanf(click_env, "%d:%d", &cx, &cy) == 2) {
                cw.steps[0].x = cx;
                cw.steps[0].y = cy;
                cw.steps[0].delay_sec = 0.8;
                cw.step_count = 1;
                fprintf(stderr, "Will inject CLICK HERE TO PLAY at (%d, %d) after loading finishes\n", cx, cy);
            }
        }
    }
    pthread_t watch_th;
    pthread_create(&watch_th, NULL, click_watchdog_proc, &cw);

    int step_rc = 0;
    for (int iter = 0; iter < 500; ++iter) {
        step_rc = zc_native_runner_step(&runner, 5000000ULL);
        if ((iter % 10) == 0 || runner.shim.frames_presented >= target_frames || step_rc != 0) {
            fprintf(stderr, "[PROG iter=%d t=%.2fs] frames=%llu insns=%llu api=%llu dlls=%u webp=%llu\n",
                    iter, zc_time_now_sec() - t0,
                    (unsigned long long)runner.shim.frames_presented,
                    (unsigned long long)runner.shim.main_cpu.insns_executed,
                    (unsigned long long)runner.shim.stats.total_api_calls,
                    runner.shim.loaded_dll_count,
                    (unsigned long long)runner.shim.webp_hijack_calls);
        }
        if (step_rc != 0) break;
        if (runner.shim.frames_presented >= target_frames) break;
        if (zc_time_now_sec() - t0 > 240.0) {
            fprintf(stderr, "Timeout 240s reached (insns=%llu, api=%llu, frames=%llu)\n",
                    (unsigned long long)runner.shim.main_cpu.insns_executed,
                    (unsigned long long)runner.shim.stats.total_api_calls,
                    (unsigned long long)runner.shim.frames_presented);
            break;
        }
    }
    cw.stop = 1;
    pthread_join(watch_th, NULL);

    double elapsed = zc_time_now_sec() - t0;
    uint32_t w = 640, h = 480;
    uint64_t fid = 0;
    uint32_t *buf = (uint32_t *)calloc(2048u * 2048u, 4u);
    uint64_t non_black = 0;
    if (buf && zc_native_runner_copy_frame(&runner, buf, 2048u * 2048u, &w, &h, &fid) == 0) {
        for (uint32_t i = 0; i < w * h; ++i) {
            if ((buf[i] & 0x00FFFFFFu) != 0) non_black++;
        }
        write_png_rgb(out_ppm, buf, w, h);
    }
    free(buf);

    zc_win32_native_dump_summary(&runner.shim);
    zc_x86_dump_profile();
    zc_blitter_dump_stats();
    int32_t cmode = 0, cw_cur = 0, ch_cur = 0, chx = 0, chy = 0;
    zc_native_runner_copy_cursor(&runner, &cmode, &cw_cur, &ch_cur, &chx, &chy, NULL, 0);
    uint32_t cgen = zc_native_runner_get_cursor_gen(&runner);
    char purl[512] = "";
    zc_native_runner_poll_open_url(&runner, purl, sizeof(purl));
    printf("CURSOR_URL: cursor_gen=%u mode=%d custom=%dx%d hot=(%d,%d) in_gameplay=%d open_url=\"%s\"\n",
           cgen, cmode, cw_cur, ch_cur, chx, chy, zc_native_runner_is_in_gameplay(&runner), purl);
    printf("RESULT: step_rc=%d elapsed=%.3fs %ux%u frames=%llu non_black=%llu missing=%u dlls=%u webp_hijacks=%llu halt=\"%s\"\n",
           step_rc, elapsed, w, h, (unsigned long long)runner.shim.frames_presented,
           (unsigned long long)non_black, runner.shim.missing_api_count,
           runner.shim.loaded_dll_count, (unsigned long long)runner.shim.webp_hijack_calls,
           runner.shim.stats.last_halt_reason);

    zc_native_runner_destroy(&runner);
    return (non_black > 0 && runner.shim.missing_api_count == 0) ? 0 : 2;
}
