# Changelog

All notable changes to the **ZuCompleluxe** framework will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

---

## [0.5.0] - 2026-10-22

### Added

- **Arbitrary Custom Resolution Engine (`zumareshandler.dll` & `.zres` PE section)**:
  - Dynamic resolution handler `zumareshandler.dll` injected via new `.zres` PE section, supporting any target resolution ≥ 480×320 (no upper ceiling). Configured via `-w <width> -h <height>` flags in `build_full.bat` or interactively at build time.
  - Scales all UI coordinates, fonts, and gameplay viewports uniformly using letterboxed aspect-ratio fit: `scale = min(W/640, H/480)`, with pixel-exact `X_offset = (W - content_w) / 2` and `Y_offset = (H - content_h) / 2` margins.
  - Fully repositions every screen: `LoadingScreen`, `TitleScreen`, `MainMenu`, `AdventureMap`, `PracticeScreen` (Gauntlet), `UserDialog`, `OptionsScreen`, `HelpScreen`, `InGameHUD` (Board + Menubar), `CreditsScreen`, and `CompletionScreen`.
  - All 100+ coordinate patch sites resolved via dynamic AOB signature scanning at runtime — zero hardcoded virtual addresses in `zumareshandler.dll`.
  - Exports `ZRH_Init`, `ZRH_GetScale`, `ZRH_Resize` for external sidecar interop.

- **Borderless Fullscreen Mode & F11 Toggle (`zumareshandler.dll`)**:
  - `zumareshandler.dll` subclasses the game window (`GWL_WNDPROC`) to intercept `WM_KEYDOWN`.
  - Pressing **F11** (or **Alt+Enter**) calls `ToggleFullscreen()`: toggles between windowed and borderless fullscreen on-the-fly without restarting the game.
  - In fullscreen, applies `WS_POPUP`, spans `(0,0)` across full display dimensions via `GetSystemMetrics`, and synchronizes `ZumaApp` and DirectDraw cooperative flags in memory.
  - A hooked `PrimarySurface::Blt` executes a letterboxed `fit-to-screen` stretch blit to the physical monitor, while `ClearFullscreenBorders` fills pillarbox/letterbox margins with solid black.
  - Hooked `ScreenToClient` and `ClientToScreen` transparently remap all cursor coordinates through the letterbox transform, ensuring aiming, button hit-testing, and score popups remain pixel-accurate in fullscreen.

- **Outscreen Brick Border Renderer (`outscreen_data.h` & `zumareshandler.dll`)**:
  - In windowed letterbox/pillarbox margins or menu/credits screens, out-of-content areas are rendered with a seamless 160×160 px tiling brick texture (`outscreen.jpg`).
  - Embedded as a C array in `src/outscreen_data.h` and instantiated as an in-memory `PopCap MemoryImage` at runtime, completely eliminating external filesystem dependencies.

- **Smart In-Game Stone Menubar Generator (`builder/patch_menubar.py`)**:
  - Synthesizes `menubar.jpg` and `_menubar.gif` for any arbitrary target width from master tile assets in `assets/media/`.
  - Preserves the 5 HUD compartments (Lives, Stage/Level, Score, Zuma Bar, Menu) at native `1:1` unscaled size (`zero gepeng`); only bridge filler segments are stretched or trimmed. Bridge alpha smoothstep-blends to zero at narrow widths (≈ 480 px).
  - Dynamically patches menubar margins (`top`, `bottom`, `left`, `right`) in `Zuma.exe` via AOB and synchronizes HUD element positions via `calc_hud_coords(w)`.

- **`HappyEnding` Fit-To-Viewport Hook (`zumareshandler.dll`)**:
  - Intercepts `happyending.jpg` credits rendering to fit and center the graphic within the content viewport, applying tiling outscreen brick margins to match other full-screen sequences.

- **Dynamic Centering for Victory & Transition Screens (`zumareshandler.dll`)**:
  - Dynamically centers `Stage Complete` and `Temple Cleared` screens across any target resolution, maintaining consistent letterbox and outscreen border fill.

- **HelpScreen Multi-Page Layout Adaptation (`zumareshandler.dll` & `zumatestingkit.dll`)**:
  - Centers and scales How-To-Play instruction pages (w1, w2, w3), lower compartments, aiming target demo, and checkbox layout while preserving native 1:1 unscaled tutorial ball/mouse sprites (`tut_mouse_m`, `tut_ball_*`) and Cancun fonts.
  - Dynamically adapts the DevTester Guide two-column layout with responsive column centering (`col1_cx`, `col2_cx`) and interactive ball roll animations.

- **Diagnostic Checker UI Refinement (`zumadllchecker.dll`)**:
  - Highlighted `[OK] Required` badge in bold cyan (`#00E5FF`) in `zumadllchecker.dll`'s diagnostic window to visually distinguish the mandatory gatekeeper from optional sidecars.

- **New 8th Sidecar DLL: `zumareshandler.dll`**:
  - Compiled as the 8th sidecar (`FILE 8/8`) by `build_full.bat` and dynamically loaded via `.zres` PE section (VA `0x00594000`, `[RX]`).
  - `builder/patch_customres_assets.py` generates scaled high-resolution UI assets (`imagescustomres/`) via Bicubic interpolation.

- **New Technical Documentation**:
  - `docs/credits_system.md`: Cave A/B/C architecture, `__thiscall` calling convention analysis, loop fix, and fullscreen button routing.
  - `docs/sidecar_dll_overview.md`: Complete matrix of all 8 sidecars (names, sources, PE sections, key exports, purposes).
  - `docs/repositioning_and_coordinate_spaces.md`: Exhaustive guide to coordinate spaces, child parenting rules, and macro hierarchy (`SX_VAL` / `SY_VAL` / `SDIM_VAL` / `PARENT_LOCAL_*`).
  - `docs/unique_attributes_and_signatures.md`: Complete AOB signature catalog updated for `zumareshandler.dll`.

### Fixed

- **Animated WebP Canvas Stretching & Aspect Distortion (`src/zumawebp.dll.c`)**:
  - Fixed a critical regression where animated WebP backgrounds and sprites were stretched to fill destination dimensions (`dw, dh`), causing distorted aspect ratios in custom resolutions.
  - Rebuilt `blit()` to enforce native 1:1 pixel rendering (`apa adanya, tidak distretch`) bounded by `min(sw, dw)` and `min(sh, dh)` with clean edge clearing.
  - Implemented `find_sprite_webp_in_leveldesc` to accurately resolve sprite WebP files per layer from `LevelDesc` coordinates `(x, y)` and priority `k`, eliminating fallback to background animations.
  - Added multi-tier pixel sampling (`sample_pixels`) supporting opaque (`alpha == 0xFF`), semi-transparent (`alpha > 0`), and uniform grid sampling, ensuring blended WebP animations maintain frame synchronization.

- **Extra Paths 4..10 Ignoring Level Settings (`zumaextrapath.dll` & `builder/patch_extrapath_stage2.py`)**:
  - In vanilla Zuma, `LevelDesc` only provides 3 inline `CurveDesc` structures (`+0xAC`, `+0x128`, `+0x1A4`). Extra paths 4..10 (`curve_idx >= 3`) failed to receive curve properties declared in `levels.xml` (`settings="<id>"` such as ball speed, start position, repeat count, score thresholds, acceleration, and timers).
  - Implemented dynamic descriptor synchronization (`ZEP_SyncLevelDesc` / `zep_sync_level_desc_`), copying 96 bytes (`0x1C..0x7B`) of runtime settings from `CurveDesc[0]` (or level settings) into `extra_desc[k]` while preserving unique trajectory paths (`mPath`).
  - Injected Cave N (`va_advance_sync`) in section `.zep2` at `STAGE2_ADVANCE_SYNC` (`0x0042173B`) before the `Board::AdvanceLevel` curve loop, ensuring extra paths 4..10 always advance with identical speed and difficulty settings.

- **Multi-Curve Color Progression Desynchronization (`builder/patch_extracolor.py`)**:
  - Fixed an issue where `zumaextracolor.dll`'s `.zcol` color loop fell out of sync with `zumaextrapath.dll` on tracks with more than 3 curves.
  - Unified the `.zcol` color loop to walk all active curve descriptors, apply `ZEC_ApplyColors` across all curves, respect manual `levels.xml` color overrides (`[edi + 0xE4]`), and clamp Lite edition curves to `<= 6` colors without corrupting extra curve arrays.

- **Testing Kit Crash on Middle-Click Cheat with > 3 Paths (`src/zumatestingkit.dll.c`)**:
  - In vanilla Zuma, `[board + 0x68]` (`mActiveCurveMgrs`) points to `&board->mCurveMgr[0]` (3 curves). With `zumaextrapath.dll`, `[board + 0x68]` points to a dynamic heap array of up to 10 `CurveMgr*` pointers.
  - Accessing `[board + 0x5C + i*4]` for `i >= 3` was reading `[board + 0x68]` itself (the pointer array), treating it as a `CurveMgr` object and calling `CurveMgr::DestroyAll` on the array pointer, causing an immediate Access Violation crash (`0xC0000005` at `0x0041132A`).
  - Fixed the curve iteration loop to read from `active_curves[i]` (`*(void***)((char*)board + 0x68)`), properly destroying balls on all active curves (1..10) in Survival and Practice modes without crashes.

- **Testing Kit Floating Score Cursor Offset in Fullscreen & Custom Resolutions (`src/zumatestingkit.dll.c`)**:
  - Retrieved cursor position from widget manager coordinates (`wm->mX`, `wm->mY`) and mapped through `ZRH_ScreenToGameCoords`, ensuring `+<diff>` floating score text spawns squarely at the cursor in fullscreen and custom resolutions.

- **True Geometric Dialog Centering (`src/zumatestingkit.dll.c`)**:
  - Overrode PopCap's hardcoded vertical bias (`+210`) in `SetupDialog` to center modals symmetrically at `(screen_w - w)/2` and `(screen_h - h)/2`.

- **Board Clipping Rect & Starfield Y Bounds (`zumareshandler.dll`)**:
  - Vanilla `Board::Draw` hardcoded the clipping rectangle to `640x480`, prematurely clipping balls, particle effects, and frog projectiles when traveling beyond vanilla boundaries in widescreen. Patched `mClipRect` and starfield Y-bounds to span the full canvas (`TARGET_W x TARGET_H`).

- **Testing Kit `DialogButtonLocked` Texture & Button State Hardening (`src/zumatestingkit.dll.c`)**:
  - Hardened `UserDialog::ButtonListener` vtable signature scanning (`push 1; push 7; ... mov [esi + 0x58], vtable`), capturing active dialog and listbox handles on init to guarantee locked grayscale textures render reliably on `Rename`/`Delete` buttons when `DevTester` is selected.

- **Floating Score Boundary Clamp (`src/zumatestingkit.dll.c`)**:
  - Clamped middle-click floating score text coordinates to prevent upward-drifting score labels from clipping or vanishing when clicking near screen edges.

- **Cave C Access Violation (`0xc0000005` at `0x00592082`) in Developer Credits (`builder/patch_zccredit.py`)**:
  - `Widget::MouseDown` uses `__thiscall` (`ecx = this`). The C `__cdecl` call to `ZCC_OnMouseDown` clobbered `ecx` and `edx`. The vanilla fallback `mov byte ptr [ecx+0x1f], 1` then wrote to a corrupted address.
  - Fixed Cave C to emit `push ecx` / `push edx` before the call and `pop edx` / `pop ecx` after, with stack argument offsets adjusted for the two saved registers. Crash at `0x00592082` fully resolved.

- **GitHub Button Unresponsive in Fullscreen (`src/zumacplxcredit.dll.c`)**:
  - `open_github_url_()` now passes the game HWND to `ShellExecuteA` and calls `ShowWindow(hwnd, SW_MINIMIZE)` to iconify the fullscreen DirectDraw surface, bringing the browser to the foreground.

- **Credits Pop-In on Loop (`src/zumareshandler.dll.c`)**:
  - `CreditsScrollResetY` and `CreditsScrollStartY` AOB patches replace the vanilla hardcoded `520` threshold with `TARGET_H + 20`, eliminating abrupt credit title appearance on loop restart at any resolution.

- **Unified Sidecar Logging into `zumatest.log` (`src/zumareshandler.dll.c`)**:
  - Replaced standalone `zuma_reshandler.log` with unified logging into `zumatest.log`, aligning `zumareshandler.dll` with all other sidecars and adhering strictly to the framework's Production Silent Mode.

### Changed

- **Total Modular Sidecar Count: 7 → 10 (Decoupled Architecture)**:
  - Decoupled `zumareshandler.dll` into:
    - **`zumadisplay.dll`**: Low-level DirectDraw & window driver (`.zres`, F11 & Alt+Enter borderless fullscreen toggle, PrimarySurface::Blt fit-to-screen blit hook, ScreenToClient/ClientToScreen coordinate remapping, outscreen brick border rendering, and `CreateFileA` asset redirection).
    - **`zumareshandler.dll`**: Engine UI & coordinate layout patcher (dynamic AOB memory scanning and layout adjustments across 20+ screens, modal dialog universal centering VTable hook, gameplay board clip rect expansion, and stone menubar HUD margin synchronization).
  - Decoupled `zumawebp.dll` into:
    - **`zumawebp.dll`**: Animated WebP level background engine (`bg.webp` playback at native 1:1 aspect ratio) and PopCap ImageLib asset loader interceptor.
    - **`zumasprite.dll`**: Multi-layer animated sprite engine (layer 0..4 node traversal, `LevelDesc` coordinate matching, and alpha-preserving transparent playback).
  - `build_full.bat` compiles and deploys all 10 modules (`zumadllchecker.dll`, `zumawebp.dll`, `zumasprite.dll`, `zumaextrapath.dll`, `zumaextracolor.dll`, `zumacustommap.dll`, `zumacplxcredit.dll`, `zumatestingkit.dll`, `zumadisplay.dll`, `zumareshandler.dll`).
  - `zumadllchecker.dll` pre-launch diagnostic window dynamically displays status checks for all 10 sidecars in real time.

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
