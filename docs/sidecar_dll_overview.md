# Sidecar DLL Overview

ZuCompleluxe injects ten modular sidecar DLLs into Zuma Deluxe (v1.0.0.1) at runtime. Modules are loaded cleanly via section `.zres` and the dynamic module loader stub (`.zldr` in `.zdata`). The sections are synthesized and injected by the Python builder pipeline in `builder/`.

> [!NOTE]
> The `modules/` directory (compiled output) is excluded from version control. Run `build_full.bat` to compile all ten sidecars.

---

## Sidecar DLL Table

| DLL | Source | PE Section | Key Exports | Purpose |
|---|---|---|---|---|
| `zumadllchecker.dll` | `src/zumadllchecker.dll.c` | `.zdata` (`.zldr`) | `ZDC_RunChecker` | Pre-launch diagnostic dialog. Inspects all 10 sidecars in `modules/`, reports integrity status (`[OK] Required` / `[OK] Present`), and enables launching Zuma Deluxe. |
| `zumawebp.dll` | `src/zumawebp.dll.c` | `.anim` | `Anim_PreDraw`, `Anim_LoadImage`, `Anim_LevelLoad` | Animated WebP level background engine. Streams and loops `levels/<id>/bg.webp` at native 1:1 pixel aspect ratio onto the level background surface, and intercepts PopCap ImageLib. |
| `zumasprite.dll` | `src/zumasprite.dll.c` | `.zdata` (`.zldr`) | `ZSP_AnimateSprites`, `ZSP_IsActive` | Multi-layer animated sprite engine. Traverses `Level` linked lists across layers 0..4, resolves sprite coordinates and priorities from `LevelDesc`, and renders alpha-preserving WebP animations. |
| `zumaextrapath.dll` | `src/zumaextrapath.dll.c` | `.zep`, `.zep2` | `ZEP_BindExtras`, `ZEP_LevelStart`, `ZEP_AddHole`, `ZEP_ExtraCount` | Multi-path curve engine (curve4..curve10). Parses `levels/levels.xml` for custom `<Graphics>` curve attributes, synchronizes with `LevelDesc`, and activates curve4..10 runtime hooks. |
| `zumaextracolor.dll` | `src/zumaextracolor.dll.c` | `.zcol` | `ZEC_ExtractAll`, `ZEC_GetBallImage`, `ZEC_ApplyColors` | 11-ball color pipeline engine. Expands the vanilla 4-to-6 color system to 11 full colors (adding Orange, Navy, Cyan, Black, Cream), managing color pools, palettes, and powerups. |
| `zumacustommap.dll` | `src/zumacustommap.dll.c` | `.zcm` | `zcm_AdjustCount`, `zcm_PickGauntletLevel`, `zcm_GetSrcId` | Gauntlet custom map extender. Enables arbitrary user-created maps in Gauntlet mode beyond the vanilla set. |
| `zumacplxcredit.dll` | `src/zumacplxcredit.dll.c` | `.zcc` | `ZCC_GetCreditsTable`, `ZCC_PreDrawCreditLine`, `ZCC_OnMouseDown` | Developer credits screen mod. Adds extended credits entries (entries 39–41 including an interactive GitHub button), intercepts the credits draw loop, and preserves calling conventions. |
| `zumatestingkit.dll` | `src/zumatestingkit.dll.c` | `.ztk` | `ZTK_IsActive`, `ZTK_OnUserDialogInit`, `ZTK_DrawHelpScreen` | Developer testing kit & Secret Temple 5. Provides dev HUD, middle-click score differential popup, stage selector, unlock cheat, and Secret Temple 5 gauntlet doors. |
| `zumadisplay.dll` | `src/zumadisplay.dll.c` | `.zres` | `ZDISP_IsActive`, `ZDISP_ToggleFullscreen`, `ZDISP_ScreenToGameCoords`, `ZDISP_GameToScreenCoords`, `ZDISP_DrawHappyEnding` | Display & window driver. DirectDraw windowed mode initialization (DDSCL_NORMAL), F11 & Alt+Enter borderless fullscreen toggle, PrimarySurface::Blt letterbox fit blit hook, ScreenToClient/ClientToScreen remapping, outscreen stone border rendering, and filesystem redirection hook. |
| `zumareshandler.dll` | `src/zumareshandler.dll.c` | `.zdata` (`.zldr`) | `ZRH_IsActive`, `ZRH_ScreenToGameCoords`, `ZRH_GameToScreenCoords`, `ZRH_IsFullscreen`, `ZRH_ApplyPatches` | Resolution & UI layout patcher. Applies dynamic AOB memory scanning and layout adjustments across 20+ screens, modal dialog universal centering VTable hook (`SetupDialog`), gameplay board clip rect expansion, and stone menubar HUD margin synchronization. |

---

## Architecture Notes

### Separation of Concerns: Display Driver vs UI Layout Patcher
In v0.5.0, resolution management is decoupled into two specialized modules:
- **`zumadisplay.dll`**: Low-level window and DirectDraw interface driver. Manages window messages, fullscreen state, primary surface stretch blits, coordinate transformation mathematics, and filesystem redirection.
- **`zumareshandler.dll`**: Engine layout patcher. Modifies screen coordinates in engine memory, expands clip rects, centers dialogs, and repositions in-game HUD elements.

### Separation of Concerns: Backgrounds vs Multi-Layer Sprites
WebP animation rendering is decoupled into:
- **`zumawebp.dll`**: Level background animation (`bg.webp`), native 1:1 scale decoding, and static asset interception.
- **`zumasprite.dll`**: Multi-layer sprite playback across sprite layers 0..4, `LevelDesc` coordinate matching, and alpha transparency blending.

### Build Variants
- **`build_full.bat`** — Compiles all 10 sidecars, applies all binary PE patches, generates assets, and verifies PE structural integrity.
- **`build_lite.bat`** — Compiles core sidecars only (`zumadllchecker`, `zumacustommap`, `zumacplxcredit`, `zumatestingkit`).

### Compiler Support
- Primary: **MinGW32 GCC** (`gcc -m32 -O2 -s -shared -static-libgcc`)
- Fallback: **Zig CC** (`python -m ziglang cc -target x86-windows-gnu -O2 -s -shared`)
