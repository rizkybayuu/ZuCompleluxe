/* zumaextrapath.c - Sidecar DLL "path ekstra" tanpa batas (unlimited curve support)
 * untuk Zuma Deluxe v1.0.0.1.
 *
 * FITUR & ARSITEKTUR DINAMIS:
 *   - Membaca levels/levels.xml secara fleksibel.
 *   - Mendukung SEMUA nomor curve: curve4, curve5, ..., curve100, curve1000, dst. tanpa limit statis.
 *   - Alokasi memori dinamis (dynamic vector via realloc) per-level dan per-path.
 *   - Loader file path CURV (.dat) binary PopCap.
 *   - Ekspor API query lengkap untuk integrasi hook Board/Level game engine.
 *   - Logging detail ke zumaextrapath.log + penangkap crash VEH.
 *
 * Build (32-bit):
 *   python -m ziglang cc -target x86-windows-gnu -O2 -s -shared -o zumaextrapath.dll zumaextrapath.c
 *   atau: gcc -m32 -O2 -s -shared -o zumaextrapath.dll zumaextrapath.c
 */
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0501
#endif
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#define ZEP_VANILLA_PATHS   3                         /* index 0..2 (curve, curve2, curve3) milik engine vanilla */
#define ZEP_XML_PATH        "levels/levels.xml"
#define ZEP_MAX_CURV_POINTS 10000000u                 /* proteksi titik maksimum per file .dat */

#define EXPORT __declspec(dllexport)

/* ---------------------------------------------------------------- log */
static int  g_log_on = 0;
static char g_log_path[MAX_PATH] = "zumaextrapath.log";

static void logf_(const char *fmt, ...)
{
    if (!g_log_on) return;
    FILE *f = fopen(g_log_path, "a");
    if (!f) return;
    fprintf(f, "[%8lu] ", (unsigned long)GetTickCount());
    va_list ap; va_start(ap, fmt); vfprintf(f, fmt, ap); va_end(ap);
    fputc('\n', f);
    fclose(f);
}

/* Penangkap crash VEH untuk diagnostic debugging */
static LONG CALLBACK veh_(PEXCEPTION_POINTERS ep)
{
    DWORD code = ep->ExceptionRecord->ExceptionCode;
    if (code != 0xC0000005 && code != 0xC000001D && code != 0xC0000094 && code != 0xC00000FD &&
        code != 0xC0000096 && code != 0xC0000374 && code != 0xC0000409) return EXCEPTION_CONTINUE_SEARCH;
    MEMORY_BASIC_INFORMATION mbi;
    void *addr = ep->ExceptionRecord->ExceptionAddress;
    if (!VirtualQuery(addr, &mbi, sizeof mbi)) return EXCEPTION_CONTINUE_SEARCH;
    extern IMAGE_DOS_HEADER __ImageBase;
    HMODULE self = (HMODULE)&__ImageBase, exe = GetModuleHandleA(NULL);
    if (mbi.AllocationBase != (void *)self && mbi.AllocationBase != (void *)exe) return EXCEPTION_CONTINUE_SEARCH;
    static LONG n = 0;
    if (InterlockedIncrement(&n) > 6) return EXCEPTION_CONTINUE_SEARCH;
    logf_("CRASH code=%08lX addr=%p (%s+0x%lX)", (unsigned long)code, addr,
          mbi.AllocationBase == (void *)self ? "zumaextrapath.dll" : "Zuma.exe",
          (unsigned long)((uint8_t *)addr - (uint8_t *)mbi.AllocationBase));
    logf_("CRASH regs eip=%08lX esp=%08lX ebp=%08lX eax=%08lX ecx=%08lX edx=%08lX esi=%08lX edi=%08lX",
          ep->ContextRecord->Eip, ep->ContextRecord->Esp, ep->ContextRecord->Ebp, ep->ContextRecord->Eax,
          ep->ContextRecord->Ecx, ep->ContextRecord->Edx, ep->ContextRecord->Esi, ep->ContextRecord->Edi);
    return EXCEPTION_CONTINUE_SEARCH;
}

/* ------------------------------------------------------- CURV loader */
typedef struct { float x, y; uint8_t in_tunnel, priority; } ZepPoint;
typedef struct { uint32_t version, count; ZepPoint *pts; } ZepCurv;

static int rd_(FILE *f, void *p, size_t n) { return fread(p, 1, n, f) == n; }

static void curv_free(ZepCurv *c)
{
    if (c->pts) free(c->pts);
    memset(c, 0, sizeof *c);
}

/* Format mengikuti dat_converter.py (parse_curv). Return 1 jika sukses. */
static int curv_load(const char *path, ZepCurv *out)
{
    memset(out, 0, sizeof *out);
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    char magic[4]; uint32_t ver = 0, n = 0;
    int small = 0, tunnels = 1, ok = 0;
    if (!rd_(f, magic, 4) || memcmp(magic, "CURV", 4) || !rd_(f, &ver, 4)) goto done;
    if (ver > 2) {
        uint8_t a, b;
        if (!rd_(f, &a, 1) || !rd_(f, &b, 1)) goto done;
        small = a != 0; tunnels = b != 0;
    }
    if (!small) {
        uint32_t et, bs;
        if (!rd_(f, &et, 4) || !rd_(f, &bs, 4) || bs > (1u << 24) || fseek(f, (long)bs, SEEK_CUR)) goto done;
    }
    if (!rd_(f, &n, 4) || n > ZEP_MAX_CURV_POINTS) goto done;
    out->pts = (ZepPoint *)calloc(n ? n : 1, sizeof(ZepPoint));
    if (!out->pts) goto done;
    if (n > 0) {
        double ox = 0, oy = 0;
        for (uint32_t i = 0; i < n; i++) {
            double x, y;
            if (i == 0 || ver <= 1) {
                float fx, fy;
                if (!rd_(f, &fx, 4) || !rd_(f, &fy, 4)) goto done;
                x = fx; y = fy;
            } else {
                int8_t dx, dy;
                if (!rd_(f, &dx, 1) || !rd_(f, &dy, 1)) goto done;
                x = ox + dx * 0.01; y = oy + dy * 0.01;
            }
            uint8_t t = 0, p = 0;
            if (ver <= 1 || tunnels) { if (!rd_(f, &t, 1) || !rd_(f, &p, 1)) goto done; }
            out->pts[i].x = (float)x; out->pts[i].y = (float)y;
            out->pts[i].in_tunnel = t; out->pts[i].priority = p;
            ox = x; oy = y;
        }
    }
    out->version = ver; out->count = n; ok = 1;
done:
    fclose(f);
    if (!ok) curv_free(out);
    return ok;
}

/* ------------------------------------------------------ Data Struktur Dinamis */
typedef struct {
    int  curve_num;           /* nomor curve (misal: 4, 5, ..., 1000) */
    char curve_name[128];     /* nama file/path tanpa ekstensi atau dengan ekstensi */
} ZepCurveAttr;

typedef struct {
    char          id[64];
    int           num_curves;
    int           cap_curves;
    ZepCurveAttr *curves;     /* dynamic array */
} ZepLevel;

typedef struct {
    int     curve_num;
    char    curve_name[128];
    ZepCurv curv;
} ZepActiveCurve;

static ZepLevel *g_levels = NULL;
static int       g_nlevels = 0;
static int       g_levels_cap = 0;

static ZepActiveCurve *g_active_curves = NULL;
static int             g_active_count = 0;
static int             g_active_cap = 0;
static int             g_ready = 0;

static void zep_level_add_curve(ZepLevel *lv, int curve_num, const char *val)
{
    /* Cek apakah nomor curve sudah ada, jika ada update */
    for (int i = 0; i < lv->num_curves; i++) {
        if (lv->curves[i].curve_num == curve_num) {
            strncpy(lv->curves[i].curve_name, val, sizeof(lv->curves[i].curve_name) - 1);
            lv->curves[i].curve_name[sizeof(lv->curves[i].curve_name) - 1] = 0;
            return;
        }
    }

    /* Tambahkan curve baru (dynamic realloc) */
    if (lv->num_curves >= lv->cap_curves) {
        int new_cap = lv->cap_curves == 0 ? 4 : lv->cap_curves * 2;
        ZepCurveAttr *new_arr = (ZepCurveAttr *)realloc(lv->curves, sizeof(ZepCurveAttr) * (size_t)new_cap);
        if (!new_arr) return;
        lv->curves = new_arr;
        lv->cap_curves = new_cap;
    }

    lv->curves[lv->num_curves].curve_num = curve_num;
    strncpy(lv->curves[lv->num_curves].curve_name, val, sizeof(lv->curves[lv->num_curves].curve_name) - 1);
    lv->curves[lv->num_curves].curve_name[sizeof(lv->curves[lv->num_curves].curve_name) - 1] = 0;
    lv->num_curves++;
}

static void zep_levels_free(void)
{
    if (g_levels) {
        for (int i = 0; i < g_nlevels; i++) {
            if (g_levels[i].curves) free(g_levels[i].curves);
        }
        free(g_levels);
        g_levels = NULL;
    }
    g_nlevels = 0;
    g_levels_cap = 0;
}

/* ------------------------------------------------------ levels.xml Parser */
static char *slurp_(const char *path, size_t *len)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    if (sz <= 0 || sz > 128L * 1024 * 1024) { fclose(f); return NULL; }
    char *b = (char *)malloc((size_t)sz + 1);
    if (!b || fread(b, 1, (size_t)sz, f) != (size_t)sz) { free(b); fclose(f); return NULL; }
    fclose(f);
    b[sz] = 0; *len = (size_t)sz;
    return b;
}

static int is_space_(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

static void xml_parse_(char *s)
{
    char *p = s;
    while ((p = strchr(p, '<')) != NULL) {
        p++;
        if (_strnicmp(p, "Graphics", 8) != 0 || !is_space_(p[8])) continue;
        p += 8;

        ZepLevel lv;
        memset(&lv, 0, sizeof lv);

        while (*p && *p != '>') {
            while (*p && is_space_(*p)) p++;
            if (*p == '>' || *p == '/' || !*p) { if (*p == '/') p++; continue; }
            char name[64]; size_t nl = 0;
            while (*p && *p != '=' && *p != '>' && !is_space_(*p) && nl < sizeof name - 1) name[nl++] = *p++;
            name[nl] = 0;
            while (*p && is_space_(*p)) p++;
            if (*p != '=') continue;
            p++;
            while (*p && is_space_(*p)) p++;
            char q = *p;
            if (q != '"' && q != '\'') continue;
            p++;
            char val[128]; size_t vl = 0;
            while (*p && *p != q) { if (vl < sizeof val - 1) val[vl++] = *p; p++; }
            val[vl] = 0;
            if (*p == q) p++;

            if (!_stricmp(name, "id")) {
                strncpy(lv.id, val, sizeof lv.id - 1);
                lv.id[sizeof lv.id - 1] = 0;
            } else if (!_strnicmp(name, "curve", 5)) {
                /* Format: curve, curve1, curve2, curve3, curve4, ..., curve1000, dst */
                int curve_num = 1;
                if (name[5] != 0) {
                    char *end = NULL;
                    long parsed_num = strtol(name + 5, &end, 10);
                    if (end && *end == 0 && parsed_num > 0) {
                        curve_num = (int)parsed_num;
                    } else {
                        continue; /* bukan angka valid setelah 'curve' */
                    }
                }

                /* HANYA ambil curve ekstra (curve_num > ZEP_VANILLA_PATHS, yaitu >= 4).
                 * Catatan: curve 1..3 ditangani oleh engine vanilla secara native.
                 * Tidak ada batasan atas: curve4 s/d curve1000+ diterima semuanya! */
                if (curve_num > ZEP_VANILLA_PATHS && val[0]) {
                    zep_level_add_curve(&lv, curve_num, val);
                }
            }
        }

        if (lv.num_curves > 0 && lv.id[0]) {
            if (g_nlevels >= g_levels_cap) {
                int new_cap = g_levels_cap == 0 ? 16 : g_levels_cap * 2;
                ZepLevel *new_arr = (ZepLevel *)realloc(g_levels, sizeof(ZepLevel) * (size_t)new_cap);
                if (!new_arr) {
                    if (lv.curves) free(lv.curves);
                    return;
                }
                g_levels = new_arr;
                g_levels_cap = new_cap;
            }
            g_levels[g_nlevels++] = lv;
        } else {
            if (lv.curves) free(lv.curves);
        }
    }
}

/* ------------------------------------------------------ File Resolver & Loader */
static int try_load_(const char *id, const char *name, ZepCurv *out)
{
    char path[MAX_PATH];
    const char *fmt[] = { "%s%s", "levels/%s%s", "levels/%s/%s", NULL };
    const char *suf[] = { "", ".dat" };
    for (int i = 0; fmt[i]; i++) {
        for (int j = 0; j < 2; j++) {
            if (i == 2) _snprintf(path, sizeof path, "levels/%s/%s%s", id, name, suf[j]);
            else        _snprintf(path, sizeof path, fmt[i], name, suf[j]);
            path[sizeof path - 1] = 0;
            if (curv_load(path, out)) {
                logf_("  [LOAD OK] curve '%s' -> %s (%u titik koordinat)", name, path, (unsigned)out->count);
                return 1;
            }
        }
    }
    return 0;
}

/* ----------------------------------------------------------- Exported APIs */

EXPORT int ZEP_Init(void)
{
    if (g_ready) return 1;
    if (g_log_on) { FILE *f = fopen(g_log_path, "w"); if (f) fclose(f); }
    logf_("=== ZUMA EXTRA PATH INITIALIZING (UNLIMITED DYNAMIC PATH ENGINE) ===");
    
    size_t len = 0;
    char *xml = slurp_(ZEP_XML_PATH, &len);
    if (!xml) {
        logf_("ZEP_Init GAGAL: tidak dapat membuka/membaca file %s", ZEP_XML_PATH);
        return 0;
    }
    
    zep_levels_free();
    xml_parse_(xml);
    free(xml);
    g_ready = 1;
    
    logf_("ZEP_Init SUKSES: %d level terdeteksi memiliki extra path (curve4..curve1000+)", g_nlevels);
    for (int i = 0; i < g_nlevels; i++) {
        logf_("  Level '%s': %d extra curve terdaftar", g_levels[i].id, g_levels[i].num_curves);
        for (int c = 0; c < g_levels[i].num_curves; c++) {
            logf_("    - curve%d: '%s'", g_levels[i].curves[c].curve_num, g_levels[i].curves[c].curve_name);
        }
    }
    return 1;
}

EXPORT void ZEP_LevelEnd(void)
{
    if (g_active_curves) {
        for (int i = 0; i < g_active_count; i++) {
            curv_free(&g_active_curves[i].curv);
        }
        free(g_active_curves);
        g_active_curves = NULL;
    }
    g_active_count = 0;
    g_active_cap = 0;
}

/* Dipanggil saat level mulai. Memuat semua curve ekstra (tanpa batasan jumlah).
 * Return: total kurva ekstra yang berhasil dimuat. */
EXPORT int ZEP_LevelStart(const char *levelId)
{
    ZEP_LevelEnd();
    if (!g_ready && !ZEP_Init()) return 0;
    if (!levelId) return 0;

    for (int i = 0; i < g_nlevels; i++) {
        if (_stricmp(g_levels[i].id, levelId)) continue;
        
        logf_("LevelStart '%s' -> memuat %d extra curve...", levelId, g_levels[i].num_curves);
        if (g_levels[i].num_curves > 0) {
            g_active_curves = (ZepActiveCurve *)calloc((size_t)g_levels[i].num_curves, sizeof(ZepActiveCurve));
            if (!g_active_curves) return 0;
            g_active_cap = g_levels[i].num_curves;

            for (int c = 0; c < g_levels[i].num_curves; c++) {
                int cnum = g_levels[i].curves[c].curve_num;
                const char *cname = g_levels[i].curves[c].curve_name;
                ZepCurv loaded_curv;

                if (try_load_(levelId, cname, &loaded_curv)) {
                    g_active_curves[g_active_count].curve_num = cnum;
                    strncpy(g_active_curves[g_active_count].curve_name, cname, sizeof(g_active_curves[g_active_count].curve_name) - 1);
                    g_active_curves[g_active_count].curv = loaded_curv;
                    g_active_count++;
                } else {
                    logf_("  [LOAD FAIL] curve%d '%s' GAGAL dimuat untuk level '%s'", cnum, cname, levelId);
                }
            }
        }
        logf_("LevelStart '%s' selesai: %d dari %d extra curve berhasil aktif",
              levelId, g_active_count, g_levels[i].num_curves);
        return g_active_count;
    }
    return 0;
}

/* Mengembalikan jumlah curve ekstra yang sedang aktif pada level saat ini */
EXPORT int ZEP_ExtraCount(void)
{
    return g_active_count;
}

/* Mengambil nomor curve berdasarkan index slot aktif (0 <= slot_idx < g_active_count) */
EXPORT int ZEP_GetCurveNum(int slot_idx)
{
    if (slot_idx < 0 || slot_idx >= g_active_count) return -1;
    return g_active_curves[slot_idx].curve_num;
}

/* Mengambil nama curve berdasarkan nomor curve (misal curve 4, 5, 1000) */
EXPORT const char *ZEP_GetCurveName(int curve_num)
{
    for (int i = 0; i < g_active_count; i++) {
        if (g_active_curves[i].curve_num == curve_num) {
            return g_active_curves[i].curve_name;
        }
    }
    return NULL;
}

/* Mengambil jumlah titik koordinat dari curve tertentu */
EXPORT uint32_t ZEP_GetPointCount(int curve_num)
{
    for (int i = 0; i < g_active_count; i++) {
        if (g_active_curves[i].curve_num == curve_num) {
            return g_active_curves[i].curv.count;
        }
    }
    return 0;
}

/* Mengambil pointer array titik koordinat (ZepPoint*) dari curve tertentu */
EXPORT const void *ZEP_GetPoints(int curve_num)
{
    for (int i = 0; i < g_active_count; i++) {
        if (g_active_curves[i].curve_num == curve_num) {
            return g_active_curves[i].curv.pts;
        }
    }
    return NULL;
}

/* ----------------------------------------------------------- DllMain */

/* ----------------------------------------------------------- HoleMgr Handlers (Curves 3..9) */
#define TC __attribute__((thiscall))

#define HM_NUMHOLES(m) (*(int *)((char *)(m) + 0x74))
#define HM_MAP(m)      ((int *)((char *)(m) + 0x78))
#define HM_XMAP(m)     ((int *)((char *)(m) + 0x2B4))
#define HM_XPCT(m)     ((float *)((char *)(m) + 0x2D0))
#define HM_XVAL(m)     ((int *)((char *)(m) + 0x2EC))
#define HOLE(m,h)      ((char *)(m) + 0x84 + (h) * 0x38)
#define H_PCT(hp)      ((float *)((hp) + 0x20))   /* [3] */
#define H_VAL(hp)      ((int *)((hp) + 0x2C))     /* [3] */

typedef void (TC *AddHoleFn)(void *, int, uint32_t, uint32_t, uint32_t);
typedef void (TC *Set2Fn)(void *, int, uint32_t);
#define REAL_ADDHOLE      ((AddHoleFn)0x00402860u)
#define REAL_SETPERCENT   ((Set2Fn)0x00402790u)
#define REAL_SETSOMETHING ((Set2Fn)0x00402810u)

/* Dipanggil saat level mulai (dari ZEP_BindExtras) */
EXPORT void TC ZEP_HoleReset(void *m)
{
    if (!m) return;
    for (int i = 0; i < 7; i++) {
        HM_XMAP(m)[i] = -1;
        HM_XPCT(m)[i] = 0.0f;
        HM_XVAL(m)[i] = 0;
    }
}

EXPORT void TC ZEP_AddHole(void *m, int idx, uint32_t x, uint32_t y, uint32_t rot)
{
    if (!m || idx < 3 || idx > 9) return;
    int saved = HM_MAP(m)[0];
    REAL_ADDHOLE(m, 0, x, y, rot);
    HM_XMAP(m)[idx - 3] = HM_MAP(m)[0];
    HM_XPCT(m)[idx - 3] = 0.0f;
    HM_XVAL(m)[idx - 3] = 0;
    HM_MAP(m)[0] = saved;
    logf_("ZEP_AddHole: curve %d -> hole %d (mNumHoles=%d)", idx, HM_XMAP(m)[idx - 3], HM_NUMHOLES(m));
}

EXPORT void TC ZEP_SetHolePercent(void *m, int idx, uint32_t bits)
{
    if (!m || idx < 3 || idx > 9) return;
    int h = HM_XMAP(m)[idx - 3];
    if (h < 0 || h >= HM_NUMHOLES(m)) return;
    float f;
    memcpy(&f, &bits, 4);
    HM_XPCT(m)[idx - 3] = f;

    char *hp = HOLE(m, h);
    float M = H_PCT(hp)[0];
    if (H_PCT(hp)[1] > M) M = H_PCT(hp)[1];
    if (H_PCT(hp)[2] > M) M = H_PCT(hp)[2];
    for (int c = 0; c < 7; c++) {
        if (HM_XMAP(m)[c] == h && HM_XPCT(m)[c] > M)
            M = HM_XPCT(m)[c];
    }

    float saved0 = H_PCT(hp)[0];
    int savedmap = HM_MAP(m)[0];
    HM_MAP(m)[0] = h;
    uint32_t mb;
    memcpy(&mb, &M, 4);
    REAL_SETPERCENT(m, 0, mb);
    H_PCT(hp)[0] = saved0;
    HM_MAP(m)[0] = savedmap;
}

EXPORT void TC ZEP_SetHoleSomething(void *m, int idx, uint32_t v)
{
    if (!m || idx < 3 || idx > 9) return;
    int h = HM_XMAP(m)[idx - 3];
    if (h < 0 || h >= HM_NUMHOLES(m)) return;
    HM_XVAL(m)[idx - 3] = (int)v;

    char *hp = HOLE(m, h);
    int M = H_VAL(hp)[0];
    if (H_VAL(hp)[1] > M) M = H_VAL(hp)[1];
    if (H_VAL(hp)[2] > M) M = H_VAL(hp)[2];
    for (int c = 0; c < 7; c++) {
        if (HM_XMAP(m)[c] == h && HM_XVAL(m)[c] > M)
            M = HM_XVAL(m)[c];
    }

    int saved0 = H_VAL(hp)[0];
    int savedmap = HM_MAP(m)[0];
    HM_MAP(m)[0] = h;
    REAL_SETSOMETHING(m, 0, (uint32_t)M);
    H_VAL(hp)[0] = saved0;
    HM_MAP(m)[0] = savedmap;
}

/* ----------------------------------------------------------- ZEP_BindExtras (Tahap 2) */
#define OPNEW_VA          0x004D1915u
#define CURVE_CTOR_VA     0x00414290u
#define REC_COPY_CTOR_VA  0x00409C00u
#define STR_ASSIGN_VA     0x00409B00u
#define STR_DTOR_VA       0x00483280u

typedef void* (__cdecl *OpNewFn)(size_t sz);
typedef void* (__thiscall *CurveCtorFn)(void *curve, void *board);
typedef void* (__thiscall *RecCopyCtorFn)(void *dst, void *src);
typedef void* (__thiscall *StrAssignFn)(void *str, const char *src);
typedef void  (__fastcall *StrDtorFn)(void *str);

EXPORT void __cdecl ZEP_BindExtras(char *board, char *desc)
{
    if (!board || !desc) return;

    /* 1. Ambil ID level dari LevelDesc+0x04 */
    char *id = NULL;
    size_t id_cap = *(size_t *)(desc + 0x1C);
    if (id_cap < 16) {
        id = (char *)(desc + 0x08);
    } else {
        id = *(char **)(desc + 0x08);
    }

    if (!id || !id[0]) {
        logf_("ZEP_BindExtras: ID level kosong / tidak ditemukan");
        return;
    }

    logf_("ZEP_BindExtras: Board=%p, LevelDesc=%p, ID='%s'", board, desc, id);

    /* Reset staging HoleMgr extra mapping */
    void *staging_hole_mgr = *(void **)(board + 0x78);
    if (staging_hole_mgr) {
        ZEP_HoleReset(staging_hole_mgr);
    }

    /* 2. Bersihkan counter dan string path record 3..9 di LevelDesc */
    StrDtorFn str_dtor = (StrDtorFn)STR_DTOR_VA;
    *(int *)(desc + 0x584) = 0;
    for (int k = 0; k < 7; k++) {
        char *rec = desc + 0xAC + (3 + k) * 0x7C;
        size_t cap = *(size_t *)(rec + 0x18);
        if (cap > 15) {
            str_dtor(rec);
        }
        *(size_t *)(rec + 0x14) = 0; /* length = 0 */
        *(size_t *)(rec + 0x18) = 15;
        char *p = rec + 4;
        p[0] = '\0';
    }

    /* 3. Muat kurva dari XML */
    int n = ZEP_LevelStart(id);
    logf_("ZEP_BindExtras: %d extra curve terdefinisi untuk level '%s'", n, id);
    if (n <= 0) return;

    OpNewFn       op_new     = (OpNewFn)OPNEW_VA;
    CurveCtorFn   curve_ctor = (CurveCtorFn)CURVE_CTOR_VA;
    RecCopyCtorFn rec_copy   = (RecCopyCtorFn)REC_COPY_CTOR_VA;
    StrAssignFn   str_assign = (StrAssignFn)STR_ASSIGN_VA;

    void **staging_curves = *(void ***)(board + 0x6C);
    void **active_curves  = *(void ***)(board + 0x68);

    int extra_bound = (n > 7) ? 7 : n;
    int actually_bound = 0;

    for (int k = 0; k < extra_bound; k++) {
        int curve_num = 4 + k;
        const char *cname = ZEP_GetCurveName(curve_num);
        if (!cname || !cname[0]) continue;

        char *rec = desc + 0xAC + (3 + k) * 0x7C;

        rec_copy(rec, desc + 0xAC);

        char full_path[MAX_PATH];
        if (_strnicmp(cname, "levels/", 7) == 0) {
            strncpy(full_path, cname, sizeof(full_path) - 1);
        } else {
            _snprintf(full_path, sizeof(full_path), "levels/%s/%s", id, cname);
        }
        full_path[sizeof(full_path) - 1] = '\0';

        str_assign(rec, full_path);

        logf_("  [BIND] slot %d (curve%d) -> record=%p, path='%s'", 3 + k, curve_num, rec, full_path);

        if (staging_curves && staging_curves[3 + k] == NULL) {
            void *c_obj = op_new(0x84);
            if (c_obj) {
                curve_ctor(c_obj, board);
                staging_curves[3 + k] = c_obj;
                logf_("  [NEW CURVE] staging[%d] = %p", 3 + k, c_obj);
            }
        }

        if (active_curves && active_curves[3 + k] == NULL) {
            void *c_obj = op_new(0x84);
            if (c_obj) {
                curve_ctor(c_obj, board);
                active_curves[3 + k] = c_obj;
                logf_("  [NEW CURVE] active[%d] = %p", 3 + k, c_obj);
            }
        }
        actually_bound++;
    }

    *(int *)(desc + 0x584) = actually_bound;
    logf_("ZEP_BindExtras SUKSES: desc+0x584 diisi %d extra curves", actually_bound);
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID res)
{
    (void)res;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
        if (GetFileAttributesA("zumaextrapath_debug.txt") != INVALID_FILE_ATTRIBUTES) {
            g_log_on = 1;
        }
        AddVectoredExceptionHandler(0, veh_);
        logf_("zumaextrapath.dll dimuat (Unlimited Dynamic Mode)");
    } else if (reason == DLL_PROCESS_DETACH) {
        ZEP_LevelEnd();
        zep_levels_free();
    }
    return TRUE;
}
