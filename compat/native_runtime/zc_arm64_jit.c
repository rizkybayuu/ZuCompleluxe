#include "zc_arm64_jit.h"
#include "../common/zc_platform.h"

#include <pthread.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

#define TAG "ZC_ARM64_JIT"

#if defined(__aarch64__)

#define ZC_JIT_CACHE_SIZE (16u * 1024u * 1024u)
#define ZC_JIT_MAX_INSNS  64u
#define ZC_JIT_BLK_WORDS  4096u

/* Fixed host register allocation inside JIT loop & blocks (NEVER touch X18!) */
enum {
    R_T0  = 0,  /* W0/X0  scratch / return next_eip */
    R_T1  = 1,  /* W1/X1  scratch / return insn_count */
    R_T2  = 2,  /* W2/X2  scratch */
    R_T3  = 3,  /* W3/X3  scratch */
    R_EA  = 4,  /* W4/X4  effective guest VA */
    R_VAL = 5,  /* W5/X5  scratch value */
    R_A   = 6,  /* W6/X6  ALU lhs */
    R_B   = 7,  /* W7/X7  ALU rhs */
    R_RES = 8,  /* W8/X8  ALU result */
    R_PG  = 14, /* X14    &g_zc_jit_pages[0] (loop only) */
    R_BUD = 15, /* X15    remaining insn budget (loop only) */
    R_CPU = 19, /* X19    ZcCpu *c */
    R_MEM = 20, /* X20    uint8_t *mem */
    R_EAX = 21  /* W21..W28 = EAX, ECX, EDX, EBX, ESP, EBP, ESI, EDI */
};

static inline int gpr_w(int x86_r) {
    return R_EAX + (x86_r & 7);
}

typedef uint32_t (*ZcJitLoopFn)(ZcCpu *c, uint64_t max_insns,
                                uint32_t expected_ret_va, uint32_t min_unwind_esp,
                                void *jit_pages);

static pthread_mutex_t g_jit_mtx = PTHREAD_MUTEX_INITIALIZER;
static uint8_t        *g_jit_cache = NULL;
static uint32_t        g_jit_tramp_end = 0u;
static uint32_t        g_jit_cursor = 0u;
static ZcJitLoopFn     g_jit_loop_fn = NULL;
static int             g_jit_avail = 0;

/* 2-level O(1) directory matching g_zc_aot_pages */
static void          **g_zc_jit_pages[ZC_NUM_PAGES] = {0};

/* =========================================================================
 * A64 Code Emitter
 * ========================================================================= */
typedef struct JitBuf {
    uint32_t *w;
    uint32_t  cap;
    uint32_t  len;
    int       overflow;
} JitBuf;

static inline void emit(JitBuf *b, uint32_t insn) {
    if (b->len < b->cap) b->w[b->len++] = insn;
    else b->overflow = 1;
}

static inline uint32_t em_ret(void) { return 0xD65F03C0u; }
static inline uint32_t em_blr(int rn) { return 0xD63F0000u | (((uint32_t)rn & 31u) << 5); }
static inline uint32_t em_b_words(int32_t woff) {
    return 0x14000000u | ((uint32_t)woff & 0x03FFFFFFu);
}
static inline uint32_t em_bcond_words(int cond, int32_t woff) {
    return 0x54000000u | (((uint32_t)woff & 0x7FFFFu) << 5) | ((uint32_t)cond & 15u);
}
static inline uint32_t em_cbz_words(int sf, int rt, int32_t woff) {
    return ((uint32_t)sf << 31) | 0x34000000u | (((uint32_t)woff & 0x7FFFFu) << 5) | (uint32_t)rt;
}
static inline uint32_t em_cbnz_words(int sf, int rt, int32_t woff) {
    return ((uint32_t)sf << 31) | 0x35000000u | (((uint32_t)woff & 0x7FFFFu) << 5) | (uint32_t)rt;
}
static inline uint32_t em_movz(int sf, int rd, uint16_t imm16, int hw) {
    return ((uint32_t)sf << 31) | 0x52800000u | ((uint32_t)hw << 21) | ((uint32_t)imm16 << 5) | (uint32_t)rd;
}
static inline uint32_t em_movk(int sf, int rd, uint16_t imm16, int hw) {
    return ((uint32_t)sf << 31) | 0x72800000u | ((uint32_t)hw << 21) | ((uint32_t)imm16 << 5) | (uint32_t)rd;
}
static inline uint32_t em_add_imm(int sf, int rd, int rn, uint32_t imm12, int sh) {
    return ((uint32_t)sf << 31) | 0x11000000u | ((uint32_t)sh << 22) | ((imm12 & 0xFFFu) << 10) | ((uint32_t)rn << 5) | (uint32_t)rd;
}
static inline uint32_t em_adds_imm(int sf, int rd, int rn, uint32_t imm12, int sh) {
    return ((uint32_t)sf << 31) | 0x31000000u | ((uint32_t)sh << 22) | ((imm12 & 0xFFFu) << 10) | ((uint32_t)rn << 5) | (uint32_t)rd;
}
static inline uint32_t em_sub_imm(int sf, int rd, int rn, uint32_t imm12, int sh) {
    return ((uint32_t)sf << 31) | 0x51000000u | ((uint32_t)sh << 22) | ((imm12 & 0xFFFu) << 10) | ((uint32_t)rn << 5) | (uint32_t)rd;
}
static inline uint32_t em_subs_imm(int sf, int rd, int rn, uint32_t imm12, int sh) {
    return ((uint32_t)sf << 31) | 0x71000000u | ((uint32_t)sh << 22) | ((imm12 & 0xFFFu) << 10) | ((uint32_t)rn << 5) | (uint32_t)rd;
}
static inline uint32_t em_add_reg(int sf, int rd, int rn, int rm, int sh) {
    return ((uint32_t)sf << 31) | 0x0B000000u | ((uint32_t)rm << 16) | (((uint32_t)sh & 63u) << 10) | ((uint32_t)rn << 5) | (uint32_t)rd;
}
static inline uint32_t em_adds_reg(int sf, int rd, int rn, int rm, int sh) {
    return ((uint32_t)sf << 31) | 0x2B000000u | ((uint32_t)rm << 16) | (((uint32_t)sh & 63u) << 10) | ((uint32_t)rn << 5) | (uint32_t)rd;
}
static inline uint32_t em_sub_reg(int sf, int rd, int rn, int rm, int sh) {
    return ((uint32_t)sf << 31) | 0x4B000000u | ((uint32_t)rm << 16) | (((uint32_t)sh & 63u) << 10) | ((uint32_t)rn << 5) | (uint32_t)rd;
}
static inline uint32_t em_subs_reg(int sf, int rd, int rn, int rm, int sh) {
    return ((uint32_t)sf << 31) | 0x6B000000u | ((uint32_t)rm << 16) | (((uint32_t)sh & 63u) << 10) | ((uint32_t)rn << 5) | (uint32_t)rd;
}
static inline uint32_t em_add_uxtw(int rd, int rn, int rm, int amt) {
    return 0x8B204000u | ((uint32_t)rm << 16) | (((uint32_t)amt & 7u) << 10) | ((uint32_t)rn << 5) | (uint32_t)rd;
}
static inline uint32_t em_and_reg(int sf, int rd, int rn, int rm) {
    return ((uint32_t)sf << 31) | 0x0A000000u | ((uint32_t)rm << 16) | ((uint32_t)rn << 5) | (uint32_t)rd;
}
static inline uint32_t em_orr_reg(int sf, int rd, int rn, int rm) {
    return ((uint32_t)sf << 31) | 0x2A000000u | ((uint32_t)rm << 16) | ((uint32_t)rn << 5) | (uint32_t)rd;
}
static inline uint32_t em_orn_reg(int sf, int rd, int rn, int rm) {
    return ((uint32_t)sf << 31) | 0x2A200000u | ((uint32_t)rm << 16) | ((uint32_t)rn << 5) | (uint32_t)rd;
}
static inline uint32_t em_eor_reg(int sf, int rd, int rn, int rm) {
    return ((uint32_t)sf << 31) | 0x4A000000u | ((uint32_t)rm << 16) | ((uint32_t)rn << 5) | (uint32_t)rd;
}
static inline uint32_t em_eor_lsr(int sf, int rd, int rn, int rm, int imm6) {
    return ((uint32_t)sf << 31) | 0x4A400000u | ((uint32_t)rm << 16) | (((uint32_t)imm6 & 63u) << 10) | ((uint32_t)rn << 5) | (uint32_t)rd;
}
static inline uint32_t em_ubfm(int sf, int rd, int rn, int immr, int imms) {
    return ((uint32_t)sf << 31) | ((uint32_t)sf << 22) | 0x53000000u | (((uint32_t)immr & 63u) << 16) | (((uint32_t)imms & 63u) << 10) | ((uint32_t)rn << 5) | (uint32_t)rd;
}
static inline uint32_t em_sbfm(int sf, int rd, int rn, int immr, int imms) {
    return ((uint32_t)sf << 31) | ((uint32_t)sf << 22) | 0x13000000u | (((uint32_t)immr & 63u) << 16) | (((uint32_t)imms & 63u) << 10) | ((uint32_t)rn << 5) | (uint32_t)rd;
}
static inline uint32_t em_bfm(int sf, int rd, int rn, int immr, int imms) {
    return ((uint32_t)sf << 31) | ((uint32_t)sf << 22) | 0x33000000u | (((uint32_t)immr & 63u) << 16) | (((uint32_t)imms & 63u) << 10) | ((uint32_t)rn << 5) | (uint32_t)rd;
}
static inline uint32_t em_cset(int sf, int rd, int cond) {
    return ((uint32_t)sf << 31) | 0x1A9F07E0u | (((uint32_t)(cond ^ 1) & 15u) << 12) | (uint32_t)rd;
}
static inline uint32_t em_csel(int sf, int rd, int rn, int rm, int cond) {
    return ((uint32_t)sf << 31) | 0x1A800000u | ((uint32_t)rm << 16) | (((uint32_t)cond & 15u) << 12) | ((uint32_t)rn << 5) | (uint32_t)rd;
}
static inline uint32_t em_smull(int rd, int rn, int rm) {
    return 0x9B207C00u | ((uint32_t)rm << 16) | ((uint32_t)rn << 5) | (uint32_t)rd;
}
static inline uint32_t em_ldrb_imm(int rt, int rn, uint32_t off) {
    return 0x39400000u | ((off & 0xFFFu) << 10) | ((uint32_t)rn << 5) | (uint32_t)rt;
}
static inline uint32_t em_strb_imm(int rt, int rn, uint32_t off) {
    return 0x39000000u | ((off & 0xFFFu) << 10) | ((uint32_t)rn << 5) | (uint32_t)rt;
}
static inline uint32_t em_ldr32_imm(int rt, int rn, uint32_t off) {
    return 0xB9400000u | (((off >> 2) & 0xFFFu) << 10) | ((uint32_t)rn << 5) | (uint32_t)rt;
}
static inline uint32_t em_str32_imm(int rt, int rn, uint32_t off) {
    return 0xB9000000u | (((off >> 2) & 0xFFFu) << 10) | ((uint32_t)rn << 5) | (uint32_t)rt;
}
static inline uint32_t em_ldr64_imm(int rt, int rn, uint32_t off) {
    return 0xF9400000u | (((off >> 3) & 0xFFFu) << 10) | ((uint32_t)rn << 5) | (uint32_t)rt;
}
static inline uint32_t em_str64_imm(int rt, int rn, uint32_t off) {
    return 0xF9000000u | (((off >> 3) & 0xFFFu) << 10) | ((uint32_t)rn << 5) | (uint32_t)rt;
}
static inline uint32_t em_ldrb_uxtw(int rt, int rn, int rm) {
    return 0x38604800u | ((uint32_t)rm << 16) | ((uint32_t)rn << 5) | (uint32_t)rt;
}
static inline uint32_t em_strb_uxtw(int rt, int rn, int rm) {
    return 0x38204800u | ((uint32_t)rm << 16) | ((uint32_t)rn << 5) | (uint32_t)rt;
}
static inline uint32_t em_ldrh_uxtw(int rt, int rn, int rm) {
    return 0x78604800u | ((uint32_t)rm << 16) | ((uint32_t)rn << 5) | (uint32_t)rt;
}
static inline uint32_t em_strh_uxtw(int rt, int rn, int rm) {
    return 0x78204800u | ((uint32_t)rm << 16) | ((uint32_t)rn << 5) | (uint32_t)rt;
}
static inline uint32_t em_ldr32_uxtw(int rt, int rn, int rm) {
    return 0xB8604800u | ((uint32_t)rm << 16) | ((uint32_t)rn << 5) | (uint32_t)rt;
}
static inline uint32_t em_str32_uxtw(int rt, int rn, int rm) {
    return 0xB8204800u | ((uint32_t)rm << 16) | ((uint32_t)rn << 5) | (uint32_t)rt;
}
static inline uint32_t em_ldr64_uxtw3(int rt, int rn, int rm) {
    return 0xF8605800u | ((uint32_t)rm << 16) | ((uint32_t)rn << 5) | (uint32_t)rt;
}
static inline uint32_t em_ldaxr32(int rt, int rn) {
    return 0x885FFC00u | ((uint32_t)rn << 5) | (uint32_t)rt;
}
static inline uint32_t em_stlxr32(int rs, int rt, int rn) {
    return 0x8800FC00u | ((uint32_t)rs << 16) | ((uint32_t)rn << 5) | (uint32_t)rt;
}
static inline uint32_t em_lslv(int sf, int rd, int rn, int rm) {
    return ((uint32_t)sf << 31) | 0x1AC02000u | ((uint32_t)rm << 16) | ((uint32_t)rn << 5) | (uint32_t)rd;
}
static inline uint32_t em_lsrv(int sf, int rd, int rn, int rm) {
    return ((uint32_t)sf << 31) | 0x1AC02400u | ((uint32_t)rm << 16) | ((uint32_t)rn << 5) | (uint32_t)rd;
}
static inline uint32_t em_asrv(int sf, int rd, int rn, int rm) {
    return ((uint32_t)sf << 31) | 0x1AC02800u | ((uint32_t)rm << 16) | ((uint32_t)rn << 5) | (uint32_t)rd;
}
static inline uint32_t em_ldar64(int rt, int rn) {
    return 0xC8DFFC00u | ((uint32_t)rn << 5) | (uint32_t)rt;
}
static inline uint32_t em_stp_pre(int r1, int r2, int rn, int32_t off) {
    return 0xA9800000u | ((((uint32_t)(off >> 3)) & 0x7Fu) << 15) | ((uint32_t)r2 << 10) | ((uint32_t)rn << 5) | (uint32_t)r1;
}
static inline uint32_t em_ldp_post(int r1, int r2, int rn, int32_t off) {
    return 0xA8C00000u | ((((uint32_t)(off >> 3)) & 0x7Fu) << 15) | ((uint32_t)r2 << 10) | ((uint32_t)rn << 5) | (uint32_t)r1;
}
static inline uint32_t em_stp_off(int r1, int r2, int rn, int32_t off) {
    return 0xA9000000u | ((((uint32_t)(off >> 3)) & 0x7Fu) << 15) | ((uint32_t)r2 << 10) | ((uint32_t)rn << 5) | (uint32_t)r1;
}
static inline uint32_t em_ldp_off(int r1, int r2, int rn, int32_t off) {
    return 0xA9400000u | ((((uint32_t)(off >> 3)) & 0x7Fu) << 15) | ((uint32_t)r2 << 10) | ((uint32_t)rn << 5) | (uint32_t)r1;
}

static inline void emit_mov32(JitBuf *b, int rd, uint32_t val) {
    emit(b, em_movz(0, rd, (uint16_t)(val & 0xFFFFu), 0));
    uint16_t hi = (uint16_t)(val >> 16);
    if (hi != 0u) emit(b, em_movk(0, rd, hi, 1));
}

static inline void emit_mov_w(JitBuf *b, int rd, int rm) {
    if (rd != rm) emit(b, em_orr_reg(0, rd, 31, rm));
}

/* =========================================================================
 * Shared ARM64 Block Execution Loop Trampoline
 * ========================================================================= */
static void emit_jit_loop_trampoline(void) {
    uint32_t *buf = (uint32_t *)g_jit_cache;
    JitBuf b = { buf, 512u, 0u, 0 };

    emit(&b, em_stp_pre(19, 20, 31, -112));
    emit(&b, em_stp_off(21, 22, 31, 16));
    emit(&b, em_stp_off(23, 24, 31, 32));
    emit(&b, em_stp_off(25, 26, 31, 48));
    emit(&b, em_stp_off(27, 28, 31, 64));
    emit(&b, em_stp_off(29, 30, 31, 80));

    emit(&b, em_str32_imm(2, 31, 96u));  /* expected_ret_va */
    emit(&b, em_str32_imm(3, 31, 100u)); /* min_unwind_esp */
    emit(&b, em_subs_imm(1, 31, 1, 0u, 0));
    emit(&b, em_cset(0, 5, 1 /* NE */));
    emit(&b, em_str32_imm(5, 31, 104u)); /* has_budget */

    emit(&b, em_orr_reg(1, R_CPU, 31, 0)); /* X19 = c */
    emit(&b, em_orr_reg(1, R_BUD, 31, 1)); /* X15 = max_insns */
    emit(&b, em_orr_reg(1, R_PG,  31, 4)); /* X14 = g_zc_jit_pages */

    emit(&b, em_ldr64_imm(R_MEM, R_CPU, (uint32_t)offsetof(ZcCpu, mem)));
    for (int i = 0; i < 8; ++i) {
        emit(&b, em_ldr32_imm(gpr_w(i), R_CPU, (uint32_t)(offsetof(ZcCpu, eax) + (size_t)i * 4u)));
    }
    emit(&b, em_ldr32_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, eip)));

    uint32_t idx_loop = b.len;
    uint32_t fix_ex[7];

    /* 1. if (W0 == expected_ret_va) break */
    emit(&b, em_ldr32_imm(R_T1, 31, 96u));
    emit(&b, em_subs_reg(0, 31, R_T0, R_T1, 0));
    fix_ex[0] = b.len; emit(&b, 0);

    /* 2. if (ESP >= min_unwind_esp) break */
    emit(&b, em_ldr32_imm(R_T1, 31, 100u));
    emit(&b, em_subs_reg(0, 31, gpr_w(4), R_T1, 0));
    fix_ex[1] = b.len; emit(&b, 0);

    /* 3. if (W0 >= 0x7EFF0000u) break */
    emit(&b, em_movz(0, R_T1, 0x7EFFu, 1));
    emit(&b, em_subs_reg(0, 31, R_T0, R_T1, 0));
    fix_ex[2] = b.len; emit(&b, 0);

    /* 4. if (c->stop_flag) break */
    emit(&b, em_ldr32_imm(R_T1, R_CPU, (uint32_t)offsetof(ZcCpu, stop_flag)));
    fix_ex[3] = b.len; emit(&b, 0);

    /* 5. Lookup block in g_zc_jit_pages[W0 >> 12][W0 & 0xFFF] */
    emit(&b, em_ubfm(0, R_T1, R_T0, 12, 31));
    emit(&b, em_ldr64_uxtw3(R_T2, R_PG, R_T1));
    fix_ex[4] = b.len; emit(&b, 0);
    emit(&b, em_ubfm(0, R_T3, R_T0, 0, 11));
    emit(&b, em_add_uxtw(R_T2, R_T2, R_T3, 3));
    emit(&b, em_ldar64(R_T3, R_T2));
    fix_ex[5] = b.len; emit(&b, 0);

    /* Run block -> returns W0 = next_eip, W1 = insn_count */
    emit(&b, em_blr(R_T3));

    /* Update c->insns_executed += (uint64_t)W1 */
    emit(&b, em_ldr64_imm(R_T2, R_CPU, (uint32_t)offsetof(ZcCpu, insns_executed)));
    emit(&b, em_add_uxtw(R_T2, R_T2, R_T1, 0));
    emit(&b, em_str64_imm(R_T2, R_CPU, (uint32_t)offsetof(ZcCpu, insns_executed)));

    /* Check instruction budget if enabled */
    emit(&b, em_ldr32_imm(R_T3, 31, 104u));
    uint32_t idx_cbz_nobud = b.len; emit(&b, 0);
    emit(&b, em_ubfm(1, R_T1, R_T1, 0, 31));
    emit(&b, em_subs_reg(1, R_BUD, R_BUD, R_T1, 0));
    fix_ex[6] = b.len; emit(&b, 0);

    uint32_t idx_nobud_tgt = b.len;
    b.w[idx_cbz_nobud] = em_cbz_words(0, R_T3, (int32_t)(idx_nobud_tgt - idx_cbz_nobud));
    emit(&b, em_b_words((int32_t)(idx_loop - b.len)));

    uint32_t idx_exit = b.len;
    b.w[fix_ex[0]] = em_bcond_words(0 /* EQ */, (int32_t)(idx_exit - fix_ex[0]));
    b.w[fix_ex[1]] = em_bcond_words(2 /* HS */, (int32_t)(idx_exit - fix_ex[1]));
    b.w[fix_ex[2]] = em_bcond_words(2 /* HS */, (int32_t)(idx_exit - fix_ex[2]));
    b.w[fix_ex[3]] = em_cbnz_words(0, R_T1, (int32_t)(idx_exit - fix_ex[3]));
    b.w[fix_ex[4]] = em_cbz_words(1, R_T2, (int32_t)(idx_exit - fix_ex[4]));
    b.w[fix_ex[5]] = em_cbz_words(1, R_T3, (int32_t)(idx_exit - fix_ex[5]));
    b.w[fix_ex[6]] = em_bcond_words(9 /* LS (<=0) */, (int32_t)(idx_exit - fix_ex[6]));

    emit(&b, em_str32_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, eip)));
    for (int i = 0; i < 8; ++i) {
        emit(&b, em_str32_imm(gpr_w(i), R_CPU, (uint32_t)(offsetof(ZcCpu, eax) + (size_t)i * 4u)));
    }

    emit(&b, em_ldp_off(21, 22, 31, 16));
    emit(&b, em_ldp_off(23, 24, 31, 32));
    emit(&b, em_ldp_off(25, 26, 31, 48));
    emit(&b, em_ldp_off(27, 28, 31, 64));
    emit(&b, em_ldp_off(29, 30, 31, 80));
    emit(&b, em_ldp_post(19, 20, 31, 112));
    emit(&b, em_ret());

    g_jit_tramp_end = (b.len * 4u + 63u) & ~63u;
    g_jit_cursor = g_jit_tramp_end;
    __builtin___clear_cache((char *)g_jit_cache, (char *)(g_jit_cache + b.len * 4u));
    g_jit_loop_fn = (ZcJitLoopFn)(void *)g_jit_cache;
}

/* =========================================================================
 * x86 -> ARM64 Compiler Helpers (Exact Flag & Semantic Parity)
 * ========================================================================= */
typedef struct ModRmInfo {
    uint8_t  mod;
    uint8_t  reg;
    uint8_t  rm;
    uint8_t  has_sib;
    uint8_t  scale;
    uint8_t  idx;
    uint8_t  base;
    uint8_t  has_disp;
    int32_t  disp;
    uint32_t len;
} ModRmInfo;

static int parse_modrm(const uint8_t *p, uint32_t max_len, ModRmInfo *m) {
    if (max_len < 1u) return 0;
    uint8_t b = p[0];
    uint32_t pos = 1u;
    memset(m, 0, sizeof(*m));
    m->mod = (b >> 6) & 3u;
    m->reg = (b >> 3) & 7u;
    m->rm  = b & 7u;
    if (m->mod == 3u) {
        m->len = pos;
        return 1;
    }
    if (m->rm == 4u) {
        if (pos + 1u > max_len) return 0;
        uint8_t sib = p[pos++];
        m->has_sib = 1;
        m->scale = (sib >> 6) & 3u;
        m->idx   = (sib >> 3) & 7u;
        m->base  = sib & 7u;
        if (m->base == 5u && m->mod == 0u) {
            if (pos + 4u > max_len) return 0;
            memcpy(&m->disp, p + pos, 4);
            pos += 4u;
            m->has_disp = 1;
            m->base = 0xFFu;
        }
    } else if (m->rm == 5u && m->mod == 0u) {
        if (pos + 4u > max_len) return 0;
        memcpy(&m->disp, p + pos, 4);
        pos += 4u;
        m->has_disp = 1;
        m->base = 0xFFu;
    } else {
        m->base = m->rm;
    }
    if (m->mod == 1u) {
        if (pos + 1u > max_len) return 0;
        m->disp = (int32_t)(int8_t)p[pos++];
        m->has_disp = 1;
    } else if (m->mod == 2u) {
        if (pos + 4u > max_len) return 0;
        memcpy(&m->disp, p + pos, 4);
        pos += 4u;
        m->has_disp = 1;
    }
    m->len = pos;
    return 1;
}

static void emit_lea_ea(JitBuf *b, int dst_w, const ModRmInfo *m) {
    int has_base = (m->base != 0xFFu);
    int base_w = has_base ? gpr_w(m->base) : 31;
    if (m->has_sib && m->idx != 4u) {
        emit(b, em_add_reg(0, dst_w, base_w, gpr_w(m->idx), m->scale));
    } else if (has_base) {
        emit_mov_w(b, dst_w, base_w);
    } else {
        emit(b, em_movz(0, dst_w, 0u, 0));
    }
    if (m->has_disp && m->disp != 0) {
        uint32_t ud = (uint32_t)m->disp;
        if (ud <= 4095u) {
            emit(b, em_add_imm(0, dst_w, dst_w, ud, 0));
        } else if ((uint32_t)(-m->disp) <= 4095u) {
            emit(b, em_sub_imm(0, dst_w, dst_w, (uint32_t)(-m->disp), 0));
        } else {
            emit_mov32(b, R_T0, ud);
            emit(b, em_add_reg(0, dst_w, dst_w, R_T0, 0));
        }
    }
}

static void emit_load_reg8(JitBuf *b, int dst_w, int x86_r) {
    if (x86_r < 4) emit(b, em_ubfm(0, dst_w, gpr_w(x86_r), 0, 7));
    else           emit(b, em_ubfm(0, dst_w, gpr_w(x86_r - 4), 8, 15));
}

static void emit_store_reg8(JitBuf *b, int x86_r, int src_w) {
    if (x86_r < 4) emit(b, em_bfm(0, gpr_w(x86_r), src_w, 0, 7));
    else           emit(b, em_bfm(0, gpr_w(x86_r - 4), src_w, 24, 7));
}

static void emit_load_rm32(JitBuf *b, int dst_w, const ModRmInfo *m) {
    if (m->mod == 3u) emit_mov_w(b, dst_w, gpr_w(m->rm));
    else { emit_lea_ea(b, R_EA, m); emit(b, em_ldr32_uxtw(dst_w, R_MEM, R_EA)); }
}

static void emit_store_rm32_ea_cached(JitBuf *b, const ModRmInfo *m, int src_w) {
    if (m->mod == 3u) emit_mov_w(b, gpr_w(m->rm), src_w);
    else emit(b, em_str32_uxtw(src_w, R_MEM, R_EA));
}

static void emit_load_rm16(JitBuf *b, int dst_w, const ModRmInfo *m) {
    if (m->mod == 3u) emit(b, em_ubfm(0, dst_w, gpr_w(m->rm), 0, 15));
    else { emit_lea_ea(b, R_EA, m); emit(b, em_ldrh_uxtw(dst_w, R_MEM, R_EA)); }
}

static void emit_store_rm16_ea_cached(JitBuf *b, const ModRmInfo *m, int src_w) {
    if (m->mod == 3u) emit(b, em_bfm(0, gpr_w(m->rm), src_w, 0, 15));
    else emit(b, em_strh_uxtw(src_w, R_MEM, R_EA));
}

static void emit_load_rm8(JitBuf *b, int dst_w, const ModRmInfo *m) {
    if (m->mod == 3u) emit_load_reg8(b, dst_w, m->rm);
    else { emit_lea_ea(b, R_EA, m); emit(b, em_ldrb_uxtw(dst_w, R_MEM, R_EA)); }
}

static void emit_store_rm8_ea_cached(JitBuf *b, const ModRmInfo *m, int src_w) {
    if (m->mod == 3u) emit_store_reg8(b, m->rm, src_w);
    else emit(b, em_strb_uxtw(src_w, R_MEM, R_EA));
}

static void emit_push32_reg(JitBuf *b, int val_w) {
    emit(b, em_sub_imm(0, gpr_w(4), gpr_w(4), 4u, 0));
    emit(b, em_str32_uxtw(val_w, R_MEM, gpr_w(4)));
}

static void emit_pop32_reg(JitBuf *b, int dst_w) {
    emit(b, em_ldr32_uxtw(R_T2, R_MEM, gpr_w(4)));
    emit(b, em_add_imm(0, gpr_w(4), gpr_w(4), 4u, 0));
    emit_mov_w(b, dst_w, R_T2);
}

static void emit_store_pf(JitBuf *b, int res_w) {
    emit(b, em_eor_lsr(0, R_T0, res_w, res_w, 4));
    emit(b, em_eor_lsr(0, R_T0, R_T0, R_T0, 2));
    emit(b, em_eor_lsr(0, R_T0, R_T0, R_T0, 1));
    emit(b, em_orn_reg(0, R_T0, 31, R_T0));
    emit(b, em_ubfm(0, R_T0, R_T0, 0, 0));
    emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, pf)));
}

static void emit_store_zsp32(JitBuf *b, int res_w) {
    emit(b, em_subs_imm(0, 31, res_w, 0u, 0));
    emit(b, em_cset(0, R_T0, 0));
    emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, zf)));
    emit(b, em_ubfm(0, R_T0, res_w, 31, 31));
    emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, sf)));
    emit_store_pf(b, res_w);
}

static void emit_store_zsp8(JitBuf *b, int res_w) {
    emit(b, em_ubfm(0, R_T1, res_w, 0, 7));
    emit(b, em_subs_imm(0, 31, R_T1, 0u, 0));
    emit(b, em_cset(0, R_T0, 0));
    emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, zf)));
    emit(b, em_ubfm(0, R_T0, R_T1, 7, 7));
    emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, sf)));
    emit_store_pf(b, R_T1);
}

static void emit_alu32(JitBuf *b, int alu_op, int w_a, int w_b, int w_res) {
    switch (alu_op & 7) {
        case 0: /* ADD */
            emit(b, em_adds_reg(0, w_res, w_a, w_b, 0));
            emit(b, em_cset(0, R_T0, 2 /* CS */));
            emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, cf)));
            emit(b, em_cset(0, R_T0, 0 /* EQ */));
            emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, zf)));
            emit(b, em_cset(0, R_T0, 4 /* MI */));
            emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, sf)));
            emit(b, em_cset(0, R_T0, 6 /* VS */));
            emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, of)));
            emit(b, em_eor_reg(0, R_T0, w_a, w_b));
            emit(b, em_eor_reg(0, R_T0, R_T0, w_res));
            emit(b, em_ubfm(0, R_T0, R_T0, 4, 4));
            emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, af)));
            emit_store_pf(b, w_res);
            break;
        case 5: /* SUB */
        case 7: /* CMP */
            emit(b, em_subs_reg(0, w_res, w_a, w_b, 0));
            emit(b, em_cset(0, R_T0, 3 /* CC = borrow */));
            emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, cf)));
            emit(b, em_cset(0, R_T0, 0));
            emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, zf)));
            emit(b, em_cset(0, R_T0, 4));
            emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, sf)));
            emit(b, em_cset(0, R_T0, 6));
            emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, of)));
            emit(b, em_eor_reg(0, R_T0, w_a, w_b));
            emit(b, em_eor_reg(0, R_T0, R_T0, w_res));
            emit(b, em_ubfm(0, R_T0, R_T0, 4, 4));
            emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, af)));
            emit_store_pf(b, w_res);
            break;
        case 2: /* ADC */
            emit(b, em_ubfm(1, R_T0, w_a, 0, 31));
            emit(b, em_ubfm(1, R_T1, w_b, 0, 31));
            emit(b, em_ldrb_imm(R_T2, R_CPU, (uint32_t)offsetof(ZcCpu, cf)));
            emit(b, em_add_reg(1, R_T3, R_T0, R_T1, 0));
            emit(b, em_add_reg(1, R_T3, R_T3, R_T2, 0));
            emit_mov_w(b, w_res, R_T3);
            emit(b, em_ubfm(1, R_T0, R_T3, 32, 32));
            emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, cf)));
            emit(b, em_eor_reg(0, R_T0, w_a, w_b));
            emit(b, em_orn_reg(0, R_T0, 31, R_T0));
            emit(b, em_eor_reg(0, R_T1, w_a, w_res));
            emit(b, em_and_reg(0, R_T0, R_T0, R_T1));
            emit(b, em_ubfm(0, R_T0, R_T0, 31, 31));
            emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, of)));
            emit(b, em_eor_reg(0, R_T0, w_a, w_b));
            emit(b, em_eor_reg(0, R_T0, R_T0, w_res));
            emit(b, em_ubfm(0, R_T0, R_T0, 4, 4));
            emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, af)));
            emit_store_zsp32(b, w_res);
            break;
        case 3: /* SBB */
            emit(b, em_ubfm(1, R_T0, w_a, 0, 31));
            emit(b, em_ubfm(1, R_T1, w_b, 0, 31));
            emit(b, em_ldrb_imm(R_T2, R_CPU, (uint32_t)offsetof(ZcCpu, cf)));
            emit(b, em_sub_reg(1, R_T3, R_T0, R_T1, 0));
            emit(b, em_sub_reg(1, R_T3, R_T3, R_T2, 0));
            emit_mov_w(b, w_res, R_T3);
            emit(b, em_ubfm(1, R_T0, R_T3, 63, 63));
            emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, cf)));
            emit(b, em_eor_reg(0, R_T0, w_a, w_b));
            emit(b, em_eor_reg(0, R_T1, w_a, w_res));
            emit(b, em_and_reg(0, R_T0, R_T0, R_T1));
            emit(b, em_ubfm(0, R_T0, R_T0, 31, 31));
            emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, of)));
            emit(b, em_eor_reg(0, R_T0, w_a, w_b));
            emit(b, em_eor_reg(0, R_T0, R_T0, w_res));
            emit(b, em_ubfm(0, R_T0, R_T0, 4, 4));
            emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, af)));
            emit_store_zsp32(b, w_res);
            break;
        case 1:
        case 4:
        case 6:
            if ((alu_op & 7) == 1) emit(b, em_orr_reg(0, w_res, w_a, w_b));
            else if ((alu_op & 7) == 4) emit(b, em_and_reg(0, w_res, w_a, w_b));
            else emit(b, em_eor_reg(0, w_res, w_a, w_b));
            emit(b, em_strb_imm(31, R_CPU, (uint32_t)offsetof(ZcCpu, cf)));
            emit(b, em_strb_imm(31, R_CPU, (uint32_t)offsetof(ZcCpu, of)));
            emit(b, em_strb_imm(31, R_CPU, (uint32_t)offsetof(ZcCpu, af)));
            emit_store_zsp32(b, w_res);
            break;
    }
}

static void emit_alu8(JitBuf *b, int alu_op, int w_a, int w_b, int w_res) {
    emit(b, em_ubfm(0, w_a, w_a, 0, 7));
    emit(b, em_ubfm(0, w_b, w_b, 0, 7));
    switch (alu_op & 7) {
        case 0: /* ADD8 */
        case 2: /* ADC8 */
            emit(b, em_add_reg(0, R_T3, w_a, w_b, 0));
            if ((alu_op & 7) == 2) {
                emit(b, em_ldrb_imm(R_T2, R_CPU, (uint32_t)offsetof(ZcCpu, cf)));
                emit(b, em_add_reg(0, R_T3, R_T3, R_T2, 0));
            }
            emit(b, em_ubfm(0, R_T0, R_T3, 8, 8));
            emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, cf)));
            emit(b, em_ubfm(0, w_res, R_T3, 0, 7));
            emit(b, em_eor_reg(0, R_T0, w_a, w_b));
            emit(b, em_orn_reg(0, R_T0, 31, R_T0));
            emit(b, em_eor_reg(0, R_T1, w_a, w_res));
            emit(b, em_and_reg(0, R_T0, R_T0, R_T1));
            emit(b, em_ubfm(0, R_T0, R_T0, 7, 7));
            emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, of)));
            emit(b, em_eor_reg(0, R_T0, w_a, w_b));
            emit(b, em_eor_reg(0, R_T0, R_T0, w_res));
            emit(b, em_ubfm(0, R_T0, R_T0, 4, 4));
            emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, af)));
            emit_store_zsp8(b, w_res);
            break;
        case 5: /* SUB8 */
        case 7: /* CMP8 */
        case 3: /* SBB8 */
            emit(b, em_sub_reg(0, R_T3, w_a, w_b, 0));
            if ((alu_op & 7) == 3) {
                emit(b, em_ldrb_imm(R_T2, R_CPU, (uint32_t)offsetof(ZcCpu, cf)));
                emit(b, em_sub_reg(0, R_T3, R_T3, R_T2, 0));
            }
            emit(b, em_ubfm(0, R_T0, R_T3, 8, 8));
            emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, cf)));
            emit(b, em_ubfm(0, w_res, R_T3, 0, 7));
            emit(b, em_eor_reg(0, R_T0, w_a, w_b));
            emit(b, em_eor_reg(0, R_T1, w_a, w_res));
            emit(b, em_and_reg(0, R_T0, R_T0, R_T1));
            emit(b, em_ubfm(0, R_T0, R_T0, 7, 7));
            emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, of)));
            emit(b, em_eor_reg(0, R_T0, w_a, w_b));
            emit(b, em_eor_reg(0, R_T0, R_T0, w_res));
            emit(b, em_ubfm(0, R_T0, R_T0, 4, 4));
            emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, af)));
            emit_store_zsp8(b, w_res);
            break;
        case 1:
        case 4:
        case 6:
            if ((alu_op & 7) == 1) emit(b, em_orr_reg(0, w_res, w_a, w_b));
            else if ((alu_op & 7) == 4) emit(b, em_and_reg(0, w_res, w_a, w_b));
            else emit(b, em_eor_reg(0, w_res, w_a, w_b));
            emit(b, em_strb_imm(31, R_CPU, (uint32_t)offsetof(ZcCpu, cf)));
            emit(b, em_strb_imm(31, R_CPU, (uint32_t)offsetof(ZcCpu, of)));
            emit(b, em_strb_imm(31, R_CPU, (uint32_t)offsetof(ZcCpu, af)));
            emit_store_zsp8(b, w_res);
            break;
    }
}

static void emit_inc32(JitBuf *b, int w_a, int w_res) {
    emit(b, em_adds_imm(0, w_res, w_a, 1u, 0));
    emit(b, em_cset(0, R_T0, 0));
    emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, zf)));
    emit(b, em_cset(0, R_T0, 4));
    emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, sf)));
    emit(b, em_cset(0, R_T0, 6));
    emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, of)));
    emit(b, em_eor_reg(0, R_T0, w_a, w_res));
    emit(b, em_ubfm(0, R_T0, R_T0, 4, 4));
    emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, af)));
    emit_store_pf(b, w_res);
}

static void emit_dec32(JitBuf *b, int w_a, int w_res) {
    emit(b, em_subs_imm(0, w_res, w_a, 1u, 0));
    emit(b, em_cset(0, R_T0, 0));
    emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, zf)));
    emit(b, em_cset(0, R_T0, 4));
    emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, sf)));
    emit(b, em_cset(0, R_T0, 6));
    emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, of)));
    emit(b, em_eor_reg(0, R_T0, w_a, w_res));
    emit(b, em_ubfm(0, R_T0, R_T0, 4, 4));
    emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, af)));
    emit_store_pf(b, w_res);
}

static void emit_eval_cc(JitBuf *b, int dst_w, int cc) {
    switch (cc & 15) {
        case 0: emit(b, em_ldrb_imm(dst_w, R_CPU, (uint32_t)offsetof(ZcCpu, of))); break;
        case 1:
            emit(b, em_ldrb_imm(dst_w, R_CPU, (uint32_t)offsetof(ZcCpu, of)));
            emit(b, em_subs_imm(0, 31, dst_w, 0u, 0));
            emit(b, em_cset(0, dst_w, 0));
            break;
        case 2: emit(b, em_ldrb_imm(dst_w, R_CPU, (uint32_t)offsetof(ZcCpu, cf))); break;
        case 3:
            emit(b, em_ldrb_imm(dst_w, R_CPU, (uint32_t)offsetof(ZcCpu, cf)));
            emit(b, em_subs_imm(0, 31, dst_w, 0u, 0));
            emit(b, em_cset(0, dst_w, 0));
            break;
        case 4: emit(b, em_ldrb_imm(dst_w, R_CPU, (uint32_t)offsetof(ZcCpu, zf))); break;
        case 5:
            emit(b, em_ldrb_imm(dst_w, R_CPU, (uint32_t)offsetof(ZcCpu, zf)));
            emit(b, em_subs_imm(0, 31, dst_w, 0u, 0));
            emit(b, em_cset(0, dst_w, 0));
            break;
        case 6:
            emit(b, em_ldrb_imm(R_T1, R_CPU, (uint32_t)offsetof(ZcCpu, cf)));
            emit(b, em_ldrb_imm(R_T2, R_CPU, (uint32_t)offsetof(ZcCpu, zf)));
            emit(b, em_orr_reg(0, dst_w, R_T1, R_T2));
            break;
        case 7:
            emit(b, em_ldrb_imm(R_T1, R_CPU, (uint32_t)offsetof(ZcCpu, cf)));
            emit(b, em_ldrb_imm(R_T2, R_CPU, (uint32_t)offsetof(ZcCpu, zf)));
            emit(b, em_orr_reg(0, R_T1, R_T1, R_T2));
            emit(b, em_subs_imm(0, 31, R_T1, 0u, 0));
            emit(b, em_cset(0, dst_w, 0));
            break;
        case 8: emit(b, em_ldrb_imm(dst_w, R_CPU, (uint32_t)offsetof(ZcCpu, sf))); break;
        case 9:
            emit(b, em_ldrb_imm(dst_w, R_CPU, (uint32_t)offsetof(ZcCpu, sf)));
            emit(b, em_subs_imm(0, 31, dst_w, 0u, 0));
            emit(b, em_cset(0, dst_w, 0));
            break;
        case 10: emit(b, em_ldrb_imm(dst_w, R_CPU, (uint32_t)offsetof(ZcCpu, pf))); break;
        case 11:
            emit(b, em_ldrb_imm(dst_w, R_CPU, (uint32_t)offsetof(ZcCpu, pf)));
            emit(b, em_subs_imm(0, 31, dst_w, 0u, 0));
            emit(b, em_cset(0, dst_w, 0));
            break;
        case 12:
            emit(b, em_ldrb_imm(R_T1, R_CPU, (uint32_t)offsetof(ZcCpu, sf)));
            emit(b, em_ldrb_imm(R_T2, R_CPU, (uint32_t)offsetof(ZcCpu, of)));
            emit(b, em_eor_reg(0, dst_w, R_T1, R_T2));
            break;
        case 13:
            emit(b, em_ldrb_imm(R_T1, R_CPU, (uint32_t)offsetof(ZcCpu, sf)));
            emit(b, em_ldrb_imm(R_T2, R_CPU, (uint32_t)offsetof(ZcCpu, of)));
            emit(b, em_eor_reg(0, R_T1, R_T1, R_T2));
            emit(b, em_subs_imm(0, 31, R_T1, 0u, 0));
            emit(b, em_cset(0, dst_w, 0));
            break;
        case 14:
            emit(b, em_ldrb_imm(R_T1, R_CPU, (uint32_t)offsetof(ZcCpu, sf)));
            emit(b, em_ldrb_imm(R_T2, R_CPU, (uint32_t)offsetof(ZcCpu, of)));
            emit(b, em_eor_reg(0, R_T1, R_T1, R_T2));
            emit(b, em_ldrb_imm(R_T2, R_CPU, (uint32_t)offsetof(ZcCpu, zf)));
            emit(b, em_orr_reg(0, dst_w, R_T1, R_T2));
            break;
        case 15:
            emit(b, em_ldrb_imm(R_T1, R_CPU, (uint32_t)offsetof(ZcCpu, sf)));
            emit(b, em_ldrb_imm(R_T2, R_CPU, (uint32_t)offsetof(ZcCpu, of)));
            emit(b, em_eor_reg(0, R_T1, R_T1, R_T2));
            emit(b, em_ldrb_imm(R_T2, R_CPU, (uint32_t)offsetof(ZcCpu, zf)));
            emit(b, em_orr_reg(0, R_T1, R_T1, R_T2));
            emit(b, em_subs_imm(0, 31, R_T1, 0u, 0));
            emit(b, em_cset(0, dst_w, 0));
            break;
    }
}

static void emit_imul32(JitBuf *b, int w_a, int w_b, int w_dst) {
    emit(b, em_smull(R_T3, w_a, w_b));
    emit(b, em_sbfm(1, R_T1, R_T3, 0, 31)); /* SXTW X1, W3 */
    emit(b, em_subs_reg(1, 31, R_T3, R_T1, 0));
    emit(b, em_cset(0, R_T0, 1 /* NE */));
    emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, cf)));
    emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, of)));
    emit_mov_w(b, w_dst, R_T3);
}

static void emit_shift_imm32(JitBuf *b, int subop, int w_a, uint8_t cnt, int w_res) {
    cnt &= 0x1Fu;
    if (cnt == 0u) {
        emit_mov_w(b, w_res, w_a);
        return;
    }
    if (subop == 4) { /* SHL */
        emit(b, em_ubfm(0, R_T0, w_a, 32 - cnt, 32 - cnt));
        emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, cf)));
        emit(b, em_ubfm(0, w_res, w_a, 32 - cnt, 31 - cnt));
        emit(b, em_ubfm(0, R_T1, w_res, 31, 31));
        emit(b, em_eor_reg(0, R_T0, R_T1, R_T0));
        emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, of)));
        emit_store_zsp32(b, w_res);
    } else if (subop == 5) { /* SHR */
        emit(b, em_ubfm(0, R_T0, w_a, cnt - 1, cnt - 1));
        emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, cf)));
        emit(b, em_ubfm(0, R_T1, w_a, 31, 31));
        emit(b, em_strb_imm(R_T1, R_CPU, (uint32_t)offsetof(ZcCpu, of)));
        emit(b, em_ubfm(0, w_res, w_a, cnt, 31));
        emit_store_zsp32(b, w_res);
    } else { /* SAR (7) */
        emit(b, em_ubfm(0, R_T0, w_a, cnt - 1, cnt - 1));
        emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, cf)));
        emit(b, em_strb_imm(31, R_CPU, (uint32_t)offsetof(ZcCpu, of)));
        emit(b, em_sbfm(0, w_res, w_a, cnt, 31));
        emit_store_zsp32(b, w_res);
    }
}

static void emit_shift_cl32(JitBuf *b, int subop, int w_a, int w_res) {
    emit(b, em_ubfm(0, R_T2, gpr_w(1), 0, 4)); /* W2 = CL & 31 */
    emit_mov_w(b, w_res, w_a);
    uint32_t idx_skip = b->len;
    emit(b, 0);
    if (subop == 4 || subop == 6) { /* SHL */
        emit(b, em_movz(0, R_T3, 32u, 0));
        emit(b, em_sub_reg(0, R_T3, R_T3, R_T2, 0)); /* 32 - cnt */
        emit(b, em_lsrv(0, R_T0, w_a, R_T3));
        emit(b, em_ubfm(0, R_T0, R_T0, 0, 0));
        emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, cf)));
        emit(b, em_lslv(0, w_res, w_a, R_T2));
        emit(b, em_ubfm(0, R_T1, w_res, 31, 31));
        emit(b, em_eor_reg(0, R_T0, R_T1, R_T0));
        emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, of)));
        emit_store_zsp32(b, w_res);
    } else if (subop == 5) { /* SHR */
        emit(b, em_sub_imm(0, R_T3, R_T2, 1u, 0)); /* cnt - 1 */
        emit(b, em_lsrv(0, R_T0, w_a, R_T3));
        emit(b, em_ubfm(0, R_T0, R_T0, 0, 0));
        emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, cf)));
        emit(b, em_ubfm(0, R_T1, w_a, 31, 31));
        emit(b, em_strb_imm(R_T1, R_CPU, (uint32_t)offsetof(ZcCpu, of)));
        emit(b, em_lsrv(0, w_res, w_a, R_T2));
        emit_store_zsp32(b, w_res);
    } else { /* SAR (7) */
        emit(b, em_sub_imm(0, R_T3, R_T2, 1u, 0)); /* cnt - 1 */
        emit(b, em_asrv(0, R_T0, w_a, R_T3));
        emit(b, em_ubfm(0, R_T0, R_T0, 0, 0));
        emit(b, em_strb_imm(R_T0, R_CPU, (uint32_t)offsetof(ZcCpu, cf)));
        emit(b, em_strb_imm(31, R_CPU, (uint32_t)offsetof(ZcCpu, of)));
        emit(b, em_asrv(0, w_res, w_a, R_T2));
        emit_store_zsp32(b, w_res);
    }
    b->w[idx_skip] = em_cbz_words(0, R_T2, (int32_t)(b->len - idx_skip));
}

static uint32_t compile_block(const ZcCpu *c, uint32_t start_va,
                              uint32_t *out_words, uint32_t cap_words) {
    JitBuf b = { out_words, cap_words, 0u, 0 };
    uint32_t page_end = (start_va & ~0xFFFu) + 0x1000u;
    uint32_t va = start_va;
    uint32_t insn_cnt = 0u;
    int term = 0;

    while (!term && insn_cnt < ZC_JIT_MAX_INSNS && va < page_end && b.len + 128u < b.cap) {
        if (zc_aot_is_native_hook(va)) break;
        if (va >= ZC_GUEST_EXIT_SENTINEL) break;
        if (!zc_arena_is_va_committed(c->arena, va)) break;
        uint32_t avail = page_end - va;
        if (avail > 15u) avail = 15u;
        const uint8_t *p = c->mem + va;

        uint32_t pos = 0u;
        int p66 = 0, p64 = 0;
        while (pos < avail && (p[pos] == 0x66u || p[pos] == 0x64u)) {
            if (p[pos] == 0x66u) p66 = 1;
            else p64 = 1;
            pos++;
        }
        if (pos >= avail) break;
        uint8_t op = p[pos++];

        if (p64) {
            ModRmInfo m;
            if (p66) break;
            if (op == 0xA1u && pos + 4u <= avail) {
                uint32_t off = zc_rd32(p, pos); pos += 4u;
                emit(&b, em_ldr32_imm(R_EA, R_CPU, (uint32_t)offsetof(ZcCpu, teb_va)));
                if (off <= 4095u) {
                    emit(&b, em_add_imm(0, R_EA, R_EA, off, 0));
                } else {
                    emit_mov32(&b, R_T1, off);
                    emit(&b, em_add_reg(0, R_EA, R_EA, R_T1, 0));
                }
                emit(&b, em_ldr32_uxtw(gpr_w(0), R_MEM, R_EA));
                va += pos; insn_cnt++; continue;
            }
            if (op == 0xA3u && pos + 4u <= avail) {
                uint32_t off = zc_rd32(p, pos); pos += 4u;
                emit(&b, em_ldr32_imm(R_EA, R_CPU, (uint32_t)offsetof(ZcCpu, teb_va)));
                if (off <= 4095u) {
                    emit(&b, em_add_imm(0, R_EA, R_EA, off, 0));
                } else {
                    emit_mov32(&b, R_T1, off);
                    emit(&b, em_add_reg(0, R_EA, R_EA, R_T1, 0));
                }
                emit(&b, em_str32_uxtw(gpr_w(0), R_MEM, R_EA));
                va += pos; insn_cnt++; continue;
            }
            if (op == 0x8Bu && parse_modrm(p + pos, avail - pos, &m) && m.mod != 3u) {
                pos += m.len;
                emit_lea_ea(&b, R_EA, &m);
                emit(&b, em_ldr32_imm(R_T1, R_CPU, (uint32_t)offsetof(ZcCpu, teb_va)));
                emit(&b, em_add_reg(0, R_EA, R_EA, R_T1, 0));
                emit(&b, em_ldr32_uxtw(gpr_w(m.reg), R_MEM, R_EA));
                va += pos; insn_cnt++; continue;
            }
            if (op == 0x89u && parse_modrm(p + pos, avail - pos, &m) && m.mod != 3u) {
                pos += m.len;
                emit_lea_ea(&b, R_EA, &m);
                emit(&b, em_ldr32_imm(R_T1, R_CPU, (uint32_t)offsetof(ZcCpu, teb_va)));
                emit(&b, em_add_reg(0, R_EA, R_EA, R_T1, 0));
                emit(&b, em_str32_uxtw(gpr_w(m.reg), R_MEM, R_EA));
                va += pos; insn_cnt++; continue;
            }
            if (op == 0xC7u && parse_modrm(p + pos, avail - pos, &m) && m.mod != 3u && m.reg == 0u && pos + m.len + 4u <= avail) {
                pos += m.len;
                uint32_t imm = zc_rd32(p, pos); pos += 4u;
                emit_lea_ea(&b, R_EA, &m);
                emit(&b, em_ldr32_imm(R_T1, R_CPU, (uint32_t)offsetof(ZcCpu, teb_va)));
                emit(&b, em_add_reg(0, R_EA, R_EA, R_T1, 0));
                emit_mov32(&b, R_VAL, imm);
                emit(&b, em_str32_uxtw(R_VAL, R_MEM, R_EA));
                va += pos; insn_cnt++; continue;
            }
            if (op == 0xFFu && parse_modrm(p + pos, avail - pos, &m) && m.mod != 3u && m.reg == 6u) {
                pos += m.len;
                emit_lea_ea(&b, R_EA, &m);
                emit(&b, em_ldr32_imm(R_T1, R_CPU, (uint32_t)offsetof(ZcCpu, teb_va)));
                emit(&b, em_add_reg(0, R_EA, R_EA, R_T1, 0));
                emit(&b, em_ldr32_uxtw(R_VAL, R_MEM, R_EA));
                emit_push32_reg(&b, R_VAL);
                va += pos; insn_cnt++; continue;
            }
            if (op == 0x8Fu && parse_modrm(p + pos, avail - pos, &m) && m.mod != 3u && m.reg == 0u) {
                pos += m.len;
                emit_pop32_reg(&b, R_VAL);
                emit_lea_ea(&b, R_EA, &m);
                emit(&b, em_ldr32_imm(R_T1, R_CPU, (uint32_t)offsetof(ZcCpu, teb_va)));
                emit(&b, em_add_reg(0, R_EA, R_EA, R_T1, 0));
                emit(&b, em_str32_uxtw(R_VAL, R_MEM, R_EA));
                va += pos; insn_cnt++; continue;
            }
            break;
        }

        if (p66) {
            ModRmInfo m;
            if (op == 0x89u && parse_modrm(p + pos, avail - pos, &m)) {
                pos += m.len;
                emit(&b, em_ubfm(0, R_VAL, gpr_w(m.reg), 0, 15));
                if (m.mod != 3u) emit_lea_ea(&b, R_EA, &m);
                emit_store_rm16_ea_cached(&b, &m, R_VAL);
                va += pos; insn_cnt++; continue;
            }
            if (op == 0x8Bu && parse_modrm(p + pos, avail - pos, &m)) {
                pos += m.len;
                emit_load_rm16(&b, R_VAL, &m);
                emit(&b, em_bfm(0, gpr_w(m.reg), R_VAL, 0, 15));
                va += pos; insn_cnt++; continue;
            }
            if (op == 0xC7u && parse_modrm(p + pos, avail - pos, &m) && m.reg == 0u && pos + m.len + 2u <= avail) {
                pos += m.len;
                uint16_t imm16 = zc_rd16(p, pos); pos += 2u;
                emit_mov32(&b, R_VAL, imm16);
                if (m.mod != 3u) emit_lea_ea(&b, R_EA, &m);
                emit_store_rm16_ea_cached(&b, &m, R_VAL);
                va += pos; insn_cnt++; continue;
            }
            if (op >= 0xB8u && op <= 0xBFu && pos + 2u <= avail) {
                uint16_t imm16 = zc_rd16(p, pos); pos += 2u;
                emit_mov32(&b, R_VAL, imm16);
                emit(&b, em_bfm(0, gpr_w(op - 0xB8u), R_VAL, 0, 15));
                va += pos; insn_cnt++; continue;
            }
            break;
        }

        ModRmInfo m;
        int handled = 0;

        if (op == 0x90u) {
            handled = 1;
        } else if (op >= 0x40u && op <= 0x47u) {
            int r = op - 0x40u;
            emit_inc32(&b, gpr_w(r), R_RES);
            emit_mov_w(&b, gpr_w(r), R_RES);
            handled = 1;
        } else if (op >= 0x48u && op <= 0x4Fu) {
            int r = op - 0x48u;
            emit_dec32(&b, gpr_w(r), R_RES);
            emit_mov_w(&b, gpr_w(r), R_RES);
            handled = 1;
        } else if (op >= 0x50u && op <= 0x57u) {
            emit_push32_reg(&b, gpr_w(op - 0x50u));
            handled = 1;
        } else if (op >= 0x58u && op <= 0x5Fu) {
            emit_pop32_reg(&b, gpr_w(op - 0x58u));
            handled = 1;
        } else if (op == 0x68u && pos + 4u <= avail) {
            uint32_t imm = zc_rd32(p, pos); pos += 4u;
            emit_mov32(&b, R_VAL, imm);
            emit_push32_reg(&b, R_VAL);
            handled = 1;
        } else if (op == 0x6Au && pos < avail) {
            int32_t imm = (int8_t)p[pos++];
            emit_mov32(&b, R_VAL, (uint32_t)imm);
            emit_push32_reg(&b, R_VAL);
            handled = 1;
        } else if (op == 0x99u) { /* CDQ */
            emit(&b, em_sbfm(0, gpr_w(2), gpr_w(0), 31, 31));
            handled = 1;
        } else if (op == 0xC9u) { /* LEAVE */
            emit_mov_w(&b, gpr_w(4), gpr_w(5));
            emit_pop32_reg(&b, gpr_w(5));
            handled = 1;
        } else if (op >= 0xB0u && op <= 0xB7u && pos < avail) {
            uint8_t imm8 = p[pos++];
            emit_mov32(&b, R_VAL, imm8);
            emit_store_reg8(&b, op - 0xB0u, R_VAL);
            handled = 1;
        } else if (op >= 0xB8u && op <= 0xBFu && pos + 4u <= avail) {
            uint32_t imm = zc_rd32(p, pos); pos += 4u;
            emit_mov32(&b, gpr_w(op - 0xB8u), imm);
            handled = 1;
        } else if ((op == 0xA0u || op == 0xA1u || op == 0xA2u || op == 0xA3u) && pos + 4u <= avail) {
            uint32_t addr = zc_rd32(p, pos); pos += 4u;
            emit_mov32(&b, R_EA, addr);
            if (op == 0xA0u) {
                emit(&b, em_ldrb_uxtw(R_VAL, R_MEM, R_EA));
                emit_store_reg8(&b, 0, R_VAL);
            } else if (op == 0xA1u) {
                emit(&b, em_ldr32_uxtw(gpr_w(0), R_MEM, R_EA));
            } else if (op == 0xA2u) {
                emit(&b, em_strb_uxtw(gpr_w(0), R_MEM, R_EA));
            } else {
                emit(&b, em_str32_uxtw(gpr_w(0), R_MEM, R_EA));
            }
            handled = 1;
        } else if (op == 0x87u && parse_modrm(p + pos, avail - pos, &m) && m.mod == 3u) {
            pos += m.len;
            emit_mov_w(&b, R_VAL, gpr_w(m.rm));
            emit_mov_w(&b, gpr_w(m.rm), gpr_w(m.reg));
            emit_mov_w(&b, gpr_w(m.reg), R_VAL);
            handled = 1;
        } else if (op >= 0x91u && op <= 0x97u) {
            int r = op - 0x90u;
            emit_mov_w(&b, R_VAL, gpr_w(0));
            emit_mov_w(&b, gpr_w(0), gpr_w(r));
            emit_mov_w(&b, gpr_w(r), R_VAL);
            handled = 1;
        } else if (op == 0x89u && parse_modrm(p + pos, avail - pos, &m)) {
            pos += m.len;
            if (m.mod != 3u) emit_lea_ea(&b, R_EA, &m);
            emit_store_rm32_ea_cached(&b, &m, gpr_w(m.reg));
            handled = 1;
        } else if (op == 0x8Bu && parse_modrm(p + pos, avail - pos, &m)) {
            pos += m.len;
            emit_load_rm32(&b, gpr_w(m.reg), &m);
            handled = 1;
        } else if (op == 0x88u && parse_modrm(p + pos, avail - pos, &m)) {
            pos += m.len;
            emit_load_reg8(&b, R_VAL, m.reg);
            if (m.mod != 3u) emit_lea_ea(&b, R_EA, &m);
            emit_store_rm8_ea_cached(&b, &m, R_VAL);
            handled = 1;
        } else if (op == 0x8Au && parse_modrm(p + pos, avail - pos, &m)) {
            pos += m.len;
            emit_load_rm8(&b, R_VAL, &m);
            emit_store_reg8(&b, m.reg, R_VAL);
            handled = 1;
        } else if (op == 0x8Du && parse_modrm(p + pos, avail - pos, &m) && m.mod != 3u) {
            pos += m.len;
            emit_lea_ea(&b, gpr_w(m.reg), &m);
            handled = 1;
        } else if (op == 0xC6u && parse_modrm(p + pos, avail - pos, &m) && m.reg == 0u && pos + m.len < avail) {
            pos += m.len;
            uint8_t imm8 = p[pos++];
            emit_mov32(&b, R_VAL, imm8);
            if (m.mod != 3u) emit_lea_ea(&b, R_EA, &m);
            emit_store_rm8_ea_cached(&b, &m, R_VAL);
            handled = 1;
        } else if (op == 0xC7u && parse_modrm(p + pos, avail - pos, &m) && m.reg == 0u && pos + m.len + 4u <= avail) {
            pos += m.len;
            uint32_t imm = zc_rd32(p, pos); pos += 4u;
            emit_mov32(&b, R_VAL, imm);
            if (m.mod != 3u) emit_lea_ea(&b, R_EA, &m);
            emit_store_rm32_ea_cached(&b, &m, R_VAL);
            handled = 1;
        } else if (op <= 0x3Du && (op & 7u) <= 5u) {
            int row = (op >> 3) & 7;
            int knd = op & 7;
            if (knd == 0 && parse_modrm(p + pos, avail - pos, &m)) {
                pos += m.len;
                emit_load_rm8(&b, R_A, &m);
                emit_load_reg8(&b, R_B, m.reg);
                emit_alu8(&b, row, R_A, R_B, R_RES);
                if (row != 7) emit_store_rm8_ea_cached(&b, &m, R_RES);
                handled = 1;
            } else if (knd == 1 && parse_modrm(p + pos, avail - pos, &m)) {
                pos += m.len;
                emit_load_rm32(&b, R_A, &m);
                emit_alu32(&b, row, R_A, gpr_w(m.reg), R_RES);
                if (row != 7) emit_store_rm32_ea_cached(&b, &m, R_RES);
                handled = 1;
            } else if (knd == 2 && parse_modrm(p + pos, avail - pos, &m)) {
                pos += m.len;
                emit_load_reg8(&b, R_A, m.reg);
                emit_load_rm8(&b, R_B, &m);
                emit_alu8(&b, row, R_A, R_B, R_RES);
                if (row != 7) emit_store_reg8(&b, m.reg, R_RES);
                handled = 1;
            } else if (knd == 3 && parse_modrm(p + pos, avail - pos, &m)) {
                pos += m.len;
                emit_load_rm32(&b, R_B, &m);
                emit_alu32(&b, row, gpr_w(m.reg), R_B, R_RES);
                if (row != 7) emit_mov_w(&b, gpr_w(m.reg), R_RES);
                handled = 1;
            } else if (knd == 4 && pos < avail) {
                uint8_t imm8 = p[pos++];
                emit_load_reg8(&b, R_A, 0);
                emit_mov32(&b, R_B, imm8);
                emit_alu8(&b, row, R_A, R_B, R_RES);
                if (row != 7) emit_store_reg8(&b, 0, R_RES);
                handled = 1;
            } else if (knd == 5 && pos + 4u <= avail) {
                uint32_t imm = zc_rd32(p, pos); pos += 4u;
                emit_mov32(&b, R_B, imm);
                emit_alu32(&b, row, gpr_w(0), R_B, R_RES);
                if (row != 7) emit_mov_w(&b, gpr_w(0), R_RES);
                handled = 1;
            }
        } else if (op == 0x80u && parse_modrm(p + pos, avail - pos, &m) && pos + m.len < avail) {
            pos += m.len;
            uint8_t imm8 = p[pos++];
            emit_load_rm8(&b, R_A, &m);
            emit_mov32(&b, R_B, imm8);
            emit_alu8(&b, m.reg, R_A, R_B, R_RES);
            if (m.reg != 7u) emit_store_rm8_ea_cached(&b, &m, R_RES);
            handled = 1;
        } else if ((op == 0x81u || op == 0x83u) && parse_modrm(p + pos, avail - pos, &m)) {
            pos += m.len;
            uint32_t need = (op == 0x81u) ? 4u : 1u;
            if (pos + need <= avail) {
                uint32_t imm = (op == 0x81u) ? zc_rd32(p, pos) : (uint32_t)(int32_t)(int8_t)p[pos];
                pos += need;
                emit_load_rm32(&b, R_A, &m);
                emit_mov32(&b, R_B, imm);
                emit_alu32(&b, m.reg, R_A, R_B, R_RES);
                if (m.reg != 7u) emit_store_rm32_ea_cached(&b, &m, R_RES);
                handled = 1;
            }
        } else if (op == 0x84u && parse_modrm(p + pos, avail - pos, &m)) {
            pos += m.len;
            emit_load_rm8(&b, R_A, &m);
            emit_load_reg8(&b, R_B, m.reg);
            emit_alu8(&b, 4 /* AND */, R_A, R_B, R_RES);
            handled = 1;
        } else if (op == 0x85u && parse_modrm(p + pos, avail - pos, &m)) {
            pos += m.len;
            emit_load_rm32(&b, R_A, &m);
            emit_alu32(&b, 4 /* AND */, R_A, gpr_w(m.reg), R_RES);
            handled = 1;
        } else if (op == 0xA8u && pos < avail) {
            uint8_t imm8 = p[pos++];
            emit_load_reg8(&b, R_A, 0);
            emit_mov32(&b, R_B, imm8);
            emit_alu8(&b, 4, R_A, R_B, R_RES);
            handled = 1;
        } else if (op == 0xA9u && pos + 4u <= avail) {
            uint32_t imm = zc_rd32(p, pos); pos += 4u;
            emit_mov32(&b, R_B, imm);
            emit_alu32(&b, 4, gpr_w(0), R_B, R_RES);
            handled = 1;
        } else if (op == 0xF6u && parse_modrm(p + pos, avail - pos, &m)) {
            pos += m.len;
            if ((m.reg == 0u || m.reg == 1u) && pos < avail) {
                uint8_t imm8 = p[pos++];
                emit_load_rm8(&b, R_A, &m);
                emit_mov32(&b, R_B, imm8);
                emit_alu8(&b, 4, R_A, R_B, R_RES);
                handled = 1;
            } else if (m.reg == 2u) { /* NOT r/m8 */
                emit_load_rm8(&b, R_VAL, &m);
                emit(&b, em_orn_reg(0, R_RES, 31, R_VAL));
                emit_store_rm8_ea_cached(&b, &m, R_RES);
                handled = 1;
            } else if (m.reg == 3u) { /* NEG r/m8 */
                emit_load_rm8(&b, R_B, &m);
                emit(&b, em_movz(0, R_A, 0u, 0));
                emit_alu8(&b, 5 /* SUB8 */, R_A, R_B, R_RES);
                emit_store_rm8_ea_cached(&b, &m, R_RES);
                handled = 1;
            }
        } else if (op == 0xF7u && parse_modrm(p + pos, avail - pos, &m)) {
            pos += m.len;
            if ((m.reg == 0u || m.reg == 1u) && pos + 4u <= avail) {
                uint32_t imm = zc_rd32(p, pos); pos += 4u;
                emit_load_rm32(&b, R_A, &m);
                emit_mov32(&b, R_B, imm);
                emit_alu32(&b, 4, R_A, R_B, R_RES);
                handled = 1;
            } else if (m.reg == 2u) { /* NOT r/m32 */
                emit_load_rm32(&b, R_VAL, &m);
                emit(&b, em_orn_reg(0, R_RES, 31, R_VAL));
                emit_store_rm32_ea_cached(&b, &m, R_RES);
                handled = 1;
            } else if (m.reg == 3u) { /* NEG r/m32 */
                emit_load_rm32(&b, R_B, &m);
                emit(&b, em_movz(0, R_A, 0u, 0));
                emit_alu32(&b, 5 /* SUB */, R_A, R_B, R_RES);
                emit_store_rm32_ea_cached(&b, &m, R_RES);
                handled = 1;
            }
        } else if (op == 0xD3u && parse_modrm(p + pos, avail - pos, &m) &&
                   (m.reg == 4u || m.reg == 5u || m.reg == 6u || m.reg == 7u)) {
            pos += m.len;
            emit_load_rm32(&b, R_A, &m);
            emit_shift_cl32(&b, m.reg, R_A, R_RES);
            emit_store_rm32_ea_cached(&b, &m, R_RES);
            handled = 1;
        } else if (op == 0xF3u && pos < avail) {
            uint8_t op2 = p[pos++];
            if (op2 == 0x90u) {
                handled = 1;
            } else if (op2 == 0xA4u || op2 == 0xA5u || op2 == 0xAAu || op2 == 0xABu) {
                uint32_t step = (op2 == 0xA5u || op2 == 0xABu) ? 4u : 1u;
                uint32_t idx_cbz = b.len;
                emit(&b, 0);
                emit(&b, em_ldrb_imm(R_T1, R_CPU, (uint32_t)offsetof(ZcCpu, df)));
                emit(&b, em_movz(0, R_T2, (uint16_t)step, 0));
                emit(&b, em_sub_reg(0, R_T3, 31, R_T2, 0));
                emit(&b, em_subs_imm(0, 31, R_T1, 0u, 0));
                emit(&b, em_csel(0, R_T2, R_T2, R_T3, 0 /* EQ */));
                uint32_t idx_loop = b.len;
                if (op2 == 0xA5u) {
                    emit(&b, em_ldr32_uxtw(R_VAL, R_MEM, gpr_w(6)));
                    emit(&b, em_str32_uxtw(R_VAL, R_MEM, gpr_w(7)));
                    emit(&b, em_add_reg(0, gpr_w(6), gpr_w(6), R_T2, 0));
                    emit(&b, em_add_reg(0, gpr_w(7), gpr_w(7), R_T2, 0));
                } else if (op2 == 0xA4u) {
                    emit(&b, em_ldrb_uxtw(R_VAL, R_MEM, gpr_w(6)));
                    emit(&b, em_strb_uxtw(R_VAL, R_MEM, gpr_w(7)));
                    emit(&b, em_add_reg(0, gpr_w(6), gpr_w(6), R_T2, 0));
                    emit(&b, em_add_reg(0, gpr_w(7), gpr_w(7), R_T2, 0));
                } else if (op2 == 0xABu) {
                    emit(&b, em_str32_uxtw(gpr_w(0), R_MEM, gpr_w(7)));
                    emit(&b, em_add_reg(0, gpr_w(7), gpr_w(7), R_T2, 0));
                } else {
                    emit(&b, em_strb_uxtw(gpr_w(0), R_MEM, gpr_w(7)));
                    emit(&b, em_add_reg(0, gpr_w(7), gpr_w(7), R_T2, 0));
                }
                emit(&b, em_subs_imm(0, gpr_w(1), gpr_w(1), 1u, 0));
                emit(&b, em_bcond_words(1 /* NE */, (int32_t)(idx_loop - b.len)));
                b.w[idx_cbz] = em_cbz_words(0, gpr_w(1), (int32_t)(b.len - idx_cbz));
                handled = 1;
            }
        } else if ((op == 0xC1u || op == 0xD1u) && parse_modrm(p + pos, avail - pos, &m) &&
                   (m.reg == 4u || m.reg == 5u || m.reg == 7u)) {
            pos += m.len;
            uint8_t cnt = 1u;
            int ok_cnt = 1;
            if (op == 0xC1u) {
                if (pos < avail) cnt = p[pos++] & 0x1Fu;
                else ok_cnt = 0;
            }
            if (ok_cnt) {
                emit_load_rm32(&b, R_A, &m);
                emit_shift_imm32(&b, m.reg, R_A, cnt, R_RES);
                emit_store_rm32_ea_cached(&b, &m, R_RES);
                handled = 1;
            }
        } else if ((op == 0x69u || op == 0x6Bu) && parse_modrm(p + pos, avail - pos, &m)) {
            pos += m.len;
            uint32_t need = (op == 0x69u) ? 4u : 1u;
            if (pos + need <= avail) {
                uint32_t imm = (op == 0x69u) ? zc_rd32(p, pos) : (uint32_t)(int32_t)(int8_t)p[pos];
                pos += need;
                emit_load_rm32(&b, R_A, &m);
                emit_mov32(&b, R_B, imm);
                emit_imul32(&b, R_A, R_B, gpr_w(m.reg));
                handled = 1;
            }
        } else if (op == 0x8Fu && parse_modrm(p + pos, avail - pos, &m) && m.reg == 0u) {
            pos += m.len;
            emit_pop32_reg(&b, R_VAL);
            if (m.mod != 3u) emit_lea_ea(&b, R_EA, &m);
            emit_store_rm32_ea_cached(&b, &m, R_VAL);
            handled = 1;
        } else if (op == 0xFFu && parse_modrm(p + pos, avail - pos, &m)) {
            pos += m.len;
            if (m.reg == 0u) {
                emit_load_rm32(&b, R_A, &m);
                emit_inc32(&b, R_A, R_RES);
                emit_store_rm32_ea_cached(&b, &m, R_RES);
                handled = 1;
            } else if (m.reg == 1u) {
                emit_load_rm32(&b, R_A, &m);
                emit_dec32(&b, R_A, R_RES);
                emit_store_rm32_ea_cached(&b, &m, R_RES);
                handled = 1;
            } else if (m.reg == 6u) {
                emit_load_rm32(&b, R_VAL, &m);
                emit_push32_reg(&b, R_VAL);
                handled = 1;
            } else if (m.reg == 2u) { /* CALL r/m32 */
                emit_load_rm32(&b, R_VAL, &m);
                emit_mov32(&b, R_T1, va + pos);
                emit_push32_reg(&b, R_T1);
                emit_mov_w(&b, R_T0, R_VAL);
                handled = 1; term = 1;
            } else if (m.reg == 4u) { /* JMP r/m32 */
                emit_load_rm32(&b, R_T0, &m);
                handled = 1; term = 1;
            }
        } else if (op == 0xC3u) { /* RET */
            emit_pop32_reg(&b, R_T0);
            handled = 1; term = 1;
        } else if (op == 0xC2u && pos + 2u <= avail) { /* RET imm16 */
            uint16_t pop_n = zc_rd16(p, pos); pos += 2u;
            emit(&b, em_ldr32_uxtw(R_T0, R_MEM, gpr_w(4)));
            uint32_t adj = 4u + (uint32_t)pop_n;
            if (adj <= 4095u) {
                emit(&b, em_add_imm(0, gpr_w(4), gpr_w(4), adj, 0));
            } else {
                emit_mov32(&b, R_T1, adj);
                emit(&b, em_add_reg(0, gpr_w(4), gpr_w(4), R_T1, 0));
            }
            handled = 1; term = 1;
        } else if (op == 0xEBu && pos < avail) {
            int32_t rel = (int8_t)p[pos++];
            emit_mov32(&b, R_T0, (uint32_t)((int32_t)(va + pos) + rel));
            handled = 1; term = 1;
        } else if (op == 0xE9u && pos + 4u <= avail) {
            int32_t rel = (int32_t)zc_rd32(p, pos); pos += 4u;
            emit_mov32(&b, R_T0, (uint32_t)((int32_t)(va + pos) + rel));
            handled = 1; term = 1;
        } else if (op == 0xE8u && pos + 4u <= avail) {
            int32_t rel = (int32_t)zc_rd32(p, pos); pos += 4u;
            uint32_t next_va = va + pos;
            uint32_t tgt_va = (uint32_t)((int32_t)next_va + rel);
            emit_mov32(&b, R_VAL, next_va);
            emit_push32_reg(&b, R_VAL);
            emit_mov32(&b, R_T0, tgt_va);
            handled = 1; term = 1;
        } else if (op >= 0x70u && op <= 0x7Fu && pos < avail) {
            int32_t rel = (int8_t)p[pos++];
            uint32_t fall_va = va + pos;
            uint32_t taken_va = (uint32_t)((int32_t)fall_va + rel);
            emit_eval_cc(&b, R_T1, op & 15);
            emit_mov32(&b, R_T2, taken_va);
            emit_mov32(&b, R_T3, fall_va);
            emit(&b, em_subs_imm(0, 31, R_T1, 0u, 0));
            emit(&b, em_csel(0, R_T0, R_T2, R_T3, 1 /* NE */));
            handled = 1; term = 1;
        } else if (op == 0x0Fu && pos < avail) {
            uint8_t op2 = p[pos++];
            if (op2 >= 0x80u && op2 <= 0x8Fu && pos + 4u <= avail) {
                int32_t rel = (int32_t)zc_rd32(p, pos); pos += 4u;
                uint32_t fall_va = va + pos;
                uint32_t taken_va = (uint32_t)((int32_t)fall_va + rel);
                emit_eval_cc(&b, R_T1, op2 & 15);
                emit_mov32(&b, R_T2, taken_va);
                emit_mov32(&b, R_T3, fall_va);
                emit(&b, em_subs_imm(0, 31, R_T1, 0u, 0));
                emit(&b, em_csel(0, R_T0, R_T2, R_T3, 1));
                handled = 1; term = 1;
            } else if (op2 >= 0x90u && op2 <= 0x9Fu && parse_modrm(p + pos, avail - pos, &m)) {
                pos += m.len;
                emit_eval_cc(&b, R_VAL, op2 & 15);
                if (m.mod != 3u) emit_lea_ea(&b, R_EA, &m);
                emit_store_rm8_ea_cached(&b, &m, R_VAL);
                handled = 1;
            } else if (op2 >= 0x40u && op2 <= 0x4Fu && parse_modrm(p + pos, avail - pos, &m)) {
                pos += m.len;
                emit_load_rm32(&b, R_VAL, &m);
                emit_eval_cc(&b, R_T1, op2 & 15);
                emit(&b, em_subs_imm(0, 31, R_T1, 0u, 0));
                emit(&b, em_csel(0, gpr_w(m.reg), R_VAL, gpr_w(m.reg), 1));
                handled = 1;
            } else if (op2 == 0xAFu && parse_modrm(p + pos, avail - pos, &m)) {
                pos += m.len;
                emit_load_rm32(&b, R_B, &m);
                emit_imul32(&b, gpr_w(m.reg), R_B, gpr_w(m.reg));
                handled = 1;
            } else if (op2 == 0xB6u && parse_modrm(p + pos, avail - pos, &m)) {
                pos += m.len;
                emit_load_rm8(&b, gpr_w(m.reg), &m);
                handled = 1;
            } else if (op2 == 0xB7u && parse_modrm(p + pos, avail - pos, &m)) {
                pos += m.len;
                emit_load_rm16(&b, gpr_w(m.reg), &m);
                handled = 1;
            } else if (op2 == 0xBEu && parse_modrm(p + pos, avail - pos, &m)) {
                pos += m.len;
                emit_load_rm8(&b, R_VAL, &m);
                emit(&b, em_sbfm(0, gpr_w(m.reg), R_VAL, 0, 7));
                handled = 1;
            } else if (op2 == 0xBFu && parse_modrm(p + pos, avail - pos, &m)) {
                pos += m.len;
                emit_load_rm16(&b, R_VAL, &m);
                emit(&b, em_sbfm(0, gpr_w(m.reg), R_VAL, 0, 15));
                handled = 1;
            }
        }

        if (!handled) break;
        va += pos;
        insn_cnt++;
    }

    if (insn_cnt == 0u || b.overflow) return 0u;
    if (!term) emit_mov32(&b, R_T0, va);
    emit_mov32(&b, R_T1, insn_cnt);
    emit(&b, em_ret());
    if (b.overflow) return 0u;
    return b.len;
}

static void *jit_lookup_unlocked(uint32_t va) {
    if (va >= 0x80000000u) return NULL;
    void **pg = g_zc_jit_pages[va >> 12];
    if (!pg) return NULL;
    return __atomic_load_n(&pg[va & 0xFFFu], __ATOMIC_ACQUIRE);
}

static void *jit_get_or_compile(const ZcCpu *c, uint32_t va) {
    if (!g_jit_avail || va < 0x1000u || va >= ZC_GUEST_EXIT_SENTINEL ||
        zc_aot_is_native_hook(va)) {
        return NULL;
    }
    void *existing = jit_lookup_unlocked(va);
    if (existing) return existing;

    uint32_t scratch[ZC_JIT_BLK_WORDS];
    uint32_t nwords = compile_block(c, va, scratch, ZC_JIT_BLK_WORDS);
    if (nwords == 0u) return NULL;

    pthread_mutex_lock(&g_jit_mtx);
    existing = jit_lookup_unlocked(va);
    if (existing) {
        pthread_mutex_unlock(&g_jit_mtx);
        return existing;
    }

    uint32_t bytes = nwords * 4u;
    uint32_t aligned_cursor = (g_jit_cursor + 15u) & ~15u;
    if (aligned_cursor + bytes > ZC_JIT_CACHE_SIZE) {
        /* Keep existing blocks intact for concurrent guest threads; fall back cleanly to interpreter. */
        static int g_cache_full_logged = 0;
        if (!g_cache_full_logged) {
            g_cache_full_logged = 1;
            ZC_LOGW(TAG, "JIT code cache full (%u MB); falling back to x86 interpreter for new blocks",
                    ZC_JIT_CACHE_SIZE / (1024u * 1024u));
        }
        pthread_mutex_unlock(&g_jit_mtx);
        return NULL;
    }

    uint8_t *dst = g_jit_cache + aligned_cursor;
    memcpy(dst, scratch, bytes);
    __builtin___clear_cache((char *)dst, (char *)(dst + bytes));
    g_jit_cursor = aligned_cursor + bytes;

    uint32_t pg_idx = va >> 12;
    void **pg = g_zc_jit_pages[pg_idx];
    if (!pg) {
        pg = (void **)calloc(4096u, sizeof(void *));
        if (!pg) {
            pthread_mutex_unlock(&g_jit_mtx);
            return NULL;
        }
        __atomic_store_n(&g_zc_jit_pages[pg_idx], pg, __ATOMIC_RELEASE);
    }
    __atomic_store_n(&pg[va & 0xFFFu], (void *)dst, __ATOMIC_RELEASE);
    pthread_mutex_unlock(&g_jit_mtx);
    return (void *)dst;
}

int zc_jit_init(void) {
    pthread_mutex_lock(&g_jit_mtx);
    if (g_jit_avail) {
        pthread_mutex_unlock(&g_jit_mtx);
        return 0;
    }
    void *p = mmap(NULL, ZC_JIT_CACHE_SIZE,
                   PROT_READ | PROT_WRITE | PROT_EXEC,
                   MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED) {
        ZC_LOGW(TAG, "mmap RWX %u MB failed; falling back to x86 interpreter",
                ZC_JIT_CACHE_SIZE / (1024u * 1024u));
        pthread_mutex_unlock(&g_jit_mtx);
        return -1;
    }
    g_jit_cache = (uint8_t *)p;
    emit_jit_loop_trampoline();
    g_jit_avail = 1;
    pthread_mutex_unlock(&g_jit_mtx);
    ZC_LOGI(TAG, "ARM64 JIT initialized (%u MB RWX cache @ %p)",
            ZC_JIT_CACHE_SIZE / (1024u * 1024u), (void *)g_jit_cache);
    return 0;
}

void zc_jit_reset(void) {
    pthread_mutex_lock(&g_jit_mtx);
    for (uint32_t i = 0; i < ZC_NUM_PAGES; ++i) {
        if (g_zc_jit_pages[i]) {
            memset(g_zc_jit_pages[i], 0, 4096u * sizeof(void *));
        }
    }
    g_jit_cursor = g_jit_tramp_end;
    pthread_mutex_unlock(&g_jit_mtx);
}

void zc_jit_invalidate_range(uint32_t va, uint32_t size) {
    if (!g_jit_avail) return;
    if (size == 0u) {
        zc_jit_reset();
        return;
    }
    if (va >= 0x80000000u) return;
    uint64_t end64 = (uint64_t)va + (uint64_t)size;
    if (end64 > 0x80000000ULL) end64 = 0x80000000ULL;
    uint32_t p0 = va >> 12;
    uint32_t p1 = (uint32_t)((end64 - 1u) >> 12);

    pthread_mutex_lock(&g_jit_mtx);
    for (uint32_t p = p0; p <= p1; ++p) {
        void **pg = __atomic_load_n(&g_zc_jit_pages[p], __ATOMIC_ACQUIRE);
        if (pg) {
            for (uint32_t off = 0u; off < 4096u; ++off) {
                if (pg[off]) __atomic_store_n(&pg[off], NULL, __ATOMIC_RELEASE);
            }
        }
    }
    pthread_mutex_unlock(&g_jit_mtx);
}

int zc_jit_is_available(void) {
    return g_jit_avail;
}

int zc_jit_run(ZcCpu *c, uint64_t max_insns,
               uint32_t expected_ret_va, uint32_t min_unwind_esp) {
    if (!g_jit_avail || !g_jit_loop_fn || !c || c->stop_flag) return 0;

    uint64_t start_insns = c->insns_executed;
    int ran_any = 0;

    while (!c->stop_flag) {
        uint32_t ip = c->eip;
        if (ip == expected_ret_va || c->esp >= min_unwind_esp ||
            ip < 0x1000u || ip >= ZC_GUEST_EXIT_SENTINEL ||
            zc_aot_is_native_hook(ip)) {
            break;
        }
        uint64_t rem = 0u;
        if (max_insns > 0u) {
            uint64_t elapsed = c->insns_executed - start_insns;
            if (elapsed >= max_insns) break;
            rem = max_insns - elapsed;
        }
        if (!jit_get_or_compile(c, ip)) {
            break;
        }
        ran_any = 1;
        uint64_t before = c->insns_executed;
        g_jit_loop_fn(c, rem, expected_ret_va, min_unwind_esp, g_zc_jit_pages);
        if (c->insns_executed == before) break;
    }
    return ran_any;
}

#else

int zc_jit_init(void) { return -1; }
void zc_jit_reset(void) {}
void zc_jit_invalidate_range(uint32_t va, uint32_t size) { (void)va; (void)size; }
int zc_jit_is_available(void) { return 0; }
int zc_jit_run(ZcCpu *c, uint64_t max_insns,
               uint32_t expected_ret_va, uint32_t min_unwind_esp) {
    (void)c; (void)max_insns; (void)expected_ret_va; (void)min_unwind_esp;
    return 0;
}

#endif
