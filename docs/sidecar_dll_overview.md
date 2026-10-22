# Sidecar DLL Overview

ZuCompleluxe injects eight sidecar DLLs into Zuma Deluxe (v1.0.0.1) at runtime. Each DLL is loaded lazily via a trampoline embedded in its corresponding PE section in `Zuma.exe`. The sections are injected by the Python builder scripts in `builder/`.

> [!NOTE]
> The `modules/` directory (compiled output) is excluded from version control. Run `build_full.bat` to compile all eight sidecars.

---

## Sidecar DLL Table

| DLL | Source | PE Section | Key Exports | Purpose |
|---|---|---|---|---|
| `zumadllchecker.dll` | `src/zumadllchecker.dll.c` | `.zdlc` | `ZDC_Check` | Startup diagnostic dialog. Verifies that all expected sidecar DLLs are present and valid before the game proceeds. |
| `zumawebp.dll` | `src/zumawebp.dll.c` | `.zwbp` | `ZWP_Init`, `ZWP_Render` | Animated WebP playback. Replaces the static splash/intro image with a looping WebP animation rendered into the DirectDraw surface. |
| `zumaextrapath.dll` | `src/zumaextrapath.dll.c` | `.zep` | `ZEP_Init`, `ZEP_LevelStart`, `ZEP_LevelEnd`, `ZEP_ExtraCount` | Extra curve paths (curve4..curve10). Parses `levels/levels.xml` for custom `<Graphics>` curve attributes and loads matching `.dat` / CURV binary files. Stage 2 patch (`patch_extrapath_stage2.py`) activates runtime hooks for path selection. |
| `zumaextracolor.dll` | `src/zumaextracolor.dll.c` | `.zec` | `ZEC_Init`, `ZEC_GetColor` | 11-color ball palette extension. Expands the vanilla 7-color ball limit to 11, mapping extra color indices to new sprite frames. |
| `zumacustommap.dll` | `src/zumacustommap.dll.c` | `.zcm` | `ZCM_Init`, `ZCM_Load` | Custom Gauntlet map support. Allows loading of user-defined level maps outside the vanilla map set. |
| `zumacplxcredit.dll` | `src/zumacplxcredit.dll.c` | `.zcc` | `ZCC_Init`, `ZCC_DrawLine`, `ZCC_OnMouseDown` | Developer credits system. Adds custom credit entries (entries 39–41 including a GitHub button), intercepts the credits draw loop (Cave B), and handles mouse click routing (Cave C). See `docs/credits_system.md` for the Cave C `__thiscall` crash fix. |
| `zumatestingkit.dll` | `src/zumatestingkit.dll.c` | `.ztk` | `ZTK_Init`, `ZTK_HUD` | Developer testing kit. Provides an in-game HUD overlay (FPS, resolution, frame time) and a middle-click score differential popup. |
| `zumareshandler.dll` | `src/zumareshandler.dll.c` | `.zres` | `ZRH_Init`, `ZRH_GetScale`, `ZRH_Resize` | **Main resolution & viewport handler.** Performs IAT hook (`kernel32!CreateFileA`) for asset filesystem redirection, dynamic AOB UI coordinate patching, VTable hooks for widget/screen resize, and credits scroll loop fix (`CreditsScrollResetY`). |

---

## Architecture Notes

### Loading Mechanism
Each PE section contains a minimal `ZTable` descriptor and a lazy-loading trampoline. On the first relevant graphics or input call, the trampoline executes `LoadLibraryA` to load the corresponding DLL from `modules/`. All subsequent calls go directly to the DLL's hooked/exported functions.

### Independence Guarantee
Sidecars do **not** communicate with each other or depend on each other's internal state. All coordinate information is obtained independently via AOB pattern scanning at load time. This means any single DLL can be omitted without breaking the others.

### Build Variants
- **`build_full.bat`** — Compiles all 8 sidecars, runs all patches, deploys to target `<zuma_dir>`.
- **`build_lite.bat`** — Compiles the 4 core sidecars only (`zumawebp`, `zumaextrapath`, `zumaextracolor`, `zumatestingkit`).

### Compiler
Primary: **MinGW32 GCC** (`C:\msys64\mingw32\bin\gcc.exe`, `-m32 -O2 -s -shared -static-libgcc`)  
Fallback: **Zig** (`python -m ziglang cc -target x86-windows-gnu -O2 -shared`)
