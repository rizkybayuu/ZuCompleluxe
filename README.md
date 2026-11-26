# ZuCompleluxe (v0.8)

> **Version:** 0.8  
> **Target Game:** *Zuma Deluxe* v1.0.0.1 (GameHouse / PopCap / Steam / RealArcade / UPX PE Builds)  
> **Architecture:** 32-bit x86 Pure-C Dynamic PE Binary Patching + Modular Sidecar DLLs + Native Android ARM64 Dynamic JIT Runtime  
> **Project Scope:** Core Engine Framework for the upcoming **Zuma Compleluxe** Mod  
> **Developer:** [Rizky Bayuu](https://github.com/rizkybayuu)  
> **Repositories:** [GitHub](https://github.com/rizkybayuu/ZuCompleluxe) | [GitLab](https://gitlab.com/rizkybayuu/ZuCompleluxe)  
> **License:** [![License: GPL v3](https://img.shields.io/badge/License-GPLv3-blue.svg)](LICENSE.md) [GPLv3 License (with Interoperability Exception)](LICENSE.md)  
> **Changelog:** [CHANGELOG.md](CHANGELOG.md)

**ZuCompleluxe** is an advanced reverse-engineering and modding framework for *Zuma Deluxe* (v1.0.0.1). It modernizes the original 2003 PopCap engine through non-invasive runtime PE code caves, struct memory layout extensions, dynamic signature scanning (AOB + x86 instruction analysis), automated asset synthesis, a mandatory pre-launch integrity gatekeeper (`zumadllchecker.dll`), and 16 modular, fully optional feature/display sidecar DLLs (17 total sidecars).

This framework represents the foundational engine layer (**v0.8**) across both **Windows (x86)** and **Android (`arm64-v8a`)**, engineered specifically to power **Zuma Compleluxe**—an upcoming, highly ambitious total conversion mod currently in active development.

> [!NOTE]
> **Repository Status:**  
> This Full Edition repository is currently maintained as **private** and will be released to the public simultaneously with the official launch of the **Zuma Compleluxe** mod. For the open-source, publicly accessible core edition, please see [ZuCompleluxe-lite](https://github.com/rizkybayuu/ZuCompleluxe-lite).

---

## Core Architecture & Engineering Philosophy

The framework is built upon four core reverse-engineering pillars:

### 1. `Zuma.exe`-Exclusive Binary Patching & `modules\` Isolation
Modifications are isolated cleanly from vanilla game files:
- **Exclusive Executable Modifications**: All engine modifications, hook stubs, and feature extensions are concentrated 100% within `Zuma.exe` through native PE section injection (`.zdata`, `.zldr`, `.zcol`, `.anim`, `.zep`, `.zep2`, `.zcm`, `.zcc`, `.ztk`, `.zprio`, `.zres`).
- **Dedicated `modules\` Subdirectory**: All 17 modular sidecar DLLs (`zumadllchecker.dll`, `zumawebploader.dll`, `zumawebpplayer.dll`, `zumaoverlay.dll`, `zumatransition.dll`, `zumaextrapath.dll`, `zumaextracolor.dll`, `zumapriority.dll`, `zumablends.dll`, `zumacustommap.dll`, `zumacplxcredit.dll`, `zumatestingkit.dll`, `zumadisplay.dll`, `zumareshandler.dll`, `zumapathattr.dll`, `zumaextraoption.dll`, `zumacolorblind.dll`) are housed inside `modules\` to keep the root game directory clean, while original vanilla files are backed up automatically to `bak\` (`modules\bak\` for legacy CLI scripts).
- **Untouched Commercial Dependencies**: Third-party commercial retail dependencies—including `bass.dll` (Un4seen audio engine) and optional `zumares.dll` (GameHouse DRM handshake, when present)—remain 100% untouched vanilla. When `zumares.dll` is absent (PopCap retail, Steam, RealArcade, or standalone GameHouse executables), `ZuCompleluxe` automatically strips `zumares.dll` + `GARR`-scoped thunks and adapts the GameHouse wrapper directly to `OEP_CRT` so `zumares.dll` is never required at launch.

### 2. Mandatory Gatekeeper (`zumadllchecker.dll`) & Pre-Launch Diagnostics
Unlike the 16 optional feature sidecars, `modules\zumadllchecker.dll` is a **strictly binding dependency**:
- **Hard Gatekeeper Enforcement in `.zldr` (`0x0058C000`)**: Before loading any optional feature modules or executing game code, `.zldr` enforces `modules\zumadllchecker.dll`. If `zumadllchecker.dll` is missing or fails to load, `Zuma.exe` displays a modal error dialog and immediately terminates via `ExitProcess(1)`.
- **Dynamic PE Version Metadata Extraction**: Reads `ProductName`, `CompanyName`, `FileVersion`, `SpecialBuild`, and `FileName` dynamically from `Zuma.exe`'s Win32 PE Version Resource (`VS_FIXEDFILEINFO` and `\VarFileInfo\Translation`) with zero hardcoded game strings.
- **Classic Adaptive Diagnostic Dialog**: Displays game metadata, patch version (`ZuCompleluxe v0.8`), developer link (**Rizky Bayuu** -> `https://github.com/rizkybayuu`), license (`GPLv3 License`), aspect ratio, resolution, and real-time presence checks for all 17 modules in `modules\` (with interactive `[Sidecars]` toggles synced 3-way with `ZuCompleluxe.exe` & `zumaextraoption.dll` via `properties/zucomplexconf.inf`), adapting automatically to Windows Light/Dark mode (`AppsUseLightTheme` + DWM Immersive Dark Mode).

### 3. 100% Independent & Optional Feature Sidecars (Zero-Dependency Graceful Degradation)
Every feature sidecar DLL in ZuCompleluxe is completely optional and independent:
- **Dynamic Runtime Sidecar Loader (`.zldr`)**: `DataDirectory[1]` (Import Directory) preserves only valid vanilla DLL descriptors (omitting `zumares.dll` and `GARR`-scoped thunks when bypassing a missing `zumares.dll`) so the Windows PE loader never aborts startup if optional feature sidecars or `zumares.dll` are removed. At startup (after `zumadllchecker.dll` approval), `.zldr` dynamically loads present feature DLLs from `modules\` via `LoadLibraryA` and populates `.zdata` IAT slots via `GetProcAddress` before transferring execution cleanly to the `GARR` stub or `OEP_CRT`.
- **Airtight Per-Hook IAT Fallbacks**: Every code cave across `.zcol`, `.anim`, `.zep2`, `.zcm`, `.zcc`, `.zprio`, and `.ztk` performs a null-check on its `.zdata` IAT pointer before calling into any sidecar:
  - **Missing `zumaextracolor.dll`**: In-engine fallback copies all 36 vanilla ball/powerup `Image*` globals into `.zdata` lookup arrays and clamps Adventure/Gauntlet curves to `<= 6` colors.
  - **Missing `zumaextrapath.dll`**: Curves 4..10 are safely ignored (`<= 3` curves), and `STAGE2_HOLE_BG_END` (Cave M) + `STAGE2_STATIC_BOARD_DRAW` (Cave L) automatically restore the vanilla `FUN_00407250` hole drawing loop so skulls and glowing eye animations render normally.
  - **Missing `zumacustommap.dll`**: Gauntlet mode falls back to the 12 vanilla stages and standard level pickers.
  - **Missing `zumacplxcredit.dll`**: Credits roll falls back to the vanilla credit table (`0x00503A08` / `0x0054948C`) and standard fonts.
  - **Missing `zumatestingkit.dll`**: User profile dialog, stage unlocking, Gauntlet defaults, Help screen, and button rendering run as pure vanilla.
  - **Missing `zumawebploader.dll` / `zumawebpplayer.dll` / `zumaoverlay.dll`**: Image loader falls back directly to PopCap's built-in ImageLib (`.png -> .jpg -> .gif` order enabled by `.anim`), skipping animated WebP decoding and companion `_overlay` stacks cleanly.
  - **Missing `zumatransition.dll` (or absent transition `.webp` assets)**: Screen switches execute PopCap's instantaneous vanilla transitions with zero overhead.
  - **Missing `zumapriority.dll` / `zumablends.dll`**: Renders standard vanilla layers `0..4` with default PopCap draw modes independently or in any hybrid combination.
  - **Missing or unchecked `zumawebpplayer.dll` / `zumacolorblind.dll` (`zumaextraoption.dll`)**: In-game `Options` checkboxes for `Animated WebP` and `Colorblind Mode` become non-clickable locked stone-gray controls (`create_locked_gray_image` matching `DialogButtonLocked.jpg`) while preserving their saved `true`/`false` values in `properties/zucomplexconf.inf`.
  - **Missing `zumaextraoption.dll` / `zumacolorblind.dll`**: `OptionsDialog` reverts to vanilla `"3-D Hardware Acceleration"` + 3 checkboxes cleanly, and balls/frog dots render cleanly without high-contrast glowing symbol overlays.

### 4. Semantic Unique Attributes over Rigid Hardcoded Addresses (AOB Signature Scanning)
Legacy patches rely on brittle hardcoded virtual addresses that break across binary re-alignments and distributor releases. ZuCompleluxe replaces static address patching with **Dynamic AOB (Array of Bytes) & Capstone Structural Scanning**:
- **Semantic Instruction Fingerprinting**: The patcher scans raw `.text` opcodes using semantic instruction fingerprints (allocation calls with `push 0x12C`, register swap sequences, unique struct displacements such as `[esi + 0x5C]`, and opcode color divisors) rather than static addresses.
- **In-Place Unique Attribute Modification**:
  - Allocation capacity: `push 0x12C` (300 B) -> `push 0x308` (776 B)
  - Vector constructor bounds: `push 3` (`6A 03`) -> `push 10` (`6A 0A`)
  - Frog ball color divisor: `6` -> `12` (DIV12 dynamic runtime hook via `zumaextracolor.dll`)
  - Sentinel descriptor status: default `mNumColors` set to `0` to discriminate explicit XML overrides from unassigned slots.
  - Loop redirection: Active and staging curve pointer arrays repointed to dynamic heap arrays.
- **Dynamic Runtime Config Injection (`.zdata` @ `+0x400`)**: Engine function RVAs (`Curve::Curve`, `CurveDesc`, `std::string::assign`, `Curve::Init`, `op_new`, `Graphics::DrawImage`, `Graphics::SetFont`, `Graphics::SetColor`, font pointers, `IMAGE_DIALOG_BUTTON`, `ZumaApp`, etc.) and buffer limits (`max_holes=10`) are resolved at build time and injected into `ZEP_EngineConfig` v3 in section `.zdata`.

---

## Key Features

- **Native Standalone Executable & Modernized Clay UI (`ZuCompleluxe.exe` & `ZuCompleluxe-lite.exe`)**:
  - Pure C99 Win32 desktop executable with zero external Python, Pip, or embedded retail PE template dependencies.
  - Powered by the `nicbarker/clay` high-performance UI layout engine with custom double-buffered GDI rendering, zlib-compressed `.zdll` resources, and valid PE timestamps/checksums for clean antivirus compatibility.
  - Pure-C dynamic PE patching engine (`zc_pe_upx`, `zc_x86`, `zc_site_resolver`, `zc_pe_stages`, `zc_pe_stages_ext`) that unpacks UPX binaries in-RAM (`NRV2B`/`NRV2D`/`NRV2E`/`LZMA`), resolves engine sites dynamically from the user's `bak\Zuma.exe`, and adaptively handles GameHouse (with or without `zumares.dll`), PopCap, Steam, and RealArcade builds.
  - Typographic integration: embedded Atkinson Hyperlegible (regular/bold) for interface text and JetBrains Mono (regular/bold) for numeric inputs and diagnostic logs.
  - Native Windows DWM theming: automatic light/dark mode adaptation with Windows 11 rounded window corners (`DWMWCP_ROUNDSMALL`), border color synchronization, and owner-drawn menus matching ZuPather styling with 0px discrepancy.
  - Dual segmented operational modes:
    - **Full-Game Mode**: Turnkey 1200x675 HD (16:9) modded experience featuring 18 reconstructed levels (`spiral`..`tunnellevel`, Stages 1–12), Stage 1-6 signature level (`tzompantli`), `assets/full-game/imagescustomres/` custom UI & Main Menu overrides (`148`-frame `loadingscreen.webp`, `151`-frame `mmscreen.webp`, `transitions/loading_to_mainmenu_{000..120}.webp`, `mmbutton.png`, `mmbutton_trigger.jpg`, `mmmoregamesbutton.png` (`ABOUT`), `mmquitbutton.png`, `loaderbar.jpg`, `_loaderbar.jpg`), `assets/full-game/properties/layout.xml`, handcrafted 3D-shaded spheres, and adaptive **Option-A + 2-domain** non-destructive conflict & native-alpha underscore mask backups (`bak/<domain>/`, `bak/images/`, `bak/.fullgame_deployed`).
    - **Patch-Only Mode**: Customizable modding mode defaulting to 640x480 vanilla with selectable resolution presets, custom W x H inputs, sphere pipeline selection, and granular component toggles.
  - **Preferences, Patch Presets & Dual-Provider Auto-Updater**: Independent **Preferences** (theme, auto-update, console behavior, safeguards) and **Patch Presets** dialogs, dual-provider GitHub & GitLab Releases failover (`rizkybayuu/ZuCompleluxe`, supporting **Connect to GitHub...** and **Connect to GitLab...**), one-click game folder restoration, and full CLI headless automation (`--cli`, `--patch-only`, `--full-game`, `--dir`, `--exe`, `--comp-mask`, `--log-file`, `-y`, `--restore`, `--screenshot`).
  - **Live Diagnostic Console, Active Game Safeguards & On-Demand UAC Elevation**: Starts normally as standard user (`asInvoker`, zero automatic UAC at startup); inspects folder/executable write permissions on protected paths (such as `C:\Program Files (x86)\...`), logs an `[ADMIN]` prompt in the Diagnostic Console and requests Windows UAC on demand when clicking **Patch**, **Restore**, or **Launch Game** (streaming elevated output live if approved, or reporting `Administrator privileges were not granted` if cancelled), plus real-time running `Zuma.exe` detection with a **`Quit Game`** control.

- **Native Android Compatibility Port & Standalone Patcher APKs (`ZuCompleluxe.apk` & `ZuCompleluxe-lite.apk`)**:
  - **Dynamic ARM64 JIT, Unique-Attribute Resolver & Pure-C Native Runtime (`compat/native_runtime/`)**: Executes retail `Zuma.exe` from any retail/publisher release alongside all 17 sidecar DLLs (11 in Lite) natively on Android 8.0+ (`arm64-v8a`, API 26+) via an on-the-fly ARM64 basic-block JIT compiler (`zc_arm64_jit`), dynamic signature resolver (`zc_guest_resolver`), OpenGL ES 2.0 presentation, an OpenMPT + AAudio tracker/SFX backend, native `libwebp`/`libjpeg`/`libpng16` + Affinity blend-mode acceleration, and a Win32/DirectDraw/BASS/GDI shim with zero Wine, external emulators, or hardcoded addresses.
  - **Standalone Clay/GLES2 Android Patcher APKs (`ZuCompleluxe.apk` & `ZuCompleluxe-lite.apk`)**: Features **Full-Game** (`1200x675`) and **Patch-Only** modes, pure-C on-device PE patching & UPX unpacking, procedural image scaling, non-destructive case-insensitive backup/restore (`bak/` archives + deployment manifests), and on-device signed standalone Runner APK generation using the retail `.ico` resource with customizable **APK Name** (`Zuma Deluxe` default overwrites cleanly; custom names install cleanly side-by-side).
  - **Android Runner & Adaptive Dual-Input System (`ZumaRunnerActivity.java`)**: Includes a full-window Portrait/Landscape pre-launch Dependency Checker (exact 8-field `Game & Patch Information` parity with Windows `zumadllchecker.dll`), integrated Android Storage Permission grant, editable target Zuma folder, `properties/zucomplexconf.inf` sync, 60Hz/120Hz native display refresh sync, 3-button Android gameplay pause (**Back**, **Home**, and **Recents/Overview**), and adaptive dual-input controls supporting **touchscreen** (aim-on-press / shoot-on-release, tap-hold-drag for movable dialogs) and **hardware OTG mouse** (native 32-bit ARGB custom Zuma cursors + hardware drag) simultaneously with zero input crosstalk.

- **Pre-Launch Module & Dependency Checker (`zumadllchecker.dll`)**:
  - Mandatory gatekeeper dialog executed prior to engine initialization, powered by `nicbarker/clay` (`src/app/clay.h` v0.14) declarative flexbox auto-layout (`ZDC_BuildClayLayout`, `ZDC_RenderClayCommandsGdi`) with dynamic window height calculation (`656px` width fitting all 17 module rows — 15 gameplay + 2 `.zres` — cleanly inside their groupboxes with zero bottom-border clipping), uniform `92px` key-value label columns across `Game & Patch Information`, and word-wrapped descriptions and footer tips.
  - Dynamically queries PE version resources (`Product`, `Publisher`, `Version`, `Special Build`, `Target File`) alongside `ZuCompleluxe v0.8` metadata, `GPLv3 License` notice, and an interactive hyperlink to [Rizky Bayuu](https://github.com/rizkybayuu).
  - Verifies the status of all 17 sidecar modules inside `modules\` (`[OK] Required`, `[OK] Present`, `[MISSING]`), exports `ZDC_IsModuleEnabled`, and shares `[Sidecars]` + `CompMask` 3-way with `ZuCompleluxe.exe` & `zumaextraoption.dll` in `properties/zucomplexconf.inf`.
- **Adaptive 3-D Visual Acceleration & Extended In-Game Options (`zumaextraoption.dll`, `src/zuma_rotator.h`)**:
  - Upgrades PopCap's legacy `"3-D Hardware Acceleration"` option (ID 4) to adaptive **`"3-D Visual Acceleration"`** (`[ExtraOptions] Visual3D=1` default ON): keeps DirectDraw safely in fast 32-bit/16-bit system RAM canvas (`mIs3D=0`) — eliminating Direct3D 7 `Test3D` >4 GB VRAM overflows, single-pixel alpha errors, `HKLM` permission failures, and WDDM lock stalls — while hooking `DDImage::BltRotated`, `MemoryImage::BltRotated`, `SexyAppBase::Is3DAccelerated` (caller-scoped), and `Gun::DrawScaled` with a CPUID-dispatched **SSE2 + pre-SSE2 scalar fixed-point 2x2 bilinear renderer** (supporting RGBA colorize tinting, `DRAWMODE_ADDITIVE` glow, rolling 50-frame balls, ball/coin shadows, powerup glow, bomb float coords, explosion rotation, skull rotation, spinning menu sunbursts, floating text filtering, and scaled+rotated frog zoom).
  - Extends `Zuma.exe`'s in-game `Options` dialog directly below `3-D Visual Acceleration` with two persistent checkboxes synced to `[ExtraOptions]` in `properties/zucomplexconf.inf`: **`Animated WebP`** (`ZWP_SetGlobalEnabled` toggle for low-end systems) and **`Colorblind Mode`** (`ZCB_SetEnabled` toggle).
  - Connected exclusively to `zumawebpplayer.dll` (`Animated WebP`) and `zumacolorblind.dll` (`Colorblind Mode`): whenever either backing DLL is omitted or unchecked in `zumadllchecker.dll`, its Options checkbox locks non-interactive, preserves its saved `true`/`false` state in `zucomplexconf.inf` without resetting to `false`, and renders a dynamic in-memory stone-gray clone of `checkbutton` / `checkboxsliver` / `checkboxcap` matching `DialogButtonLocked.jpg` (zero baked assets in `assets/`).
- **High-Contrast Glowing Colorblind Symbol Overlay Sidecar (`zumacolorblind.dll`, `_baSymbol.jpg`, `_baDotSymbol.jpg`)**:
  - Preserves original full PopCap ball and frog `baDotz` colors untouched while loading PopCap alpha-image resources `images/_baSymbol.jpg` (`384x32`, 12x `32x32`) and `images/_baDotSymbol.jpg` (`180x15`, 12x `15x15`) once in-memory and pre-baking 6 uncolorized 32-bit ARGB sheets (eliminating 2D colorize double-premultiplication): natural un-thickened linear alpha cores framed by a tight pure-black outline (`0,0,0`) + color-matched soft outer shadow (`DRAWMODE_NORMAL`), dual-scale 2D Gaussian color-matched additive neon glow (`DRAWMODE_ADDITIVE`), radial center-faded powerup sheets so Bomb/Slow/Backwards/Accuracy icons stay sharp alongside the outlined glowing emblem, and crisp `15x15` `baDotz` sheets. Draws over track balls, flying shot bullets, powerup balls, frog mouth ball (rendered above `FrogBodyTop` in `Gun::Draw`), and back-dot indicators (rotated in 3D HW acceleration mode, upright in 2D software mode with matched orbit kinematics).
- **Legacy 1-Click Batch Patcher (`build_full.bat` & `build_lite.bat`) — *Deprecated***:
  - *(Scheduled for removal in the next release in favor of standalone **`ZuCompleluxe.exe`** / **`ZuCompleluxe-lite.exe`** built via `build_app_full.bat` / `build_app_lite.bat`.)*
  - Opens a modern Windows Explorer folder selection dialog (`builder/select_folder.ps1`) featuring a custom **"Patch Folder"** button (or accepts a target directory via CLI `build_full.bat "<path>" /yes`).
  - **Universal Multi-Binary Adaptivity**:
    - **Adaptive Executable Discovery**: Scans target folder for Zuma Deluxe executables (`*.exe` >= 300 KB with PopCap/Zuma `.rsrc` VersionInfo / `.rdata` signatures) if `Zuma.exe` is renamed (e.g. `Zuma800x600.exe`), with interactive choice dialog for multiple candidates.
    - **Automated UPX Decompression (`builder/ensure_unpacked.py`)**: Transparently detects UPX-compressed executables (`UPX0`/`UPX1`/`UPX!`), automatically bootstraps official pinned UPX v5.2.1 win64 (`builder/.tools/upx.exe`) with SHA-256 verification, and decompresses to a clean vanilla baseline PE. *(Note: Antivirus software may occasionally flag UPX decompressor binaries as heuristic false positives; `upx.exe` is fetched directly from official UPX releases with cryptographically validated SHA-256).*
    - **Dual-Backup Idempotency Architecture**: Automatically creates an untouched byte-exact backup (`modules\bak\<target>.orig`, strictly immutable and never overwritten) and plain baseline (`modules\bak\Zuma.base.exe`). Prevents corruption if the target binary is already patched, and migrates legacy backups (`Zuma.exe.bak` / `modules\bak\Zuma.exe`) automatically.
  - Automatically backs up vanilla files (`resources.xml`, `levels.xml`, `baDotz.gif`) into `modules\bak\`.
  - Automatically synthesizes all 36 extra ball/powerup GIF assets (6 extra colors), extends `baDotz.gif` to 12 dots, generates locked button textures, deploys Secret Temple 5 (`advtemple5.jpg`, `_advtemple5.gif`, `advdoor5.jpg`) and DevTester HelpScreen media, and patches `resources.xml` and unified `levels.xml` via `builder/patch_assets.py`.
- **Gauntlet Custom Map Subsystem (`zumacustommap.dll` & `.zcm`)**:
  - Automatically discovers custom maps defined in `levels/levels.xml` outside of Adventure `StageProgression` (up to 256 custom maps) and adds them to the Gauntlet carousel.
  - Supports custom `<Gauntlet>` XML tags and preserves natural 4-tier rank progression (7 stages -> Eagle, 14 -> Jaguar, 21 -> Sun God).
  - Enforces a 3-tier Gauntlet thumbnail lookup priority (`levels/perm_thumbnails/` -> `levels/zupather_thumbnails/` -> `levels/cached_thumbnails/`) via `hk_GetLevelThumbnail` in `zumareshandler.dll`, enhances `hk_cached_thumbnail_scale` with priority-aware `<Sprite>` / `<Cutout>` (`pri=0..9`) and rotated skull compositing, and bundles 19 pre-rendered `320x240` full-composite `.jpg` thumbnails under `assets/full-game/levels/perm_thumbnails/`.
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
  - Appends custom developer credits at the bottom of the credits roll (`ZuCompleluxe Project` in scaled Native Alien font, `Developer` / `Rizky Bayuu "Lamp?x"`, `6 Extra Spheres Mod` / `Jacob "JCB Game Studios"`, and `Art Designer` / `RizyDr "OrbSlingers"`) with an interactive 3-state `GitHub` stone button (`DialogButton.jpg`) that opens the repository URL via `ShellExecuteA`.
- **Multi-Curve Architecture (Up to 10 Paths)**:
  - Bypasses the native 3-curve limitation (`curve`, `curve2`, `curve3`), providing scalable runtime support for up to 10 concurrent active ball curves (`curve4` through `curve10`) per level.
- **Dynamic Multi-Skull Subsystem (10 Holes) & Priority-Aware Rendering**:
  - Native physical hole allocation for up to 10 skulls with automatic multi-curve mouth-opening interpolation (`max` percentage across feeding curves).
  - Priority-aware layering (`Overlay [prio P] -> Skull [prio P] -> Balls [prio P]`) ensuring same-priority cutouts never occlude skulls while higher-priority cutouts cover lower-priority skulls naturally.
- **Official Handcrafted Extra Spheres Mode (High Quality GIFs)**:
  - Official handcrafted 12-ball sprite sheets (`baBallBlack.gif`, `baBallCream.gif`, `baBallCyan.gif`, `baBallNavy.gif`, `baBallOrange.gif`, `baBallBrown.gif`) authored in collaboration with **Jacob / JCB** ([JCB Game Studios](https://www.youtube.com/channel/UCBM_XH5JYb8zZi8RMLl6ysg)), customized and re-shaded in **Blender** by Rizky Bayuu for enhanced **3D shading**.
  - Automated row detection (`detect_dynamic_ball_rows`) in `builder/patch_assets.py` dynamically computes sprite sheet frame counts from actual image dimensions and alphagrid masks, preventing sprite stretching or animation artifacts.
  - Interactive selection during build: `--spheres=official` (Official Handcrafted GIFs, default) or `--spheres=legacy` (Algorithmic Palette LUT transformation).
- **Dynamic Widescreen Backdrop Auto-Centering & Outscreen Clipping (`zumareshandler.dll`)** *(New in v0.6.1)*:
  - Supports arbitrary custom backdrop dimensions (e.g. 1057x675 or 1200x675 full widescreen) for `loadingscreen.jpg`, `mmscreen.jpg`, and `gauntscreen.jpg`.
  - Dynamically calculates visible width and auto-shrinks tiling brick borders (`outscreen.jpg`): if the backdrop fills the full widescreen, outscreen margins shrink to 0 px.
  - Resolves PopCap widget clipping mask (`w[0x1B] = 0`), eliminating black voids on the right edge of stretched backdrops.
  - Fixes the idle mouse hover black screen bug on `LoadingScreen` by preserving the backbuffer and eliminating full-screen clears inside graphics constructors.
  - Restores `AdventureScreen` composite temple layering (`IMG_ADVTEMPLE1..4`, `IMG_ADVMIDDLE`, `IMG_ADVTEMPLE2V`, `IMG_ADVTEMPLE3V`), removing misaligned layer offsets.
- **Dedicated 12-Color Sidecar (`zumaextracolor.dll` & `.zcol`)**:
  - Expands Zuma's 6 ball colors to 12 colors (`Blue`, `Yellow`, `Red`, `Green`, `Purple`, `White`, `Orange`, `Navy`, `Cyan`, `Black`, `Cream`, `Brown`) with dynamic stage/rank progression (Cream and Brown appearing synchronously in Adventure Stage 13+ and Gauntlet Sun God 8+) and PopCap resource tree walking.
- **Universal WebP Loader, Animated Playback & Stacked Overlays (`zumawebploader.dll`, `zumawebpplayer.dll`, `zumaoverlay.dll` & `.anim`)**:
  - Replaces legacy `zumawebpbg.dll` + `zumawebpsprite.dll` with three focused, composable modules:
    - **`zumawebploader.dll`**: Hooks `ImageLib::GetImage` across `levels/`, `images/`, and `imagescustomres/` with strict `.webp -> .png -> .jpg -> .gif` priority, `imagescustomres/` directory precedence, re-entry stem protection (`_loadingscreen` / `loadingscreen_`), and native-alpha `.webp` & `.png` protection against legacy `_alpha.*` overrides. (In-PE `.anim` AOB patching also flips PopCap's native ImageLib order from `.jpg -> .png -> .gif` to `.png -> .jpg -> .gif` in both Full and Lite builds.)
    - **`zumawebpplayer.dll`**: Automatically animates all detected multi-frame `.webp` assets across level backgrounds, sprites, cutouts `0..20`, UI screens, buttons, dialogs, and overlays via a streaming RIFF `ANMF` chunk decoder (`zumawebp_player.c`), an asynchronous worker thread with O(1) double-buffered pointer swaps (`wp_update`), `Graphics::DrawImage*` / `ZWP_NotifyDrawn` demand-driven playback that auto-hibernates undrawn slots after `2500 ms` (`0` decoder RAM/CPU for preloaded off-screen levels), random-seek / slot-pause exports (`ZWP_GetSlotInfo`, `ZWP_SetSlotFrame`, `ZWP_SetSlotPaused`), and lockless negative/path lookup caches.
    - **`zumaoverlay.dll` + `properties/overlay.xml`**: Dynamically discovers companion `<image>_overlay` / `_overlay1`..`_overlay16` assets over any game image and defaults them to `Normal` blend mode automatically without hardcoded rules, while allowing optional `<OverlayRules>` overrides with Affinity blend modes.
- **Hybrid WebP Screen Transition Engine (`zumatransition.dll` & `properties/transitions.xml`)** *(Full Only)*:
  - Intercepts UI panel switches (`LoadingScreen -> MainMenu`, `MainMenu <-> Adventure / Gauntlet / MoreGames`) via 100% AOB dynamic hooks, preserves vanilla *"Resume Saved Game?"* prompts, suppresses `WidgetMover` horizontal slide animations cleanly, and falls back instantaneously when transition `.webp` assets are absent.
  - Combines the remaining gap `G` to the next 30-frame checkpoint `C` (`0, 30, 60, 90, 120`) + camera motion clip `D` (`30` frames) through smooth Hybrid Time-Warp curves (`front_weighted`, `quintic`, `hermite`, `linear`) starting and landing at `1.0x`, synced with `zumawebpplayer.dll` across `packed` (150-frame), `split` (`_CCC.webp`), or `single` clips.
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
- **Priority 0..20 Layer, Earthquake Bake & 33 Affinity Blend Modes (`zumapriority.dll`, `zumablends.dll` & `.zprio`)**:
  - Split monolithic `zumapriolayer.dll` into two standalone hybrid DLLs with shared AOB helpers (`src/zuma_hook_util.h`):
    - **`zumapriority.dll`**: Manages unified Priority `0..20` (`ZPR_PRI_MIN..ZPR_PRI_MAX`) across XML `<Sprite>` / `<Cutout>`, Stage Completion Earthquake Bake (State 5 whole-board snapshot onto `MemoryImage`), and extended curve ball/shadow/sparkle pools cleanly separated from vanilla PopCap `0..4` limits.
    - **`zumablends.dll`**: Standalone **33 Affinity blend modes** engine (`docs/blend_modes_specification.md`) across Normal, Darken, Lighten, Contrast, Comparative, Component, Specialized, and Erase categories—operating independently on vanilla layers `0..4`, with `zumapriority.dll` (`0..20`), and with `zumaoverlay.dll` stacks using hybrid acceleration: native D3D7 1-pass/2-pass hardware render-state blending (`ZBL_HwBlendHook` + 8-slot LRU `DDImage*` cache) for `HardLight`, `Multiply`, and `Screen` when `is_3d == 1`, automatic runtime **128-bit SSE2 SIMD** vectorization when locking surfaces (`is_3d == 0` or fallback), and exact 32-bit `DDImage::Lock` / `Unlock` compositing for all remaining modes.
- **Curve Engine & Portal Teleportation Driver (`zumapathattr.dll`)** *(Evolved from `zumateleport.dll`)*:
  - Dynamically restores PopCap's native float32 Curve Version 1 waypoint reader by patching the in-memory version comparison typo (`[ebp-18h]+14h` vs global).
  - Integrates the unconstrained float32 waypoint trailer reader (`ZPV1`), enabling lossless, sub-pixel path fidelity without 8-bit integer truncation.
  - Implements an explicit teleport snap hook inside `WayPointMgr::SetWayPoint` (`cmp byte ptr [edi+0x22], 0`) that instantly snaps balls across portal jump coordinates in a single frame with zero magic distance thresholds.
  - Pre-computes portal-safe perpendicular vectors and smoothed ball rotation angles across the `[i-10 .. i+11]` portal boundary window, preventing rotation contamination from cross-screen chords and ensuring uninitialized rotation never occurs.
  - 100% dynamic AOB pattern scanning (`zuma_hook_util.h`) with zero hardcoded virtual addresses, providing seamless fallback to vanilla Zuma mechanics when the DLL is absent. (Priority `0..20` layer management now lives cleanly in `zumapriority.dll`.)
- **Universal XML UI Layout, Overlay & Transition Configuration (`properties/layout.xml`, `properties/overlay.xml`, `properties/transitions.xml`)**:
  - Extracted over 16 distinct UI coordinate blocks into user-editable `properties/layout.xml` (`src/zrh_layout.c`, `.h`), companion stack blend rules into `properties/overlay.xml`, and Hybrid Time-Warp WebP screen transition routes into `properties/transitions.xml`.
  - Dynamic aspect-ratio adaptation engine: all elements defined in canonical PopCap 640x480 space and mapped with sub-pixel precision across ANY aspect ratio (4:3, 3:2, 16:9, 16:10, 21:9).
  - Configurable UI modules include Adventure Map Temples (Temple 1..5, Middle), Doors (0..12 with separate `doorX/doorY` and `frogX/frogY`), navigation buttons, labels & stats, practice/survival carousel, score banner, lives banner, HUD menubar margins, dialogs, and DevHelpScreen.
  - Supports `visible="true|false"` per-element toggling across `40` layout elements (`12` MainMenu, `13` Adventure, `10` Gauntlet, `5` MoreGames), `<MainMenu space="1200x675">` canvas-space projection, `<CompositeButton>` + pixel trigger-mask hit testing (`MM_BUTTON` / `MM_BUTTON_TRIGGER` in `properties/resources_extra.xml`), and adaptive native-alpha legacy mask suppression (`zumareshandler.dll`).
  - Automated self-generating template fallbacks via `ensure_layout_xml()`, `ensure_overlay_xml()`, and `ensure_transitions_xml()` in `builder/patch_assets.py`.
- **Secret Temple 5 ("The Void") & Stage 13-1 Runtime Integration (`zumatestingkit.dll`)**:
  - Fully interactive Secret Temple 5 on Adventure Map with custom `advtemple5` and glowing door `advdoor5`.
  - Door 12 hover and double-click triggers in `zumatestingkit.dll` allowing DevTester profile to launch Stage 13-1 ("The Void") directly from the Adventure Map.
- **Pure RX Code Caves & Clean PE Compliance (`verify_pe.py`)**:
  - Zero code caves in `.text` padding, zero writable-executable (W+X) code caves, `.rdata` strictly read-only (`0x40000040`), and authentic PopCap DRM entry point `0x00589000`.

---

## Repository Structure

```text
ZuCompleluxe/
├── builder/                     # Byte-level PE patchers, code cave generators, and asset tools
│   ├── __init__.py              # PEP 517 package marker for the builder toolkit
│   ├── libwebp/                 # Bundled 32-bit libwebp headers and static archives (libwebpdemux.a, libwebpdecoder.a)
│   ├── bootstrap.bat            # Multi-tier zero-dependency toolchain bootstrap engine
│   ├── requirements.txt         # Pinned Python package dependencies for automated bootstrap
│   ├── probe_compiler.py        # 32-bit compiler detector and runtime GUI dialog suppressor
│   ├── prepare_embed.py         # Isolated-mode .pth patcher for embedded Python
│   ├── color_tables.json        # Exact RGB palette lookup tables for 12-color GIF synthesis
│   ├── customres_sigs.json      # Dynamic AOB signature definitions for custom resolution
│   ├── ensure_unpacked.py       # Ephemeral UPX decompression baseline tool
│   ├── find_target_exe.py       # Adaptive Zuma Deluxe executable discovery
│   ├── patch_anim_hook.py        # WebP drawing hooks (PreDraw and LoadImage in .anim)
│   ├── patch_assets.py           # Automated 12-color GIF synthesizer, Temple 5 & Dev Help media patcher
│   ├── patch_custommap.py        # Gauntlet Custom Map hooks (.zcm RX section)
│   ├── patch_customres.py        # .zres RX section injection, .zdata ZTable setup & resolution AOB patching
│   ├── patch_customres_assets.py # Bicubic-scaled high-res UI asset generator (imagescustomres/)
│   ├── patch_extracolor.py       # 12-color mod (.zcol RX section, vanilla fallback, palettes)
│   ├── patch_extrapath.py        # Stage 1: Board curve heap array expansion (.zep RX section)
│   ├── patch_extrapath_stage2.py # Stage 2: Runtime curve 4..10 & skull priority (.zep2 RX section)
│   ├── patch_imports.py          # Mandatory gatekeeper + dynamic loader (.zldr) & ZEP_EngineConfig v3 (.zdata)
│   ├── patch_menubar.py          # Smart menubar synthesizer for arbitrary target widths
│   ├── patch_priolayer.py        # Priority 0..20, earthquake bake & Affinity blend hooks (.zprio RX section)
│   ├── patch_testingkit.py       # Developer Testing Kit hooks (.ztk RX section, Sites A2..R)
│   ├── patch_zccredit.py         # Developer Credits & GitHub button hooks (.zcc RX section)
│   ├── pe_util.py                # Pure-Python PE parser and section manipulator
│   ├── select_folder.ps1         # Modern Windows Explorer IFileOpenDialog folder picker
│   ├── select_folder.py          # Tkinter folder picker fallback
│   ├── site_resolver.py          # Dynamic AOB & Capstone structural site resolver
│   ├── update_level_resources.py # Wrapper invoking zc_fullgame_gen for adaptive resource regeneration
│   ├── verify_pe.py              # Automated PE security, section, and export audit
│   ├── zc_fullgame_gen.c         # Adaptive pure-C assets/full-game/ scanner & Lite WebP->PNG converter
│   └── zc_zdll_pack.c            # Deflate .zdll sidecar bundler & PE timestamp/checksum stamper
├── assets/
│   ├── patch-only/               # Engine & UI assets used by Patch-Only and as base layer
│   │   ├── images/               # Handcrafted spheres, menubar tiles, outscreen.jpg & DevTester media
│   │   └── properties/           # User-editable XML configurations
│   │       ├── layout.xml        # Universal XML layout specification for all aspect ratios
│   │       ├── overlay.xml       # Companion overlay blend mode rules (<OverlayRules>)
│   │       └── transitions.xml   # Hybrid WebP screen transition routes & time-warp curves
│   └── full-game/                # Adaptive Turnkey Full-Game content (auto-scanned by domain)
│       ├── imagescustomres/      # loadingscreen.webp (148f), mmscreen.webp (151f), transitions/, mmbutton.png, mmbutton_trigger.jpg, mmmoregamesbutton.png, mmquitbutton.png, loaderbar.jpg, _loaderbar.jpg
│       ├── levels/               # 18 reconstructed levels + tzompantli + dummy, thumbnails & levels.xml
│       └── properties/           # Full-Game layout.xml overrides (visible="false" for 2D elements & <CompositeButton>)
├── docs/                         # Reverse engineering audits, memory maps, and struct notes
│   ├── ANDROID_COMPAT_BLUEPRINT_AND_HANDOFF.md # Android native runtime blueprint, Termux findings & PC roadmap
│   ├── blend_modes_specification.md # Complete mathematical & technical specification for 33 Affinity blend modes
│   ├── cached_thumbnail_and_skull_rotation.md
│   ├── credits_system.md
│   ├── custom_resolution_system.md
│   ├── layout_specification.md   # Universal aspect-ratio XML layout engine architecture & schema
│   ├── level_progression_roadmap.md # Stage 1-13 progression design (unique maps & Solar System Stage 13)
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
├── cmake/                       # CMake module helpers
│   └── sources.cmake            # Explicit C99 source and header manifest
├── compat/                       # Cross-platform native compatibility layer (Android arm64-v8a & future ports)
│   ├── ARCHITECTURE.md           # Dynamic ARM64 JIT, unique-attribute resolver & native runtime design spec
│   ├── common/                   # Shared VFS, PE/UPX patcher, image scaler, .ico extractor & curve utilities
│   ├── native_runtime/           # Dynamic ARM64 JIT, signature resolver, Win32/DDraw/BASS/GDI shim, PE loader & blitter
│   ├── pe_runtime/               # Reference PE loader & Win32 runtime shim components
│   ├── android/                  # Android build_android.sh, OpenMPT+AAudio JNI, Clay GLES2 Patcher & Runner APKs
│   └── linux/ / macos/ / ios/    # Cross-platform scaffolding for future native desktop & mobile targets
├── src/                          # C source files for the 17 modular sidecar DLLs & standalone GUI app
│   ├── zuma_hook_util.h          # Shared AOB scanner, on-disk baseline fallback & trampoline utilities
│   ├── zuma_rotator.h            # CPUID-dispatched SSE2 + fixed-point 2x2 bilinear rotated+scaled blitter
│   ├── zumadllchecker.dll.c      # Mandatory pre-launch gatekeeper, PE metadata reader & dependency UI
│   ├── zumaextraoption.c / .h / .def # Adaptive 3-D Visual Acceleration, OptionsDialog extension, locked checkboxes & INF sync
│   ├── zumacolorblind.c / .h / .def  # Un-thickened alpha + pure-black outline + color-matched glow/shadow symbol engine
│   ├── zumapriority.c / .h / .def # Unified Priority 0..20 layer, curve/ball/sparkle pools & Earthquake Bake
│   ├── zumablends.c / .h / .def  # Standalone 33 Affinity blend modes engine (D3D7 GPU + SSE2 SIMD)
│   ├── zumaoverlay.c / .h / .def # Companion stacked _overlay / _overlay1..16 engine (overlay.xml)
│   ├── zumatransition.c / .h / .def # Hybrid Time-Warp animated WebP screen transition engine
│   ├── zumatransition_math.h     # Pure C1/C2 Hybrid Time-Warp curve & checkpoint math
│   ├── zumawebploader.c / .h / .def # Universal WebP -> PNG -> JPG -> GIF loader & directory precedence
│   ├── zumawebpplayer.c / .h / .def # Demand-driven animated WebP player & auto-hibernation engine
│   ├── zrh_layout.c / .h         # XML layout parser and coordinate mapping subsystem for zumareshandler
│   ├── zumaextrapath.dll.c       # Dynamic curve 4..10, 10-hole HoleMgr & skull priority
│   ├── zumaextracolor.dll.c      # 12-ball color progression & PopCap resource tree walker
│   ├── zumacustommap.dll.c       # Gauntlet Custom Map discovery, carousel & progression
│   ├── zumacplxcredit.dll.c      # Standalone Developer Credits, zumacompleluxelogo.png banner & Tutorial/GitHub buttons
│   ├── zumatestingkit.dll.c      # Virtual DevTester profile, Temple 5, MMB cheat & DevTester Guide
│   ├── zumadisplay.dll.c         # Display & window driver, F11 borderless fullscreen, GPU hardware cursor, outscreen border
│   ├── zumareshandler.dll.c      # Resolution & viewport handler, screen repositioning, asset redirection
│   ├── zumapathattr.dll.c / .def # Curve Version 1 float32, ZPV1 trailer & explicit portal teleport driver
│   ├── outscreen_data.h          # Embedded 160x160 brick texture for pillarbox/letterbox fill
│   ├── zumawebp_player.c / .h    # Streaming RIFF chunk indexer, async WebP decoder & double-buffered frame timer
│   └── app/                      # Standalone C99 Win32 / Clay UI patcher frontend sources
├── res/                          # Application manifests, icons, embedded fonts & .rc resource scripts
├── build_app_full.bat            # Standalone Native GUI App Builder (ZuCompleluxe.exe)
├── build_app_lite.bat            # Standalone Native GUI App Builder (ZuCompleluxe-lite.exe)
├── build_full.bat                # [DEPRECATED] Legacy CLI/Batch Patcher (Full Edition)
├── build_lite.bat                # [DEPRECATED] Legacy CLI/Batch Patcher (Lite Edition)
├── CMakeLists.txt                # CMake >= 3.20 build configuration (standalone app & sidecar DLLs)
├── pyproject.toml                # PEP 621 / setuptools Python packaging & dependency manifest
├── .gitattributes                # Line ending normalizations (*.bat eol=crlf)
├── .gitignore                    # Git exclusion rules
├── LICENSE.md                    # Legal notices, GPLv3 license & interop exception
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
> Extract the downloaded release archive (`ZuCompleluxe-v0.8-windows.zip`) into its own separate folder (e.g. `Downloads\ZuCompleluxe\` or `Desktop\ZuCompleluxe\`). The patcher will safely inject the necessary modules, assets, and code caves into your target game directory.

#### Step 1: Close the Game
Ensure *Zuma Deluxe* (`Zuma.exe`) is completely closed and not running in the background.

#### Step 2: Run the Patcher
Navigate to your extracted patcher folder and launch:
- **`ZuCompleluxe.exe`** for the **Full Edition** (or build from source via `build_app_full.bat`).
- **`ZuCompleluxe-lite.exe`** for the **Lite Edition** (or build from source via `build_app_lite.bat`).

> [!WARNING]
> **Deprecation Notice (`build_full.bat` & `build_lite.bat`):**  
> The legacy Python/batch patcher scripts **`build_full.bat`** and **`build_lite.bat`** are now **Deprecated** and will likely be **removed in the next release**. Please use the standalone native GUI/CLI executables (**`ZuCompleluxe.exe`** / **`ZuCompleluxe-lite.exe`**) instead.

*(Tip: `ZuCompleluxe.exe` starts without forcing UAC at startup (`asInvoker`). If your Zuma Deluxe is installed under protected system paths like `C:\Program Files (x86)\...`, you can either right-click and choose **"Run as administrator"** from the start, or run normally and click **Patch** / **Restore** / **Launch Game** — the Diagnostic Console will automatically prompt Windows UAC elevation on demand.)*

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
3. **The ZuCompleluxe Pre-Launch Gatekeeper** (`zumadllchecker.dll`) dialog will appear:
   - It displays detected game metadata, patch version (`ZuCompleluxe v0.8`), and the real-time presence of all 17 modules in `modules\`.
   - Click **Run** to start the game!

---

### Restoring Vanilla Game (Unpatching)

ZuCompleluxe uses a strictly non-destructive **Single-Backup Architecture**. If you ever wish to revert your game to 100% vanilla:
1. Navigate to your Zuma Deluxe folder: `<ZumaDir>\modules\bak\`.
2. Copy `Zuma.exe` from `modules\bak\` back into your root Zuma Deluxe folder, replacing the patched `Zuma.exe`.
3. *(Optional)* Delete the `modules\` and `imagescustomres\` folders.
4. Your game is now restored to its authentic vanilla state.

*(Inside `ZuCompleluxe.exe`, clicking **Restore Original** performs this safely—dimming to 50% opacity and prompting **`Active Game Process`** with **`Restore Anyway`** / **`Go Back`** if `Zuma.exe` is still running.)*

---

### Android Installation & Usage (Android 8.0+ / arm64-v8a)

1. **Prerequisites**:
   - An Android 8.0+ (`arm64-v8a`, API 26+) device.
   - A legally owned retail copy of *Zuma Deluxe* (v1.0.0.1) copied to a folder on your device storage.
2. **Quick Start**:
   - Extract `ZuCompleluxe-v0.8-android.zip` (Full Edition, 17 DLLs) or `ZuCompleluxe-lite-v0.8-android.zip` (Lite Edition, 11 DLLs) and install **`ZuCompleluxe.apk`** or **`ZuCompleluxe-lite.apk`**.
   - Launch the Patcher app, grant storage access when prompted, and select your *Zuma Deluxe* game folder containing `Zuma.exe`.
   - Choose **Full-Game** (`1200x675` HD 16:9 turnkey deployment) or **Patch-Only** (custom resolution presets, custom WxH, and module toggles) and tap **Patch**.
   - When prompted, install and launch the on-device generated & signed **`Zuma Deluxe`** standalone Runner APK (which carries the retail executable icon and displays the Android pre-launch Dependency Checker synced with `properties/zucomplexconf.inf`).
3. **Adaptive Controls & Non-Destructive Restore**:
   - **Touchscreen & 3-Button Pause**: Aim on touch/drag, shoot on release, tap-hold-drag movable dialogs, use multi-finger gestures for secondary clicks, sync seamlessly at 60Hz/120Hz display refresh rates, and trigger gameplay Pause automatically via Android **Back**, **Home**, or **Recents/Overview** alongside Android back confirmation.
   - **Hardware OTG Mouse**: Plug-and-play custom 32-bit ARGB Zuma `PointerIcon` cursors, hardware drag, right/middle click, and scroll input working seamlessly without touch crosstalk.
   - **Restore**: Tap **Restore** inside the Patcher app at any time to revert the game folder cleanly to its untouched vanilla state via `bak/` conflict backups and deployment manifests.

---

### Building from Source (Windows & Android)

#### 1. Native MinGW Batch Build (Recommended Quick Build)
Ensure a 32-bit MinGW toolchain is available in `tools\w64devkit\bin\` (or `PATH`), then run:
```bat
build_app_full.bat
```

#### 2. Standard CMake Build (C99 + Win32 Resources)
Uses [CMakeLists.txt](CMakeLists.txt) and [cmake/sources.cmake](cmake/sources.cmake) to run `zc_fullgame_gen` (generating `.build/fullgame_full.rc` & `.build/zc_fullgame_full.inc`), pack zlib-compressed `.zdll` sidecar bundles, compile all 17 32-bit x86 sidecar DLLs (`bin/modules/*.dll`), build the standalone `ZuCompleluxe.exe`, and stamp valid PE timestamps/checksums:
```bat
:: Configure with 32-bit MinGW Makefiles and build
cmake -S . -B build -G "MinGW Makefiles"
cmake --build build --parallel
```
*(Pass `-DZUCOMPLELUXE_BUILD_SIDECARS=OFF` if you only want to recompile `ZuCompleluxe.exe` against existing sidecar DLLs.)*

#### 3. Python Builder Package (`pyproject.toml`)
The `builder/` PE-patching and asset toolkit includes PEP 621 / PEP 517 metadata ([pyproject.toml](pyproject.toml)) aligned with [builder/requirements.txt](builder/requirements.txt) (Python `>= 3.11`):
```bat
pip install -e .
```
Direct script execution (`python builder/verify_pe.py ...`, etc.) remains fully supported for legacy workflows.

#### 4. Android Native Build (Termux / Android SDK)
From an Android `aarch64` Termux environment with `clang`, `python3`, `android-35/android.jar`, `d8`, `zipalign`, and `apksigner` configured, build both APKs and `ZIP_DEFLATED` release archives via [compat/android/build_android.sh](compat/android/build_android.sh):
```bash
# Build both Full & Lite APKs and release ZIPs
bash compat/android/build_android.sh --all

# Or build a single edition (--full or --lite)
bash compat/android/build_android.sh --full
```
This outputs clean root APKs (`ZuCompleluxe.apk`, `ZuCompleluxe-lite.apk`) and release ZIPs (`ZuCompleluxe-v0.8-android.zip`, `ZuCompleluxe-lite-v0.8-android.zip`).

---

### Command-Line & Automation Interface (CLI)

#### Official Project Build Command (1200x675 Widescreen Standard)

> [!IMPORTANT]
> The canonical resolution standard for ZuCompleluxe widescreen UI layout is **1200x675** (16:9).
> In non-interactive mode (`--non-interactive` / `/yes` / `-y`), resolution flags (`-w 1200 -h 675` or `--res 1200x675`) are **strictly enforced** by the builder script to prevent silent regressions to vanilla 640x480.

- **`build_full.bat` / `build_lite.bat` (Legacy CLI Batch Patcher) — *Deprecated***:
  - Note that legacy batch scripts `build_full.bat` and `build_lite.bat` remain functional for automated/legacy builds in `v0.8`, though they are **Deprecated** and may be removed in the next version in favor of **`ZuCompleluxe.exe`** / **`ZuCompleluxe-lite.exe`**.

```cmd
:: Official Full Edition Build Command (Deprecated legacy batch interface)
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
| `--cli` | `-c` | Enable headless CLI mode in standalone `ZuCompleluxe.exe` | GUI Mode |
| `--restore` | | Restore original vanilla game executable and files (supports custom exe names) | Disabled |
| `--full-game` | | Select Full-Game deployment mode (`ZuCompleluxe.exe`) | Configured default |
| `--patch-only` | | Select Patch-Only deployment mode (`ZuCompleluxe.exe`) | Configured default |
| `--exe <name>` | | Explicit target executable filename inside `--dir` | Auto-detected |
| `--comp-mask <hex>` | | Hexadecimal 140-bit component toggle bitmask for Patch-Only automation | All enabled |
| `--log-file <path>` | | Append clean diagnostic log output to a file (also used for live UAC streaming) | Console only |

---

### Troubleshooting & FAQ

- **Error: "Target executable is already patched with ZuCompleluxe sections"**:
  - The patcher prevents double-patching an already-modified executable to protect binary integrity.
  - *Solution:* If you want to change resolutions or re-patch, copy the clean backup from `modules\bak\Zuma.exe` back to the root folder first, or delete the patched `Zuma.exe` and restore it from `modules\bak\`.
- **Antivirus warning on `upx.exe`**:
  - `builder/.tools/upx.exe` is fetched directly from the official UPX GitHub repository with SHA-256 verification solely to decompress retail Zuma executables. Some antivirus software flags UPX with heuristic false positives. It is completely safe.
- **Permission Denied / Access Denied when patching, restoring, or launching**:
  - If your game is in `C:\Program Files`, `C:\Program Files (x86)`, or another NTFS-protected directory, Windows restricts write access for standard users.
  - *Solutions:*
    1. When clicking **Patch**, **Restore**, or **Launch Game** in `ZuCompleluxe.exe`, accept the on-demand Windows Administrator (UAC) prompt triggered by the Diagnostic Console (cancelling UAC aborts safely with an error).
    2. Right-click `ZuCompleluxe.exe` (or legacy `build_full.bat`) and choose **"Run as administrator"** from the start.
    3. Move your Zuma Deluxe folder outside `Program Files` to a user-writable folder (e.g., `D:\Games\Zuma Deluxe`).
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

To define up to 10 curves and up to 12 ball colors in a level, configure the `<Graphics>` and `<StageProgression>` tags in `levels/levels.xml`:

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
- **Smart Image Priority & Companion Overlays**: Setting `image="bg"` automatically resolves `.webp -> .png -> .jpg -> .gif` via `zumawebploader.dll` (with `.png -> .jpg -> .gif` baseline fallback), while `zumaoverlay.dll` automatically discovers companion `<image>_overlay` / `_overlay1..N` layers blended via `properties/overlay.xml` + `zumablends.dll`.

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
GARR       0x00589000   0x00001000     0x000719   0xE0000060   [RWX/RX] GameHouse stub (adapted -> [RX] OEP_CRT when zumares.dll absent; omitted on pure PopCap builds)
.zdata     0x0058A000   0x00002000     0x002000   0xC0000040   [RW]     Zero-init sidecar IAT, ZEP_EngineConfig v3, color arrays, ZTable (+0x1800)
.zldr      0x0058C000   0x00001000     0x001000   0x60000020   [RX]     Mandatory gatekeeper check & dynamic sidecar loader
.zcol      0x0058D000   0x00001000     0x001000   0x60000020   [RX]     12-color thunks, vanilla image copy & color clamps
.anim      0x0058E000   0x00001000     0x001000   0x60000020   [RX]     ImageLib PNG->JPG->GIF swap + WebP PreDraw/LoadImage trampolines
.zep       0x0058F000   0x00001000     0x001000   0x60000020   [RX]     Stage 1: 10-curve Board heap array allocation
.zep2      0x00590000   0x00001000     0x001000   0x60000020   [RX]     Stage 2: Curve 4..10 routing, clamps & skull priority
.zcm       0x00591000   0x00001000     0x001000   0x60000020   [RX]     Gauntlet Custom Map carousel & level picker caves
.zcc       0x00592000   0x00001000     0x001000   0x60000020   [RX]     Developer Credits & interactive GitHub button caves
.ztk       0x00593000   0x00001000     0x001000   0x60000020   [RX]     Developer Testing Kit (DevTester) caves (Sites A2..R)
.zprio     0x00594000   0x00001000     0x001000   0x60000020   [RX]     Priority 0..20 (zumapriority.dll), Earthquake Bake & 33 Affinity Blends (zumablends.dll)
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
- **Source License**: All original code, scripts in `builder/`, and sidecar libraries in this repository are authored by [Rizky Bayuu](https://github.com/rizkybayuu) and contributors and licensed under the **GNU General Public License Version 3 (GPLv3)** with an **Additional Permission under GPLv3 Section 7 for Non-Commercial Runtime Interoperability** (automatically revoked upon commercial or closed-source bundling); see [LICENSE.md](LICENSE.md) for full terms and third-party notices.
- **Official Collaboration & Extra Spheres Credits**:
  - **Collaborator**: Special thanks to **JCB** (also known as **Jacob** / [JCB Game Studios](https://www.youtube.com/channel/UCBM_XH5JYb8zZi8RMLl6ysg) on YouTube, [JCBGameStudios](https://github.com/JCBGameStudios) on GitHub) for collaborating with the project and creating the official handcrafted 6 extra sphere assets (Black, Cream, Cyan, Navy, Orange, Brown) specifically designed for *Zuma Compleluxe*.
  - *Note on GitHub availability*: The developer's GitHub profile may return HTTP 404 for public visitors due to regional/sanctions restrictions affecting developers in the Russian Federation, but Jacob actively collaborates on project repositories and accepts private repository collaboration invitations.
  - *Asset Licensing*: By mutual agreement between Jacob and Rizky Bayuu, the extra sphere assets remain contributor IP and follow the project's strict non-commercial community license and Third-Party IP Disclaimer in [LICENSE.md](LICENSE.md).
