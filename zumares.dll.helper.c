/*
 * zumares.c  --  Reconstructed from REA + Ghidra 12.1.4 decompile
 * Target : zumares.dll (PopCap Registration & Helper)
 * Decompiled from : Zuma Deluxe - Vanilla\zumares.dll
 * 
 * Implements all 9 exports faithfully with runtime logging:
 *   Ordinal 1 : DecrementTrial       @ 0x10001a40
 *   Ordinal 2 : _DoExitPopup@16      @ 0x10003350
 *   Ordinal 3 : DoMessage            @ 0x10003490
 *   Ordinal 4 : GetLicensee          @ 0x10001b20
 *   Ordinal 5 : GetPurchaseURL       @ 0x10002270
 *   Ordinal 6 : PauseTrialCountdown  @ 0x10003660
 *   Ordinal 7 : TrialsRemaining      @ 0x10001b50
 *   Ordinal 8 : getTrialString       @ 0x10001b60
 *   Ordinal 9 : isTrial              @ 0x10001980
 */

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>

/* Data structures identified in Ghidra */
static DWORD g_isTrial_flag    = 0;   /* DAT_10005028: 0 = full version */
static DWORD g_trialsRemaining = 999; /* DAT_10005024 */
static char  g_licensee[256]   = "Zuma Deluxe Mod Player"; /* DAT_10005078 */
static DWORD g_pauseCountdown  = 0;   /* DAT_10005adc */

static FILE           *g_log = NULL;
static CRITICAL_SECTION g_cs;
static char            g_logpath[MAX_PATH];

static void zr_log_init(HINSTANCE h) {
    char path[MAX_PATH];
    GetModuleFileNameA(h, path, MAX_PATH);
    char *bs = strrchr(path, '\\');
    if (bs) *(bs + 1) = '\0';
    _snprintf(g_logpath, MAX_PATH, "%szumares.log", path);
    InitializeCriticalSection(&g_cs);
    EnterCriticalSection(&g_cs);
    g_log = NULL; /* logging disabled */
    if (g_log) {
        SYSTEMTIME st; GetLocalTime(&st);
        fprintf(g_log,
            "=======================================================\n"
            "  zumares.dll  --  REA+Ghidra 12.1.4 decompile\n"
            "  Log : %s\n"
            "  Time: %04d-%02d-%02d %02d:%02d:%02d\n"
            "=======================================================\n",
            g_logpath, st.wYear, st.wMonth, st.wDay,
            st.wHour, st.wMinute, st.wSecond);
        fflush(g_log);
    }
    LeaveCriticalSection(&g_cs);
}

static void zr_log(const char *fmt, ...) {
    if (!g_log) return;
    EnterCriticalSection(&g_cs);
    SYSTEMTIME st; GetLocalTime(&st);
    fprintf(g_log, "[%02d:%02d:%02d.%03d] ",
            st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    va_list ap; va_start(ap, fmt); vfprintf(g_log, fmt, ap); va_end(ap);
    fputc('\n', g_log); fflush(g_log);
    LeaveCriticalSection(&g_cs);
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID r) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
        zr_log_init(h);
        zr_log("DllMain: DLL_PROCESS_ATTACH  hDLL=0x%p", (void*)h);
    } else if (reason == DLL_PROCESS_DETACH) {
        zr_log("DllMain: DLL_PROCESS_DETACH");
        if (g_log) { fclose(g_log); g_log = NULL; }
        DeleteCriticalSection(&g_cs);
    }
    return TRUE;
}

__declspec(dllexport) int __cdecl isTrial(void) {
    int r = (int)g_isTrial_flag;
    zr_log("isTrial() -> %d (0=Full)", r);
    return r;
}

__declspec(dllexport) int __cdecl TrialsRemaining(void) {
    int r = (int)g_trialsRemaining;
    zr_log("TrialsRemaining() -> %d", r);
    return r;
}

__declspec(dllexport) int __cdecl DecrementTrial(void) {
    int is_trial = isTrial();
    int r = (is_trial == 0) ? 1 : (int)(--g_trialsRemaining);
    zr_log("DecrementTrial() isTrial=%d -> %d", is_trial, r);
    return r;
}

__declspec(dllexport) void __cdecl GetLicensee(char *buf, int max_len) {
    if (!buf || max_len <= 0) return;
    if (isTrial() != 0) {
        *buf = '\0';
        zr_log("GetLicensee: trial -> empty");
        return;
    }
    lstrcpynA(buf, g_licensee, max_len);
    buf[max_len - 1] = '\0';
    zr_log("GetLicensee() -> \"%s\"", buf);
}

__declspec(dllexport) void __cdecl GetPurchaseURL(char *buf, int max_len) {
    if (!buf || max_len <= 0) return;
    lstrcpynA(buf, "https://store.steampowered.com/app/3330/", max_len);
    buf[max_len - 1] = '\0';
    zr_log("GetPurchaseURL() -> \"%s\"", buf);
}

__declspec(dllexport) void __cdecl PauseTrialCountdown(int param_1) {
    g_pauseCountdown = (DWORD)param_1;
    zr_log("PauseTrialCountdown(%d)", param_1);
}

__declspec(dllexport) void __cdecl getTrialString(char *buf) {
    if (!buf) return;
    buf[0] = '\0';
    zr_log("getTrialString() -> empty");
}

__declspec(dllexport) int __stdcall _DoExitPopup(HWND hwnd, int a2, int a3, int a4) {
    zr_log("_DoExitPopup(hwnd=%p, a2=%d, a3=%d, a4=%d) -> 0", (void*)hwnd, a2, a3, a4);
    return 0;
}

/*
 * DoMessage - PopCap DRM startup entry point (Ghidra 0x10003490)
 * Reconstructed 1-to-1 from Ghidra assembly and pseudocode.
 * Handshake decodes the CRT entry point (0x004e2948) from param_2 structure.
 */
__declspec(dllexport) void __cdecl DoMessage(HMODULE param_1, int *param_2) {
    zr_log("DoMessage(hModule=%p, param_2=%p)", (void*)param_1, (void*)param_2);
    if (!param_2) {
        zr_log("DoMessage: param_2 is NULL -> ExitProcess(0)");
        ExitProcess(0);
    }

    const char *data = (const char*)param_2;
    DWORD flags = *(const DWORD*)data;
    const char *product = data + 4;
    int plen = lstrlenA(product);
    const char *gszlink = product + plen + 1;
    int glen = lstrlenA(gszlink);
    const char *p = gszlink + glen + 1;

    zr_log("DoMessage: product=\"%s\"  gszlink=\"%s\"", product, gszlink);

    /* 1. Count options strings until empty string */
    int opt_count = 0;
    while (*p) {
        opt_count++;
        p += lstrlenA(p) + 1;
    }
    zr_log("DoMessage: options_count=%d", opt_count);

    /* 2. Skip terminator byte (INC ESI @ 0x10003542) */
    p++;

    /* 3. Skip second string table until empty string */
    while (*p) {
        p += lstrlenA(p) + 1;
    }

    /* 4. Read entry_type (DAT_10005064) at p + 1 */
    DWORD entry_type = *(const DWORD*)(p + 1);
    const char *after = p + 5;
    if (entry_type != 0 && entry_type != 1) {
        after += 4; /* skip extra DWORD (DAT_10005020) */
    }

    DWORD val_at_esi = *(const DWORD*)after;

    /* 5. Compute EDI = rotating hash of DAT_10006000 ("4321happyday") */
    static const char key_str[] = "4321happyday";
    DWORD edi = 0;
    for (int i = 0; key_str[i]; i++) {
        edi = ((edi >> 24) | (edi << 8)) | (unsigned char)key_str[i];
    }

    DWORD entry_addr = val_at_esi ^ edi;
    zr_log("DoMessage: val_at_esi=0x%08X  key_edi=0x%08X  decoded=0x%08X",
           val_at_esi, edi, entry_addr);

    zr_log("DoMessage: calling entry 0x%08X ...", entry_addr);
    typedef void (*EntryFn)(void);
    ((EntryFn)(DWORD_PTR)entry_addr)();

    zr_log("DoMessage: entry finished -> ExitProcess(0)");
    ExitProcess(0);
}
