// build: dipanggil build_zuresolver.py (gcc -m32 -O2 -s -shared -DTARGET_W -DTARGET_H)
#include <windows.h>
#include <string.h>
#include <stddef.h>
#include <stdio.h>
#include <stdarg.h>

#ifndef TARGET_W
#define TARGET_W 800
#endif
#ifndef TARGET_H
#define TARGET_H 600
#endif
#ifndef ZRES_UNCLIP
#define ZRES_UNCLIP 1          /* 0 = jangan matikan mClip/transient (peluru terpotong di 640x480) */
#endif
#define LW 640
#define LH 480
#define FC __attribute__((fastcall))

/* Tabel di awal section .zres (ditulis builder; sel di bawah +0x18 dibaca trampolin) */
typedef struct {
    unsigned magic;                      /* 0x00 'ZRES' = 0x53455A52 */
    void *initdx, *ddinit, *gfxctor, *fillrect, *drawscreen;   /* 0x04..0x14 */
    void *volatile slot;                 /* 0x18 -> &ZApi; 0 = DLL belum aktif */
    volatile unsigned tried;             /* 0x1C */
    float negx, negy;                    /* 0x20,0x24  batas kiri/atas peluru (-Xoff,-Yoff) */
    int   rlim, blim;                    /* 0x28,0x2C  batas kanan/bawah peluru (W-Xoff, H-Yoff) */
    int   dminx, dmaxx, dminy, dmaxy;    /* 0x30..0x3C clamp drag dialog */
    int   bw, bh;                        /* 0x40,0x44  ukuran Board saat dibuat (default 640x480) */
} ZTable;
_Static_assert(sizeof(ZTable) == 0x48, "ZTable layout");
_Static_assert(offsetof(ZTable, slot) == 0x18 && offsetof(ZTable, negx) == 0x20 &&
               offsetof(ZTable, dmaxy) == 0x3C && offsetof(ZTable, bw) == 0x40, "ZTable offsets");
static ZTable *P;

typedef struct {
    void *hk_initdx, *hk_ddinit, *hk_rootgfx, *hk_drawscreen;  /* +0x00..0x0C */
    int dim[2];                                                /* +0x10 (H4)  */
    int off[2];                                                /* +0x18 (H6)  */
} ZApi;
static ZApi ZRES_Api;

typedef int   (FC *fInitDX)(void *app, void *edx);
typedef int   (FC *fDDInit)(void *dd, void *edx, HWND h, int win);
typedef void *(FC *fGfxCtor)(void *g, void *edx, void *img);
typedef void  (FC *fFill)(void *g, void *edx, int x, int y, int w, int h);
typedef unsigned char (FC *fDrawScreen)(void *wm, void *edx);

#define APP_W(a)   (*(int *)((char *)(a) + 0x5C))
#define APP_H(a)   (*(int *)((char *)(a) + 0x60))

static int g_W = LW, g_H = LH;

static void LogF(const char *fmt, ...)
{
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    OutputDebugStringA(buf);

    const char *log_name = NULL;
    if (GetFileAttributesA("zumatest.log") != INVALID_FILE_ATTRIBUTES)
        log_name = "zumatest.log";
    else if (GetFileAttributesA("zumalog.test") != INVALID_FILE_ATTRIBUTES)
        log_name = "zumalog.test";

    if (log_name) {
        FILE *f = fopen(log_name, "a");
        if (f) {
            fprintf(f, "[%8lu][CustomRes] %s\n", (unsigned long)GetTickCount(), buf);
            fflush(f);
            fclose(f);
        }
    }
}

static void Offsets(int W, int H, int *xo, int *yo, int *cw, int *ch)
{
    float sw = (float)W / (float)LW;
    float sh = (float)H / (float)LH;
    float s = sw < sh ? sw : sh;
    int c_w = (int)((float)LW * s + 0.5f);
    int c_h = (int)((float)LH * s + 0.5f);
    if (cw) *cw = c_w;
    if (ch) *ch = c_h;
    if (xo) *xo = (W - c_w) / 2;
    if (yo) *yo = (H - c_h) / 2;
}

static void SetCells(int W, int H)
{
    int xo, yo;
    Offsets(W, H, &xo, &yo, NULL, NULL);
    if (!P) return;
    P->negx  = xo ? -(float)xo : 0.0f;  P->negy = yo ? -(float)yo : 0.0f;
    P->rlim  = W - xo;       P->blim  = H - yo;
    P->dminx = -xo - 8;      P->dmaxx = W - xo + 8;
    P->dminy = -yo - 8;      P->dmaxy = H - yo + 8;
    P->bw = W;               P->bh = H;
}

static void ApplyMode(int windowed)
{
    int W = TARGET_W < LW ? LW : TARGET_W;
    int H = TARGET_H < LH ? LH : TARGET_H;
    int xo, yo;
    if (!windowed) { W = LW; H = LH; }          /* fullscreen: pass-through */
    g_W = W; g_H = H;
    Offsets(W, H, &xo, &yo, NULL, NULL);
    ZRES_Api.dim[0] = W;  ZRES_Api.dim[1] = H;
    ZRES_Api.off[0] = xo; ZRES_Api.off[1] = yo;
    SetCells(W, H);
}

/* ========================================================
   File Redirection Hook: images/ -> imagescustomres/
   ======================================================== */
typedef HANDLE (WINAPI *fCreateFileA)(
    LPCSTR lpFileName,
    DWORD dwDesiredAccess,
    DWORD dwShareMode,
    LPSECURITY_ATTRIBUTES lpSecurityAttributes,
    DWORD dwCreationDisposition,
    DWORD dwFlagsAndAttributes,
    HANDLE hTemplateFile
);
static fCreateFileA g_real_CreateFileA = NULL;

static HANDLE WINAPI hk_CreateFileA(
    LPCSTR lpFileName,
    DWORD dwDesiredAccess,
    DWORD dwShareMode,
    LPSECURITY_ATTRIBUTES lpSecurityAttributes,
    DWORD dwCreationDisposition,
    DWORD dwFlagsAndAttributes,
    HANDLE hTemplateFile
) {
    if (lpFileName && g_real_CreateFileA) {
        char redirected[MAX_PATH];
        const char *p = NULL;
        if (strnicmp(lpFileName, "images\\", 7) == 0 || strnicmp(lpFileName, "images/", 7) == 0) {
            snprintf(redirected, sizeof(redirected), "imagescustomres\\%s", lpFileName + 7);
            p = redirected;
        } else if ((p = strstr(lpFileName, "\\images\\")) != NULL) {
            int prefix_len = (int)(p - lpFileName);
            snprintf(redirected, sizeof(redirected), "%.*s\\imagescustomres\\%s", prefix_len, lpFileName, p + 8);
            p = redirected;
        } else if ((p = strstr(lpFileName, "/images/")) != NULL) {
            int prefix_len = (int)(p - lpFileName);
            snprintf(redirected, sizeof(redirected), "%.*s/imagescustomres/%s", prefix_len, lpFileName, p + 8);
            p = redirected;
        }
        if (p) {
            DWORD attr = GetFileAttributesA(p);
            if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
                LogF("[ZRES] Redirected: %s -> %s", lpFileName, p);
                return g_real_CreateFileA(p, dwDesiredAccess, dwShareMode,
                                         lpSecurityAttributes, dwCreationDisposition,
                                         dwFlagsAndAttributes, hTemplateFile);
            }
        }
    }
    return g_real_CreateFileA(lpFileName, dwDesiredAccess, dwShareMode,
                             lpSecurityAttributes, dwCreationDisposition,
                             dwFlagsAndAttributes, hTemplateFile);
}

static void InstallFileHook(void)
{
    char *base = (char *)GetModuleHandleA(NULL);
    IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER *)base;
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + dos->e_lfanew);
    DWORD impRVA = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
    if (!impRVA) return;

    FARPROC pTarget = GetProcAddress(GetModuleHandleA("kernel32.dll"), "CreateFileA");
    if (!pTarget) return;

    IMAGE_IMPORT_DESCRIPTOR *imp = (IMAGE_IMPORT_DESCRIPTOR *)(base + impRVA);
    for (; imp->Name; imp++) {
        if (stricmp(base + imp->Name, "kernel32.dll") == 0) {
            IMAGE_THUNK_DATA *iat = (IMAGE_THUNK_DATA *)(base + imp->FirstThunk);
            IMAGE_THUNK_DATA *oft = imp->OriginalFirstThunk ? (IMAGE_THUNK_DATA *)(base + imp->OriginalFirstThunk) : NULL;

            for (int idx = 0; iat[idx].u1.Function; idx++) {
                int match = 0;
                if ((FARPROC)iat[idx].u1.Function == pTarget) {
                    match = 1;
                } else if (oft && !IMAGE_SNAP_BY_ORDINAL(oft[idx].u1.Ordinal)) {
                    IMAGE_IMPORT_BY_NAME *ibn = (IMAGE_IMPORT_BY_NAME *)(base + oft[idx].u1.AddressOfData);
                    if (strcmp((char *)ibn->Name, "CreateFileA") == 0) {
                        match = 1;
                    }
                }

                if (match) {
                    DWORD old;
                    VirtualProtect(&iat[idx].u1.Function, sizeof(void *), PAGE_EXECUTE_READWRITE, &old);
                    g_real_CreateFileA = (fCreateFileA)iat[idx].u1.Function;
                    iat[idx].u1.Function = (DWORD)hk_CreateFileA;
                    VirtualProtect(&iat[idx].u1.Function, sizeof(void *), old, &old);
                    LogF("[ZRES] Hooked CreateFileA in IAT: %p (orig=%p)", &iat[idx].u1.Function, g_real_CreateFileA);
                    return;
                }
            }
        }
    }
    LogF("[ZRES] Warning: CreateFileA not found in IAT");
}

static int VerifyAndPatchDword(void *addr, DWORD expected_old, DWORD new_val, const char *name) {
    DWORD current = *(DWORD *)addr;
    if (current != expected_old) {
        LogF("[ZRES] VERIFY FAILED @ %p for %s: expected 0x%08X (%u), got 0x%08X (%u)", addr, name, expected_old, expected_old, current, current);
        return 0;
    }
    DWORD old_prot;
    VirtualProtect(addr, 4, PAGE_EXECUTE_READWRITE, &old_prot);
    *(DWORD *)addr = new_val;
    VirtualProtect(addr, 4, old_prot, &old_prot);
    LogF("[ZRES] Patched %s @ %p: %u -> %u", name, addr, expected_old, new_val);
    return 1;
}

static int VerifyAndPatchByte(void *addr, BYTE expected_old, BYTE new_val, const char *name) {
    BYTE current = *(BYTE *)addr;
    if (current != expected_old) {
        LogF("[ZRES] VERIFY FAILED @ %p for %s: expected 0x%02X (%u), got 0x%02X (%u)", addr, name, expected_old, expected_old, current, current);
        return 0;
    }
    DWORD old_prot;
    VirtualProtect(addr, 1, PAGE_EXECUTE_READWRITE, &old_prot);
    *(BYTE *)addr = new_val;
    VirtualProtect(addr, 1, old_prot, &old_prot);
    LogF("[ZRES] Patched %s @ %p: %u -> %u", name, addr, expected_old, new_val);
    return 1;
}

static int VerifyAndPatchBytes(void *addr, const unsigned char *expected, const unsigned char *replacement, size_t len, const char *name) {
    if (!addr) return 0;
    if (expected && memcmp(addr, expected, len) != 0) {
        LogF("[ZRES] VERIFY FAILED @ %p for %s (bytes mismatch)", addr, name);
        return 0;
    }
    DWORD old_prot;
    VirtualProtect(addr, len, PAGE_EXECUTE_READWRITE, &old_prot);
    memcpy(addr, replacement, len);
    VirtualProtect(addr, len, old_prot, &old_prot);
    LogF("[ZRES] Patched bytes for %s @ %p (len=%u)", name, addr, (unsigned)len);
    return 1;
}

static void *VerifyAndPatchCall(void *site, void *expected_target, void *new_target, const char *name) {
    if (!site) return NULL;
    BYTE op = *(BYTE *)site;
    if (op != 0xE8) {
        LogF("[ZRES] VERIFY FAILED @ %p for %s: opcode is 0x%02X (expected 0xE8)", site, name, op);
        return NULL;
    }
    DWORD rel = *(DWORD *)((char *)site + 1);
    void *current_tgt = (char *)site + 5 + (int)rel;
    if (expected_target && current_tgt != expected_target) {
        LogF("[ZRES] VERIFY FAILED @ %p for %s: target is %p (expected %p)", site, name, current_tgt, expected_target);
        return NULL;
    }
    DWORD old_prot;
    VirtualProtect((char *)site + 1, 4, PAGE_EXECUTE_READWRITE, &old_prot);
    *(DWORD *)((char *)site + 1) = (DWORD)((char *)new_target - ((char *)site + 5));
    VirtualProtect((char *)site + 1, 4, old_prot, &old_prot);
    LogF("[ZRES] Patched call %s @ %p -> %p (orig %p)", name, site, new_target, current_tgt);
    return current_tgt;
}

static inline int SX_VAL(int v) {
    float sw = (float)TARGET_W / 640.0f;
    float sh = (float)TARGET_H / 480.0f;
    float scale = sw < sh ? sw : sh;
    int content_w = (int)(640.0f * scale + 0.5f);
    int xo = (TARGET_W - content_w) / 2;
    return (int)((float)v * scale + 0.5f) + xo;
}

static inline int SY_VAL(int v) {
    float sw = (float)TARGET_W / 640.0f;
    float sh = (float)TARGET_H / 480.0f;
    float scale = sw < sh ? sw : sh;
    int content_h = (int)(480.0f * scale + 0.5f);
    int yo = (TARGET_H - content_h) / 2;
    return (int)((float)v * scale + 0.5f) + yo;
}

static inline int SDIM_VAL(int v) {
    float sw = (float)TARGET_W / 640.0f;
    float sh = (float)TARGET_H / 480.0f;
    float scale = sw < sh ? sw : sh;
    return (int)((float)v * scale + 0.5f);
}

#define THISCALL __attribute__((thiscall))
typedef void (THISCALL *fWidgetResize)(void *w, int x, int y, int width, int height);
typedef void (THISCALL *fWMResize)(void *wm, int width, int height);
typedef void (THISCALL *fDrawImage)(void *g, void *img, int x, int y);
typedef void (THISCALL *fDrawImageStretch)(void *g, void *img, const int *destRect, const int *srcRect);
typedef void (THISCALL *fDrawDoors)(void *this, void *g, int start, int end);
typedef void (THISCALL *fSetDrawMode)(void *g, int mode);
typedef void *(THISCALL *fColorCtor)(void *color, int r, int g, int b, int a);
typedef void (THISCALL *fSetColor)(void *g, void *color);
typedef void (THISCALL *fTranslate)(void *g, int dx, int dy);

static fDrawImage        g_pfnDrawImage = NULL;
static fDrawDoors        g_pfnDrawDoors = NULL;
static fSetDrawMode      g_pfnSetDrawMode = NULL;
static fSetColor         g_pfnSetColor = NULL;
static fColorCtor        g_pfnColorCtor = NULL;
static fTranslate        g_pfnTranslate = NULL;
static fWidgetResize     g_pfnWidgetResize = NULL;
static fWMResize         g_pfnWMResize = NULL;
static fDrawImageStretch g_pfnDrawImageStretch = NULL;

static void **g_pImgAdvTemple1  = NULL;
static void **g_pImgAdvTemple2  = NULL;
static void **g_pImgAdvTemple2V = NULL;
static void **g_pImgAdvTemple3  = NULL;
static void **g_pImgAdvTemple3V = NULL;
static void **g_pImgAdvTemple4  = NULL;
static void **g_pImgAdvMiddle   = NULL;

#define DrawImg(g, img, x, y)                do { if (g_pfnDrawImage) g_pfnDrawImage((g), (img), (x), (y)); } while(0)
#define DrawDoors(this, g, s, e)             do { if (g_pfnDrawDoors) g_pfnDrawDoors((this), (g), (s), (e)); } while(0)
#define SetDrawMode(g, m)                    do { if (g_pfnSetDrawMode) g_pfnSetDrawMode((g), (m)); } while(0)
#define SetColor(g, c)                       do { if (g_pfnSetColor) g_pfnSetColor((g), (c)); } while(0)
#define ColorCtor(c, r, g, b, a)             (g_pfnColorCtor ? g_pfnColorCtor((c), (r), (g), (b), (a)) : (c))
#define TranslateG(g, dx, dy)                do { if (g_pfnTranslate) g_pfnTranslate((g), (dx), (dy)); } while(0)
#define WidgetResize(w, x, y, width, height) do { if (g_pfnWidgetResize) g_pfnWidgetResize((w), (x), (y), (width), (height)); } while(0)

#define IMG_ADVTEMPLE1  (g_pImgAdvTemple1  ? *g_pImgAdvTemple1  : NULL)
#define IMG_ADVTEMPLE2  (g_pImgAdvTemple2  ? *g_pImgAdvTemple2  : NULL)
#define IMG_ADVTEMPLE2V (g_pImgAdvTemple2V ? *g_pImgAdvTemple2V : NULL)
#define IMG_ADVTEMPLE3  (g_pImgAdvTemple3  ? *g_pImgAdvTemple3  : NULL)
#define IMG_ADVTEMPLE3V (g_pImgAdvTemple3V ? *g_pImgAdvTemple3V : NULL)
#define IMG_ADVTEMPLE4  (g_pImgAdvTemple4  ? *g_pImgAdvTemple4  : NULL)
#define IMG_ADVMIDDLE   (g_pImgAdvMiddle   ? *g_pImgAdvMiddle   : NULL)

struct AdventureDoor {
    void *mImage;    // +0x00
    int   mX1;       // +0x04
    int   mY1;       // +0x08
    int   mCelW;     // +0x0C
    int   mCelH;     // +0x10
    int   mX2;       // +0x14
    int   mY2;       // +0x18
};

static void PopulateAdventureDoors(void *this) {
    if (!this) return;
    struct AdventureDoor *d = (struct AdventureDoor *)((char *)this + 0x68);

    d[0].mX1  = SX_VAL(226); d[0].mY1  = SY_VAL(300); d[0].mX2  = SX_VAL(256); d[0].mY2  = SY_VAL(361);
    d[1].mX1  = SX_VAL(296); d[1].mY1  = SY_VAL(270); d[1].mX2  = SX_VAL(327); d[1].mY2  = SY_VAL(364);
    d[2].mX1  = SX_VAL(366); d[2].mY1  = SY_VAL(300); d[2].mX2  = SX_VAL(398); d[2].mY2  = SY_VAL(360);
    d[3].mX1  = SX_VAL(0);   d[3].mY1  = SY_VAL(164); d[3].mX2  = SX_VAL(56);  d[3].mY2  = SY_VAL(218);
    d[4].mX1  = SX_VAL(69);  d[4].mY1  = SY_VAL(159); d[4].mX2  = SX_VAL(116); d[4].mY2  = SY_VAL(201);
    d[5].mX1  = SX_VAL(120); d[5].mY1  = SY_VAL(155); d[5].mX2  = SX_VAL(167); d[5].mY2  = SY_VAL(188);
    d[6].mX1  = SX_VAL(452); d[6].mY1  = SY_VAL(154); d[6].mX2  = SX_VAL(462); d[6].mY2  = SY_VAL(188);
    d[7].mX1  = SX_VAL(509); d[7].mY1  = SY_VAL(154); d[7].mX2  = SX_VAL(521); d[7].mY2  = SY_VAL(192);
    d[8].mX1  = SX_VAL(568); d[8].mY1  = SY_VAL(154); d[8].mX2  = SX_VAL(584); d[8].mY2  = SY_VAL(196);
    d[9].mX1  = SX_VAL(220); d[9].mY1  = SY_VAL(35);  d[9].mX2  = SX_VAL(248); d[9].mY2  = SY_VAL(86);
    d[10].mX1 = SX_VAL(291); d[10].mY1 = SY_VAL(35);  d[10].mX2 = SX_VAL(324); d[10].mY2 = SY_VAL(86);
    d[11].mX1 = SX_VAL(369); d[11].mY1 = SY_VAL(35);  d[11].mX2 = SX_VAL(408); d[11].mY2 = SY_VAL(85);
}

struct GauntletDoor {
    void *mImage;    // +0x00
    int   mX;        // +0x04
    int   mY;        // +0x08
    int   mCelW;     // +0x0C
    int   mCelH;     // +0x10
};

static void PopulateGauntletDoors(void *this) {
    if (!this) return;
    struct GauntletDoor *gd = (struct GauntletDoor *)((char *)this + 0x9C);
    gd[0].mX = SX_VAL(209); gd[0].mY = SY_VAL(179);
    gd[1].mX = SX_VAL(232); gd[1].mY = SY_VAL(129);
    gd[2].mX = SX_VAL(249); gd[2].mY = SY_VAL(82);
    gd[3].mX = SX_VAL(265); gd[3].mY = SY_VAL(28);
}

/* Temple Draw Sidecar Hooks */
static void THISCALL hk_adv_draw_temple1(void *this, void *g) {
    PopulateAdventureDoors(this);
    if (IMG_ADVTEMPLE1)
        DrawImg(g, IMG_ADVTEMPLE1, SX_VAL(0), SY_VAL(188));
    DrawDoors(this, g, 0, 3);
}

static void THISCALL hk_adv_draw_temple2(void *this, void *g) {
    PopulateAdventureDoors(this);
    int unlock = *(int *)((char *)this + 0x1D4);
    int stage  = *(int *)((char *)this + 0x64);
    if (unlock != 2) {
        if (stage < 3) {
            if (IMG_ADVTEMPLE2V) DrawImg(g, IMG_ADVTEMPLE2V, SX_VAL(0), SY_VAL(112));
            return;
        }
        if (IMG_ADVTEMPLE2) DrawImg(g, IMG_ADVTEMPLE2, SX_VAL(0), SY_VAL(112));
        DrawDoors(this, g, 3, 6);
        return;
    }
    int trans = *(int *)((char *)this + 0x1DC);
    int alpha = (trans * 255) / 100;
    if (alpha < 0) alpha = 0; if (alpha > 255) alpha = 255;
    SetDrawMode(g, 1);
    int col[4];
    ColorCtor(col, 255, 255, 255, 255 - alpha);
    SetColor(g, col);
    if (IMG_ADVTEMPLE2V) DrawImg(g, IMG_ADVTEMPLE2V, SX_VAL(0), SY_VAL(112));
    ColorCtor(col, 255, 255, 255, alpha);
    SetColor(g, col);
    if (IMG_ADVTEMPLE2) DrawImg(g, IMG_ADVTEMPLE2, SX_VAL(0), SY_VAL(112));
    DrawDoors(this, g, 3, 6);
    SetDrawMode(g, 0);
}

static void THISCALL hk_adv_draw_temple3(void *this, void *g) {
    PopulateAdventureDoors(this);
    int unlock = *(int *)((char *)this + 0x1D4);
    int stage  = *(int *)((char *)this + 0x64);
    if (unlock != 3) {
        if (stage < 6) {
            if (IMG_ADVTEMPLE3V) DrawImg(g, IMG_ADVTEMPLE3V, SX_VAL(395), SY_VAL(125));
            return;
        }
        if (IMG_ADVTEMPLE3) DrawImg(g, IMG_ADVTEMPLE3, SX_VAL(395), SY_VAL(125));
        DrawDoors(this, g, 6, 9);
        return;
    }
    int trans = *(int *)((char *)this + 0x1DC);
    int alpha = (trans * 255) / 100;
    if (alpha < 0) alpha = 0; if (alpha > 255) alpha = 255;
    SetDrawMode(g, 1);
    int col[4];
    ColorCtor(col, 255, 255, 255, 255 - alpha);
    SetColor(g, col);
    if (IMG_ADVTEMPLE3V) DrawImg(g, IMG_ADVTEMPLE3V, SX_VAL(395), SY_VAL(125));
    ColorCtor(col, 255, 255, 255, alpha);
    SetColor(g, col);
    if (IMG_ADVTEMPLE3) DrawImg(g, IMG_ADVTEMPLE3, SX_VAL(395), SY_VAL(125));
    DrawDoors(this, g, 6, 9);
    SetDrawMode(g, 0);
}

static void THISCALL hk_adv_draw_temple4(void *this, void *g) {
    PopulateAdventureDoors(this);
    int unlock = *(int *)((char *)this + 0x1D4);
    int stage  = *(int *)((char *)this + 0x64);
    if (unlock != 4) {
        if (stage < 9) return;
        if (IMG_ADVTEMPLE4) DrawImg(g, IMG_ADVTEMPLE4, SX_VAL(174), SY_VAL(1));
        DrawDoors(this, g, 9, 12);
        if (IMG_ADVMIDDLE) DrawImg(g, IMG_ADVMIDDLE, SX_VAL(0), SY_VAL(72));
        return;
    }
    int trans = *(int *)((char *)this + 0x1DC);
    if (trans < 0) {
        if (IMG_ADVMIDDLE) DrawImg(g, IMG_ADVMIDDLE, SX_VAL(0), SY_VAL(72));
        return;
    }
    int diff = 300 - trans;
    int shift = (int)((((unsigned long long)(diff * diff)) * 0x1B4E81B5ULL) >> 37);
    int transX = *(int *)((char *)this + 0x1D0);
    TranslateG(g, transX, shift);
    if (IMG_ADVTEMPLE4) DrawImg(g, IMG_ADVTEMPLE4, SX_VAL(174), SY_VAL(1));
    DrawDoors(this, g, 9, 12);
    TranslateG(g, -transX, -shift);
    if (IMG_ADVMIDDLE) DrawImg(g, IMG_ADVMIDDLE, SX_VAL(0), SY_VAL(72));
}

static void THISCALL hk_moregames_resize(void *this, int x, int y, int w, int h) {
    WidgetResize(this, x, y, w, h);

    void *t0 = *(void **)((char *)this + 0x5C);
    void *t1 = *(void **)((char *)this + 0x60);
    void *t2 = *(void **)((char *)this + 0x64);
    void *t3 = *(void **)((char *)this + 0x68);
    void *btn = *(void **)((char *)this + 0x6C);

    if (t0) (*(fWidgetResize *)(*(void ***)t0 + 0x34/4))(t0, x + SX_VAL(58), y + SY_VAL(107), SDIM_VAL(250), SDIM_VAL(150));
    if (t1) (*(fWidgetResize *)(*(void ***)t1 + 0x34/4))(t1, x + SX_VAL(330), y + SY_VAL(107), SDIM_VAL(250), SDIM_VAL(150));
    if (t2) (*(fWidgetResize *)(*(void ***)t2 + 0x34/4))(t2, x + SX_VAL(58), y + SY_VAL(277), SDIM_VAL(250), SDIM_VAL(150));
    if (t3) (*(fWidgetResize *)(*(void ***)t3 + 0x34/4))(t3, x + SX_VAL(330), y + SY_VAL(277), SDIM_VAL(250), SDIM_VAL(150));
    if (btn) {
        int bw = *(int *)((char *)btn + 0x10);
        int bh = *(int *)((char *)btn + 0x14);
        (*(fWidgetResize *)(*(void ***)btn + 0x34/4))(btn, x + SX_VAL(164), y + SY_VAL(445), bw, bh);
    }
}

static void THISCALL hk_draw_gauntlet_thumbnail(void *g, void *img, int x, int y) {
    if (!g || !img) return;
    int img_w = *(int *)((char *)img + 4);
    int img_h = *(int *)((char *)img + 8);
    if (img_w <= 0 || img_h <= 0) return;

    if (g_pfnDrawImageStretch) {
        int dest[4] = { x, y, SDIM_VAL(320), SDIM_VAL(240) };
        int src[4]  = { 0, 0, img_w, img_h };
        g_pfnDrawImageStretch(g, img, dest, src);
    } else {
        DrawImg(g, img, x, y);
    }
}

static void THISCALL hk_gauntlet_resize(void *this, int x, int y, int w, int h) {
    WidgetResize(this, x, y, w, h);

    PopulateGauntletDoors(this);

    void *btn_practice = *(void **)((char *)this + 0x60);
    void *btn_survival = *(void **)((char *)this + 0x64);
    void *btn_back     = *(void **)((char *)this + 0x5C);
    void *btn_mainmenu = *(void **)((char *)this + 0x68);
    void *btn_next     = *(void **)((char *)this + 0x70);
    void *btn_play     = *(void **)((char *)this + 0x6C);

    if (btn_practice) (*(fWidgetResize *)(*(void ***)btn_practice + 0x34/4))(btn_practice, x + SX_VAL(177), y + SY_VAL(444), *(int*)((char*)btn_practice+16), *(int*)((char*)btn_practice+20));
    if (btn_survival) (*(fWidgetResize *)(*(void ***)btn_survival + 0x34/4))(btn_survival, x + SX_VAL(277), y + SY_VAL(444), *(int*)((char*)btn_survival+16), *(int*)((char*)btn_survival+20));
    if (btn_back)     (*(fWidgetResize *)(*(void ***)btn_back + 0x34/4))(btn_back, x + SX_VAL(390), y + SY_VAL(444), *(int*)((char*)btn_back+16), *(int*)((char*)btn_back+20));
    if (btn_mainmenu) (*(fWidgetResize *)(*(void ***)btn_mainmenu + 0x34/4))(btn_mainmenu, x + SX_VAL(10), y + SY_VAL(422), *(int*)((char*)btn_mainmenu+16), *(int*)((char*)btn_mainmenu+20));
    if (btn_next)     (*(fWidgetResize *)(*(void ***)btn_next + 0x34/4))(btn_next, x + SX_VAL(506), y + SY_VAL(413), *(int*)((char*)btn_next+16), *(int*)((char*)btn_next+20));
    if (btn_play)     (*(fWidgetResize *)(*(void ***)btn_play + 0x34/4))(btn_play, x + SX_VAL(505), y + SY_VAL(446), *(int*)((char*)btn_play+16), *(int*)((char*)btn_play+20));
}

static void THISCALL hk_adventure_resize(void *this, int x, int y, int w, int h) {
    WidgetResize(this, x, y, w, h);

    PopulateAdventureDoors(this);

    void *btn_mainmenu = *(void **)((char *)this + 0x5C);
    void *btn_play     = *(void **)((char *)this + 0x60);

    if (btn_mainmenu) (*(fWidgetResize *)(*(void ***)btn_mainmenu + 0x34/4))(btn_mainmenu, x + SX_VAL(0), y + SY_VAL(438), *(int*)((char*)btn_mainmenu+16), *(int*)((char*)btn_mainmenu+20));
    if (btn_play)     (*(fWidgetResize *)(*(void ***)btn_play + 0x34/4))(btn_play, x + SX_VAL(542), y + SY_VAL(441), *(int*)((char*)btn_play+16), *(int*)((char*)btn_play+20));
}

static void THISCALL hk_setup_dialog_resize(void *this, int x, int y, int w, int h) {
    (void)x; (void)y;
    if (w > 0 && h > 0) {
        x = (TARGET_W - w) / 2;
        y = (TARGET_H - h) / 2;
        if (y < 10) y = 10;
    }
    void **vt = *(void ***)this;
    fWidgetResize resize = (fWidgetResize)vt[0x34 / 4];
    resize(this, x, y, w, h);
}

static fWidgetResize g_orig_HelpResize = NULL;

static void THISCALL hk_help_resize(void *this, int x, int y, int w, int h) {
    (void)x; (void)y; (void)w; (void)h;
    int W = TARGET_W;
    int H = TARGET_H;

    int xo = 0, yo = 0;
    Offsets(W, H, &xo, &yo, NULL, NULL);

    if (g_orig_HelpResize) {
        g_orig_HelpResize(this, xo, yo, W - 2 * xo, H - 2 * yo);
    }
    if (W == 640 && H == 480) return;

    void *w1 = *(void **)((char *)this + 0x60);
    void *w2 = *(void **)((char *)this + 0x64);
    void *w3 = *(void **)((char *)this + 0x68);
    void *w4 = *(void **)((char *)this + 0x6C);
    void *mCheckbox = *(void **)((char *)this + 0x70);
    void *mDoneBtn = *(void **)((char *)this + 0x74);

    /* w4 is the background stone backing widget (0x4343e0).
       Its constructor hardcoded (0, 0, 640, 480) and g_orig_HelpResize never resizes it.
       We must resize it to (xo, yo, content_w, content_h) so it does not clip helpback.jpg. */
    if (w4) {
        void **vt = *(void ***)w4;
        ((fWidgetResize)vt[0x34 / 4])(w4, xo, yo, W - 2 * xo, H - 2 * yo);
    }

    /* Proportional Quadrant Resizing */
    int q_x1 = SX_VAL(11);
    int q_y1 = SY_VAL(25);
    int q_gap = SDIM_VAL(10);
    int content_w = W - 2 * xo;
    int q_w = (content_w - 2 * (q_x1 - xo) - q_gap) / 2;
    int q_h1 = SDIM_VAL(220);

    int q_x2 = q_x1 + q_w + q_gap;
    int q_y2 = q_y1;

    int q_x3 = q_x1;
    int q_y3 = q_y1 + q_h1 + SDIM_VAL(10);
    int q_w3 = (q_x2 + q_w) - q_x3;
    int q_h3 = SDIM_VAL(160);

    if (w1) { void **vt = *(void ***)w1; ((fWidgetResize)vt[0x34 / 4])(w1, q_x1, q_y1, q_w, q_h1); }
    if (w2) { void **vt = *(void ***)w2; ((fWidgetResize)vt[0x34 / 4])(w2, q_x2, q_y2, q_w, q_h1); }
    if (w3) { void **vt = *(void ***)w3; ((fWidgetResize)vt[0x34 / 4])(w3, q_x3, q_y3, q_w3, q_h3); }

    /* Resize OK Button and Checkbox */
    int btn_w = SDIM_VAL(150);
    int btn_h = *(int *)((char *)mDoneBtn + 0x14); /* Keep native 48px height to prevent vertical texture distortion */
    int btn_x = SX_VAL(480);
    int btn_y = SY_VAL(437) + (SDIM_VAL(48) - btn_h) / 2;
    if (mDoneBtn) {
        void **vt = *(void ***)mDoneBtn;
        ((fWidgetResize)vt[0x34 / 4])(mDoneBtn, btn_x, btn_y, btn_w, btn_h);
    }

    int cb_x = SX_VAL(10);
    int cb_y = SY_VAL(437);
    int cb_w = 50; /* Native unscaled frame width of checkbutton.gif */
    int cb_h = 46; /* Native unscaled frame height of checkbutton.gif */
    if (mCheckbox) {
        void **vt = *(void ***)mCheckbox;
        ((fWidgetResize)vt[0x34 / 4])(mCheckbox, cb_x, cb_y, cb_w, cb_h);
    }
}

static void *FindPattern(const char *pattern) {
    char *base = (char *)GetModuleHandleA(NULL);
    IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER *)base;
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + dos->e_lfanew);
    IMAGE_SECTION_HEADER *sec = IMAGE_FIRST_SECTION(nt);
    unsigned char *text_data = NULL;
    DWORD text_size = 0;
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; i++) {
        if (memcmp(sec[i].Name, ".text", 5) == 0) {
            text_data = (unsigned char *)(base + sec[i].VirtualAddress);
            text_size = sec[i].Misc.VirtualSize;
            break;
        }
    }
    if (!text_data || text_size == 0) return NULL;

    unsigned char pat_bytes[128];
    char pat_mask[128];
    size_t pat_len = 0;
    const char *p = pattern;
    while (*p && pat_len < 128) {
        while (*p == ' ') p++;
        if (!*p) break;
        if (*p == '?') {
            pat_bytes[pat_len] = 0;
            pat_mask[pat_len] = '?';
            pat_len++;
            if (*(p + 1) == '?') p += 2;
            else p++;
        } else {
            char hex[3] = { p[0], p[1], 0 };
            pat_bytes[pat_len] = (unsigned char)strtoul(hex, NULL, 16);
            pat_mask[pat_len] = 'x';
            pat_len++;
            p += 2;
        }
    }

    for (DWORD i = 0; i <= text_size - pat_len; i++) {
        int found = 1;
        for (size_t j = 0; j < pat_len; j++) {
            if (pat_mask[j] == 'x' && text_data[i + j] != pat_bytes[j]) {
                found = 0;
                break;
            }
        }
        if (found) return (void *)(text_data + i);
    }
    return NULL;
}

static void *FindVTableSlot(void *func_ptr) {
    char *base = (char *)GetModuleHandleA(NULL);
    IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER *)base;
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + dos->e_lfanew);
    IMAGE_SECTION_HEADER *sec = IMAGE_FIRST_SECTION(nt);
    unsigned char *rdata_data = NULL;
    DWORD rdata_size = 0;
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; i++) {
        if (memcmp(sec[i].Name, ".rdata", 6) == 0) {
            rdata_data = (unsigned char *)(base + sec[i].VirtualAddress);
            rdata_size = sec[i].Misc.VirtualSize;
            break;
        }
    }
    if (!rdata_data || rdata_size < 4) return NULL;

    DWORD target = (DWORD)func_ptr;
    for (DWORD i = 0; i <= rdata_size - 4; i += 4) {
        if (*(DWORD *)(rdata_data + i) == target) {
            return (void *)(rdata_data + i);
        }
    }
    return NULL;
}

static float s_godhead_base_x = 130.0f;
static float s_frog_temple_x  = 200.0f;
static float s_star_max_y     = 600.0f;

static void ApplyUIPatches(void) {
    static int s_ui_patched = 0;
    if (s_ui_patched) return;
    s_ui_patched = 1;

    float sw = (float)TARGET_W / 640.0f;
    float sh = (float)TARGET_H / 480.0f;
    float scale = sw < sh ? sw : sh;
    int content_w = (int)(640.0f * scale + 0.5f);

    /* Dynamic engine function resolution (Zero hardcoded addresses) */
    g_pfnDrawImage        = (fDrawImage)FindPattern("55 8B EC 83 EC 20 53 56 8B F1 8B 5E 08 8B 56 0C");
    g_pfnDrawDoors        = (fDrawDoors)FindPattern("55 8B EC 8B 45 0C 53 8B D9 3B 45 10 57 8B F8 7D");
    g_pfnSetDrawMode      = (fSetDrawMode)FindPattern("55 8B EC 8A 45 08 88 41 48 5D C2 04 00");
    g_pfnSetColor         = (fSetColor)FindPattern("55 8B EC 8B 45 08 8B 10 83 C1 20 89 11 8B 50 04");
    g_pfnColorCtor        = (fColorCtor)FindPattern("55 8B EC 8B 55 0C 8B C1 8B 4D 08 89 08 8B 4D 10 89 50 04 8B");
    g_pfnTranslate        = (fTranslate)FindPattern("55 8B EC 8B 45 08 8B 51 08 03 D0 8B 41 0C 89 51");
    g_pfnWidgetResize     = (fWidgetResize)FindPattern("55 8B EC 53 8B 5D 14 56 8B F1 8B 46 08 57 8B 7D");
    g_pfnWMResize         = (fWMResize)FindPattern("55 8B EC 8B 45 08 56 8B F1 39 46 1C 8B 4D 0C");
    g_pfnDrawImageStretch = (fDrawImageStretch)FindPattern("55 8B EC 83 EC 50 8B 45 0C 53 8B 18 56 8B F1 8B 56 0C");

    LogF("[ZRES] Engine funcs: DrawImg=%p DrawDoors=%p SetDrawMode=%p SetColor=%p ColorCtor=%p Translate=%p WidgetResize=%p WMResize=%p DrawImgStretch=%p",
         g_pfnDrawImage, g_pfnDrawDoors, g_pfnSetDrawMode, g_pfnSetColor, g_pfnColorCtor, g_pfnTranslate, g_pfnWidgetResize, g_pfnWMResize, g_pfnDrawImageStretch);

    /* 1. LoadingScreen (loaderbar & "Click Here To Play!" button) */
    void *pLoadBarY = FindPattern("5D 01 00 00 68 80");
    if (pLoadBarY) VerifyAndPatchDword(pLoadBarY, 349, SY_VAL(349), "LoadingBarY");

    void *pLoadBarX = FindPattern("80 00 00 00 89 4D E0 89 4D");
    if (pLoadBarX) VerifyAndPatchDword(pLoadBarX, 128, SX_VAL(128), "LoadingBarX");

    void *pClickPlay = FindPattern("AE 01 00 00 03");
    if (pClickPlay) VerifyAndPatchDword(pClickPlay, 430, SY_VAL(430), "ClickToPlayY");

    /* 2. MainMenu (5 buttons) */
    void *pBtn1Y = FindPattern("40 68 C4 01 00 00");
    if (pBtn1Y) VerifyAndPatchByte(pBtn1Y, 64, (BYTE)SY_VAL(64), "MainMenuBtn1Y");

    void *pBtn1X = FindPattern("C4 01 00 00 56");
    if (pBtn1X) VerifyAndPatchDword(pBtn1X, 452, SX_VAL(452), "MainMenuBtn1X");

    void *pBtn2Y = FindPattern("99 00 00 00 68 B4");
    if (pBtn2Y) VerifyAndPatchDword(pBtn2Y, 153, SY_VAL(153), "MainMenuBtn2Y");

    void *pBtn2X = FindPattern("B4 01 00 00 56");
    if (pBtn2X) VerifyAndPatchDword(pBtn2X, 436, SX_VAL(436), "MainMenuBtn2X");

    void *pBtn3Y = FindPattern("EC 00 00 00 68 A2");
    if (pBtn3Y) VerifyAndPatchDword(pBtn3Y, 236, SY_VAL(236), "MainMenuBtn3Y");

    void *pBtn3X = FindPattern("A2 01 00 00 56");
    if (pBtn3X) VerifyAndPatchDword(pBtn3X, 418, SX_VAL(418), "MainMenuBtn3X");

    void *pBtn4Y = FindPattern("31 01 00 00 68 8A 01 00 00");
    if (pBtn4Y) VerifyAndPatchDword(pBtn4Y, 305, SY_VAL(305), "MainMenuBtn4Y");

    void *pBtn4X = FindPattern("8A 01 00 00 56");
    if (pBtn4X) VerifyAndPatchDword(pBtn4X, 394, SX_VAL(394), "MainMenuBtn4X");

    void *pBtn5Y = FindPattern("3B 01 00 00 68 F0 01 00 00");
    if (pBtn5Y) VerifyAndPatchDword(pBtn5Y, 315, SY_VAL(315), "MainMenuBtn5Y");

    void *pBtn5X = FindPattern("F0 01 00 00 56 6A");
    if (pBtn5X) VerifyAndPatchDword(pBtn5X, 496, SX_VAL(496), "MainMenuBtn5X");

    /* 3. MainMenu Frog Head & Sun Offsets */
    void *pEyesInit = FindPattern("BF 00 00 00 B9 4B");
    if (pEyesInit) {
        VerifyAndPatchDword(pEyesInit, 191, SX_VAL(191), "MainMenuEyesX");
        VerifyAndPatchDword((char *)pEyesInit + 5, 331, SY_VAL(331), "MainMenuEyesY");
    }

    void *pSun1X = FindPattern("C1 6A BB 50");
    if (pSun1X) {
        VerifyAndPatchByte(pSun1X, 0xC1, (BYTE)(int)(-63.0f * scale + 0.5f), "MainMenuSun1X");
        VerifyAndPatchByte((char *)pSun1X + 2, 0xBB, (BYTE)(int)(-69.0f * scale + 0.5f), "MainMenuSun1Y");
    }

    void *pSun2X = FindPattern("C1 6A BB 51");
    if (pSun2X) {
        VerifyAndPatchByte(pSun2X, 0xC1, (BYTE)(int)(-63.0f * scale + 0.5f), "MainMenuSun2X");
        VerifyAndPatchByte((char *)pSun2X + 2, 0xBB, (BYTE)(int)(-69.0f * scale + 0.5f), "MainMenuSun2Y");
    }

    /* 4. MainMenu Frog Eyes: Idle coordinates, Raycast starts, Eyelid Blink */
    void *pEyeIdle = FindPattern("C7 45 DC 00 60 6B 40 8B 55 DC 89 50 04");
    if (pEyeIdle) {
        double sc_eye1_x = 219.0 * scale;
        double sc_eye1_y = 368.0 * scale;
        double sc_eye2_x = 276.0 * scale;
        double sc_eye2_y = 355.0 * scale;
        DWORD hi_eye1_x = *(DWORD*)((char*)&sc_eye1_x + 4);
        DWORD hi_eye1_y = *(DWORD*)((char*)&sc_eye1_y + 4);
        DWORD hi_eye2_x = *(DWORD*)((char*)&sc_eye2_x + 4);
        DWORD hi_eye2_y = *(DWORD*)((char*)&sc_eye2_y + 4);
        VerifyAndPatchDword((char*)pEyeIdle + 3,    0x406B6000, hi_eye1_x, "EyeIdle1X");
        VerifyAndPatchDword((char*)pEyeIdle + 0x1D, 0x40770000, hi_eye1_y, "EyeIdle1Y");
        VerifyAndPatchDword((char*)pEyeIdle + 0x3C, 0x40714000, hi_eye2_x, "EyeIdle2X");
        VerifyAndPatchDword((char*)pEyeIdle + 0x53, 0x40763000, hi_eye2_y, "EyeIdle2Y");
    }

    void *pEyeRay = FindPattern("C7 45 F0 1D 00 00 00 C7 45 F4 19 00 00 00 C7 45 E0 57 00 00 00 C7 45 E4 10 00 00 00");
    if (pEyeRay) {
        VerifyAndPatchDword((char*)pEyeRay + 3,  29, (DWORD)(int)(29.0f * scale + 0.5f), "EyeRay1X");
        VerifyAndPatchDword((char*)pEyeRay + 10, 25, (DWORD)(int)(25.0f * scale + 0.5f), "EyeRay1Y");
        VerifyAndPatchDword((char*)pEyeRay + 17, 87, (DWORD)(int)(87.0f * scale + 0.5f), "EyeRay2X");
        VerifyAndPatchDword((char*)pEyeRay + 24, 16, (DWORD)(int)(16.0f * scale + 0.5f), "EyeRay2Y");
    }

    void *pBlink = FindPattern("F7 00 00 00 68 BC 00 00 00 51 8B CE");
    if (pBlink) {
        VerifyAndPatchDword(pBlink, 247, SY_VAL(247), "EyeBlinkY");
        VerifyAndPatchDword((char*)pBlink + 5, 188, SX_VAL(188), "EyeBlinkX");
    }

    /* 5. MainMenu User and Welcome Centering */
    void *pUserCenter = FindPattern("80 02 00 00 2B C1 99 51 8B 4E 70 2B");
    if (pUserCenter) VerifyAndPatchDword(pUserCenter, 640, content_w, "MainMenuUserCenter");

    void *pWelcomeCenter = FindPattern("80 02 00 00 2B C8 8B C1 99");
    if (pWelcomeCenter) VerifyAndPatchDword(pWelcomeCenter, 640, content_w, "MainMenuWelcomeCenter");

    /* 6. AdventureScreen: VTable Resize hook + 4 Temple Call hooks + Draw Text & Plate */
    void *fnAdvResize = FindPattern("55 8B EC 8B 45 14 53 8B 5D 08 56 57 8B 7D 0C 8B F1 8B 4D 10 50 51 57 53 8B CE E8 ?? ?? ?? ?? 8B 46 24");
    if (fnAdvResize) {
        void *slot = FindVTableSlot(fnAdvResize);
        if (slot) {
            DWORD old_prot;
            VirtualProtect(slot, 4, PAGE_EXECUTE_READWRITE, &old_prot);
            *(DWORD *)slot = (DWORD)hk_adventure_resize;
            VirtualProtect(slot, 4, old_prot, &old_prot);
            LogF("[ZRES] Hooked AdventureScreen VTable Resize @ %p -> %p", slot, hk_adventure_resize);
        }
    }

    void *pCallT1 = FindPattern("E8 ?? ?? ?? ?? 8B 87 B8 01 00 00");
    if (pCallT1) {
        void *orig = VerifyAndPatchCall(pCallT1, NULL, (void *)hk_adv_draw_temple1, "AdvTemple1");
        if (orig && *(unsigned char *)orig == 0x55) {
            g_pImgAdvTemple1 = *(void ***)((char *)orig + 4);
        }
    }

    void *pCallT2 = FindPattern("E8 ?? ?? ?? ?? 8B 87 C8 01 00 00");
    if (pCallT2) {
        void *orig = VerifyAndPatchCall(pCallT2, NULL, (void *)hk_adv_draw_temple2, "AdvTemple2");
        if (orig && *(unsigned char *)orig == 0x55) {
            g_pImgAdvTemple2V = *(void ***)((char *)orig + 0x1E);
            g_pImgAdvTemple2  = *(void ***)((char *)orig + 0x35);
        }
    }

    void *pCallT3 = FindPattern("E8 ?? ?? ?? ?? 8B 8F CC 01 00 00");
    if (pCallT3) {
        void *orig = VerifyAndPatchCall(pCallT3, NULL, (void *)hk_adv_draw_temple3, "AdvTemple3");
        if (orig && *(unsigned char *)orig == 0x55) {
            g_pImgAdvTemple3V = *(void ***)((char *)orig + 0x21);
            g_pImgAdvTemple3  = *(void ***)((char *)orig + 0x38);
        }
    }

    void *pCallT4 = FindPattern("E8 ?? ?? ?? ?? E9 ?? ?? ?? ?? 90 6A 00");
    if (pCallT4) {
        void *orig = VerifyAndPatchCall(pCallT4, NULL, (void *)hk_adv_draw_temple4, "AdvTemple4");
        if (orig && *(unsigned char *)orig == 0x55) {
            g_pImgAdvTemple4  = *(void ***)((char *)orig + 0x1F);
            g_pImgAdvMiddle   = *(void ***)((char *)orig + 0x43);
        }
    }

    void *pAdvHsTitle = FindPattern("C8 01 00 00 52");
    if (pAdvHsTitle) VerifyAndPatchDword(pAdvHsTitle, 456, SX_VAL(456), "AdvHighscoreTitleX");

    void *pAdvBottomBoxY = FindPattern("7E 01 00 00 68 21 01 00 00");
    if (pAdvBottomBoxY) {
        VerifyAndPatchDword(pAdvBottomBoxY, 382, SY_VAL(382), "AdvBottomBoxY");
        VerifyAndPatchDword((char*)pAdvBottomBoxY + 5, 289, SX_VAL(289), "AdvBottomBoxX");
    }

    void *pAdvStageNum = FindPattern("68 8C 01 00 00 68 58 01 00 00 8D 45");
    if (pAdvStageNum) {
        VerifyAndPatchDword((char*)pAdvStageNum + 1, 396, SY_VAL(396), "AdvStageNumY");
        VerifyAndPatchDword((char*)pAdvStageNum + 6, 344, SX_VAL(344), "AdvStageNumX");
    }

    void *pAdvStageTextY = FindPattern("A6 01 00 00 8D 85 58 FF FF");
    if (pAdvStageTextY) VerifyAndPatchDword(pAdvStageTextY, 422, SY_VAL(422), "AdvStageTextY");

    void *pAdvStageCenterX = FindPattern("46 01 00 00 2B C8 51 8D 55 CC");
    if (pAdvStageCenterX) VerifyAndPatchDword(pAdvStageCenterX, 326, SX_VAL(326), "AdvStageCenterX");

    void *pAdvSubtitleY = FindPattern("C8 01 00 00 B9 46 01 00 00");
    if (pAdvSubtitleY) VerifyAndPatchDword(pAdvSubtitleY, 456, SY_VAL(456), "AdvSubtitleY");

    void *pAdvSubtitleCenterX = FindPattern("46 01 00 00 2B C8 51 8D 55 A0 52 8B CE E8");
    if (pAdvSubtitleCenterX) VerifyAndPatchDword(pAdvSubtitleCenterX, 326, SX_VAL(326), "AdvSubtitleCenterX");

    void *pAdvHsScoresX = FindPattern("3F 02 00 00 53 8D 8D 00");
    if (pAdvHsScoresX) VerifyAndPatchDword(pAdvHsScoresX, 575, SX_VAL(575), "AdvHighscoreScoresX");

    void *pAdvHsDateX = FindPattern("37 02 00 00 6A 00 6A 00 8D 8D 00 FF FF FF");
    if (pAdvHsDateX) VerifyAndPatchDword(pAdvHsDateX, 567, SX_VAL(567), "AdvHighscoreDateX");

    void *pAdvHsNamesX = FindPattern("D6 01 00 00 8D 43 0C 50 8D");
    if (pAdvHsNamesX) VerifyAndPatchDword(pAdvHsNamesX, 470, SX_VAL(470), "AdvHighscoreNamesX");

    void *pAdvInfoBox = FindPattern("C7 45 90 14 00 00 00 C7 45 94 3C 00 00 00 C7 45 98 96 00 00 00 C7 45 9C 64 00 00 00 E8 ?? ?? ?? ?? 68 4C 53 28 00");
    if (pAdvInfoBox) {
        VerifyAndPatchDword((char*)pAdvInfoBox + 3,  20,  SX_VAL(20),   "AdvInfoBoxX");
        VerifyAndPatchDword((char*)pAdvInfoBox + 10, 60,  SY_VAL(60),   "AdvInfoBoxY");
        VerifyAndPatchDword((char*)pAdvInfoBox + 17, 150, SDIM_VAL(150), "AdvInfoBoxW");
        VerifyAndPatchDword((char*)pAdvInfoBox + 24, 100, SDIM_VAL(100), "AdvInfoBoxH");
    }

    /* 7. GauntletScreen: VTable Resize hook + Draw coords + preview box */
    void *fnGauntResize = FindPattern("55 8B EC 8B 45 14 53 8B 5D 0C 56 57 8B 7D 08 8B F1 8B 4D 10 50 51 53 57 8B CE E8 ?? ?? ?? ?? 8B 4E 60");
    if (fnGauntResize) {
        void *slot = FindVTableSlot(fnGauntResize);
        if (slot) {
            DWORD old_prot;
            VirtualProtect(slot, 4, PAGE_EXECUTE_READWRITE, &old_prot);
            *(DWORD *)slot = (DWORD)hk_gauntlet_resize;
            VirtualProtect(slot, 4, old_prot, &old_prot);
            LogF("[ZRES] Hooked GauntletScreen VTable Resize @ %p -> %p", slot, hk_gauntlet_resize);
        }
    }

    void *pGauntDoorFrameY = FindPattern("DC 00 00 00 68 AA 00 00 00");
    if (pGauntDoorFrameY) {
        VerifyAndPatchDword(pGauntDoorFrameY, 220, SY_VAL(220), "GauntDoorFrameY");
        VerifyAndPatchDword((char*)pGauntDoorFrameY + 5, 170, SX_VAL(170), "GauntDoorFrameX");

        unsigned char *call_site = (unsigned char *)pGauntDoorFrameY + 12;
        if (*call_site == 0xE8) {
            DWORD old_prot;
            VirtualProtect(call_site, 5, PAGE_EXECUTE_READWRITE, &old_prot);
            *(int *)(call_site + 1) = (int)((uintptr_t)hk_draw_gauntlet_thumbnail - ((uintptr_t)call_site + 5));
            VirtualProtect(call_site, 5, old_prot, &old_prot);
            LogF("[ZRES] Hooked GauntletScreen preview DrawImage @ %p -> %p", call_site, hk_draw_gauntlet_thumbnail);
        }
    }

    void *pGauntHsTitleX = FindPattern("B2 01 00 00 50");
    if (pGauntHsTitleX) VerifyAndPatchDword(pGauntHsTitleX, 434, SX_VAL(434), "GauntHighscoreTitleX");

    void *pGauntDoorNameY = FindPattern("AB 01 00 00 8D 45 BC 50 8B");
    if (pGauntDoorNameY) VerifyAndPatchDword(pGauntDoorNameY, 427, SY_VAL(427), "GauntDoorNameY");

    void *pGauntDoorNameX = FindPattern("AA 00 00 00 50 8D");
    if (pGauntDoorNameX) VerifyAndPatchDword(pGauntDoorNameX, 170, SX_VAL(170), "GauntDoorNameX");

    void *pGauntDoorNameW = FindPattern("8B 4F 74 8B 51 04 2B D0 8B C2 99");
    if (pGauntDoorNameW) {
        unsigned char expected[6] = { 0x8B, 0x4F, 0x74, 0x8B, 0x51, 0x04 };
        unsigned char repl[6]     = { 0xBA, 0, 0, 0, 0, 0x90 };
        *(DWORD *)(repl + 1) = SDIM_VAL(320);
        VerifyAndPatchBytes(pGauntDoorNameW, expected, repl, 6, "GauntDoorNameW");
    }

    void *pGauntPracticeY = FindPattern("04 01 00 00 8D 45 BC");
    if (pGauntPracticeY) VerifyAndPatchDword(pGauntPracticeY, 260, SY_VAL(260), "GauntPracticeTextY");

    void *pGauntPracticeX = FindPattern("96 00 00 00 52 8D");
    if (pGauntPracticeX) VerifyAndPatchDword(pGauntPracticeX, 150, SX_VAL(150), "GauntPracticeTextX");

    void *pGauntPracticeW = FindPattern("8B 4F 74 8B 51 04 2B D0 81 C2");
    if (pGauntPracticeW) {
        unsigned char expected[6] = { 0x8B, 0x4F, 0x74, 0x8B, 0x51, 0x04 };
        unsigned char repl[6]     = { 0xBA, 0, 0, 0, 0, 0x90 };
        *(DWORD *)(repl + 1) = SDIM_VAL(320);
        VerifyAndPatchBytes(pGauntPracticeW, expected, repl, 6, "GauntPracticeTextW");
    }

    void *pGauntGemY = FindPattern("DC 00 00 00 2B C3");
    if (pGauntGemY) VerifyAndPatchDword(pGauntGemY, 220, SY_VAL(220), "GauntGemY");

    void *pGauntGemX = FindPattern("30 02 00 00 2B D0");
    if (pGauntGemX) VerifyAndPatchDword(pGauntGemX, 560, SX_VAL(560), "GauntGemX");

    void *pGauntGem3X = FindPattern("BB 30 02 00 00 2B D8");
    if (pGauntGem3X) VerifyAndPatchDword((char*)pGauntGem3X + 1, 560, SX_VAL(560), "GauntGem3X");

    void *pGauntGem3Y = FindPattern("B8 DC 00 00 00 2B C1");
    if (pGauntGem3Y) VerifyAndPatchDword((char*)pGauntGem3Y + 1, 220, SY_VAL(220), "GauntGem3Y");

    void *pGauntGem2Y = FindPattern("BA DC 00 00 00 2B D3");
    if (pGauntGem2Y) VerifyAndPatchDword((char*)pGauntGem2Y + 1, 220, SY_VAL(220), "GauntGem2Y");

    void *pGauntHsScoresX = FindPattern("3F 02 00 00 53 8D 8D 38");
    if (pGauntHsScoresX) VerifyAndPatchDword(pGauntHsScoresX, 575, SX_VAL(575), "GauntHighscoreScoresX");

    void *pGauntHsNamesX = FindPattern("BD 01 00 00 8D");
    if (pGauntHsNamesX) VerifyAndPatchDword(pGauntHsNamesX, 445, SX_VAL(445), "GauntHighscoreNamesX");

    void *pGauntHsClipX = FindPattern("37 02 00 00 6A 00 6A 00 8D 8D 38 FF FF FF");
    if (pGauntHsClipX) {
        VerifyAndPatchDword((char*)pGauntHsClipX - 5, 480, TARGET_H, "GauntHighscoreClipH");
        VerifyAndPatchDword(pGauntHsClipX, 567, SX_VAL(567), "GauntHighscoreClipW");
    }


    void *pGauntInfoBox = FindPattern("C7 45 90 14 00 00 00 C7 45 94 3C 00 00 00 C7 45 98 96 00 00 00 C7 45 9C 64 00 00 00 E8 ?? ?? ?? ?? 68 0A 01 5B 00");
    if (pGauntInfoBox) {
        VerifyAndPatchDword((char*)pGauntInfoBox + 3,  20,  SX_VAL(20),   "GauntInfoBoxX");
        VerifyAndPatchDword((char*)pGauntInfoBox + 10, 60,  SY_VAL(60),   "GauntInfoBoxY");
        VerifyAndPatchDword((char*)pGauntInfoBox + 17, 150, SDIM_VAL(150), "GauntInfoBoxW");
        VerifyAndPatchDword((char*)pGauntInfoBox + 24, 100, SDIM_VAL(100), "GauntInfoBoxH");
    }

    /* 8. MoreGamesScreen: VTable Resize hook */
    void *fnMoreGamesResize = FindPattern("55 8B EC 8B 45 14 53 8B 5D 08 56 57 8B 7D 0C 8B F1 8B 4D 10 50 51 57 53 8B CE E8 ?? ?? ?? ?? 8B 4E 5C 8B 11 68 96 00 00 00 68 FA 00 00 00");
    if (fnMoreGamesResize) {
        void *slot = FindVTableSlot(fnMoreGamesResize);
        if (slot) {
            DWORD old_prot;
            VirtualProtect(slot, 4, PAGE_EXECUTE_READWRITE, &old_prot);
            *(DWORD *)slot = (DWORD)hk_moregames_resize;
            VirtualProtect(slot, 4, old_prot, &old_prot);
            LogF("[ZRES] Hooked MoreGamesScreen VTable Resize @ %p -> %p", slot, hk_moregames_resize);
        }
    }

    /* 9. In-Game & Overlay Fill / Buffer Patches */
    /* 9a. Board pause darkening layer: FillRect(g, 0, 0, 640, 480) */
    void *pBoardPauseFill = FindPattern("68 E0 01 00 00 68 80 02 00 00 6A 00 6A 00 8B CB");
    if (pBoardPauseFill) {
        VerifyAndPatchDword((char*)pBoardPauseFill + 1, 480, TARGET_H, "BoardPauseFillH");
        VerifyAndPatchDword((char*)pBoardPauseFill + 6, 640, TARGET_W, "BoardPauseFillW");
    }

    /* 9b. CurveDrawer buffer: Image::Create(640, 480) */
    void *pCurveDrawerBuf = FindPattern("68 E0 01 00 00 89 44 BE 20 8B 10 68 80 02 00 00");
    if (pCurveDrawerBuf) {
        VerifyAndPatchDword((char*)pCurveDrawerBuf + 1, 480, TARGET_H, "CurveDrawerBufferH");
        VerifyAndPatchDword((char*)pCurveDrawerBuf + 12, 640, TARGET_W, "CurveDrawerBufferW");
    }

    /* 9c. Level background image buffer: Image::Create(640, 480) */
    void *pLevelDefaultBg = FindPattern("68 E0 01 00 00 89 46 4C 8B 10 68 80 02 00 00");
    if (pLevelDefaultBg) {
        VerifyAndPatchDword((char*)pLevelDefaultBg + 1, 480, TARGET_H, "LevelDefaultBgH");
        VerifyAndPatchDword((char*)pLevelDefaultBg + 11, 640, TARGET_W, "LevelDefaultBgW");
    }

    /* 9d. Sky fill background: FillRect(g, 0, 0, 640, 480) */
    void *pSkyFill = FindPattern("8D 55 F0 52 8B CE E8 ?? ?? ?? ?? 68 E0 01 00 00 68 80 02 00 00 6A 00 6A 00 8B CE");
    if (pSkyFill) {
        VerifyAndPatchDword((char*)pSkyFill + 12, 480, TARGET_H, "SkyFillH");
        VerifyAndPatchDword((char*)pSkyFill + 17, 640, TARGET_W, "SkyFillW");
    }

    /* 9e. MainMenuOverlay resize (0, 0, 640, 480) & draw fill */
    void *pMMOverlayResize = FindPattern("68 E0 01 00 00 68 80 02 00 00 51 89 46 58");
    if (pMMOverlayResize) {
        VerifyAndPatchDword((char*)pMMOverlayResize + 1, 480, TARGET_H, "MainMenuOverlayResizeH");
        VerifyAndPatchDword((char*)pMMOverlayResize + 6, 640, TARGET_W, "MainMenuOverlayResizeW");
    }

    void *pMMOverlayFill = FindPattern("68 E0 01 00 00 68 80 02 00 00 6A 00 6A 00 8B CF");
    if (pMMOverlayFill) {
        VerifyAndPatchDword((char*)pMMOverlayFill + 1, 480, TARGET_H, "MainMenuOverlayFillH");
        VerifyAndPatchDword((char*)pMMOverlayFill + 6, 640, TARGET_W, "MainMenuOverlayFillW");
    }

    /* 9f. ScreenFade fill & LoadingScreen fill */
    void *pScreenFadeFill = FindPattern("8B 75 08 50 8B CE E8 ?? ?? ?? ?? 68 E0 01 00 00 68 80 02 00 00");
    if (pScreenFadeFill) {
        VerifyAndPatchDword((char*)pScreenFadeFill + 12, 480, TARGET_H, "ScreenFadeFillH");
        VerifyAndPatchDword((char*)pScreenFadeFill + 17, 640, TARGET_W, "ScreenFadeFillW");
    }

    void *pLoadingScreenFill = FindPattern("8D 45 F0 50 8B CE E8 ?? ?? ?? ?? 68 E0 01 00 00 68 80 02 00 00");
    if (pLoadingScreenFill) {
        VerifyAndPatchDword((char*)pLoadingScreenFill + 12, 480, TARGET_H, "LoadingScreenFillH");
        VerifyAndPatchDword((char*)pLoadingScreenFill + 17, 640, TARGET_W, "LoadingScreenFillW");
    }

    /* 9g. Floating Text & Floating Score Clamp (Match / Middle-Click / Combos) */
    void *pFloatingTextClamp = FindPattern("81 FA 58 02 00 00 89 75 0C 7E 0A B8 58 02 00 00");
    if (pFloatingTextClamp) {
        VerifyAndPatchDword((char*)pFloatingTextClamp + 2,  600, TARGET_W - 40, "FloatingTextClampMaxX_1");
        VerifyAndPatchDword((char*)pFloatingTextClamp + 12, 600, TARGET_W - 40, "FloatingTextClampMaxX_2");
        VerifyAndPatchDword((char*)pFloatingTextClamp + 25, 440, TARGET_H - 40, "FloatingTextClampMaxY_1");
        VerifyAndPatchDword((char*)pFloatingTextClamp + 32, 440, TARGET_H - 40, "FloatingTextClampMaxY_2");
    }

    /* 9h. Floating Text Particle Movement Boundary Clamp */
    void *pFloatingTextUpdate = FindPattern("81 F9 76 02 00 00 7C 10 8B 56 0C");
    if (pFloatingTextUpdate) {
        VerifyAndPatchDword((char*)pFloatingTextUpdate + 2,  630, TARGET_W - 10, "FloatingTextBoundX_1");
        VerifyAndPatchDword((char*)pFloatingTextUpdate + 15, 640, TARGET_W,      "FloatingTextBoundX_2");
        VerifyAndPatchDword((char*)pFloatingTextUpdate + 46, 470, TARGET_H - 10, "FloatingTextBoundY_1");
        VerifyAndPatchDword((char*)pFloatingTextUpdate + 59, 480, TARGET_H,      "FloatingTextBoundY_2");
    }

    /* 9i. Board::Draw Graphics Clip Rects (Expanding in-game drawing bounds) */
    void *pBoardClip1 = FindPattern("68 E0 01 00 00 68 80 02 00 00 53 53 8B CE E8 ?? ?? ?? ?? 68 00 FF FF 00");
    if (pBoardClip1) {
        VerifyAndPatchDword((char*)pBoardClip1 + 1, 480, TARGET_H, "BoardClipRect1H");
        VerifyAndPatchDword((char*)pBoardClip1 + 6, 640, TARGET_W, "BoardClipRect1W");
    }

    void *pBoardClip2 = FindPattern("8B 75 08 8D 45 F0 50 8B CE E8 ?? ?? ?? ?? 68 E0 01 00 00 68 80 02 00 00 6A 00 6A 00 8B CE");
    if (pBoardClip2) {
        VerifyAndPatchDword((char*)pBoardClip2 + 14, 480, TARGET_H, "BoardClipRect2H");
        VerifyAndPatchDword((char*)pBoardClip2 + 19, 640, TARGET_W, "BoardClipRect2W");
    }

    void *pBoardClip3 = FindPattern("68 E0 01 00 00 68 80 02 00 00 6A 00 8B CE 6A 00 E8 ?? ?? ?? ?? 5B 8B 4F 04");
    if (pBoardClip3) {
        VerifyAndPatchDword((char*)pBoardClip3 + 1, 480, TARGET_H, "BoardClipRect3H");
        VerifyAndPatchDword((char*)pBoardClip3 + 6, 640, TARGET_W, "BoardClipRect3W");
    }

    void *pBoardClipReset = FindPattern("68 E0 01 00 00 68 80 02 00 00 6A 00 6A 00 8B CE E8 ?? ?? ?? ?? 5E 8B E5 5D");
    if (pBoardClipReset) {
        VerifyAndPatchDword((char*)pBoardClipReset + 1, 480, TARGET_H, "BoardClipResetH");
        VerifyAndPatchDword((char*)pBoardClipReset + 6, 640, TARGET_W, "BoardClipResetW");
    }

    /* 9j. Gauntlet Mode Level Banner (bottom-right text e.g. 'RABBIT 1') */
    void *pGauntLevelBanner = FindPattern("68 B8 01 00 00 57 FF 50 1C B9 58 02 00 00 2B C8");
    if (pGauntLevelBanner) {
        VerifyAndPatchDword((char*)pGauntLevelBanner + 1,  440, TARGET_H - 40, "GauntLevelBannerY");
        VerifyAndPatchDword((char*)pGauntLevelBanner + 10, 600, TARGET_W - 40, "GauntLevelBannerX");
    }

    /* 9k. Stage Complete Sparkles / Particle Spread (600 / 640) */
    void *pStageCompleteSparkles = FindPattern("B9 58 02 00 00 F7 F9 51 83 EA 78 89 55 EC");
    if (pStageCompleteSparkles) {
        VerifyAndPatchDword((char*)pStageCompleteSparkles + 1,  600, TARGET_H + 120, "StageCompleteSparklesH");
        VerifyAndPatchDword((char*)pStageCompleteSparkles + 27, 640, TARGET_W,       "StageCompleteSparklesW");
    }

    /* 9l. MainMenuOverlay Second ClipRect */
    void *pMMOverlayClip = FindPattern("68 E0 01 00 00 68 80 02 00 00 53 53 8B CF E8");
    if (pMMOverlayClip) {
        VerifyAndPatchDword((char*)pMMOverlayClip + 1, 480, TARGET_H, "MainMenuOverlayClipH");
        VerifyAndPatchDword((char*)pMMOverlayClip + 6, 640, TARGET_W, "MainMenuOverlayClipW");
    }

    /* 9m. Universal Dialog Box Dynamic Centering (Options, Credits, Profile, AreYouSure, Warning, etc.) */
    void *pSetupDialogResize = FindPattern("8B C1 8B CE FF 50 34 8B 56 60");
    if (pSetupDialogResize) {
        DWORD old_prot;
        VirtualProtect(pSetupDialogResize, 7, PAGE_EXECUTE_READWRITE, &old_prot);
        unsigned char *p = (unsigned char *)pSetupDialogResize;
        p[0] = 0x8B; /* mov ecx, esi */
        p[1] = 0xCE;
        p[2] = 0xE8; /* call hk_setup_dialog_resize */
        *(int *)(p + 3) = (int)((uintptr_t)hk_setup_dialog_resize - ((uintptr_t)p + 7));
        VirtualProtect(pSetupDialogResize, 7, old_prot, &old_prot);
        LogF("[CustomRes] Hooked SetupDialog Resize @ %p -> %p (universal perfect dialog centering)", pSetupDialogResize, hk_setup_dialog_resize);
    }

    /* 9n. HelpScreen (Instruction Screen & Dev Mode Instructions) Centering */
    void *pHelpResizeBody = FindPattern("8B 4E 60 68 DC 00 00 00 03 D8 03 FA 83 C0 0A 68 31 01 00 00 83 C2 19 89 45 14 8B 01 52 8B 55 14");
    if (pHelpResizeBody) {
        void *fnHelpResize = (char *)pHelpResizeBody - 0x2B;
        void *slot = FindVTableSlot(fnHelpResize);
        if (slot) {
            g_orig_HelpResize = (fWidgetResize)fnHelpResize;
            DWORD old_prot;
            VirtualProtect(slot, 4, PAGE_EXECUTE_READWRITE, &old_prot);
            *(DWORD *)slot = (DWORD)hk_help_resize;
            VirtualProtect(slot, 4, old_prot, &old_prot);
            LogF("[ZRES] Hooked HelpScreen VTable Resize @ %p -> %p (orig=%p)", slot, hk_help_resize, g_orig_HelpResize);
        }
    }

    /* 9o. HelpScreen Background Image Draw Position (IMAGE_HELP_BACK @ 0x434440) */
    void *pHelpBack = FindPattern("8B 4D 08 6A 33 6A 0B 50");
    if (pHelpBack) {
        BYTE new_y = (BYTE)(SY_VAL(51) > 127 ? 127 : SY_VAL(51));
        BYTE new_x = (BYTE)(SX_VAL(11) > 127 ? 127 : SX_VAL(11));
        VerifyAndPatchByte((char *)pHelpBack + 4, 0x33, new_y, "HelpBackY");
        VerifyAndPatchByte((char *)pHelpBack + 6, 0x0B, new_x, "HelpBackX");
    }

    /* 9p. HelpScreen Lower Compartments & Tutorial Ball Dynamic Positions (0x437780 & 0x436030) */
    float h_sx = (float)TARGET_W / 640.0f;
    float h_sy = (float)TARGET_H / 480.0f;

    /* Skull Pos @ 0x4377D5 & 0x4377E7 (6A 14 6A 41) */
    void *pSkull1 = FindPattern("6A 14 6A 41 51 8B CE E8");
    if (pSkull1) {
        VerifyAndPatchByte((char *)pSkull1 + 1, 0x14, (BYTE)((float)0x14 * h_sy + 0.5f), "HelpSkullY");
        VerifyAndPatchByte((char *)pSkull1 + 3, 0x41, (BYTE)((float)0x41 * h_sx + 0.5f), "HelpSkullX");
    }
    void *pSkullCover = FindPattern("6A 00 6A 14 6A 41 52 8B CE E8");
    if (pSkullCover) {
        VerifyAndPatchByte((char *)pSkullCover + 3, 0x14, (BYTE)((float)0x14 * h_sy + 0.5f), "HelpSkullCoverY");
        VerifyAndPatchByte((char *)pSkullCover + 5, 0x41, (BYTE)((float)0x41 * h_sx + 0.5f), "HelpSkullCoverX");
    }
    /* Skull Text @ 0x43780E (C7 45 E4 1E 00 00 00) */
    void *pSkullText = FindPattern("C7 45 E4 1E 00 00 00 89 5D E8 C7 45 EC A0 00 00 00");
    if (pSkullText) {
        VerifyAndPatchDword((char *)pSkullText + 3, 30, (DWORD)(30.0f * h_sx + 0.5f), "HelpSkullTextX");
        VerifyAndPatchDword((char *)pSkullText + 13, 160, (DWORD)(160.0f * h_sx + 0.5f), "HelpSkullTextW");
    }

    /* Coin Pos @ 0x4378B5 (6A 2D 68 1A 01 00 00) */
    void *pCoinPos = FindPattern("6A 2D 68 1A 01 00 00 52 E8");
    if (pCoinPos) {
        VerifyAndPatchByte((char *)pCoinPos + 1, 0x2D, (BYTE)((float)0x2D * h_sy + 0.5f), "HelpCoinY");
        VerifyAndPatchDword((char *)pCoinPos + 3, 282, (DWORD)(282.0f * h_sx + 0.5f), "HelpCoinX");
    }
    /* Coin Text @ 0x4378CA (C7 45 D4 DC 00 00 00) */
    void *pCoinText = FindPattern("C7 45 D4 DC 00 00 00 89 5D D8 C7 45 DC A0 00 00 00");
    if (pCoinText) {
        VerifyAndPatchDword((char *)pCoinText + 3, 220, (DWORD)(220.0f * h_sx + 0.5f), "HelpCoinTextX");
        VerifyAndPatchDword((char *)pCoinText + 13, 160, (DWORD)(160.0f * h_sx + 0.5f), "HelpCoinTextW");
    }

    /* Swap Frog Pos @ 0x437961 (6A 41 68 F4 01 00 00) */
    void *pFrogPos = FindPattern("6A 41 68 F4 01 00 00 E8 ?? ?? ?? ?? 8B 4F 58 56");
    if (pFrogPos) {
        VerifyAndPatchByte((char *)pFrogPos + 1, 0x41, (BYTE)((float)0x41 * h_sy + 0.5f), "HelpSwapFrogY");
        VerifyAndPatchDword((char *)pFrogPos + 3, 500, (DWORD)(500.0f * h_sx + 0.5f), "HelpSwapFrogX");
    }
    /* Swap Text @ 0x437984 (C7 45 C4 AE 01 00 00) */
    void *pSwapText = FindPattern("C7 45 C4 AE 01 00 00 C7 45 CC AA 00 00 00");
    if (pSwapText) {
        VerifyAndPatchDword((char *)pSwapText + 3, 430, (DWORD)(430.0f * h_sx + 0.5f), "HelpSwapTextX");
        VerifyAndPatchDword((char *)pSwapText + 10, 170, (DWORD)(170.0f * h_sx + 0.5f), "HelpSwapTextW");
    }
    /* Swap Click Text @ 0x437A07 (6A 37 68 30 02 00 00) */
    void *pSwapClick = FindPattern("6A 37 68 30 02 00 00 8D 55 A8 52 8B CE");
    if (pSwapClick) {
        VerifyAndPatchByte((char *)pSwapClick + 1, 0x37, (BYTE)((float)0x37 * h_sy + 0.5f), "HelpSwapClickY");
        VerifyAndPatchDword((char *)pSwapClick + 3, 560, (DWORD)(560.0f * h_sx + 0.5f), "HelpSwapClickX");
    }
    /* Swap Mouse Icon @ 0x437A50 (6A 3C 68 44 02 00 00) */
    void *pSwapMouse = FindPattern("6A 3C 68 44 02 00 00 52 8B CE");
    if (pSwapMouse) {
        VerifyAndPatchByte((char *)pSwapMouse + 1, 0x3C, (BYTE)((float)0x3C * h_sy + 0.5f), "HelpSwapMouseY");
        VerifyAndPatchDword((char *)pSwapMouse + 3, 580, (DWORD)(580.0f * h_sx + 0.5f), "HelpSwapMouseX");
    }

    /* Widget1 Yellow Ball Target @ 0x4360F9 (C7 46 60 A0 00 00 00) */
    void *pW1BallTarget = FindPattern("C7 46 60 A0 00 00 00 8B 4E 60 C7 46 5C F0 00 00 00");
    if (pW1BallTarget) {
        VerifyAndPatchDword((char *)pW1BallTarget + 3, 160, (DWORD)(160.0f * h_sy + 0.5f), "HelpW1BallTargetY");
        VerifyAndPatchDword((char *)pW1BallTarget + 13, 240, (DWORD)(240.0f * h_sx + 0.5f), "HelpW1BallTargetX");
    }

    /* 9q. Stage Complete Cutscene Centering (Stage Text, Sparkles, Frog Waypoint, Complete Text) */
    DWORD stage_complete_cx = (DWORD)(TARGET_W / 2);

    /* "STAGE %d" Text Center X @ 0x428FA3 */
    void *pStageTextCX = FindPattern("D1 F8 BF 40 01 00 00 2B F8");
    if (pStageTextCX) {
        VerifyAndPatchDword((char *)pStageTextCX + 3, 320, stage_complete_cx, "StageCompleteStageTextCX");
    }

    /* Frog Final Waypoint Destination X @ 0x4291A7 */
    void *pFrogWaypoint = FindPattern("C7 45 E0 F4 01 00 00 C7 45 C4 40 01 00 00 E8");
    if (pFrogWaypoint) {
        VerifyAndPatchDword((char *)pFrogWaypoint + 10, 320, stage_complete_cx, "StageCompleteFrogWaypointX");
    }

    /* "COMPLETE" Sparkle X Center @ 0x429214 */
    void *pSparkleCX = FindPattern("D1 F9 B8 40 01 00 00 2B C1 33 FF 89 45 EC");
    if (pSparkleCX) {
        VerifyAndPatchDword((char *)pSparkleCX + 3, 320, stage_complete_cx, "StageCompleteSparkleCX");
    }

    /* "COMPLETE" Text Draw Center X @ 0x426DC3 */
    void *pCompleteTextCX = FindPattern("68 FA 00 00 00 BA 40 01 00 00 2B D0 52");
    if (pCompleteTextCX) {
        VerifyAndPatchDword((char *)pCompleteTextCX + 6, 320, stage_complete_cx, "StageCompleteCompleteTextCX");
    }

    /* 9r. Temple Cleared / Congratulations Dialog Centering (Godhead, Frog, Speeches, Button, FillRect) */
    int delta_x = (TARGET_W - 640) / 2;
    s_godhead_base_x = 50.0f + (float)delta_x;
    s_frog_temple_x  = 120.0f + (float)delta_x;

    /* Sun God Statue Base X @ 0x426F92 */
    void *pGodheadBaseX = FindPattern("D8 0D D8 E3 4F 00 D8 05 70 E5 4F 00 E8");
    if (pGodheadBaseX) {
        VerifyAndPatchDword((char *)pGodheadBaseX + 8, 0x004FE570, (DWORD)&s_godhead_base_x, "TempleGodheadBaseXPtr");
    }

    /* Frog Base X @ 0x425D90 */
    void *pFrogTempleX = FindPattern("D8 0D D8 E3 4F 00 D8 05 8C F2 4F 00 E8");
    if (pFrogTempleX) {
        VerifyAndPatchDword((char *)pFrogTempleX + 8, 0x004FF28C, (DWORD)&s_frog_temple_x, "TempleFrogBaseXPtr");
    }

    /* CONTINUE Button Position @ 0x4189DD */
    void *pContinueBtn = FindPattern("57 68 9A 01 00 00 FF 52 34");
    if (pContinueBtn) {
        VerifyAndPatchDword((char *)pContinueBtn + 2, 410, (DWORD)(410 + delta_x), "TempleContinueBtnX");
    }

    /* Background Dark Blue FillRect @ 0x426EC9 */
    void *pTempleFillRect = FindPattern("68 E0 01 00 00 68 80 02 00 00 53 53 8B CE E8");
    if (pTempleFillRect) {
        VerifyAndPatchDword((char *)pTempleFillRect + 1, 480, (DWORD)TARGET_H, "TempleFillRectH");
        VerifyAndPatchDword((char *)pTempleFillRect + 6, 640, (DWORD)TARGET_W, "TempleFillRectW");
    }

    /* Temple Speech Texts in FUN_004284d0 */
    void *pSpeechEntry = FindPattern("55 8B EC 6A FF 68 A0 6B 4F 00 64 A1 00 00 00 00");
    if (pSpeechEntry) {
        int statue_count = 0;
        int frog_count = 0;
        unsigned char *code = (unsigned char *)pSpeechEntry;
        for (DWORD i = 0; i < 0x400; i++) {
            if (code[i] == 0x68) {
                DWORD val = *(DWORD *)(code + i + 1);
                if (val == 220) {
                    if (VerifyAndPatchDword(code + i + 1, 220, (DWORD)(220 + delta_x), "TempleStatueSpeechX")) {
                        statue_count++;
                    }
                } else if (val == 200) {
                    if (VerifyAndPatchDword(code + i + 1, 200, (DWORD)(200 + delta_x), "TempleFrogSpeechX")) {
                        frog_count++;
                    }
                }
            }
        }
        LogF("[ZRES] Temple Speeches patched: %d statue lines, %d frog lines (delta_x=%d)", statue_count, frog_count, delta_x);
    }

    /* 9s. Credits Screen Layout (Whatever Button, Credits Text Center X, Scroll Start Y) */
    void *pWhateverBtn = FindPattern("BB E0 01 00 00 2B D8 53 68 FE 01 00 00");
    if (pWhateverBtn) {
        VerifyAndPatchDword((char *)pWhateverBtn + 1, 480, (DWORD)TARGET_H, "CreditsWhateverBtnH");
        VerifyAndPatchDword((char *)pWhateverBtn + 9, 510, (DWORD)(TARGET_W - 130), "CreditsWhateverBtnX");
    }

    void *pCreditsTextCX = FindPattern("FF 50 1C 8B 4D 08 99 2B C2 D1 F8 BA 40 01 00 00");
    if (pCreditsTextCX) {
        VerifyAndPatchDword((char *)pCreditsTextCX + 12, 320, (DWORD)(TARGET_W / 2), "CreditsTextCenterX");
    }

    void *pCreditsScrollStartY = FindPattern("C6 45 FC 01 C7 46 5C E0 01 00 00");
    if (pCreditsScrollStartY) {
        VerifyAndPatchDword((char *)pCreditsScrollStartY + 7, 480, (DWORD)TARGET_H, "CreditsScrollStartY");
    }

    /* 9t. Space Level (13-1) & In-Game Stone Menubar HUD Framing */
    s_star_max_y = (float)TARGET_H;

    /* Star Kill Threshold Y in Background::Update @ 0x41220a (Prevents stars from being deleted at Y=480) */
    void *pStarKillThreshold = FindPattern("D8 1D 50 E7 4F 00 DF E0 F6 C4 01");
    if (pStarKillThreshold) {
        VerifyAndPatchDword((char *)pStarKillThreshold + 2, 0x004FE750, (DWORD)&s_star_max_y, "StarKillMaxYPtr");
    }

    /* Board::Draw Background ClipRect @ 0x40ccbe (Prevents starfield from being clipped to 640x480) */
    void *pBoardBgClip = FindPattern("68 E0 01 00 00 68 80 02 00 00 8D 8D 00 FF FF FF C6 45 FC 02");
    if (pBoardBgClip) {
        VerifyAndPatchDword((char *)pBoardBgClip + 1, 480, (DWORD)TARGET_H, "BoardBgClipH");
        VerifyAndPatchDword((char *)pBoardBgClip + 6, 640, (DWORD)TARGET_W, "BoardBgClipW");
    }

    /* Background Pre-render ClipRect @ 0x4125e1 */
    void *pBgInitClip = FindPattern("68 E0 01 00 00 68 80 02 00 00 8D 4D A8 89 5D FC");
    if (pBgInitClip) {
        VerifyAndPatchDword((char *)pBgInitClip + 1, 480, (DWORD)TARGET_H, "BgInitClipH");
        VerifyAndPatchDword((char *)pBgInitClip + 6, 640, (DWORD)TARGET_W, "BgInitClipW");
    }

    void *pStarSpawnX = FindPattern("B9 80 02 00 00 F7 F9 89 55 08");
    if (pStarSpawnX) {
        VerifyAndPatchDword((char *)pStarSpawnX + 1, 640, (DWORD)TARGET_W, "StarSpawnX");
    }

    void *pStarSpawnY1 = FindPattern("E8 ?? ?? ?? ?? 99 B9 E0 01 00 00 F7 F9 8B CE 52 E8 EB FE FF FF");
    if (pStarSpawnY1) {
        VerifyAndPatchDword((char *)pStarSpawnY1 + 7, 480, (DWORD)TARGET_H, "StarSpawnY1");
    }

    void *pStarSpawnY2 = FindPattern("BF E8 03 00 00 E8 ?? ?? ?? ?? 99 B9 E0 01 00 00 F7 F9 8B CE 52 E8");
    if (pStarSpawnY2) {
        VerifyAndPatchDword((char *)pStarSpawnY2 + 12, 480, (DWORD)TARGET_H, "StarSpawnY2");
    }

    void *pStarWrapX = FindPattern("81 F9 76 02 00 00 7C 10 8B 56 0C 03 D0 81 FA 80 02 00 00");
    if (pStarWrapX) {
        VerifyAndPatchDword((char *)pStarWrapX + 2, 630, (DWORD)(TARGET_W - 10), "StarWrapX_Threshold");
        VerifyAndPatchDword((char *)pStarWrapX + 15, 640, (DWORD)TARGET_W, "StarWrapX_Max");
    }

    void *pStarWrapY = FindPattern("81 F9 D6 01 00 00 7C 10 8B 56 10 03 D0 81 FA E0 01 00 00");
    if (pStarWrapY) {
        VerifyAndPatchDword((char *)pStarWrapY + 2, 470, (DWORD)(TARGET_H - 10), "StarWrapY_Threshold");
        VerifyAndPatchDword((char *)pStarWrapY + 15, 480, (DWORD)TARGET_H, "StarWrapY_Max");
    }

    void *pDrawStarsFill = FindPattern("8D 55 F0 52 8B CE E8 ?? ?? ?? ?? 68 E0 01 00 00 68 80 02 00 00");
    if (pDrawStarsFill) {
        VerifyAndPatchDword((char *)pDrawStarsFill + 12, 480, (DWORD)TARGET_H, "DrawStarsFillRectH");
        VerifyAndPatchDword((char *)pDrawStarsFill + 17, 640, (DWORD)TARGET_W, "DrawStarsFillRectW");
    }

    void *pBoardDrawFill = FindPattern("8B CB E8 ?? ?? ?? ?? 68 E0 01 00 00 68 80 02 00 00");
    if (pBoardDrawFill) {
        VerifyAndPatchDword((char *)pBoardDrawFill + 8, 480, (DWORD)TARGET_H, "BoardDrawFillRectH");
        VerifyAndPatchDword((char *)pBoardDrawFill + 13, 640, (DWORD)TARGET_W, "BoardDrawFillRectW");
    }

    void *pMenubarMargins = FindPattern("8B 15 C0 7E 54 00 6A 64 6A 32 68 96 00 00 00 68 C8 00 00 00");
    if (pMenubarMargins) {
        VerifyAndPatchByte((char *)pMenubarMargins + 7, 100, (BYTE)(100.0f * scale + 0.5f), "MenubarMarginBottom");
        VerifyAndPatchByte((char *)pMenubarMargins + 9, 50, (BYTE)(50.0f * scale + 0.5f), "MenubarMarginTop");
        VerifyAndPatchDword((char *)pMenubarMargins + 11, 150, (DWORD)(150.0f * scale + 0.5f), "MenubarMarginRight");
        VerifyAndPatchDword((char *)pMenubarMargins + 16, 200, (DWORD)(200.0f * scale + 0.5f), "MenubarMarginLeft");
    }

    void *pMenuBtnX = FindPattern("6A 03 68 1C 02 00 00");
    if (pMenuBtnX) {
        VerifyAndPatchDword((char *)pMenuBtnX + 3, 540, (DWORD)(540.0f * scale + 0.5f), "InGameMenuBtnX");
    }

    void *pZumaBarX = FindPattern("6A 02 68 99 01 00 00 33 DB");
    if (pZumaBarX) {
        VerifyAndPatchDword((char *)pZumaBarX + 3, 409, (DWORD)(409.0f * scale + 0.5f), "InGameZumaBarX");
    }

    /* Adventure Mode Level Banner Position Clamp (LEVEL %d-%d) @ 0x4177f8 */
    void *pAdvLevelBanner = FindPattern("81 FA 58 02 00 00 89 75 0C 7E 0A B8 58 02 00 00 2B C1 89 45 0C 8D 04 3B 3D B8 01 00 00 7E 07 BF B8 01 00 00");
    if (pAdvLevelBanner) {
        VerifyAndPatchDword((char *)pAdvLevelBanner + 2,  600, (DWORD)(TARGET_W - 40), "AdvLevelBannerMaxX_1");
        VerifyAndPatchDword((char *)pAdvLevelBanner + 12, 600, (DWORD)(TARGET_W - 40), "AdvLevelBannerMaxX_2");
        VerifyAndPatchDword((char *)pAdvLevelBanner + 25, 440, (DWORD)(TARGET_H - 40), "AdvLevelBannerMaxY_1");
        VerifyAndPatchDword((char *)pAdvLevelBanner + 32, 440, (DWORD)(TARGET_H - 40), "AdvLevelBannerMaxY_2");
    }

    LogF("[ZRES] Applied all UI layout patches dynamically for %dx%d (scale=%.2f)", TARGET_W, TARGET_H, scale);
}

static void LogBoardOnce(void *wm)
{
    static void *last = NULL;
    void *app, *b;
    if (!wm) return;
    app = *(void **)((char *)wm + 0x0C);
    if (!app) return;
    b = *(void **)((char *)app + 0x5E4);
    if (!b || b == last) return;
    last = b;
    LogF("[ZRES] Board=%p x=%d y=%d w=%d h=%d", b,
         *(int *)((char *)b + 0x08), *(int *)((char *)b + 0x0C),
         *(int *)((char *)b + 0x10), *(int *)((char *)b + 0x14));
}

/* H1: InitDirectX (slot vtbl) */
static int FC hk_initdx(void *app, void *edx)
{
    int r;
    (void)edx;
    ApplyMode(*((unsigned char *)app + 0x2F2));
    APP_W(app) = g_W; APP_H(app) = g_H;
    r = ((fInitDX)P->initdx)(app, 0);
    // APP_W/H tetap g_W / g_H agar semua screen widget di-resize ke ukuran resolusi baru
    return r;
}

/* H1b: DDInterface::Init (3 situs call) */
static int FC hk_ddinit(void *dd, void *edx, HWND h, int win)
{
    void *app = *(void **)((char *)dd + 4);
    int r;
    (void)edx;
    ApplyMode(win != 0);
    APP_W(app) = g_W; APP_H(app) = g_H;
    r = ((fDDInit)P->ddinit)(dd, 0, h, win);
    return r;
}

/* H5: ctor Graphics root di DrawScreen -> translate, clip tetap penuh W x H */
static void *FC hk_rootgfx(void *g, void *edx, void *img)
{
    (void)edx;
    ((fGfxCtor)P->gfxctor)(g, 0, img);
    *(int *)((char *)g + 0x08) += ZRES_Api.off[0];   /* mTransX */
    *(int *)((char *)g + 0x0C) += ZRES_Api.off[1];   /* mTransY */
    return g;
}

static void FillBlack(unsigned char *g, int x, int y, int w, int h)
{
    if (w > 0 && h > 0) ((fFill)P->fillrect)(g, 0, x, y, w, h);
}

typedef struct { char *w; int off; char old; } Saved;

/* Matikan sementara flag transparansi widget manapun (= CursorWidget) supaya DrawScreen
   memakai jalur non-transient (langsung ke root graphics). Node list: [0]=next, [8]=widget. */
static int Unclip(void *wm, Saved *sv, int max)
{
    unsigned *sent = *(unsigned **)((char *)wm + 0x34), *nd;
    int n = 0, guard = 0;
    if (!sent) return 0;
    for (nd = (unsigned *)sent[0]; nd && nd != sent && guard < 64; nd = (unsigned *)nd[0], guard++) {
        char *w = *(char **)(nd + 2);
        if (w && w[0x1C] && n < max) { sv[n].w = w; sv[n].off = 0x1C; sv[n].old = w[0x1C]; w[0x1C] = 0; n++; }
    }
    return n;
}

/* H7: margin hitam + unclip, lalu DrawScreen asli, lalu restore flag */
static unsigned char FC hk_drawscreen(void *wm, void *edx)
{
    if (wm && g_pfnWMResize) {
        int cur_w = *(int *)((char *)wm + 0x1C);
        int cur_h = *(int *)((char *)wm + 0x20);
        if (cur_w != g_W || cur_h != g_H) {
            g_pfnWMResize(wm, g_W, g_H);
            LogF("[ZRES] Resized WidgetManager from %dx%d to %dx%d", cur_w, cur_h, g_W, g_H);
        }
    }

    void *img = *(void **)((char *)wm + 0x10);
    int W = ZRES_Api.dim[0], H = ZRES_Api.dim[1];
    int xo, yo, cw, ch;
    Saved sv[16];
    int n = 0, i;
    unsigned char r;
    (void)edx;
    Offsets(W, H, &xo, &yo, &cw, &ch);
    if (img && (W > cw || H > ch)) {
        unsigned char g[0x60] __attribute__((aligned(4)));
        int *c;
        memset(g, 0, sizeof g);
        ((fGfxCtor)P->gfxctor)(g, 0, img);       /* clip = (0,0,W,H), trans 0 */
        c = (int *)(g + 0x20); c[0] = c[1] = c[2] = 0; c[3] = 255;
        FillBlack(g, 0,       0,       xo,              H);
        FillBlack(g, xo + cw, 0,       W - xo - cw,     H);
        FillBlack(g, xo,      0,       cw,              yo);
        FillBlack(g, xo,      yo + ch, cw,              H - yo - ch);
#if ZRES_UNCLIP
        n = Unclip(wm, sv, 16);
#endif
    }
    r = ((fDrawScreen)P->drawscreen)(wm, 0);
    for (i = 0; i < n; i++) sv[i].w[sv[i].off] = sv[i].old;
    LogBoardOnce(wm);
    return r;
}

static int LoadTable(void)
{
    char *m = (char *)GetModuleHandleA(NULL);
    IMAGE_DOS_HEADER *d = (IMAGE_DOS_HEADER *)m;
    IMAGE_NT_HEADERS *n = (IMAGE_NT_HEADERS *)(m + d->e_lfanew);
    IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(n);
    WORD i;
    for (i = 0; i < n->FileHeader.NumberOfSections; i++)
        if (!memcmp(s[i].Name, ".zres\0\0\0", 8)) {
            P = (ZTable *)(m + s[i].VirtualAddress);
            if (P->magic == 0x53455A52) return 1;
            P = NULL; return 0;
        }
    return 0;
}

__declspec(dllexport) int __cdecl ZCR_IsActive(void)
{
    return P != NULL;
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID r)
{
    (void)r;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
        if (!LoadTable()) return TRUE;           /* tanpa .zres: diam, tidak ada yang aktif */
        LogF("zumacustomres.dll loaded (Target: %dx%d)", TARGET_W, TARGET_H);
        InstallFileHook();
        ApplyUIPatches();
        ZRES_Api.hk_initdx     = (void *)hk_initdx;
        ZRES_Api.hk_ddinit     = (void *)hk_ddinit;
        ZRES_Api.hk_rootgfx    = (void *)hk_rootgfx;
        ZRES_Api.hk_drawscreen = (void *)hk_drawscreen;
        ZRES_Api.dim[0] = LW; ZRES_Api.dim[1] = LH;
        ZRES_Api.off[0] = 0;  ZRES_Api.off[1] = 0;
        SetCells(LW, LH);                        /* = nilai vanilla sampai ApplyMode jalan */
        P->slot = &ZRES_Api;                     /* terakhir: mengaktifkan semua thunk */
    } else if (reason == DLL_PROCESS_DETACH) {
        if (P) P->slot = 0;
    }
    return TRUE;
}
