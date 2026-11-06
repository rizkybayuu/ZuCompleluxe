# ZuCompleluxe (v0.6.1.2)

> **Version:** 0.6.1.2  
> **Target Game:** *Zuma Deluxe* v1.0.0.1 (GameHouse / PopCap / Regional PE Builds)  
> **Project Scope:** Core Engine Framework for the upcoming **Zuma Compleluxe** Mod  
> **Developer:** [Rizky Bayuu](https://github.com/rizkybayuu)  
> **License:** [MIT License](LICENSE.md)  
> **Changelog:** [CHANGELOG.md](CHANGELOG.md)

**ZuCompleluxe** is an advanced reverse-engineering and modding framework for *Zuma Deluxe* (v1.0.0.1). It modernizes the original 2003 PopCap engine through non-invasive runtime PE code caves, struct memory layout extensions, dynamic signature scanning (AOB + Capstone), automated asset synthesis, a mandatory pre-launch integrity gatekeeper (`zumadllchecker.dll`), and 10 modular, fully optional feature sidecar DLLs (11 total sidecars).

This framework represents the foundational engine layer (**v0.6.1.2**) engineered specifically to power **Zuma Compleluxe**—an upcoming, highly ambitious total conversion mod currently in active development.

> [!NOTE]
> **Repository Status:**  
> This Full Edition repository is currently maintained as **private** and will be released to the public simultaneously with the official launch of the **Zuma Compleluxe** mod. For the open-source, publicly accessible core edition, please see [ZuCompleluxe-lite](https://github.com/rizkybayuu/ZuCompleluxe-lite).

---

## Core Architecture & Engineering Philosophy

The framework is built upon four core reverse-engineering pillars:

### 1. `Zuma.exe`-Exclusive Binary Patching & `modules\` Isolation
Modifications are isolated cleanly from vanilla game files:
- **Exclusive Executable Modifications**: All engine modifications, hook stubs, and feature extensions are concentrated 100% within `Zuma.exe` through native PE section injection (`.zdata`, `.zldr`, `.zcol`, `.anim`, `.zep`, `.zep2`, `.zcm`, `.zcc`, `.ztk`, `.zprio`, `.zres`).
- **Dedicated `modules\` Subdirectory**: All 11 modular sidecar DLLs (`zumadllchecker.dll`, `zumawebpbg.dll`, `zumawebpsprite.dll`, `zumaextrapath.dll`, `zumaextracolor.dll`, `zumacustommap.dll`, `zumacplxcredit.dll`, `zumatestingkit.dll`, `zumadisplay.dll`, `zumareshandler.dll`, `zumapriolayer.dll`) are housed inside `modules\` to keep the root game directory clean, while original vanilla files are backed up automatically to `modules\bak\`.
- **Untouched Commercial Dependencies**: Third-party commercial retail dependencies—specifically `zumares.dll` (GameHouse DRM handshake and CRT startup decoder) and `bass.dll` (Un4seen audio engine)—remain 100% untouched vanilla.

### 2. Mandatory Gatekeeper (`zumadllchecker.dll`) & Pre-Launch Diagnostics
Unlike the 6 feature sidecars, `modules\zumadllchecker.dll` is a **strictly binding dependency**:
- **Hard Gatekeeper Enforcement in `.zldr` (`0x0058C000`)**: Before loading any optional feature modules or executing game code, `.zldr` enforces `modules\zumadllchecker.dll`. If `zumadllchecker.dll` is missing or fails to load, `Zuma.exe` displays a modal error dialog and immediately terminates via `ExitProcess(1)`.
- **Dynamic PE Version Metadata Extraction**: Reads `ProductName`, `CompanyName`, `FileVersion`, `SpecialBuild`, and `FileName` dynamically from `Zuma.exe`'s Win32 PE Version Resource (`VS_FIXEDFILEINFO` and `\VarFileInfo\Translation`) with zero hardcoded game strings.
- **Classic Adaptive Diagnostic Dialog**: Displays game metadata, patch version (`ZuCompleluxe v0.6.1.2`), developer link (**Rizky Bayuu** -> `https://github.com/rizkybayuu`), license (`MIT License`), and real-time presence checks for all 11 modules in `modules\`, adapting automatically to Windows Light/Dark mode (`AppsUseLightTheme` + DWM Immersive Dark Mode).

### 3. 100% Independent & Optional Feature Sidecars (Zero-Dependency Graceful Degradation)
Every feature sidecar DLL in ZuCompleluxe is completely optional and independent:
- **Dynamic Runtime Sidecar Loader (`.zldr` @ `0x0058C000`)**: `DataDirectory[1]` (Import Directory) is terminated immediately after the vanilla DLL descriptors so the Windows PE loader never aborts startup if optional feature sidecars are removed. At startup (after `zumadllchecker.dll` approval), `.zldr` dynamically loads present feature DLLs from `modules\` via `LoadLibraryA` and populates `.zdata` IAT slots via `GetProcAddress` before jumping to the original PopCap entry point (`0x00589000`).
- **Airtight Per-Hook IAT Fallbacks**: Every code cave across `.zcol`, `.anim`, `.zep2`, `.zcm`, `.zcc`, and `.ztk` performs a null-check on its `.zdata` IAT pointer before calling into any sidecar:
  - **Missing `zumaextracolor.dll`**: In-engine fallback copies all 36 vanilla ball/powerup `Image*` globals into `.zdata` lookup arrays and clamps Adventure/Gauntlet curves to `<= 6` colors.
  - **Missing `zumaextrapath.dll`**: Curves 4..10 are safely ignored (`<= 3` curves), and `STAGE2_HOLE_BG_END` (Cave M) + `STAGE2_STATIC_BOARD_DRAW` (Cave L) automatically restore the vanilla `FUN_00407250` hole drawing loop so skulls and glowing eye animations render normally.
  - **Missing `zumacustommap.dll`**: Gauntlet mode falls back to the 12 vanilla stages and standard level pickers.
  - **Missing `zumacplxcredit.dll`**: Credits roll falls back to the vanilla credit table (`0x00503A08` / `0x0054948C`) and standard fonts.
  - **Missing `zumatestingkit.dll`**: User profile dialog, stage unlocking, Gauntlet defaults, Help screen, and button rendering run as pure vanilla.
  - **Missing `zumawebpbg.dll` / `zumawebpsprite.dll`**: Image loader and sprite engine fall back directly to PopCap's built-in ImageLib (`.jpg`, `.png`, `.gif`).

### 4. Semantic Unique Attributes over Rigid Hardcoded Addresses (AOB Signature Scanning)
Legacy patches rely on brittle hardcoded virtual addresses that break across binary re-alignments and distributor releases. ZuCompleluxe replaces static address patching with **Dynamic AOB (Array of Bytes) & Capstone Structural Scanning**:
- **Semantic Instruction Fingerprinting**: The patcher scans raw `.text` opcodes using semantic instruction fingerprints (allocation calls with `push 0x12C`, register swap sequences, unique struct displacements such as `[esi + 0x5C]`, and opcode color divisors) rather than static addresses.
- **In-Place Unique Attribute Modification**:
  - Allocation capacity: `push 0x12C` (300 B) -> `push 0x308` (776 B)
  - Vector constructor bounds: `push 3` (`6A 03`) -> `push 10` (`6A 0A`)
  - Frog ball color divisor: `6` -> `11`
  - Sentinel descriptor status: default `mNumColors` set to `0` to discriminate explicit XML overrides from unassigned slots.
  - Loop redirection: Active and staging curve pointer arrays repointed to dynamic heap arrays.
- **Dynamic Runtime Config Injection (`.zdata` @ `+0x400`)**: Engine function RVAs (`Curve::Curve`, `CurveDesc`, `std::string::assign`, `Curve::Init`, `op_new`, `Graphics::DrawImage`, `Graphics::SetFont`, `Graphics::SetColor`, font pointers, `IMAGE_DIALOG_BUTTON`, `ZumaApp`, etc.) and buffer limits (`max_holes=10`) are resolved at build time and injected into `ZEP_EngineConfig` v3 in section `.zdata`.

---

## Key Features

- **Pre-Launch Module & Dependency Checker (`zumadllchecker.dll`)**:
  - Mandatory gatekeeper dialog executed prior to engine initialization.
  - Dynamically queries PE version resources (`Product`, `Publisher`, `Version`, `Special Build`, `Target File`) alongside `ZuCompleluxe v0.6.1.2` metadata, `MIT License` notice, and an interactive hyperlink to [Rizky Bayuu](https://github.com/rizkybayuu).
  - Verifies the status of all 11 sidecar modules inside `modules\` (`[OK] Required`, `[OK] Present`, `[MISSING]`) with `Run` and `Quit` controls.
- **1-Click Direct Installation Folder Patcher (`build_full.bat` & `build_lite.bat`)**:
  - Opens a modern Windows Explorer folder selection dialog (`builder/select_folder.ps1`) featuring a custom **"Patch Folder"** button (or accepts a target directory via CLI `build_full.bat "<path>" /yes`).
  - **Universal Multi-Binary Adaptivity**:
    - **Adaptive Executable Discovery**: Scans target folder for Zuma Deluxe executables (`*.exe` >= 300 KB with PopCap/Zuma `.rsrc` VersionInfo / `.rdata` signatures) if `Zuma.exe` is renamed (e.g. `Zuma800x600.exe`), with interactive choice dialog for multiple candidates.
    - **Automated UPX Decompression (`builder/ensure_unpacked.py`)**: Transparently detects UPX-compressed executables (`UPX0`/`UPX1`/`UPX!`), automatically bootstraps official pinned UPX v5.2.1 win64 (`builder/.tools/upx.exe`) with SHA-256 verification, and decompresses to a clean vanilla baseline PE. *(Note: Antivirus software may occasionally flag UPX decompressor binaries as heuristic false positives; `upx.exe` is fetched directly from official UPX releases with cryptographically validated SHA-256).*
    - **Dual-Backup Idempotency Architecture**: Automatically creates an untouched byte-exact backup (`modules\bak\<target>.orig`, strictly immutable and never overwritten) and plain baseline (`modules\bak\Zuma.base.exe`). Prevents corruption if the target binary is already patched, and migrates legacy backups (`Zuma.exe.bak` / `modules\bak\Zuma.exe`) automatically.
  - Automatically backs up vanilla files (`resources.xml`, `levels.xml`, `baDotz.gif`) into `modules\bak\`.
  - Automatically synthesizes all 30 extra ball/powerup GIF assets, extends `baDotz.gif` to 11 dots, generates locked button textures, deploys Secret Temple 5 (`advtemple5.jpg`, `_advtemple5.gif`, `advdoor5.jpg`) and DevTester HelpScreen media, and patches `resources.xml` and `levels.xml` via `builder/patch_assets.py`.
- **Gauntlet Custom Map Subsystem (`zumacustommap.dll` & `.zcm`)**:
  - Automatically discovers custom maps defined in `levels/levels.xml` outside of Adventure `StageProgression` (up to 256 custom maps) and adds them to the Gauntlet carousel.
  - Supports custom `<Gauntlet>` XML tags and preserves natural 4-tier rank progression (7 stages -> Eagle, 14 -> Jaguar, 21 -> Sun God).
- **Developer Testing Kit (`zumatestingkit.dll` & `.ztk`)**:
  - Activated exclusively when `zumatest.log` exists in the game folder; completely inert during normal play.
  - Injects a zero-disk-pollution virtual user profile **`DevTester`** directly beneath `(CREATE A NEW USER)` in `UserDialog`, rendered in glowing neon cyan-blue (`0x00E5FF`) alongside `"Welcome to Zuma, DevTester!"` on the Main Menu.
  - Unlocks all 12 Adventure stages and all Gauntlet maps (vanilla and custom) straight to **Sun God** rank via an in-memory MSVC 7.1 Dinkumware Red-Black Tree (`std::map<std::string, short>`).
  - Defaults Gauntlet selection for `DevTester` to **Random** map and **Practice** mode.
  - Visually locks `Rename` and `Delete` buttons with custom grayscale stone textures when `DevTester` is selected and displays a centered native PopCap warning dialog (`"ACTION NOT ALLOWED"`) if clicked.
  - **Secret Temple 5 (`advtemple5` + `_advtemple5.gif`) & Door 5 (`advdoor5`) (Stage 13: "The Void")**:
    - Unveils a secret 5th temple and doorway in Adventure mode MapScreen exclusively for `DevTester` (`zumatest.log`).
    - Layered strictly above `advtemple4` and beneath `advtemple1..3` with proper alpha mask transparency (`_advtemple5.gif`) and dynamic 50% opacity fog blending via `IMAGE_ADVMIDDLE`.
    - Features a 3-state doorway (Open/Black, Hover/Green with hand cursor, Clicked/Red with custom Stage 13 banner `"THE VOID: THE PLACE OF NO ENDING"`).
    - Selecting Door 5 safely maintains `[MapScreen + 0x1B8] = -1` in an isolated virtual state, completely avoiding vanilla out-of-bounds stack array crashes (`local_48`/`local_dc`).
    - Double-clicking Door 5 or pressing Play immediately launches Stage 13-1 (`space`).
  - **Middle Mouse Button (`VK_MBUTTON`) Instant Win Cheat**:
    - Pressing the Middle Mouse Button during gameplay as `DevTester` computes the exact score differential to fill the Zuma bar (`Board::IncScore`), spawns upward-floating cyan score text (`+<diff>`), triggers `mDestroyAll`, and invokes `Board::WinLevel` to clear the stage immediately.
  - **Custom DevTester Guide (`HelpScreen::Draw` Replacement @ `0x00437CA8`)**:
    - Replaces the standard How-To-Play screen when `DevTester` is active with a custom two-column + bottom section **DevTester Guide** (`helpfront_dev.jpg`, `helpback_dev.jpg`).
    - Showcases Adventure Mode (with glowing green-eyed `advtemple5_tut.jpg` preview), Gauntlet Mode (with native PopCap ball textures dynamically rotated 90° CCW via `Graphics::DrawImageRotatedF`), and the Middle Mouse Button Instant Win guide (`tut_mouse_m.jpg`).
- **Standalone Interactive Developer Credits (`zumacplxcredit.dll` & `.zcc`)**:
  - Appends custom developer credits at the bottom of the credits roll (`ZuCompleluxe Project` in scaled Native Alien font, `Developer`, `Rizky Bayuu "Lamp?x"`) with an interactive 3-state `GitHub` stone button (`DialogButton.jpg`) that opens the repository URL via `ShellExecuteA`.
- **Multi-Curve Architecture (Up to 10 Paths)**:
  - Bypasses the native 3-curve limitation (`curve`, `curve2`, `curve3`), providing scalable runtime support for up to 10 concurrent active ball curves (`curve4` through `curve10`) per level.
- **Dynamic Multi-Skull Subsystem (10 Holes) & Priority-Aware Rendering**:
  - Native physical hole allocation for up to 10 skulls with automatic multi-curve mouth-opening interpolation (`max` percentage across feeding curves).
  - Priority-aware layering (`Overlay [prio P] -> Skull [prio P] -> Balls [prio P]`) ensuring same-priority cutouts never occlude skulls while higher-priority cutouts cover lower-priority skulls naturally.
- **Official Handcrafted Extra Spheres Mode (High Quality GIFs)** *(New in v0.6.1)*:
  - Official handcrafted 11-ball sprite sheets (`baBallBlack.gif`, `baBallCream.gif`, `baBallCyan.gif`, `baBallNavy.gif`, `baBallOrange.gif`) authored in collaboration with **Jacob / JCB** ([JCB Game Studios](https://www.youtube.com/channel/UCBM_XH5JYb8zZi8RMLl6ysg)).
  - Automated row detection (`detect_dynamic_ball_rows`) in `builder/patch_assets.py` dynamically computes sprite sheet frame counts from actual image dimensions and alphagrid masks, preventing sprite stretching or animation artifacts.
  - Interactive selection during build: `--spheres=official` (Official Handcrafted GIFs, default) or `--spheres=legacy` (Algorithmic Palette LUT transformation).
- **Dynamic Widescreen Backdrop Auto-Centering & Outscreen Clipping (`zumareshandler.dll`)** *(New in v0.6.1)*:
  - Supports arbitrary custom backdrop dimensions (e.g. 1057x675 or 1200x675 full widescreen) for `loadingscreen.jpg`, `mmscreen.jpg`, and `gauntscreen.jpg`.
  - Dynamically calculates visible width and auto-shrinks tiling brick borders (`outscreen.jpg`): if the backdrop fills the full widescreen, outscreen margins shrink to 0 px.
  - Resolves PopCap widget clipping mask (`w[0x1B] = 0`), eliminating black voids on the right edge of stretched backdrops.
  - Fixes the idle mouse hover black screen bug on `LoadingScreen` by preserving the backbuffer and eliminating full-screen clears inside graphics constructors.
  - Restores `AdventureScreen` composite temple layering (`IMG_ADVTEMPLE1..4`, `IMG_ADVMIDDLE`, `IMG_ADVTEMPLE2V`, `IMG_ADVTEMPLE3V`), removing misaligned layer offsets.
- **Dedicated 11-Color Sidecar (`zumaextracolor.dll` & `.zcol`)**:
  - Expands Zuma's 6 ball colors to 11 colors (`Blue`, `Yellow`, `Red`, `Green`, `Purple`, `White`, `Orange`, `Navy`, `Cyan`, `Black`, `Cream`) with dynamic stage/rank progression and PopCap resource tree walking.
- **Animated WebP Backgrounds & Sprites (`zumawebpbg.dll`, `zumawebpsprite.dll` & `.anim`)**:
  - Decoupled into `zumawebpbg.dll` (animated background playback at native 1:1 scale and PopCap ImageLib hook) and `zumawebpsprite.dll` (multi-layer sprite playback across layers 0..4 with alpha transparency preservation).
  - Integrated `libwebp` demuxing and decoding enabling animated backgrounds (`bg.webp`) and multi-layer sprites with extensionless XML resolution and `#1` WebP priority.
- **Arbitrary Custom Resolution & Display Engine (`zumadisplay.dll`, `zumareshandler.dll` & `.zres`)** *(New in v0.5.1)*:
  - Decoupled into two specialized sidecars: `zumadisplay.dll` (window subclassing, F11/Alt+Enter fullscreen, 3D acceleration preservation, GPU hardware cursor handling, DirectDraw PrimarySurface letterbox Blt, mouse remapping, and outscreen brick rendering) and `zumareshandler.dll` (dynamic AOB coordinate scanning, screen layout patching, dialog centering, board clip rect expansion, stone menubar HUD margins, and `CreateFileA` asset redirection to `imagescustomres/` with fallback to `images/`).
  - Dynamically scales every screen, dialog, and UI element to any target resolution >= 480x320 at runtime. Passed as `-w <W> -h <H>` to `build_full.bat` / `build_lite.bat` or entered interactively.
  - Letterboxed aspect-ratio fit: `scale = min(W/640, H/480)` with symmetric `X_offset`/`Y_offset` pillarbox margins. All 100+ coordinate patch sites resolved via AOB at load time with zero hardcoded addresses.
  - Exports `ZDISP_*` and `ZRH_*` coordinate mapping functions for external sidecar interop.
- **Borderless Fullscreen & F11 Toggle with 3D Acceleration Preservation (`zumadisplay.dll`)** *(New in v0.5.1)*:
  - Press **F11** (or **Alt+Enter**) during gameplay to toggle between windowed and borderless fullscreen without restarting the game.
  - Hardware 3D acceleration (`mIs3D`) is 100% preserved during fullscreen toggling, ensuring crisp rendering across display modes.
  - A `PrimarySurface::Blt` hook letterboxes the game viewport onto the monitor with solid black borders. Hooked `ScreenToClient` / `ClientToScreen` remap all mouse coordinates through the letterbox transform — cursor tracking, button hit-testing, and projectile aiming remain pixel-perfect in fullscreen.
- **Modernized True 32-bit ARGB GPU Hardware Cursors (`HCURSOR`)** *(New in v0.5.1)*:
  - Replaces PopCap's legacy 2003 DirectDraw software cursor surface blits (`DDInterface::DrawCursor` & 10ms polling thread) with native Win32 hardware `HCURSOR`s dynamically generated from `MemoryImage` bitmaps.
  - Silenced `DDInterface::SetCursorPos` with immediate `ret 8` to eliminate DirectDraw critical section contention.
  - Completely eliminates custom cursor rendering lag, high CPU contention, and top-right ghost cursor artifacts in fullscreen.
- **Outscreen Brick Border Renderer (`zumadisplay.dll` & `outscreen_data.h`)** *(New in v0.5.1)*:
  - Pillarbox/letterbox margins (windowed and fullscreen menu/credits screens) are filled with a tiling 160x160 px brick texture embedded as a C array in `src/outscreen_data.h` — no external file dependency at runtime.
- **Smart Stone Menubar Generator (`builder/patch_menubar.py`)** *(New in v0.5.1)*:
  - Synthesizes `menubar.jpg` + `_menubar.gif` for any target width from reference tiles in `assets/media/`. HUD compartments (Lives, Stage, Score, Zuma Bar, Menu) are always native `1:1` scale; only bridge fill segments are stretched. Bridge alpha smoothstep-blended to zero at narrow widths.
  - Menubar HUD element positions are synchronized with `zumareshandler.dll` coordinate patches via `calc_hud_coords(w)`.
- **Dynamic Centering for Victory & Help Screens (`zumareshandler.dll` & `zumatestingkit.dll`)** *(New in v0.5.1)*:
  - Dynamically centers `Stage Complete`, `Temple Cleared`, and multi-page `HelpScreen` (How-To-Play & DevTester Guide) layouts across any target resolution while preserving native 1:1 tutorial icons and ball sprites.
- **High-Priority Sprite & Cutout Layer & Earthquake Engine (`zumapriolayer.dll` & `.zprio`)** *(New in v0.6.0.5)*:
  - Injected an 11th modular sidecar (`zumapriolayer.dll`) in Full Edition and a 7th sidecar in Lite Edition via new executable PE code section `.zprio` (`0x60000020 [RX]`).
  - Added 100% dynamic AOB signature scanning across 13 code caves (Sites A, B, C, D, E, M4, F, S1, S3, S4, DL, G, NB) with zero hardcoded virtual addresses.
  - Prioritized dynamic rendering for sprites and cutouts with priority >= 10 (`ZPL_PRI_MIN = 10`, `ZPL_PRI_MAX = 19`) above Frog, Coins, and Bullets across normal gameplay (State 0), level intro pan (State 1), stage transition (State 6), and score countdown (State 4).
  - Stage Completion Earthquake Engine (State 5): whole-board snapshot bake (`ZPL_DrawBake`) rendering layers 0..4 onto `MemoryImage` bake canvas before breaking into crumbling puzzle pieces with authentic screen shake and rumble.
  - Zero hooks on vanilla PopCap XML parser for 100% crash resilience and memory safety.
- **Complete 33 Affinity Blend Modes Engine (`docs/blend_modes_specification.md`)** *(New in v0.6.0.5)*:
  - Implemented the full suite of 33 industry-standard Affinity blend modes across Normal, Darken (Multiply, Color Burn, Linear Burn, Darker Color), Lighten (Screen, Color Dodge, Add, Lighter Color), Contrast (Overlay, Soft Light, Hard Light, Vivid Light, Linear Light, Pin Light, Hard Mix), Comparative (Difference, Exclusion, Subtract, Divide), and Component categories.
  - Pure 32-bit hardware backbuffer direct locking (`DDImage::Lock` / `Unlock`) and software fast lookup tables with zero performance penalty.
- **Universal XML UI Layout Configuration Engine (`properties/layout.xml`, `src/zrh_layout.c`, `src/zrh_layout.h`)** *(New in v0.6.0.5)*:
  - Extracted over 16 distinct UI coordinate blocks into user-editable `properties/layout.xml`.
  - Dynamic aspect-ratio adaptation engine: all elements defined in canonical PopCap 640x480 space and mapped with sub-pixel precision across ANY aspect ratio (4:3, 3:2, 16:9, 16:10, 21:9).
  - Configurable UI modules include Adventure Map Temples (Temple 1..5, Middle), Doors (0..12 with separate `doorX/doorY` and `frogX/frogY`), navigation buttons, labels & stats, practice/survival carousel, score banner, lives banner, HUD menubar margins, dialogs, and DevHelpScreen.
  - Automated self-generating template fallback via `ensure_layout_xml()` in `builder/patch_assets.py` to upgrade older installations without overwriting custom edits.
- **Secret Temple 5 ("The Void") & Stage 13-1 Runtime Integration (`zumatestingkit.dll`)** *(New in v0.6.0.5)*:
  - Fully interactive Secret Temple 5 on Adventure Map with custom `advtemple5` and glowing door `advdoor5`.
  - Door 12 hover and double-click triggers in `zumatestingkit.dll` allowing DevTester profile to launch Stage 13-1 ("The Void") directly from the Adventure Map.
- **Pure RX Code Caves & Clean PE Compliance (`verify_pe.py`)**:
  - Zero code caves in `.text` padding, zero writable-executable (W+X) code caves, `.rdata` strictly read-only (`0x40000040`), and authentic PopCap DRM entry point `0x00589000`.

---

## Resolved Critical Bugs (from v0.2.0 to v0.6.1.2)

### 0. Universal Canonical 640x480 UI Layout Standardization & Widescreen Subtraction Hack Removal (Resolved in v0.6.0.5)
- **Elimination of Hardcoded Aspect Offsets & Dynamic Coordinate Decoupling (`src/zumareshandler.dll.c`, `src/zrh_layout.c`)**:
  - Removed brittle `(TARGET_W - 900) / 2` and `v - 150` subtraction hacks previously used for centering widescreen UI panels.
  - Standardized all 17 layout sections (`assets/properties/layout.xml`) to pure PopCap Canonical 640x480 reference space (`space="640x480"`), decoupling coordinate definitions from rigid hardcoded resolutions.
  - Implemented dynamic aspect projection functions (`ProjectLocalX`, `ProjectLocalY`, `PARENT_LOCAL_X`, `PARENT_LOCAL_Y`) to mathematically compute exact container-relative translations across any target viewport width, height, or aspect ratio (4:3, 16:9, 16:10, 21:9).

### 1. Stage 13-1 Congratulations DEP Crash & Native Hook Restoration (Resolved in v0.6)
- **DEP Access Violation (0xC0000005) in `zumareshandler.dll`**:
  - Eliminated `.bss` trampoline hooks (`s_trampoline_AddSpeech`, `s_trampoline_AddFrogReply`, `s_trampoline_DrawCongratulations`) that attempted execution in `PAGE_READWRITE` memory.
  - Restored clean switch-case JMP hook at `0x00427340` (`CutsceneMgr::Draw`) to `hk_DrawCongratulations`, translating graphics matrix offsets (`g->mTransX`, `g->mTransY`) without touching function prologues.
- **Multi-State Skull Hole & Priority Rendering Fixes (`src/zumaextrapath.dll.c`)**:
  - Reverted intrusive cutscene state checking in `ZEP_CheckHolePriority`, ensuring golden skull holes render consistently across all game states: Level Start (Intro Pan), Normal Gameplay, In-Game Pause Menu, Stage Tally / Score Countdown, Earthquake Transition, and Gauntlet Mode.
- **DevTester Help Screen Gauntlet Instruction Alignment (`src/zumatestingkit.dll.c`)**:
  - Corrected horizontal coordinate calculation for Gauntlet Mode instructions from `col2_cx - D_LX(640 - gaunt_text_x)` to `col2_cx - D_LX(col2_base - gaunt_text_x)` (set to `col2_cx - D_LX(135)` when default).
  - Eliminates the 297px leftward offset bug, aligning bullet points cleanly beneath the "GAUNTLET MODE" heading in the right column.

### 1. 2D Software Rendering Powerup Crash & Transparency Glitches (Resolved in v0.5.1.4)
- **2D Software Bomb Powerup Crash & Buffer Overflow (`builder/patch_extracolor.py`)**:
  - Fixed fatal crash (`C0000005` Access Violation in `Image::GetWidth()` at `0x00447EA0`) when Bomb powerups spawn or detonate on extra ball colors (Orange, Navy, Cyan, Black, Cream) under 2D software rendering (`3D Hardware Acceleration = Off`).
  - Relocated hardcoded 2D `RotationImage` template caches from `.data` into `.zdata`:
    - Relocated powerup rotation cache (`0x00533D08`, originally 24 slots with stride 6) to `va_powerup_rot` (44 slots, stride 11) in `.zdata`.
    - Relocated Bomb Light rotation cache (`0x00533D78`, originally 6 slots) to `va_bomblight_rot` (11 slots) in `.zdata`.
    - Patched stride calculation in `FUN_00403670` (`0x0040368E`) from `lea eax, [eax+eax*2]; push edi; lea edi, [ecx+eax*2]` (stride 6) to `imul eax, eax, 11; push edi; lea edi, [ecx+eax]` (`6b c0 0b 57 8d 3c 01`, stride 11).
    - Repointed all lookup sites in `FUN_00403670` (`0x00403698`, `0x004036E5`, `0x004036EF`) and `FUN_00403790` (`0x004037AE`, `0x00403807`, `0x00403812`) to the new 11-slot `.zdata` arrays.
    - Eliminates memory corruption where extra-color Bomb and Backwards pointers previously overwrote neighboring globals `g_LastCurveBallCount` (`0x00533D94`), `g_CurveFlag` (`0x00533D98`), and `g_FrogTongueImg` (`0x00533D9C`).
  - Added missing hook at `0x004037B6` in `FUN_00403790` (`push esi; push edi; call vas['light']; nop; nop; nop`), redirecting `<COLOR>_LIGHT` resource queries to `ZEC_GetLightImage` for extra colors 6..10.
  - Adjusted 2D rotation cache cleanup loop strides in `FUN_00401090` (`0x004010E9`, `0x004010F2`) from `0x18` (6 slots) to `0x2C` (11 slots).
- **Extra Colors Powerup Visual Glitch & Double-Masking Conflict (`builder/patch_assets.py`)**:
  - Removed erroneous fallback `trans_val = int(bg_idx)` when generating 30 extra color GIF assets (`baBall*.gif`, `baAccuracy*.gif`, `baBackwards*.gif`, `baSlow*.gif`, `baBomb*.gif`, `baLight*.gif`).
  - Preserved native PopCap `transparency = None` behavior for ball and powerup textures, eliminating double-masking conflicts against 8-bit grayscale alpha masks (`_ballalpha.gif`, `_baBomb.gif`, `_baLight.gif`) in `MemoryImage::BltMasked`.
  - Fixes visual glitches where Navy Accuracy and Cream Backwards powerups previously rendered with misaligned gray boxes or disappeared on 2D software surfaces.

### 2. Bundled 32-Bit `libwebp` SDK & Pure `[RX]` `.zres` Section Enforcement (Resolved in v0.5.1.3)
- **Bundled 32-Bit `libwebp` Development SDK (`builder/libwebp/` & `builder/bootstrap.bat`)**: Vendored standalone 32-bit `libwebp` headers (`decode.h`, `demux.h`, `mux_types.h`, `types.h`) and static archives (`libwebpdemux.a`, `libwebpdecoder.a`) directly into `builder/libwebp/`, and removed a premature `if "!GCC32!"=="" exit /b 0` guard in `:ProbeWebp`. `zumawebpbg.dll` and `zumawebpsprite.dll` now compile 100% out-of-the-box via Zig CC (`ziglang cc -target x86-windows-gnu`) on any clean Windows system without requiring external MSYS2/MinGW32 packages.
- **Pure `[RX]` (`0x60000020`) Enforcement on `.zres` (`builder/patch_customres.py`, `src/zumareshandler.dll.c`, `builder/verify_pe.py`)**: Relocated the 72-byte mutable `ZTable` block (`SLOT`, `TRIED`, and dynamic boundary floats/ints) from `.zres` to `.zdata + 0x1800` (`[RW]`), keeping only read-only metadata (`0x53455A52`, `ztable_va` at `+0x04`, `w, h` at `+0x48`) in `.zres`. Changed `.zres` characteristics from `0xE0000060` (`[RWX]`) to `0x60000020` (`[RX]`) and removed `.zres` from the W+X whitelist in `verify_pe.py`.
- **Adaptive Python Shim & Zig Cache Hardening (`builder/bootstrap.bat`)**: Resolved Windows `.exe.__target__` Python shims to their real underlying binaries and configured `ZIG_LOCAL_CACHE_DIR` alongside `ZIG_GLOBAL_CACHE_DIR` to eliminate `CacheCheckFailed` errors.

### 3. Cached Thumbnail Skull Holes & Curve Tangent Rotations (Resolved in v0.5.1.2)
- **Golden Skull Hole Rendering on Cached Thumbnails (`zumareshandler.dll`)**: Fixed map preview thumbnails (`levels/cached_thumbnails/*.png`) generating without golden skulls due to Cave M in `zumaextrapath.dll` bypassing `HoleMgr::Draw`. Hooked `CreateCachedThumbnail` downscaling (`0x0040CD8E`) via `hk_cached_thumbnail_scale` to explicitly draw all active curve holes onto the staging canvas before downscaling.
- **Accurate Curve Tangent & Fixed `skullrot` Orientations (`zumareshandler.dll`)**: Fixed skull holes rendering unrotated (strictly upright) on software `MemoryImage` canvases. Zuma's engine computes hole rotation from XML `skullrot` (degrees to radians) or falls back to the curve tangent of the entering waypoint (`curve.points[last].mTangent`). However, `HoleMgr::DrawHole` (`0x00404D50`) contained a legacy 2003 performance branch at `0x00404D9B` that bypassed `Graphics::DrawImageRotated` when `Is3DAccelerated()` returned false. Patched opcode at `0x00404D9B` (`75 37` -> `EB 37`), unlocking full software rotation via `MemoryImage::BltRotated` so skulls naturally align with curve trajectories.
- **In-Game Text Banners Centering (`zumareshandler.dll`)**: Patched `Board::SpawnFloatingBanner` (`0x00428C60`) to center floating banners (`"%d LIVES LEFT"`, `"LAST LIFE!"`, `"GAME OVER"`) at `(TARGET_W / 2, TARGET_H / 2)` instead of hardcoded 4:3 `(320, 240)`.

### 4. Hardware Cursor Hover Corruption (Resolved in v0.5.1.1)
- **Button Hover Hardware Custom Cursor Visual Corruption (`zumadisplay.dll`)**: Fixed visual static when hovering over interactive buttons (`CURSOR_HAND`). PopCap `MemoryImage` initializes loaded GIF assets as 8-bit paletted images with `mBits` (`+0x14`) initially `NULL`. The hardware cursor generator previously mistook `mColorTable` (`+0x24`) for pixel data, reading heap garbage. Now invokes `MemoryImage::GetBits()` via virtual method `vftable[22]` (`+0x58`) to trigger PopCap's native palette unpacking into a clean 32-bit ARGB buffer, zero-initializes the monochrome mask bitmap, and applies premultiplied alpha before passing to `CreateIconIndirect`.

### 5. Resolution Engine, Multi-Path Sync, WebP & Credits (Resolved in v0.5.1)
- **Animated WebP Aspect & Sprite Resolution (`src/zumawebp.dll.c`)**: Corrected `blit()` to preserve native 1:1 pixel rendering (as-is, without stretching) bounded by `min(sw, dw)` and `min(sh, dh)` with proper edge clearing. Added `find_sprite_webp_in_leveldesc` for accurate sprite layer binding and multi-tier pixel sampling (`sample_pixels`) for semi-transparent WebP animations.
- **Extra Paths 4..10 Level Settings Synchronization (`zumaextrapath.dll` & `builder/patch_extrapath_stage2.py`)**: Dynamically synchronizes 96 bytes (`0x1C..0x7B`) of runtime settings (speed, start distance, repeat count, score, timers, colors) from `CurveDesc[0]` into `extra_desc[k]` via `zep_sync_level_desc_`, triggered automatically before `Board::AdvanceLevel` via Cave N at `STAGE2_ADVANCE_SYNC` (`0x0042173B`).
- **Multi-Curve Color Progression Desynchronization (`builder/patch_extracolor.py`)**: Unified the `.zcol` color loop to walk all active curve descriptors and apply `ZEC_ApplyColors` across all curves, respecting manual `levels.xml` overrides (`[edi + 0xE4]`) and clamping Lite curves to `<= 6` colors without corrupting extra curve arrays.
- **Testing Kit Crash on Middle-Click Cheat with > 3 Paths (`src/zumatestingkit.dll.c`)**: Corrected curve iteration loop in `ZTK_UpdateDevCheat` to read from `active_curves[i]` (`*(void***)((char*)board + 0x68)`) rather than flat struct indexing (`[board + 0x5C + i*4]`), eliminating Access Violation crashes at `0x0041132A` when clearing tracks with 4 to 10 curves.
- **Testing Kit Floating Score Cursor Offset in Fullscreen (`src/zumatestingkit.dll.c`)**: Retrieved cursor position from widget manager coordinates (`wm->mX`, `wm->mY`) and mapped through `ZRH_ScreenToGameCoords`, ensuring `+<diff>` floating score text spawns squarely at the cursor in fullscreen and custom resolutions.
- **True Geometric Dialog Centering (`src/zumatestingkit.dll.c`)**: Overrode PopCap's hardcoded vertical bias (`+210`) in `SetupDialog` to center modals symmetrically at `(screen_w - w)/2` and `(screen_h - h)/2`.
- **Board Clipping Rect & Starfield Bounds (`zumareshandler.dll`)**: Expanded vanilla `Board::Draw` 640x480 clip rect (`mClipRect`) and starfield Y bounds to full canvas (`TARGET_W x TARGET_H`), preventing premature ball, effect, and projectile clipping in widescreen.
- **Testing Kit Button Locking & State Hardening (`src/zumatestingkit.dll.c`)**: Hardened `UserDialog::ButtonListener` vtable signature scanning to guarantee grayscale `DialogButtonLocked` textures reliably display on `Rename` and `Delete` buttons when `DevTester` is active.
- **Floating Score Boundary Clamp (`src/zumatestingkit.dll.c`)**: Clamped middle-click floating score text coordinates to prevent labels from clipping off-screen when clicked near window borders.
- **Cave C Access Violation (`0x00592082`)**: Cave C in `.zcc` now emits `push ecx` / `push edx` before calling `ZCC_OnMouseDown` (`__cdecl`) and `pop edx` / `pop ecx` after, preserving `ecx` for the vanilla fallback `mov byte ptr [ecx+0x1f], 1`.
- **GitHub Button Unresponsive in Fullscreen**: `open_github_url_()` now passes the game HWND to `ShellExecuteA` and calls `ShowWindow(hwnd, SW_MINIMIZE)` to bring the browser to the foreground.
- **Credits Pop-In on Loop**: `CreditsScrollResetY` and `CreditsScrollStartY` AOB patches replace hardcoded `520` with `TARGET_H + 20`, eliminating abrupt credit title appearance on loop restart at any resolution.
- **Unified Sidecar Logging into `zumatest.log`**: Replaced standalone `zuma_reshandler.log` with unified logging into `zumatest.log`, aligning `zumareshandler.dll` with all other sidecars and adhering strictly to Production Silent Mode.

### 2. GameHouse Retail DRM, Engine Spatial Hash & Survival Cheat (Resolved in v0.5)
- **Safe Section-Bound IAT Directory**: Fixed `DataDirectory[12]` (IAT) calculation in `builder/patch_imports.py` to preserve original IAT bounds (`RVA=0xFE000, Size=0x398`) and restrict fallback calculations to `.rdata`, preventing Windows PE Loader from marking the GameHouse DRM `GARR` section as read-only and eliminating the fatal `0xC0000005` crash in `zumares.dll` (`xor byte ptr [eax], 0x83`).
- **Engine Spatial Hash Priority Overflow Fix (`0x00401EEA`)**: Injected in-place assembly clamping (`cmp eax, 4; jbe .ok; push 4; pop eax`) into `0x00401EA0` and `0x00401ED0`, preventing memory corruption when balls approach the skull pit on multi-path maps (`tripleserpent-3.dat`).
- **Survival Mode Middle-Click Cheat (`CurveMgr::DestroyAll`)**: Dynamically resolved `0x00411310` via AOB signature scanning to destroy all curve chains instantly in Survival mode.
- **Score Floating Text Color**: Set middle-click floating score text color in `zumatestingkit.dll` to authentic combo yellow (`0xFFFF00`).
- **Gauntlet 11-Color Cream Progression**: Corrected sublevel threshold (`sub >= 7 ? 11 : 10`) to properly unlock the 11th ball color (Cream) starting at Sun God 8.
- **Scope-Based UI Button Draw Wrapper**: Replaced permanent button texture mutations with a clean wrapper around `ButtonWidget::Draw`, removing static buffer reliance (`0x0054802c`).

### 3. Lite Edition Color Progression Hotfix (Resolved in v0.4.1.1)
- **`levels.xml` Stage Color Differentiation**: Differentiated stage color progression logic in `builder/patch_assets.py` between Full and Lite editions. Lite edition strictly respects vanilla engine limits (Stage 1–3: 4 colors; Stage 4–6: 5 colors; Stage 7–13: 6 colors), while Full edition retains up to 11 custom colors powered by `zumaextracolor.dll` (Stage 1–3: 4 colors; Stage 4–6: 6 colors; Stage 7–9: 8 colors; Stage 10–12: 10 colors; Stage 13: 11 colors).
- **Automated `--lite` Flag & Workspace Detection**: Added automatic detection in `builder/patch_assets.py` via `--lite` CLI argument and repository folder name inspection (`-lite`).

### 4. Zero-Dependency Toolchain & Pipeline Hardening (Resolved in v0.4.1)
- **Automated Toolchain Bootstrap (`builder/bootstrap.bat`)**: Unified cross-edition toolchain engine with automatic portable embedded Python 3.11.9 amd64 fallback, cryptographic SHA-256 integrity verification, automated `pip` bootstrapping, and package pinning.
- **Universal Zig Cross-Compiler**: Full support for 32-bit x86 sidecar compilation (`ziglang cc -target x86-windows-gnu`) for clean machines lacking native MinGW.
- **Compiler Safety & GUI Popup Suppression (`builder/probe_compiler.py`)**: Automatic probing for 32-bit multilib support with kernel-level error suppression (`SetErrorMode(0x8003)`), preventing broken compiler DLL modals.
- **Asset Patcher Dependency Verification**: Resolved `ModuleNotFoundError: No module named 'numpy'` by enforcing prioritized dependency verification before asset generation.
- **Git Line Ending Hardening (`.gitattributes`)**: Mandated `eol=crlf` for all batch scripts across checkouts and zip downloads.

### 5. Independent Sidecar Fallback & Displacement Bugs (Resolved in v0.4.0.1)
- **`.zcol` Image Getter Thunk Displacement Crash (`0x0058D083`)**: Replaced an off-by-3 hardcoded jump (`\x75\x0B`) in `make_getter` with `\x75\x05` (skipping the 5-byte `mov eax, [va_default]` cleanly to `ret`), preventing mid-instruction execution (`0x58` / `pop eax`) and stack pointer misalignment when `zumaextracolor.dll` is removed.
- **`.zcol` Adventure Color Clamp Displacement**: Replaced an off-by-1 jump (`\x7E\x07` -> dynamic `+6` bytes over `mov dword ptr [edi], 6`) in `builder/patch_extracolor.py` when clamping Adventure curves without `zumaextracolor.dll`.
- **`.zcc` Credits Table Fallback Displacement**: Replaced an off-by-1 jump (`\x74\x06` -> dynamic `+7` bytes over `call [ZCC_GetCreditsTable]` + `ret`) in `builder/patch_zccredit.py` so `mov eax, orig_table` executes properly when `zumacplxcredit.dll` is missing.
- **Missing Skulls Without `zumaextrapath.dll`**: Added Cave M (`va_cave_hole_bg_end`) at `STAGE2_HOLE_BG_END` (`0x0040727C`) and updated Cave L (`va_draw_static_board`) so `FUN_00407250` runs its native hole rendering loop when `zumaextrapath.dll` is absent.

### 6. Multi-Path & Heap Safety Bugs (Resolved in v0.3.0 - v0.3.0.3)
- **`CreditsScreen` HoleMgr Buffer Overflow (`0x004017A8`)**: Expanded `CreditsScreen`'s internal `HoleMgr` heap allocation (`0x004304E8`) from `0x12C` (300 B) to `0x308` (776 B) to match the 10-hole constructor.
- **`Ball::mNearestWaypoint` Out-of-Bounds (`0x00401D46`)**: Guarded `Ball::SetWayPoint` (`0x00401D20`) and `Ball::GetWayPoint` (`0x00401D40`) against curve indices `>= 3`.
- **`TreasurePoint` & `DescReset` Loop Overruns**: Installed semantic clamp caves (`min(mNumCurves, 3)`) in `.zep2` for `FUN_00413BA0` and `FUN_00421A10`.
- **10-Hole Skull Instantiation & Mouth Animations**: Unlocked `HoleMgr` proxy capacity to `max_holes=10` across `ZEP_AddHole`, `ZEP_SetHolePercent`, and `ZEP_SetHoleSomething`.

---

## Repository Structure

```text
ZuCompleluxe/
├── builder/                     # Byte-level PE patchers, code cave generators, and asset tools
│   ├── libwebp/                 # Bundled 32-bit libwebp headers and static archives (libwebpdemux.a, libwebpdecoder.a)
│   ├── bootstrap.bat            # Multi-tier zero-dependency toolchain bootstrap engine
│   ├── requirements.txt         # Pinned Python package dependencies for automated bootstrap
│   ├── probe_compiler.py        # 32-bit compiler detector and runtime GUI dialog suppressor
│   ├── prepare_embed.py         # Isolated-mode .pth patcher for embedded Python
│   ├── color_tables.json        # Exact RGB palette lookup tables for 11-color GIF synthesis
│   ├── customres_sigs.json      # Dynamic AOB signature definitions for custom resolution
│   ├── ensure_unpacked.py       # Ephemeral UPX decompression baseline tool
│   ├── find_target_exe.py       # Adaptive Zuma Deluxe executable discovery
│   ├── patch_anim_hook.py        # WebP drawing hooks (PreDraw and LoadImage in .anim)
│   ├── patch_assets.py           # Automated 11-color GIF synthesizer, Temple 5 & Dev Help media patcher
│   ├── patch_custommap.py        # Gauntlet Custom Map hooks (.zcm RX section)
│   ├── patch_customres.py        # .zres RX section injection, .zdata ZTable setup & resolution AOB patching
│   ├── patch_customres_assets.py # Bicubic-scaled high-res UI asset generator (imagescustomres/)
│   ├── patch_extracolor.py       # 11-color mod (.zcol RX section, vanilla fallback, palettes)
│   ├── patch_extrapath.py        # Stage 1: Board curve heap array expansion (.zep RX section)
│   ├── patch_extrapath_stage2.py # Stage 2: Runtime curve 4..10 & skull priority (.zep2 RX section)
│   ├── patch_imports.py          # Mandatory gatekeeper + dynamic loader (.zldr) & ZEP_EngineConfig v3 (.zdata)
│   ├── patch_menubar.py          # Smart menubar synthesizer for arbitrary target widths
│   ├── patch_priolayer.py        # High-priority sprite/cutout layer, earthquake bake & blend modes (.zprio RX section)
│   ├── patch_testingkit.py       # Developer Testing Kit hooks (.ztk RX section, Sites A2..R)
│   ├── patch_zccredit.py         # Developer Credits & GitHub button hooks (.zcc RX section)
│   ├── pe_util.py                # Pure-Python PE parser and section manipulator
│   ├── select_folder.ps1         # Modern Windows Explorer IFileOpenDialog folder picker
│   ├── select_folder.py          # Tkinter folder picker fallback
│   ├── site_resolver.py          # Dynamic AOB & Capstone structural site resolver
│   └── verify_pe.py              # Automated PE security, section, and export audit
├── assets/
│   ├── media/                    # Menubar tile assets, outscreen.jpg, and Secret Temple 5 / DevTester media
│   └── properties/               # User-editable UI layout configuration
│       └── layout.xml            # Universal XML layout specification for all aspect ratios
├── docs/                         # Reverse engineering audits, memory maps, and struct notes
│   ├── blend_modes_specification.md # Complete mathematical & technical specification for 33 Affinity blend modes
│   ├── cached_thumbnail_and_skull_rotation.md
│   ├── credits_system.md
│   ├── custom_resolution_system.md
│   ├── layout_specification.md   # Universal aspect-ratio XML layout engine architecture & schema
│   ├── map_audit.md
│   ├── map_curve.md
│   ├── map_curvecreate.md
│   ├── map_leveldesc.md
│   ├── map_limits.md
│   ├── map_loader.md
│   ├── map_loops.md
│   ├── repositioning_and_coordinate_spaces.md
│   ├── sidecar_dll_overview.md
│   ├── toolchain_and_dll.md
│   ├── unique_attributes_and_signatures.md
│   ├── UNMAPPED_AND_EXTENDED_LAYOUT_ELEMENTS.md # Granular control guide for all extended and unmapped UI elements
│   ├── ZUMA_ENGINE_MECHANICS_AND_ZUPATHER_INTEGRATION_GUIDE.md # Cross-project integration guide with ZuPather
│   └── ZUMA_EXE_DEEP_TRACE_AND_LAYOUT_SPECIFICATION.md # Deep assembly trace of 134 native Zuma UI elements
├── src/                          # C source files for the 11 modular sidecar DLLs
│   ├── zumadllchecker.dll.c      # Mandatory pre-launch gatekeeper, PE metadata reader & dependency UI
│   ├── zumapriolayer.c / .h / .def # High-priority sprite & cutout rendering layer, earthquake bake & blend modes
│   ├── zrh_layout.c / .h         # XML layout parser and coordinate mapping subsystem for zumareshandler
│   ├── zumawebpbg.dll.c          # Animated WebP level background engine
│   ├── zumawebpsprite.dll.c      # Multi-layer animated sprite engine
│   ├── zumaextrapath.dll.c       # Dynamic curve 4..10, 10-hole HoleMgr & skull priority
│   ├── zumaextracolor.dll.c      # 11-ball color progression & PopCap resource tree walker
│   ├── zumacustommap.dll.c       # Gauntlet Custom Map discovery, carousel & progression
│   ├── zumacplxcredit.dll.c      # Standalone Developer Credits & interactive GitHub button
│   ├── zumatestingkit.dll.c      # Virtual DevTester profile, Temple 5, MMB cheat & DevTester Guide
│   ├── zumadisplay.dll.c         # Display & window driver, F11 borderless fullscreen, GPU hardware cursor, outscreen border
│   ├── zumareshandler.dll.c      # Resolution & viewport handler, screen repositioning, asset redirection
│   ├── outscreen_data.h          # Embedded 160x160 brick texture for pillarbox/letterbox fill
│   └── zumawebp_player.c / .h    # libwebp demuxer and frame timer
├── build_full.bat                # 1-Click Direct Installation Folder Patcher & Builder (Full Edition)
├── build_lite.bat                # 1-Click Direct Installation Folder Patcher & Builder (Lite Edition)
├── .gitattributes                # Line ending normalizations (*.bat eol=crlf)
├── .gitignore                    # Git exclusion rules
├── LICENSE.md                    # Legal notices and MIT license
├── CHANGELOG.md                  # Version release history
└── README.md                     # Project documentation
```

---

## Build & Installation Instructions

### Prerequisites
1. **Windows OS**: Windows 7, 8, 10, or 11 (32-bit or 64-bit).
2. **Authentic Zuma Deluxe Game**: A working installation of *Zuma Deluxe* v1.0.0.1 (GameHouse, PopCap retail, Steam, or compatible regional build).
3. **Zero Manual Toolchain Setup**:
   - The patcher runs out-of-the-box with zero prior development setup.
   - If Python or a C compiler is not installed on your system, the automated bootstrap engine (`builder/bootstrap.bat`) transparently provisions portable embedded Python 3.11.9 and a 32-bit Zig cross-compiler (`ziglang cc -target x86-windows-gnu`) with SHA-256 integrity verification inside `.build\tools\`.

---

### Step-by-Step Installation Guide (Quick Start)

> [!IMPORTANT]
> **Do NOT extract the patcher files directly into your Zuma Deluxe folder!**  
> Extract the downloaded release archive (`ZuCompleluxe-v0.6.1.2-windows.zip`) into its own separate folder (e.g. `Downloads\ZuCompleluxe\` or `Desktop\ZuCompleluxe\`). The patcher will safely inject the necessary modules, assets, and code caves into your target game directory.

#### Step 1: Close the Game
Ensure *Zuma Deluxe* (`Zuma.exe`) is completely closed and not running in the background.

#### Step 2: Run the Patcher
Navigate to your extracted patcher folder and double-click:
- **`build_full.bat`** for the **Full Edition** (with 10-curve multi-path, 11-ball colors, and WebP animated background/sprite playback).
- **`build_lite.bat`** for the **Lite Edition** (lightweight core engine with 6-ball colors, 3 curves, custom resolutions, and F11 borderless fullscreen).

*(Tip: If your Zuma Deluxe is installed under protected system paths like `C:\Program Files (x86)\...`, right-click the `.bat` file and select **"Run as administrator"**).*

#### Step 3: Select Your Zuma Deluxe Folder
1. A Windows Explorer folder selection window will appear automatically.
2. Browse to and select your *Zuma Deluxe* installation directory (the folder containing `Zuma.exe`).
3. Click the **"Patch Folder"** (or **"Select Folder"**) button.

*(Note: If the graphical folder picker is closed or unavailable, the console will safely prompt you to paste your game path manually).*

#### Step 4: Choose Display Resolution
The console will ask you to select your preferred display resolution:
- **Option 1 (Default):** `640x480` — Authentic vanilla 4:3 resolution.
- **Option 2:** `800x600` — High-definition SVGA 4:3 with automatically synthesized high-res UI textures (`imagescustomres/`).
- **Option 3:** `Custom Resolution` — Enter any custom width and height $\ge 480 \times 320$ (e.g., `1280x720`, `1920x1080` FHD, `2560x1440` QHD, `3840x2160` 4K, or 21:9 Ultrawide).

#### Step 5: Automated Build & PE Injection
The builder pipeline automatically handles the entire installation process:
1. **Safety Backup**: Creates an untouched, byte-exact backup of your original executable at `<ZumaDir>\modules\bak\Zuma.exe` and archives vanilla manifests (`resources.xml`, `levels.xml`, `baDotz.gif`).
2. **Decompression**: Transparently decompresses UPX-packed executables to a clean baseline PE.
3. **Module Compilation**: Compiles all sidecar DLLs into `<ZumaDir>\modules\`.
4. **PE Injection**: Injects native code cave sections (`.zdata`, `.zldr`, `.zcol`, `.anim`, `.zep`, `.zep2`, `.zcm`, `.zcc`, `.ztk`, `.zres`) directly into `Zuma.exe`.
5. **Asset Synthesis**: Generates all required extra color textures, locked button sprites, Secret Temple 5 media, DevTester HelpScreen assets, and high-res UI elements.
6. **Integrity Audit**: Runs `verify_pe.py` to ensure 100% clean PE header compliance and export validity.

#### Step 6: Launch & Play!
1. Open your *Zuma Deluxe* game folder.
2. Launch **`Zuma.exe`**.
3. The **ZuCompleluxe Pre-Launch Gatekeeper** (`zumadllchecker.dll`) dialog will appear:
   - It displays detected game metadata, patch version (`ZuCompleluxe v0.6.1.2`), and the real-time presence of all modules in `modules\`.
   - Click **Run** to start the game!

---

### Restoring Vanilla Game (Unpatching)

ZuCompleluxe uses a strictly non-destructive **Single-Backup Architecture**. If you ever wish to revert your game to 100% vanilla:
1. Navigate to your Zuma Deluxe folder: `<ZumaDir>\modules\bak\`.
2. Copy `Zuma.exe` from `modules\bak\` back into your root Zuma Deluxe folder, replacing the patched `Zuma.exe`.
3. *(Optional)* Delete the `modules\` and `imagescustomres\` folders.
4. Your game is now restored to its authentic vanilla state.

---

### Command-Line & Automation Interface (CLI)

#### Official Project Build Command (1200x675 Widescreen Standard)

> [!IMPORTANT]
> The canonical resolution standard for ZuCompleluxe widescreen UI layout is **1200x675** (16:9).
> In non-interactive mode (`--non-interactive` / `/yes` / `-y`), resolution flags (`-w 1200 -h 675` or `--res 1200x675`) are **strictly enforced** by the builder script to prevent silent regressions to vanilla 640x480.

```cmd
:: Official Full Edition Build Command
build_full.bat --dir "<ZumaDir>" --non-interactive -w 1200 -h 675
```

For custom resolutions, headless deployments, batch modding, or automated testing, you can pass parameters directly:

```cmd
:: Patch Full Edition with 1080p resolution in non-interactive mode
build_full.bat -d "C:\Games\Zuma Deluxe" -w 1920 -h 1080 /yes

:: Patch Full Edition at 800x600 SVGA
build_full.bat -d "C:\Games\Zuma Deluxe" --res 800x600 -y

:: Patch Lite Edition in non-interactive mode
build_lite.bat -d "C:\Games\Zuma Deluxe" -w 1280 -h 720 /yes
```

#### Supported CLI Options:

| Option | Shorthand | Description | Default |
| :--- | :--- | :--- | :--- |
| `--dir <path>` | `-d <path>` | Path to the target Zuma Deluxe installation folder | Interactive Picker |
| `--width <w>` | `-w <w>` | Target game width in pixels (minimum: `480`) | Required in non-interactive mode |
| `--height <h>`| `-h <h>` | Target game height in pixels (minimum: `320`) | Required in non-interactive mode |
| `--res <WxH>`  | | Combined resolution shortcut (e.g. `--res 1200x675`) | Required in non-interactive mode |
| `--non-interactive` | `/yes`, `-y` | Run silently without any interactive prompts | Disabled |

---

### Troubleshooting & FAQ

- **Error: "Target executable is already patched with ZuCompleluxe sections"**:
  - The patcher prevents double-patching an already-modified executable to protect binary integrity.
  - *Solution:* If you want to change resolutions or re-patch, copy the clean backup from `modules\bak\Zuma.exe` back to the root folder first, or delete the patched `Zuma.exe` and restore it from `modules\bak\`.
- **Antivirus warning on `upx.exe`**:
  - `builder/.tools/upx.exe` is fetched directly from the official UPX GitHub repository with SHA-256 verification solely to decompress retail Zuma executables. Some antivirus software flags UPX with heuristic false positives. It is completely safe.
- **Permission Denied / Access Denied when patching**:
  - If your game is in `C:\Program Files (x86)\...`, Windows restricts write access to regular user accounts.
  - *Solution:* Right-click `build_full.bat` or `build_lite.bat` and choose **"Run as administrator"**.
- **Can I run `build_full.bat` multiple times?**
  - Yes! Because the original vanilla executable is safely archived in `modules\bak\Zuma.exe`, the patcher always uses the clean backup as its source baseline whenever re-patching.

---

### Activating Developer Testing Mode (`DevTester`)
To enable the built-in **`DevTester`** profile (unlocking all 12 Adventure stages, Secret Stage 13 / Temple 5, all Gauntlet maps at Sun God rank, Middle Mouse Button instant win, and the custom DevTester Guide without modifying your save files):
- Create an empty file named `zumatest.log` in your Zuma Deluxe root folder.
- Launch `Zuma.exe`, click **Run** in the Dependency Checker dialog, open **Change User**, and select **`DevTester`**.
- Delete or rename `zumatest.log` at any time to return to normal gameplay.

---

## Configuration Example (`levels.xml`)

To define up to 10 curves and up to 11 ball colors in a level, configure the `<Graphics>` and `<StageProgression>` tags in `levels/levels.xml`:

```xml
<Graphics id="spiral" 
          curve="spiral-1" 
          curve2="spiral-2" 
          curve3="spiral-3" 
          curve4="spiral-4" 
          curve5="spiral-5" 
          curve6="spiral-6" 
          curve7="spiral-7" 
          curve8="spiral-8" 
          curve9="spiral-9" 
          curve10="spiral-10" 
          image="bg" 
          dispname="Spiral of Doom" 
          gx="327" 
          gy="233">
```

- **Multi-Path**: Curves `curve4` through `curve10` are automatically bound by `zumaextrapath.dll`.
- **Custom Gauntlet Maps**: Any `<Graphics>` map not listed in Adventure `<StageProgression>` is automatically discovered by `zumacustommap.dll` and added to the Gauntlet screen.
- **Smart WebP Resolution**: Setting `image="bg"` automatically resolves `bg.webp` with `#1` format priority over `.png`/`.jpg`/`.gif`, falling back cleanly if no `.webp` exists.

---

## Technical Details: PE Layout & Memory Structures

### Patched `Zuma.exe` PE Section Layout
```text
Section    VA           VirtualSize    RawSize    Chars        Access   Purpose
--------------------------------------------------------------------------------------------------------------------
.text      0x00401000   0x000FC8F2     0x0FD000   0x60000020   [RX]     Original game code + hook jumps
.rdata     0x004FE000   0x0002F91C     0x030000   0x40000040   [R]      Read-only constants & vtables
.data      0x0052E000   0x00053E38     0x006000   0xC0000040   [RW]     Game globals
.rsrc      0x00582000   0x00006818     0x007000   0x40000040   [R]      Win32 resources
GARR       0x00589000   0x00001000     0x000719   0xE0000060   [RWX]    PopCap startup entry point (0x00589000)
.zdata     0x0058A000   0x00002000     0x002000   0xC0000040   [RW]     Zero-init sidecar IAT, ZEP_EngineConfig v3, color arrays, ZTable (+0x1800)
.zldr      0x0058C000   0x00001000     0x001000   0x60000020   [RX]     Mandatory gatekeeper check & dynamic sidecar loader
.zcol      0x0058D000   0x00001000     0x001000   0x60000020   [RX]     11-color thunks, vanilla image copy & color clamps
.anim      0x0058E000   0x00001000     0x001000   0x60000020   [RX]     WebP PreDraw and LoadImage trampolines
.zep       0x0058F000   0x00001000     0x001000   0x60000020   [RX]     Stage 1: 10-curve Board heap array allocation
.zep2      0x00590000   0x00001000     0x001000   0x60000020   [RX]     Stage 2: Curve 4..10 routing, clamps & skull priority
.zcm       0x00591000   0x00001000     0x001000   0x60000020   [RX]     Gauntlet Custom Map carousel & level picker caves
.zcc       0x00592000   0x00001000     0x001000   0x60000020   [RX]     Developer Credits & interactive GitHub button caves
.ztk       0x00593000   0x00001000     0x001000   0x60000020   [RX]     Developer Testing Kit (DevTester) caves (Sites A2..R)
.zprio     0x00594000   0x00001000     0x001000   0x60000020   [RX]     High-Priority Sprite & Cutout Layer, Earthquake Bake & Blend Modes
.zres      0x00595000   0x00001000     0x001000   0x60000020   [RX]     Resolution & viewport handler lazy-loader trampoline
```

### Extended `HoleMgr` Layout (`0x308` bytes, Dynamic Allocation)
```text
+0x000: vtable pointer (0x004FE734)
+0x074: int mNumHoles               (Active hole count)
+0x078: int mCurveToHole[3]         (Vanilla curves 0..2 mapping)
+0x084: Hole mHoles[10]             (10 inline Hole objects @ 0x38 bytes, spanning +0x084..+0x2B4)
        ├─ +0x00: id / flags
        ├─ +0x0C: float x
        ├─ +0x10: float y
        ├─ +0x14: int mFrame        (Skull animation frame, read by DrawSingleHole)
        ├─ +0x18: int mTimer        (0 readers in engine)
        ├─ +0x1C: float mRotation   (Skull rotation angle)
        ├─ +0x20: float mPercent[3] (Vanilla curve approach percentage)
        └─ +0x2C: int mSomething[3] (Auxiliary value buffer)
+0x2B4..+0x308: Safe buffer headroom (84 bytes safe padding)
```

### Layout `ZEP_EngineConfig` v3 (`.zdata` @ `+0x400`, 92 bytes / 23 dwords)
```text
[Offset] Type      Field                      Description
+0x00    uint32_t  magic                      0x4350455A ("ZEPC")
+0x04    uint32_t  version                    3 (Structure v3)
+0x08    uint32_t  struct_size                92 (0x5C bytes)
+0x0C    uint32_t  rva_curve_ctor             RVA Curve::Curve (0x00414290)
+0x10    uint32_t  rva_curvedesc_ctor         RVA CurveDesc::CurveDesc (0x00406B20)
+0x14    uint32_t  rva_str_assign             RVA std::string::assign (0x00409B00)
+0x18    uint32_t  rva_curve_init             RVA Curve::Init (0x004173E0)
+0x1C    uint32_t  rva_op_new                 RVA operator new (0x004D1915)
+0x20    uint32_t  rva_add_hole               RVA HoleMgr::AddHole (0x00402860)
+0x24    uint32_t  rva_set_percent            RVA HoleMgr::SetHolePercent (0x00402790)
+0x28    uint32_t  rva_set_something          RVA HoleMgr::SetHoleSomething (0x00402810)
+0x2C    uint32_t  sizeof_curve               Size of struct Curve (0x84 bytes)
+0x30    uint32_t  max_holes                  Maximum HoleMgr capacity (10)
+0x34    uint32_t  va_graphics_set_font       VA Graphics::SetFont (0x00447840)
+0x38    uint32_t  va_draw_image_rect         VA Graphics::DrawImage (0x0044D730)
+0x3C    uint32_t  va_credits_count_ptr       VA Credits entry count global
+0x40    uint32_t  va_font_header_ptr         VA FONT_HEADER global pointer
+0x44    uint32_t  va_font_name_ptr           VA FONT_NAME global pointer
+0x48    uint32_t  va_image_dialog_button_ptr VA IMAGE_DIALOG_BUTTON global pointer
+0x4C    uint32_t  va_font_title_ptr          VA FONT_TITLE global pointer
+0x50    uint32_t  va_original_credits_table  VA Vanilla credits table (0x00503A08)
+0x54    uint32_t  va_zuma_app_ptr            VA ZumaApp* global pointer (0x0057EF00)
+0x58    uint32_t  va_font_dialog_ptr         VA FONT_DIALOG global pointer
+0x5C    uint32_t  va_graphics_set_color      VA Graphics::SetColor (0x00447850)
```

---

## License & Legal Disclaimer

- **Trademarks & Copyrights**: *Zuma* and *Zuma Deluxe* are registered trademarks and copyrights of **PopCap Games, Inc.** (a subsidiary of **Electronic Arts Inc.**). The retail edition analyzed in this project originates from the **GameHouse, Inc.** distribution channel.
- **Non-Commercial Research**: This repository is an independent reverse engineering and software preservation project conducted strictly for educational and interoperability purposes under statutory exemptions (e.g., 17 U.S.C. Section 1201(f)). It is not affiliated with or endorsed by PopCap Games, Electronic Arts, or GameHouse.
- **No Assets Distributed**: This repository does not distribute any proprietary game assets (such as `.pak` archives, audio tracks, or retail executables). Users must legally own an authentic retail copy of *Zuma Deluxe* (v1.0.0.1) to apply the patches.
- **Source License**: All original code, scripts in `builder/`, and sidecar libraries in this repository are authored by [Rizky Bayuu](https://github.com/rizkybayuu) and licensed under the [MIT License](LICENSE.md).
- **Official Collaboration & Extra Spheres Credits**:
  - **Collaborator**: Special thanks to **JCB** (also known as **Jacob** / [JCB Game Studios](https://www.youtube.com/channel/UCBM_XH5JYb8zZi8RMLl6ysg) on YouTube, [JCBGameStudios](https://github.com/JCBGameStudios) on GitHub) for collaborating with the project and creating the official handcrafted 5 extra sphere assets (Black, Cream, Cyan, Navy, Orange) specifically designed for *Zuma Compleluxe*.
  - *Note on GitHub availability*: The developer's GitHub profile may return HTTP 404 for public visitors due to regional/sanctions restrictions affecting developers in the Russian Federation, but Jacob actively collaborates on project repositories and accepts private repository collaboration invitations.
  - *Asset Licensing*: By mutual agreement between Jacob and Rizky Bayuu, the extra sphere assets follow the project's non-commercial MIT License / open collaboration policy.
