#include "zc_native_runner.h"
#include "zc_arm64_jit.h"
#include "zc_native_blitter_inject.h"
#include "zc_native_webp_inject.h"
#include "zc_x86_patch_exec.h"
#include "../common/zc_platform.h"

#include <stdio.h>
#include <string.h>

#define TAG "ZC_NAT_RUN"

int zc_native_runner_init(ZcNativeRunner *runner, const char *exe_path,
                          const char *game_root, int trace_calls) {
    if (!runner || !exe_path || !game_root) return -1;
    memset(runner, 0, sizeof(*runner));

    zc_aot_table_reset();
    zc_jit_init();
    zc_jit_reset();

    if (zc_win32_native_init(&runner->shim, game_root, trace_calls) != 0) {
        return -2;
    }
    zc_win32_native_set_dll_hook(&runner->shim, zc_native_webp_on_dll_loaded);
    zc_win32_native_set_dll_post_init_hook(&runner->shim, zc_native_blitter_on_dll_loaded);

    if (zc_native_pe_load_file(&runner->shim.arena, exe_path, 0,
                               zc_win32_native_resolve_import,
                               &runner->shim, &runner->shim.main_image) != 0) {
        zc_win32_native_destroy(&runner->shim);
        return -3;
    }

    zc_native_blitter_install(&runner->shim);
    /* If OEP jumps via E9 (e.g. GARR stub to .zldr), mark its entry page patched dynamically */
    if (runner->shim.main_image.entry_va != 0u &&
        zc_rd8(runner->shim.arena.base, runner->shim.main_image.entry_va) == 0xE9u) {
        zc_arena_mark_patched(&runner->shim.arena, runner->shim.main_image.entry_va & ~0xFFFu, 0x1000u);
    }

    zc_wr32(runner->shim.arena.base, ZC_GUEST_PEB_BASE + 0x08u,
            runner->shim.main_image.image_base);

    /* Push exit sentinel onto main stack top */
    zc_wr32(runner->shim.arena.base, ZC_GUEST_STACK_TOP, ZC_GUEST_EXIT_SENTINEL);

    zc_cpu_init_main(&runner->shim.main_cpu, &runner->shim.arena, &runner->shim,
                     runner->shim.main_image.entry_va, ZC_GUEST_TEB_BASE,
                     ZC_GUEST_STACK_TOP);

    runner->initialized = 1;
    return 0;
}

void zc_native_runner_set_audio_callbacks(ZcNativeRunner *runner, const ZcNativeAudioCallbacks *cb) {
    if (!runner || !runner->initialized) return;
    zc_win32_native_set_audio_callbacks(&runner->shim, cb);
}

int zc_native_runner_step(ZcNativeRunner *runner, uint64_t max_insns) {
    if (!runner || !runner->initialized) return -1;
    if (runner->shim.stats.exit_requested) return 2;
    if (runner->shim.stats.halted_on_missing) return 1;

    ZcCpu *c = &runner->shim.main_cpu;
    int rc = zc_native_exec_until_sentinel(c, c->eip, max_insns);

    if (runner->shim.stats.halted_on_missing) return 1;
    if (runner->shim.stats.exit_requested) return 2;
    if (c->eip >= ZC_GUEST_EXIT_SENTINEL && c->eip < ZC_GUEST_SENTINEL_END) {
        runner->shim.stats.exit_requested = 1;
        runner->shim.stats.exit_code = c->eax;
        snprintf(runner->shim.stats.last_halt_reason,
                 sizeof(runner->shim.stats.last_halt_reason),
                 "OEP returned cleanly with EAX=%u", c->eax);
        return 2;
    }
    return (rc < 0) ? -2 : 0;
}

void zc_native_runner_request_stop(ZcNativeRunner *runner) {
    if (!runner || !runner->initialized) return;
    zc_win32_native_signal_stop(&runner->shim);
}

void zc_native_runner_push_mouse(ZcNativeRunner *runner, int32_t x, int32_t y,
                                 uint32_t message, uint32_t wparam) {
    if (!runner || !runner->initialized) return;
    zc_win32_native_push_mouse(&runner->shim, x, y, message, wparam);
}

void zc_native_runner_push_key(ZcNativeRunner *runner, uint32_t vk, int down) {
    if (!runner || !runner->initialized) return;
    zc_win32_native_push_key(&runner->shim, vk, down);
}

int zc_native_runner_is_in_gameplay(const ZcNativeRunner *runner) {
    if (!runner || !runner->initialized) return 0;
    return zc_win32_native_is_in_gameplay(&runner->shim);
}

int zc_native_runner_is_gameplay_paused(const ZcNativeRunner *runner) {
    if (!runner || !runner->initialized) return 0;
    return zc_win32_native_is_gameplay_paused(&runner->shim);
}

void zc_native_runner_request_gameplay_pause(ZcNativeRunner *runner) {
    if (!runner || !runner->initialized) return;
    zc_win32_native_request_gameplay_pause(&runner->shim);
}

int zc_native_runner_copy_frame(ZcNativeRunner *runner, uint32_t *out_rgba, uint32_t max_pixels,
                                uint32_t *out_w, uint32_t *out_h, uint64_t *out_frame_id) {
    if (!runner || !runner->initialized) return -1;
    return zc_win32_native_copy_framebuffer(&runner->shim, out_rgba, max_pixels,
                                            out_w, out_h, out_frame_id);
}

int zc_native_runner_wait_copy_frame(ZcNativeRunner *runner, uint32_t *out_rgba, uint32_t max_pixels,
                                     uint64_t last_frame_id, uint32_t timeout_ms,
                                     uint32_t *out_w, uint32_t *out_h, uint64_t *out_frame_id) {
    if (!runner || !runner->initialized) return -1;
    return zc_win32_native_wait_copy_framebuffer(&runner->shim, out_rgba, max_pixels,
                                                 last_frame_id, timeout_ms, out_w, out_h, out_frame_id);
}

int zc_native_runner_poll_open_url(ZcNativeRunner *runner, char *out_url, size_t out_cap) {
    if (!runner || !runner->initialized) return 0;
    return zc_win32_native_poll_open_url(&runner->shim, out_url, out_cap);
}

void zc_native_runner_set_hw_pointer(ZcNativeRunner *runner, int active) {
    if (!runner || !runner->initialized) return;
    zc_win32_native_set_hw_pointer(&runner->shim, active);
}

uint32_t zc_native_runner_get_cursor_gen(ZcNativeRunner *runner) {
    if (!runner || !runner->initialized) return 0u;
    return zc_win32_native_get_cursor_gen(&runner->shim);
}

int zc_native_runner_copy_cursor(ZcNativeRunner *runner, int *out_mode, int *out_w, int *out_h,
                                 int *out_hot_x, int *out_hot_y, uint32_t *out_argb, size_t max_pixels) {
    if (!runner || !runner->initialized) return 0;
    return zc_win32_native_copy_cursor(&runner->shim, out_mode, out_w, out_h,
                                       out_hot_x, out_hot_y, out_argb, max_pixels);
}

void zc_native_runner_destroy(ZcNativeRunner *runner) {
    if (!runner || !runner->initialized) return;
    zc_win32_native_destroy(&runner->shim);
    memset(runner, 0, sizeof(*runner));
}
