# Changelog

All notable changes to the **ZuCompleluxe** framework will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

---

## [0.5.0] - 2026-10-22

### Added

- **Arbitrary Custom Resolution Engine (`zumareshandler.dll` & `.zres` PE section)**:
  - Replaced the old fixed-size `zumacustomres.dll` / `zumaresconfig.dll` approach with a fully dynamic resolution handler, `zumareshandler.dll`, compiled as a sidecar and injected via a new `.zres` PE section.
  - Accepts any target resolution ≥ 480×320 (no upper limit), passed as `-W <width> -H <height>` to `build_full.bat` or interactively via the prompt at build time.
  - Scales all UI coordinates, fonts, and gameplay viewports uniformly using letterboxed aspect-ratio fit: `scale = min(W/640, H/480)`, with pixel-exact `X_offset = (W - content_w) / 2` and `Y_offset = (H - content_h) / 2` margins.
  - Fully repositions every screen: `LoadingScreen`, `TitleScreen`, `MainMenu`, `AdventureMap`, `PracticeScreen` (Gauntlet), `UserDialog`, `OptionsScreen`, `HelpScreen`, `InGameHUD` (Board + Menubar), `CreditsScreen`, `CompletionScreen`.
  - All 100+ coordinate patch sites resolved via AOB signature scanning at runtime — zero hardcoded virtual addresses in `zumareshandler.dll`.
  - `ZRH_Init`, `ZRH_GetScale`, `ZRH_Resize` exports for external sidecar interop.

- **Borderless Fullscreen Mode & F11 Toggle**:
  - `zumareshandler.dll` subclasses the game HWND via `SetWindowLongPtrA` to intercept `WM_KEYDOWN`.
  - Pressing **F11** (or **Alt+Enter**) calls `ToggleFullscreen()`: toggles between windowed and borderless fullscreen at runtime without restarting the game.
  - Fullscreen applies `SetWindowLongPtrA(GWL_STYLE, WS_POPUP)`, moves the window to `(0,0)` with the full monitor dimensions via `GetSystemMetrics`, and patches the `ZumaApp` fullscreen flag and DirectDraw cooperative-level flag in memory.
  - A `PrimarySurface::Blt` hook performs a letterboxed `fit-to-screen` stretch blit from the game surface to the actual monitor, with `ClearFullscreenBorders` filling pillarbox/letterbox margins with solid black.
  - Hooked `ScreenToClient` and `ClientToScreen` transparently remap all mouse coordinates through the letterbox transform, so cursor tracking, button hit-testing, and projectile aiming remain pixel-perfect in fullscreen.

- **Outscreen Border Renderer** (`outscreen_data.h` + `zumareshandler.dll`):
  - In non-fullscreen windowed mode with pillarbox/letterbox margins, or in Menu/Credits/HelpScreen fullscreen mode, the out-of-content areas are filled with a tiling `outscreen.jpg` brick texture (160×160 px) instead of solid black.
  - Brick texture is embedded directly as a C array in `src/outscreen_data.h` (committed to the repo) and reconstructed as an in-memory `PopCap MemoryImage` at runtime — no dependency on the game's asset filesystem.

- **Smart In-Game Stone Menubar Generator** (`builder/patch_menubar.py`):
  - Synthesizes `menubar.jpg` and `_menubar.gif` (alpha mask) for any arbitrary target resolution from reference tile assets stored in `assets/media/`.
  - **Design constraint**: The 5 HUD compartments (Lives, Stage/Level, Score, Zuma Bar, Menu) are always rendered at native `1:1` unscaled size; only the bridge segments between them are stretched or trimmed.
  - At narrow widths (≈ 480 px), bridge tile alpha is smoothstep-blended to zero so seams vanish gracefully.
  - Menubar margins (`top`, `bottom`, `left`, `right`) are correspondingly patched in `Zuma.exe` via AOB using `MenubarMarginTop`, `MenubarMarginBottom`, `MenubarMarginLeft`, `MenubarMarginRight` signatures.
  - Exposes `calc_hud_coords(w)` for synchronizing HUD element positions with `zumareshandler.dll` coordinate patches.
  - CLI: `python builder/patch_menubar.py <zuma_dir> --width <W> --height <H>`.

- **`HappyEnding` Fit-To-Viewport Hook** (`zumareshandler.dll`):
  - The `happy ending` credits image (`happyending.jpg`) is drawn via a hooked `DrawImage` call that automatically fits and centers the image in the current content viewport, using the same outscreen tiling border fill on side margins — consistent with all other full-page screens.

- **Credits Screen Seamless Loop Fix** (`zumareshandler.dll`):
  - `CreditsScrollStartY` and `CreditsScrollResetY` patches replace the vanilla hardcoded reset Y value of `520` with `TARGET_H + 20`, so the credits scroll smoothly from below the actual screen edge and loop without pop-in at any resolution.

- **Floating Score Text Cursor Fix in Fullscreen** (`zumareshandler.dll`):
  - Middle-click floating score text (`+<diff>`) in `zumatestingkit.dll` was appearing offset from the cursor in fullscreen mode. The hooked `ScreenToClient` in `zumareshandler.dll` corrects the coordinate transform, so the floating text always spawns exactly at the cursor position regardless of resolution or fullscreen state.

- **New 8th Sidecar DLL: `zumareshandler.dll`**:
  - Now compiled as the 8th sidecar (`FILE 8/8`) by `build_full.bat`, injected into `Zuma.exe` via `.zres` section (VA `0x00594000`, `[RX]`).
  - `build_full.bat` now accepts `-w <width>` / `--width <width>` and `-h <height>` / `--height <height>` CLI arguments (or interactive prompt at build time).
  - `builder/patch_customres.py` injects `.zres` and orchestrates AOB patches for all resolution-sensitive sites.
  - `builder/patch_customres_assets.py` generates all scaled high-resolution UI assets (`imagescustomres/` directory) via Bicubic interpolation.

- **`assets/media/` Menubar Tile Set** (committed to repo):
  - 22 reference tile images (`menubar_bridge_*.png`, `menubar_tile_*.png`, `_menubar_bridge_*.png`, `_menubar_tile_*.png`) and `outscreen.jpg` committed under `assets/media/` as source masters for the menubar generator and outscreen renderer.

- **New documentation**:
  - `docs/credits_system.md`: Cave A/B/C architecture, `__thiscall` crash fix, credits loop fix, GitHub button fullscreen, extended credits entries.
  - `docs/sidecar_dll_overview.md`: Complete table of all 8 sidecars — name, source, PE section, key exports, purpose.
  - `docs/repositioning_and_coordinate_spaces.md`: Exhaustive guide to coordinate space separations, child widget parenting rules, `SX_VAL` / `SY_VAL` / `SDIM_VAL` / `PARENT_LOCAL_*` macro system.
  - `docs/unique_attributes_and_signatures.md`: Full AOB signature catalog (fully in English, updated for `zumareshandler.dll`).

### Fixed

- **Cave C Access Violation (`0xc0000005` at `0x00592082`)** (`builder/patch_zccredit.py`):
  - `Widget::MouseDown` uses `__thiscall` (game engine passes `this` in `ecx`). The C `__cdecl` call to `ZCC_OnMouseDown` clobbered `ecx` and `edx`. The vanilla fallback `mov byte ptr [ecx+0x1f], 1` then wrote to a corrupted address.
  - Fix: Cave C now emits `push ecx` / `push edx` before the call and `pop edx` / `pop ecx` after, with stack argument offsets adjusted for the two saved registers. Crash at `0x00592082` fully resolved.

- **GitHub Button Unresponsive in Fullscreen** (`src/zumacplxcredit.dll.c`):
  - `open_github_url_()` now retrieves the game HWND via `FindWindowA("MainWindow", NULL)`, passes it to `ShellExecuteA`, and immediately calls `ShowWindow(hwnd, SW_MINIMIZE)` to iconify the fullscreen DirectDraw surface, bringing the browser to the foreground.

- **Credits Pop-In on Loop** (`src/zumareshandler.dll.c`):
  - `CreditsScrollResetY` AOB patch replaces the hardcoded `520` reset threshold with `TARGET_H + 20`, eliminating the abrupt appearance of the credits title at the wrong Y on loop restart.

- **All Coordinate Repositioning in Fullscreen**:
  - Score popup, button hit boxes, mouse cursor conversion, dialog centering, and all HUD elements now correctly account for the letterbox offset when in borderless fullscreen mode.

### Changed

- **`zumareshandler.dll` replaces `zumacustomres.dll` / `zumaresconfig.dll`**:
  - `src/zumacustomres.dll.c` removed from the repository (`git rm`). `src/zumareshandler.dll.c` is the canonical source going forward.
  - `.gitignore` updated to exclude the entire `modules/` directory (compiled build output).
  - `build_full.bat` purge list updated to remove the stale `zumacustomres.dll` entry.
  - `builder/patch_menubar.py` rewritten to remove all hardcoded local paths; now fully CLI-driven with `argparse`.
  - All documentation updated to use `zumareshandler.dll` consistently.

- **Total sidecar count: 7 → 8**:
  - `build_full.bat` compile sequence now ends with `FILE 8/8: zumareshandler.dll`.
  - `zumadllchecker.dll` diagnostic table updated to display all 8 modules.

---

## [0.4.2] - 2026-10-19

### Added
- **1-Click Universal Target Folder Patcher & Adaptive Game Discovery**:
  - Patcher now accepts any target Zuma Deluxe installation directory directly (via CLI argument, drag-and-drop, or native Windows folder picker).
  - Implemented `builder/find_target_exe.py` to adaptively discover valid game executables across various distributor packagings (`Zuma.exe`, `popcapgame1.exe`, etc.) with zero hardcoded paths.
  - Implemented `builder/ensure_unpacked.py` with automatic, ephemeral UPX decompression during build time, creating a clean baseline for analysis while leaving zero clutter.
  - Implemented Single-Backup Architecture (`modules\bak\Zuma.exe`) guaranteeing strict idempotency and zero duplicate backup proliferation across repeated patch runs.
  - Unified local tooling convention: isolated internal helper binaries under `builder/.tools/` with automatic ignore patterns.

### Fixed
- **PE Import Directory & GameHouse Retail DRM Protection (`builder/patch_imports.py`)**:
  - Fixed `DataDirectory[12]` (IAT) bounds calculation that previously spanned 570 KB across `.rdata`, `.data`, `.rsrc`, and `GARR` sections.
  - Preserved original IAT bounds when present (`RVA=0xFE000, Size=0x398`) and strictly confined dynamic fallback calculations within `.rdata`.
  - Prevented Windows PE Loader from marking the GameHouse DRM `GARR` section as `PAGE_READONLY`, eliminating the fatal `0xC0000005` Access Violation crash in `zumares.dll` (`0x100032B0: xor byte ptr [eax], 0x83`).
- **Engine Spatial Hash Priority Overflow Crash (`0x00401EEA`)**:
  - Injected in-place assembly clamping (`cmp eax, 4; jbe .ok; push 4; pop eax`) into engine subroutines `STAGE2_SPATIAL_ADD1` (`0x00401EA0`) and `STAGE2_SPATIAL_ADD2` (`0x00401ED0`).
  - Clamped track waypoints with `priority >= 5` in `zumaextrapath.dll` (`curv_load`), preventing out-of-bounds layer bucket indexing and fatal memory corruption when balls approach the skull pit on multi-path maps (e.g. `tripleserpent-3.dat`).
- **Developer Middle-Click Cheat in Survival Mode (`src/zumatestingkit.dll.c`)**:
  - Dynamically resolved `CurveMgr::DestroyAll` (`0x00411310`) via runtime AOB signature scanning (`53 8B D9 8B 43 30 85 C0 57 75 04 33 FF EB 02 8B 38 3B 7B 30`).
  - Added an active curve iteration loop specifically for Survival mode (`mIsSurvival != 0`), bypassing vanilla engine jumps to detonate all balls instantly on middle-click.
- **Floating Score Text Color (`src/zumatestingkit.dll.c`)**:
  - Updated middle-click floating score text color in `ZTK_UpdateDevCheat` from dev cyan (`0x00E5FF`) to authentic combo yellow (`0xFFFF00` / RGB 255, 255, 0).
- **11-Color Cream Progression in Gauntlet Mode (`src/zumaextracolor.dll.c`)**:
  - Corrected 0-based sublevel threshold logic (`sub >= 7 ? 11 : 10`) in `ZEC_NumColors`, properly unlocking the 11th ball color (Cream) starting at Sun God 8.
- **Scope-Based Button Draw Wrapper & State Integrity (`src/zumatestingkit.dll.c`)**:
  - Replaced persistent image swapping with a non-destructive scope-based wrapper around `ButtonWidget::Draw`.
  - Removed reliance on global dialog pointers and hardcoded buffer addresses (`0x0054802c`), using dynamic button validation (`*(dialog+0x120/0x124) == btn`) and safe virtual memory queries.
- **Honest Distributor & Mod Metadata Detection (`src/zumadllchecker.dll.c`)**:
  - Prioritized explicit `launch.ini [Main] RealArcade=Yes` and `partner.xml` markers over guessed substrings.
  - Clearly separated distributor claims from mod expansion labels, displaying `(detected)` tags for inferred data.

## [0.4.1.1] - 2026-10-19

### Fixed
- **`levels.xml` Stage Color Progression Differentiation**:
  - Differentiated stage color progression logic in `builder/patch_assets.py` between Full and Lite editions.
  - **Lite Edition Progression**: Adjusted stages 4–13 to adhere strictly to the vanilla PopCap 6-color engine boundary (Stage 1–3: 4 colors; Stage 4–6: 5 colors; Stage 7–13: 6 colors), preventing out-of-bounds palette crashes caused by attempts to spawn colors beyond vanilla limits without `zumaextracolor.dll`.
  - **Full Edition Progression**: Preserved custom 11-color palette progression powered by `zumaextracolor.dll` (Stage 1–3: 4 colors; Stage 4–6: 6 colors; Stage 7–9: 8 colors; Stage 10–12: 10 colors; Stage 13: 11 colors).
  - Updated `build_lite.bat` to pass `--lite` flag to `builder/patch_assets.py`, and added directory name suffix matching (`-lite`) for automated workspace detection.
- **Diagnostic Checker & Script Version Alignment**:
  - Synchronized `ZUCOMPLELUXE_VERSION` define and diagnostic window titles to `v0.4.1.1` in `src/zumadllchecker.dll.c`.
  - Updated builder banners and logging messages in `build_full.bat` and `build_lite.bat`.

## [0.4.1] - 2026-10-19

### Added
- **Zero-Dependency Toolchain Bootstrap (`builder/bootstrap.bat`)**:
  - Unified toolchain engine shared across Full and Lite editions.
  - Automatic detection and portable fallback to embedded Python 3.11.9 amd64 with built-in cryptographic SHA-256 integrity verification.
  - Automated pip bootstrapping and package pinning (`builder/requirements.txt`: capstone, numpy, packaging, pefile, pillow, ziglang).
  - Multi-tier 32-bit compiler probing (`builder/probe_compiler.py`) with kernel-level GUI error dialog suppression (`SetErrorMode(0x8003)`).
  - Universal Zig cross-compiler fallback targeting `x86-windows-gnu` for clean machines without native MinGW.
- **Git CRLF Line Ending Enforcement (`.gitattributes`)**:
  - Mandated `eol=crlf` for all `.bat` and `.cmd` files to ensure stability across git checkouts and zip releases.

### Fixed
- **Missing Python Module Crashes**:
  - Resolved `ModuleNotFoundError: No module named 'numpy'` by enforcing prioritized dependency verification before asset generation.
- **Batch Parenthesis Syntax Error**:
  - Eliminated cmd.exe parenthesized block parse crashes (`. was unexpected at this time`).
- **Export Symbol Name Preservation**:
  - Added strict PE export verification via `pefile` to validate exact undecorated symbols across all sidecar DLLs.
- **Testing Kit Tutorial Screen & Asset Optimization (`src/zumatestingkit.dll.c` & `builder/patch_assets.py`)**:
  - Bound tutorial screen ball display directly to vanilla PopCap ball textures (`IMAGE_RED_BALL` .. `IMAGE_PURPLE_BALL`) via `ResourceManager` with global engine pointer fallbacks, rendered dynamically with 90° CCW rotation via native `Graphics::DrawImageRotatedF` (`0x00450740`).
  - Rendered mode titles (`ADVENTURE MODE`, `GAUNTLET MODE`, `MAIN MENU`) dynamically using native `CancunFloat14` font, eliminating obsolete `tut_ball_*.gif` and `tut_title_*.gif` bitmap dependencies.
  - Removed all `os.remove` file deletions from `builder/patch_assets.py`, ensuring zero-touch non-destructive behavior across game directories.

## [0.4.0.1] - 2026-10-18

### Fixed
- **Asset Patcher Re-patch & Replace (`builder/patch_assets.py`)**:
  - Modified asset pipeline to always load pristine original assets from `modules\bak\` (`baDotz.gif`, `resources.xml`, `levels.xml`) and re-synthesize/overwrite target files instead of skipping when files already exist.
  - Ensured `DialogButtonLocked.jpg` and `_Dialogbuttonlocked.gif` are always regenerated from their respective base assets and replaced deterministically.

## [0.4.0] - 2026-10-18

### Added
- **7-Sidecar Modular Architecture & `modules\` Subdirectory Isolation**:
  - Expanded the framework from 3 root DLLs to 7 specialized, single-responsibility DLLs isolated inside the `modules\` subdirectory (1 mandatory gatekeeper + 6 optional feature sidecars):
    1. `modules\zumadllchecker.dll` (`.zldr` section): **Mandatory Pre-Launch Gatekeeper & Dependency Checker**.
    2. `modules\zumawebp.dll` (`.anim` section): Animated WebP background and multi-layer sprite engine.
    3. `modules\zumaextrapath.dll` (`.zep` & `.zep2` sections): Up to 10 simultaneous ball paths (`curve4`..`curve10`), 10-hole `HoleMgr`, and priority-aware skull rendering.
    4. `modules\zumaextracolor.dll` (`.zcol` section): 11-color ball expansion, dynamic Adventure/Gauntlet color progression, and PopCap resource tree extraction.
    5. `modules\zumacustommap.dll` (`.zcm` section): Gauntlet Custom Map expansion, unreferenced `levels.xml` map discovery, custom `<Gauntlet>` XML support, and 4-tier rank progression.
    6. `modules\zumacplxcredit.dll` (`.zcc` section): Dedicated Developer Credits sidecar (decoupled from `zumaextrapath.dll`) with interactive `GitHub` stone button.
    7. `modules\zumatestingkit.dll` (`.ztk` section): Conditional Developer Testing Kit (`DevTester` virtual profile) activated via `zumatest.log`.
- **Lite Edition 1-Click Builder (`build_lite.bat`) & Dynamic Neutralization**:
  - Added dedicated `build_lite.bat` pipeline for users desiring core gameplay additions without heavy sidecars (`zumawebp.dll`, `zumaextrapath.dll`, `zumaextracolor.dll`).
  - Automatically compiles and deploys the 4 core modules (`zumadllchecker.dll` with `-DZUCOMPLELUXE_LITE=1`, `zumacustommap.dll`, `zumacplxcredit.dll`, `zumatestingkit.dll`), while purging excluded sidecars from `modules\`.
  - In Lite Edition, `zumadllchecker.dll` displays `ZuCompleluxe v0.4 Lite`, informs users of the limited core mod scope via bottom notes, and marks omitted sidecars as `[DISABLED]`.
  - Added `DisableLiteExcludedModules()` inside `src/zumadllchecker.dll.c`: upon pressing **Run**, actively neutralizes excluded DLL paths in `.zldr` memory so that `LoadLibraryA` is never invoked and excluded DLLs are completely ignored even if manually copied into `modules\`.
- **Mandatory Pre-Launch Gatekeeper & Dependency Checker (`zumadllchecker.dll` & `builder/patch_imports.py`)**:
  - **Hard Gatekeeper Enforcement in `.zldr` (`0x0058C000`)**: If `modules\zumadllchecker.dll` is missing, corrupt, or fails to export `ZDC_RunChecker`, `.zldr` displays a modal error dialog and immediately aborts via `ExitProcess(1)`.
  - Dynamically queries `Zuma.exe`'s Win32 Version Resource (`GetFileVersionInfoA` / `VerQueryValueA`) with zero hardcoded game strings.
  - Classic adaptive Win32 dialog with dependency table (`[OK] Required`, `[OK] Present`, `[MISSING]`) and automatic Windows Light/Dark mode theming (`AppsUseLightTheme` + DWM Immersive Dark Mode titlebar).
- **100% Independent & Optional Feature Sidecars (Zero-Dependency Graceful Degradation)**:
  - Dynamic Runtime Sidecar Loader (`.zldr` RX section @ `0x0058C000`) terminates `DataDirectory[1]` immediately after vanilla DLL imports and dynamically probes `modules\` via `LoadLibraryA`.
  - Comprehensive per-hook IAT null-checking with vanilla fallbacks across `.zcol`, `.anim`, `.zep2`, `.zcm`, `.zcc`, and `.ztk`.
- **Gauntlet Custom Map Sidecar (`zumacustommap.dll` & `builder/patch_custommap.py`)**.
- **Developer Testing Kit Sidecar (`zumatestingkit.dll` & `builder/patch_testingkit.py`)** with DevTester virtual profile, Secret Temple 5 / Door 5 (Stage 13: "The Void"), Middle Mouse Button instant-win cheat, and custom DevTester Guide.
- **Standalone Developer Credits Sidecar (`zumacplxcredit.dll` & `builder/patch_zccredit.py`)** with interactive 3-state GitHub stone button.
- **Direct Installation Folder Patcher & Automated Asset Synthesis (`patch_assets.py`)**.

### Fixed
- Off-by-3 jump displacement crash in `.zcol` image getter thunks (`0x0058D083`).
- Off-by-1 jump displacement in `.zcol` Adventure color clamp loop.
- Off-by-1 jump displacement in `.zcc` Credits table fallback (Cave A).
- Missing skulls when `zumaextrapath.dll` is removed (Cave M/L restoration).
- Stage 13 banner occlusion & Temple 5 alpha mask (`0x0043653A` Hook Site O).
- Play button launch dispatch for Stage 13 / Door 5 (`0x004334C0` Hook Site P).

---

## [0.3.0.3] - 2026-10-16

### Added
- **Priority-Aware Skull (Hole) Rendering Subsystem**.
- **Dynamic Patcher Site Expansion**: 59 → 63 resolved sites.
- **Sidecar Hole Storage Expansion**: `ZepHoleData` expanded to 32 entries across 16 round-robin instances.

### Fixed
- **Credits Screen HoleMgr Buffer Overflow Crash (`0x004017A8`)**: Expanded `CreditsScreen` internal `HoleMgr` heap allocation from `0x12C` (300 B) to `0x308` (776 B) to match the 10-hole constructor.

---

## [0.3.0.2] - 2026-10-16

### Added
- Adaptive executable staging in `build.bat`: accepts both direct `.exe` path and parent directory.
- Polite compatibility advisory & centralized failure handling in `build.bat`.

### Changed
- Eliminated rigid upfront byte-size and hash gatekeeping; builder attempts AOB patching on any valid PE.
- Eliminated hardcoded sibling directory sniffing.

---

## [0.3.0.1] - 2026-10-15

### Fixed
- **Strict `levels.xml` Asset Resolution in `zumawebp.dll`**: Eliminated automatic folder-to-`bg.webp` redirection; WebP only loads when explicitly declared in `levels.xml`.

---

## [0.3.0] - 2026-10-15

### Added
- **Dynamic AOB & Capstone Structural Signature Resolver (`site_resolver.py`)**: Resolves all 59 engine sites dynamically. Zero hardcoded virtual addresses.
- **Dynamic Engine Config v2 (`.zdata` @ +0x400)**: 52-byte runtime config passing engine RVAs and `max_holes=10`.
- **10-Hole Skull & Multi-Path Subsystem**: Full visual rendering and independent mouth-opening for all 10 paths.
- **5-Gate Strict Acceptance Test Suite (`test_aob_scan.py`)**.

### Fixed
- Definitive resolution of Ball waypoint crash (PageHeap UAF / Out-of-Bounds).
- Multi-curve loop clamping (`TreasurePoint`, `DescReset`) via pure RX cave in `.zep2`.
- Multi-skull visual bug (missing skulls on path 9 & 10).

---

## [0.2.0] - 2026-10-14

### Added
- **Dedicated 11-Color Sidecar (`zumaextracolor.dll`)** with dynamic ball color progression, explicit `colors="X"` XML override, and runtime `std::map` resource tree walker.
- **Pure RX `.zcol` Trampoline Architecture**: Zero W+X code caves, zero `.text` padding abuse.
- **PE Security & Integrity Audit Tool (`verify_pe.py`)**.

### Removed
- Legacy monolithic patcher `builder/build_mod_exe.py`.
- Obsolete `src/zumares.dll.helper.c` and `src/zumares.dll.def`.

---

## [0.1.1] - 2026-10-14

### Added
- Smart WebP asset resolution with extensionless XML reference support.
- Format priority hierarchy: WebP > PNG > JPG > GIF with seamless fallback.

### Changed
- Relaxed string length constraints in `Anim_LoadImage` for short asset names.
- Removed hardcoded extension filtering in level memory scanner.

---

## [0.1.0] - 2026-10-13

Initial milestone release establishing the core binary modification framework engineered to power the upcoming **Zuma Compleluxe** total conversion mod.

### Added
- **Multi-Curve Architecture**: Full support for up to 10 simultaneous ball paths per level.
- **Dynamic Skull Hole Subsystem**: Expanded `HoleMgr` heap layout to `0x308` bytes (10 inline `Hole` objects).
- **11-Color Ball Extension**: Custom palette definitions in `levels.xml`.
- **Animated WebP Backgrounds & Multi-Layer Sprites** (`zumawebp.dll`).
- **Automated Build Pipeline** (`build_binary.bat`, `builder/patch_*.py`).
- **Comprehensive Technical Documentation** in `docs/`.
- **Production Silent Mode**: All sidecar DLLs default to silent operation.
