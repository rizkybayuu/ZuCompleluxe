# ZuCompleluxe (v0.9.3)

> **Version:** 0.9.3  
> **Target Game:** *Zuma Deluxe* v1.0.0.1 (GameHouse / PopCap / Steam / RealArcade / UPX PE Builds)  
> **Architecture:** 32-bit x86 Pure-C Dynamic PE Binary Patching + Modular Sidecar DLLs + Native Linux `x86_64`, Android (`arm64-v8a` / `x86_64`), macOS (`arm64` / `x86_64`), & iOS (`arm64`) Runtime  
> **Project Scope:** Core Engine Framework for the upcoming **Zuma Compleluxe** Mod  
> **Developer:** [Rizky Bayuu](https://github.com/rizkybayuu)  
> **Repositories:** [GitHub](https://github.com/rizkybayuu/ZuCompleluxe) | [GitLab](https://gitlab.com/rizkybayuu/ZuCompleluxe)  
> **Website:** [rizkybayuu.github.io/projects/ZuCompleluxe](https://rizkybayuu.github.io/projects/ZuCompleluxe)  
> **Community Discord:** [discord.gg/8cgTdExQUJ](https://discord.gg/8cgTdExQUJ)  
> **License:** [![License: GPL v3](https://img.shields.io/badge/License-GPLv3-blue.svg)](LICENSE.md) [GPLv3 License (with Interoperability Exception)](LICENSE.md)  
> **Changelog:** [CHANGELOG.md](CHANGELOG.md)

**ZuCompleluxe** is an advanced reverse-engineering and modding framework for *Zuma Deluxe* (v1.0.0.1). It modernizes the original 2003 PopCap engine through non-invasive runtime PE code caves, struct memory layout extensions, dynamic signature scanning (AOB + x86 instruction analysis), automated asset synthesis, a mandatory pre-launch integrity gatekeeper (`zumadllchecker.dll`), and 23 modular, optional feature, display, and diagnostic sidecar DLLs (**24 total sidecars**).

This framework represents the foundational engine layer (**v0.9.3**) across **Windows (XP SP3+, x86/x64)**, **Linux (`x86_64` `.AppImage` / `.tar.gz`)**, **Android (`8.0+`, API 26+, `arm64-v8a` + `x86_64` Unified Single-APK)**, **macOS (`10.9+`, `arm64` / `x86_64` / Universal `.app`)**, and **iOS / iPadOS (`13.0+`, `arm64` `.ipa`)**, engineered specifically to power **Zuma Compleluxe**—an upcoming, highly ambitious total conversion mod currently in active development.

> [!NOTE]
> **Repository Status & Full vs Lite Edition:**  
> Starting with **`v0.8.2`**, **Full Edition** ([ZuCompleluxe](https://github.com/rizkybayuu/ZuCompleluxe)) is **no longer private** and is publicly open-source on GitHub and GitLab alongside **Lite Edition** ([ZuCompleluxe-lite](https://github.com/rizkybayuu/ZuCompleluxe-lite)) under GPLv3 (with Section 7 Runtime Interoperability Exception). Both editions are kept separate because **Full Edition** bundles large animated WebP backgrounds, overlays, and screen transitions (`~145 MB`), while **Lite Edition** omits animated WebP assets and `libwebp` to stay compact and lightweight (`~32-52 MB`).

---

## Supported Operating Systems & Minimum / Maximum Specifications

| Platform | Minimum Supported OS | Maximum / Latest Tested OS | CPU / ABI & Binary Packaging | Runtime Engine & Key Requirements |
| :--- | :--- | :--- | :--- | :--- |
| **Windows** | **Windows XP SP3** (`NT 5.1`, 32-bit & 64-bit) | **Windows 11 (`24H2`/`25H2` — no hard upper cap)**; `x64` via WoW64 & `ARM64` via Prism | **32-bit `x86` (`i686`)** native (`ZuCompleluxe.exe` + `modules\*.dll`; `PE Subsystem 5.1`, `-mno-sse -mno-sse2 -mstackrealign`, `-static`) | Native Win32 PE execution with CPUID-dispatched SSE2 + pre-SSE2 scalar fallback, zero Vista+ static imports, embedded BearSSL TLS 1.2 updater (XP/Win7), on-demand UAC (`asInvoker`), and zero Registry writes (`properties/zucomplexconf.ini`). |
| **Linux** | **`x86_64` glibc `>= 2.31` / CI Ubuntu 24.04 (`glibc 2.39`), Kernel `>= 4.15`**, OpenGL 2.1 / GLES 2.0 | **Latest rolling & LTS `x86_64` distros** (Void `glibc 2.41`, Arch, Fedora 41+, Ubuntu 24.04/25.04+, Debian 12/13, SteamOS — no hard upper cap) | **`x86_64`** (`ZuCompleluxe.AppImage` Type-2 / `ZuCompleluxe-v0.9.3-linux-x86_64-64bit.tar.gz`) | Native **Patch-Time AOT ELF64** (`libzuma_aot.so`, `0` Wine, `0` Box64, `0` runtime JIT/RWX), SDL2 + OpenMPT audio, and on-demand Auto-Root (`pkexec` / `kdesu`). |
| **Android** | **Android 8.0 Oreo (`API 26`, `minSdkVersion 26`)** *(32-bit & Android `<= 7.1` unsupported)* | **Android 16 (`API 36` & newer — no hard upper cap)**; `targetSdkVersion 34`, `compileSdk 35`, **`16 KB` ELF page-aligned** (Android 15+/16+) | Unified Single-APK Multi-ABI **`arm64-v8a` + `x86_64`** (`ZuCompleluxe.apk` inside `ZuCompleluxe-v0.9.3-android-arm64-v8a_x86_64-64bit.zip`) | Native **Patch-Time AOT ELF64** + OpenGL ES 2.0 + OpenMPT/AAudio (`0` nested APKs, `0 REQUEST_INSTALL_PACKAGES`, verified in-app download + SHA-256 cert pinning, `0` Wine/Box64/RWX). Requires `MANAGE_EXTERNAL_STORAGE` for user-owned game folders. |
| **macOS** | **Intel `x86_64`:** **OS X 10.9 Mavericks** (`10.14.6` live-verified)<br>**Apple Silicon `arm64`:** **macOS 11.0 Big Sur** | **macOS 15 Sequoia / macOS 26 Tahoe (latest — no hard upper cap while OpenGL 2.1 is present)**; `14.8.9 Sonoma` Intel & `15` Apple Silicon verified | **`x86_64`**, **`arm64`**, or **Universal (`arm64;x86_64`)** `.app` / `ZuCompleluxe-v0.9.3-macos-<arch>-64bit.tar.gz` | Native Cocoa bridge + SDL2 / OpenGL 2.1 + `.zcaot` (`MAP_JIT` + `pthread_jit_write_protect_np` on `arm64`) + OpenMPT/SDL2 audio; self-contained `Contents/Frameworks/` (`MACOSX_DEPLOYMENT_TARGET=10.9` for Intel cross-version portability, zero Homebrew/Xcode/CLT required at runtime). |
| **iOS & iPadOS** | **iOS / iPadOS 13.0** (`MinimumOSVersion 13.0`) | **iOS / iPadOS 18 / 26 (latest — no hard upper cap)**; verified on `arm64` Xcode/iOS Simulator | **`arm64`** unsigned/sideloadable `.ipa` (iPhone & iPad; AltStore / SideStore / Sideloadly / TrollStore / Xcode) | Unified UIKit / OpenGL ES 2.0 (`CAEAGLLayer`) / CoreAudio `AudioQueue` single-app with `UIDocumentPickerViewController` bookmarks; **Zero-JIT** W^X interpreter + native C blitter/WebP on stock iOS, optional `MAP_JIT` `.zcaot` under `CS_DEBUGGED` (AltJIT/SideStore/Xcode). |

> **Hardware Guidance:** Minimum ~512 MB RAM (Win/Linux/macOS desktop) / 2 GB RAM (Android/iOS) and ~250 MB free disk for Full Edition patched game assets (~80 MB Lite). Recommended 2+ CPU cores and hardware OpenGL 2.1 / GLES 2.0 GPU for smooth `1200x675` animated WebP & 33 Affinity blend modes.
>
> **Supported Retail *Zuma Deluxe* Builds:** *Zuma Deluxe* v1.0.0.1 across **GameHouse** (with or without `zumares.dll`), **PopCap Retail**, **Steam**, **RealArcade**, and **UPX-packed** executables.

---

## Core Architecture & Engineering Philosophy

The framework is built upon four core reverse-engineering pillars:

### 1. `Zuma.exe`-Exclusive Binary Patching & `modules\` Isolation
Modifications are isolated cleanly from vanilla game files:
- **Exclusive Executable Modifications**: All engine modifications, hook stubs, and feature extensions are concentrated 100% within `Zuma.exe` through native PE section injection (`.zdata`, `.zldr`, `.zcol`, `.anim`, `.zep`, `.zep2`, `.zcm`, `.zcc`, `.ztk`, `.zprio`, `.zres`).
- **Dedicated `modules\` Subdirectory**: All 24 modular sidecar DLLs (`zumadllchecker.dll`, `zumawebploader.dll`, `zumawebpplayer.dll`, `zumaoverlay.dll`, `zumatransition.dll`, `zumaextracurve.dll`, `zumaextracolor.dll`, `zumacolorramp.dll`, `zumapriority.dll`, `zumablends.dll`, `zumacustommap.dll`, `zumacplxcredit.dll`, `zumatestingkit.dll`, `zumadisplay.dll`, `zumareshandler.dll`, `zumapathattr.dll`, `zumaextraoption.dll`, `zumacolorblind.dll`, `zumaerrorreport.dll`, `zumaextraskin.dll`, `zumacustompath.dll`, `zumaachievement.dll`, `zumaextraadv.dll`, `zumapopup.dll`) are housed inside `modules\` to keep the root game directory clean, while original vanilla files are backed up automatically to `bak\`.
- **Untouched Commercial Dependencies**: Third-party commercial retail dependencies—including `bass.dll` (Un4seen audio engine) and optional `zumares.dll` (GameHouse DRM handshake, when present)—remain 100% untouched vanilla. When `zumares.dll` is absent (PopCap retail, Steam, RealArcade, or standalone GameHouse executables), `ZuCompleluxe` automatically strips `zumares.dll` + `GARR`-scoped thunks and adapts the GameHouse wrapper directly to `OEP_CRT` so `zumares.dll` is never required at launch.

### 2. Mandatory Gatekeeper (`zumadllchecker.dll`) & Pre-Launch Diagnostics
Unlike the 23 optional feature and diagnostic sidecars, `modules\zumadllchecker.dll` is a **strictly binding dependency**:
- **Hard Gatekeeper Enforcement in `.zldr` (`0x0058C000`)**: Before loading any optional feature modules or executing game code, `.zldr` enforces `modules\zumadllchecker.dll`. If `zumadllchecker.dll` is missing or fails to load, `Zuma.exe` displays a modal error dialog and immediately terminates via `ExitProcess(1)`.
- **Dynamic PE Version Metadata Extraction**: Reads `ProductName`, `CompanyName`, `FileVersion`, `SpecialBuild`, and `FileName` dynamically from `Zuma.exe`'s Win32 PE Version Resource (`VS_FIXEDFILEINFO` and `\VarFileInfo\Translation`) with zero hardcoded game strings.
- **Classic Adaptive Diagnostic Dialog**: Displays game metadata, patch version (`ZuCompleluxe v0.9.3`), developer link (**Rizky Bayuu** with clickable GitHub & GitLab vector icons), license (`GPLv3 License`), aspect ratio, resolution, and real-time presence checks for all 24 modules in `modules\` (with interactive `[Sidecars]` toggles synced 3-way with the Patcher & `zumaextraoption.dll` via unified `properties/zucomplexconf.ini`), adapting automatically to Windows/Linux/Android Light & Dark modes.

### 3. 100% Independent & Optional Feature Sidecars (Zero-Dependency Graceful Degradation)
Every feature sidecar DLL in ZuCompleluxe is completely optional and independent:
- **Dynamic Runtime Sidecar Loader (`.zldr`)**: `DataDirectory[1]` (Import Directory) preserves only valid vanilla DLL descriptors (omitting `zumares.dll` and `GARR`-scoped thunks when bypassing a missing `zumares.dll`) so the Windows PE loader never aborts startup if optional feature sidecars or `zumares.dll` are removed. At startup (after `zumadllchecker.dll` approval), `.zldr` dynamically loads present feature DLLs from `modules\` via `LoadLibraryA` and populates `.zdata` IAT slots via `GetProcAddress` before transferring execution cleanly to the `GARR` stub or `OEP_CRT`.
- **Airtight Per-Hook IAT Fallbacks**: Every code cave across `.zcol`, `.anim`, `.zep2`, `.zcm`, `.zcc`, `.zprio`, and `.ztk` performs a null-check on its `.zdata` IAT pointer before calling into any sidecar:
  - **Missing `zumaextracolor.dll`**: In-engine fallback copies all 36 vanilla ball/powerup `Image*` globals into `.zdata` lookup arrays and clamps Adventure/Gauntlet curves to `<= 6` colors.
  - **Missing `zumaextracurve.dll`**: Curves 4..10 are safely ignored (`<= 3` curves), and `STAGE2_HOLE_BG_END` (Cave M) + `STAGE2_STATIC_BOARD_DRAW` (Cave L) automatically restore the vanilla `FUN_00407250` hole drawing loop so skulls and glowing eye animations render normally.
  - **Missing `zumacustommap.dll`**: Gauntlet mode falls back to the 12 vanilla stages and standard level pickers.
  - **Missing `zumacplxcredit.dll`**: Credits roll falls back to the vanilla credit table (`0x00503A08` / `0x0054948C`) and standard fonts.
  - **Missing `zumatestingkit.dll`**: User profile dialog, stage unlocking, Gauntlet defaults, Help screen, and button rendering run as pure vanilla.
  - **Missing `zumawebploader.dll` / `zumawebpplayer.dll` / `zumaoverlay.dll`**: Image loader falls back directly to PopCap's built-in ImageLib (`.png -> .jpg -> .gif` order enabled by `.anim`), skipping animated WebP decoding and companion `_overlay` stacks cleanly.
  - **Missing `zumatransition.dll` (or absent transition `.webp` assets)**: Screen switches execute PopCap's instantaneous vanilla transitions with zero overhead.
  - **Missing `zumapriority.dll` / `zumablends.dll`**: Renders standard vanilla layers `0..4` with default PopCap draw modes independently or in any hybrid combination.
  - **Missing or unchecked `zumawebpplayer.dll` / `zumacolorblind.dll` (`zumaextraoption.dll`)**: In-game `Options` checkboxes for `Animated WebP` and `Colorblind Mode` become non-clickable locked stone-gray controls (`create_locked_gray_image` matching `DialogButtonLocked.jpg`) while preserving their saved `true`/`false` values in `properties/zucomplexconf.ini`.
  - **Missing `zumaextraoption.dll` / `zumacolorblind.dll`**: `OptionsDialog` reverts to vanilla `"3-D Hardware Acceleration"` + 3 checkboxes cleanly, and balls/frog dots render cleanly without high-contrast glowing symbol overlays.
  - **Missing `zumaerrorreport.dll`**: Fatal runtime exceptions fall back to PopCap's standard Win32 crash handler without generating the interactive Hybrid Clay report or `<game_dir>/crash.txt` dump.
  - **Missing `zumaextraskin.dll`**: Conditional `when="..."` elements default to base/`none` behavior (ignored cleanly by vanilla `LevelParser`), `<StageProgression var1..var13>` attributes are ignored, and Gauntlet displays standard maps without skin selection.
  - **Missing `zumacustompath.dll`**: Level asset paths use Zuma's stock directory resolution without relative `./` / `../` / `dir="..."` path rewriting.
  - **Missing `zumacolorramp.dll`**: `zumaextracolor.dll` falls back seamlessly to static per-stage `ZEC_NumColors` assignment with vanilla clump density and static curve settings.
  - **Missing `zumaachievement.dll`**: The Achievement & Reward Trophy overlay, trophy card export, and progression triggers are skipped cleanly with zero impact on core gameplay.
  - **Missing `zumaextraadv.dll`**: Adventure mode defaults to the standard single `<StageProgression>` chain cleanly without multi-mode `<AdventureMode>` switching.
  - **Missing `zumapopup.dll`**: Loading screens run directly without the delayed tips popup or `? TIPS` corner pill.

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
    - **Full-Game Mode**: Turnkey `1200x675` HD (16:9) modded experience featuring 20 reconstructed levels (`spiral`..`overunder` across Stages 1–12, including *Celestial Serpent* in Slots `3-5`, `6-5`, `9-5`, `12-5` and *Sun Monolith* in Slots `6-6`, `9-6`, `12-6`), Stage 1-6 signature level (`tzompantli`), `assets/full-game/imagescustomres/` custom UI & Main Menu overrides (`148`-frame `loadingscreen.webp`, `151`-frame `mmscreen.webp`, `transitions/loading_to_mainmenu_{000..120}.webp`, `mmbutton.png`, `mmbutton_trigger.jpg`, `mmmoregamesbutton.png` (`ABOUT`), `mmquitbutton.png`, `loaderbar.jpg`, `_loaderbar.jpg`), `assets/full-game/properties/layout.xml`, handcrafted 3D-shaded spheres, and adaptive **Option-A + 2-domain** non-destructive conflict & native-alpha underscore mask backups (`bak/<domain>/`, `bak/images/`, `bak/.fullgame_deployed`).
    - **Patch-Only Mode**: Customizable modding mode defaulting to `640x480` vanilla with selectable resolution presets, custom `W x H` inputs, sphere pipeline selection, and granular component toggles.
  - **Resizable Adaptive Clay UI, Preferences, Presets & Token-Auth Auto-Updater**: Free window resizing down to `640x560` with automatic single-column / two-column card reflow, adaptive inline-below submenu expansion (`View -> Theme`, `Help -> Auto-Update`) when narrow/portrait menus would clip right flyouts, `DIAGNOSTIC CONSOLE` 2D scrolling + `Copy` / `Clear` actions, independent **Preferences** & **Patch Presets** dialogs, dual-provider GitHub & GitLab Releases failover (`rizkybayuu/ZuCompleluxe` via direct Personal Access Token auth), one-click game folder restoration, and full CLI headless automation (`--cli`, `--patch-only`, `--full-game`, `--dir`, `--exe`, `--comp-mask`, `--log-file`, `-y`, `--restore`, `--screenshot`).
  - **Live Diagnostic Console, Active Game Safeguards & On-Demand UAC Elevation**: Starts normally as standard user (`asInvoker`, zero automatic UAC at startup); inspects folder/executable write permissions on protected paths (such as `C:\Program Files (x86)\...`), logs an `[ADMIN]` prompt in the Diagnostic Console and requests Windows UAC on demand when clicking **Patch**, **Restore**, or **Launch Game** (streaming elevated output live if approved, or reporting `Administrator privileges were not granted` if cancelled), plus real-time running `Zuma.exe` detection with a **`Quit Game`** control.

- **Native Linux & Android Compatibility Ports (`ZuCompleluxe.AppImage` & Unified Single-APK `ZuCompleluxe.apk`)**:
  - **Patch-Time AOT ELF64 Binary Translator, Unique-Attribute Resolver & Pure-C Native Runtime (`compat/native_runtime/`, `ZC_AOT_BUNDLE_VERSION = 7`)**: Executes retail `Zuma.exe` from any retail/publisher release alongside all 24 sidecar DLLs (`20` active DLLs in Lite) natively on **Android 8.0+ (`arm64-v8a` + `x86_64`, API 26+, `16 KB` page-aligned)**, **Linux (`x86_64` `.AppImage`)**, **macOS (`10.9+` Intel / `11.0+` Apple Silicon)**, and **iOS / iPadOS (`13.0+`, `arm64`)** via a W^X Patch-Time AOT ELF64 compiler (`zc_aot_compiler`, `0` runtime JIT / `0` RWX on Android/Linux), dynamic signature resolver (`zc_guest_resolver`), separated sidecar `ImageBase` addresses (`0` overlaps), `DDImage` blitter acceleration, ARM64 NEON `pal8` paths, GLES `.bgr` shader swizzle + double-buffered swap, Android ADPF `APerformanceHintManager` (API 33+), OpenMPT + AAudio / SDL2 audio, native `libwebp`/`libjpeg`/`libpng16`, and Registry-free INI (`properties/zucomplexconf.ini`).
  - **Unified Single-APK Android App (`ZuCompleluxe.apk` & `ZuCompleluxe-lite.apk`)**: Combines the `nicbarker/clay` GLES2 Patcher **and** the integrated native Runner inside a single v2/v3-signed Multi-ABI APK (`0` nested APKs, `0 REQUEST_INSTALL_PACKAGES`, verified in-app APK download to `Download/ZuCompleluxe/` with HTTPS/host + ZIP/DEX + anti-downgrade + SHA-256 cert pinning). Features **Full-Game** (`1200x675`) and **Patch-Only** modes, pure-C on-device PE patching & UPX unpacking, procedural image scaling, non-destructive case-insensitive backup/restore (`bak/`), adaptive inline-below portrait menus, 2D touch-drag scrolling in `DIAGNOSTIC CONSOLE`, clickable **GitHub** & **GitLab** icons, and token-based auto-update checks.
  - **Integrated Android Runner & Adaptive Dual-Input System (`ZumaRunnerActivity.java`)**: Launches patched games directly from the unified app with a Portrait/Landscape Pre-Launch Dependency Checker (exact 8-field `Game & Patch Information` parity with Windows `zumadllchecker.dll`), integrated Android Storage Permission grant, editable target Zuma folder, `properties/zucomplexconf.ini` sync, 60Hz/120Hz native display refresh sync, 3-button Android gameplay pause (**Back**, **Home**, and **Recents/Overview**), and adaptive dual-input controls supporting **touchscreen** (aim-on-press / shoot-on-release, tap-hold-drag for movable dialogs) and **hardware OTG mouse** (native 32-bit ARGB custom Zuma cursors + hardware drag) simultaneously with zero input crosstalk.
  - **Native Linux Desktop Patcher GUI, CLI & SDL2 Runner (`compat/linux/`)**: Ships **`zucompleluxe-gui`**, **`zucompleluxe-patcher`** CLI, and **`zucompleluxe-runner`** inside `ZuCompleluxe.AppImage`, adding adaptive inline-below submenus, 2D console drag/scroll, standalone `<App Name>.AppImage` & `.desktop` export, in-game `Options -> Fullscreen` + `F11` toggling, and on-demand **`pkexec` / `kdesu`** Auto-Root for protected directories.

- **Pre-Launch Module & Dependency Checker (`zumadllchecker.dll`)**:
  - Mandatory gatekeeper dialog executed prior to engine initialization, powered by `nicbarker/clay` (`src/app/clay.h` v0.14) declarative flexbox auto-layout (`ZDC_BuildClayLayout`, `ZDC_RenderClayCommandsGdi`) with dynamic window height calculation (`656px` width fitting all 24 module rows — 22 gameplay/diagnostic + 2 `.zres` — cleanly inside their groupboxes with zero bottom-border clipping), uniform `92px` key-value label columns across `Game & Patch Information`, and word-wrapped descriptions and footer tips.
  - Dynamically queries PE version resources (`Product`, `Publisher`, `Version`, `Special Build`, `Target File`) alongside `ZuCompleluxe v0.9.3` metadata, `GPLv3 License` notice, and [Rizky Bayuu](https://github.com/rizkybayuu) paired with clickable **GitHub** and **GitLab** vector icons.
  - Verifies the status of all 24 sidecar modules inside `modules\` (`[OK] Required`, `[OK] Present`, `[MISSING]`), exports `ZDC_IsModuleEnabled`, and shares `[Sidecars]` + `CompMask` 3-way with the Patcher & `zumaextraoption.dll` in `properties/zucomplexconf.ini`.
- **Cross-Platform Crash & Error Reporter (`zumaerrorreport.dll`, `zuma_linux_error_ui.c`, `ZumaRunnerActivity.java`)**:
  - Replaces legacy PopCap Win32 SEH / `MessageBoxA` fatal crash popups with an adaptive Light/Dark Hybrid dialog sharing `zumadllchecker.dll`'s outer chrome (GroupBoxes, Checker buttons, balanced `Crash & Fault Summary`) and a 1:1 `DIAGNOSTIC CONSOLE` inner viewport (`JetBrains Mono` 12px, syntax-colored lines, 6px vertical right & horizontal bottom scrollbars with mouse-wheel and 2D click/touch-drag panning).
  - Automatically writes diagnostics to `<game_dir>/crash.txt` and provides **Copy Report**, **Report on GitHub**, **Report on GitLab**, and **Close** buttons across Windows, Linux, and Android.
- **Adaptive 3-D Visual Acceleration & Extended In-Game Options (`zumaextraoption.dll`, `src/zuma_rotator.h`)**:
  - Upgrades PopCap's legacy `"3-D Hardware Acceleration"` option (ID 4) to adaptive **`"3-D Visual Acceleration"`** (`[ExtraOptions] Visual3D=1` default ON): keeps DirectDraw safely in fast 32-bit/16-bit system RAM canvas (`mIs3D=0`) — eliminating Direct3D 7 `Test3D` >4 GB VRAM overflows, single-pixel alpha errors, `HKLM` permission failures, and WDDM lock stalls — while hooking `DDImage::BltRotated`, `MemoryImage::BltRotated`, `SexyAppBase::Is3DAccelerated` (caller-scoped), and `Gun::DrawScaled` with a CPUID-dispatched **SSE2 + pre-SSE2 scalar fixed-point 2x2 bilinear renderer** (supporting RGBA colorize tinting, `DRAWMODE_ADDITIVE` glow, rolling 50-frame balls, ball/coin shadows, powerup glow, bomb float coords, explosion rotation, skull rotation, spinning menu sunbursts, floating text filtering, and scaled+rotated frog zoom).
  - Extends `Zuma.exe`'s in-game `Options` dialog directly below `3-D Visual Acceleration` with two persistent checkboxes synced to `[ExtraOptions]` in `properties/zucomplexconf.ini`: **`Animated WebP`** (`ZWP_SetGlobalEnabled` toggle for low-end systems) and **`Colorblind Mode`** (`ZCB_SetEnabled` toggle).
  - Connected exclusively to `zumawebpplayer.dll` (`Animated WebP`) and `zumacolorblind.dll` (`Colorblind Mode`): whenever either backing DLL is omitted or unchecked in `zumadllchecker.dll`, its Options checkbox locks non-interactive, preserves its saved `true`/`false` state in `zucomplexconf.ini` without resetting to `false`, and renders a dynamic in-memory stone-gray clone of `checkbutton` / `checkboxsliver` / `checkboxcap` matching `DialogButtonLocked.jpg` (zero baked assets in `assets/`).
- **High-Contrast Glowing Colorblind Symbol Overlay Sidecar (`zumacolorblind.dll`, `_baSymbol.jpg`, `_baDotSymbol.jpg`)**:
  - Preserves original full PopCap ball and frog `baDotz` colors untouched while loading PopCap alpha-image resources `images/_baSymbol.jpg` (`384x32`, 12x `32x32`) and `images/_baDotSymbol.jpg` (`180x15`, 12x `15x15`) once in-memory and pre-baking 6 uncolorized 32-bit ARGB sheets (eliminating 2D colorize double-premultiplication): natural un-thickened linear alpha cores framed by a tight pure-black outline (`0,0,0`) + color-matched soft outer shadow (`DRAWMODE_NORMAL`), dual-scale 2D Gaussian color-matched additive neon glow (`DRAWMODE_ADDITIVE`), radial center-faded powerup sheets so Bomb/Slow/Backwards/Accuracy icons stay sharp alongside the outlined glowing emblem, and crisp `15x15` `baDotz` sheets. Draws over track balls, flying shot bullets, powerup balls, frog mouth ball (rendered above `FrogBodyTop` in `Gun::Draw`), and back-dot indicators (rotated in 3D HW acceleration mode, upright in 2D software mode with matched orbit kinematics).
- **Standalone Native Patcher Pipeline (`ZuCompleluxe.exe` & `ZuCompleluxe-lite.exe`)**:
  - Zero Python or compiler dependencies at runtime — pure C99 native patcher with adaptive executable discovery (`*.exe` >= 300 KB with PopCap/Zuma signatures), transparent UPX decompression, non-destructive backup idempotency (`bak/`), automatic 12-color sphere/GIF synthesis, Secret Temple 5 deployment, high-res UI asset scaling (`imagescustomres/`), and on-demand elevation (Windows UAC / Linux `pkexec` & `kdesu`).
- **Gauntlet Custom Map Subsystem (`zumacustommap.dll` & `.zcm`)**:
  - Automatically discovers custom maps defined in `levels/levels.xml` outside of Adventure `StageProgression` (up to 256 custom maps) and adds them to the Gauntlet carousel.
  - Supports custom `<Gauntlet>` XML tags and preserves natural 4-tier rank progression (7 stages -> Eagle, 14 -> Jaguar, 21 -> Sun God).
  - Enforces a 3-tier Gauntlet thumbnail lookup priority (`levels/perm_thumbnails/` -> `levels/zupather_thumbnails/` -> `levels/cached_thumbnails/`) via `hk_GetLevelThumbnail` in `zumareshandler.dll`, enhances `hk_cached_thumbnail_scale` with priority-aware `<Sprite>` / `<Cutout>` (`pri=0..9`) and rotated skull compositing, and bundles 21 pre-rendered `320x240` full-composite `.jpg` thumbnails under `assets/full-game/levels/perm_thumbnails/`.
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
  - Appends custom credits (`70` total entries: `ZuCompleluxe Project` in scaled Native Alien font + centered `zumacompleluxelogo.png` banner, `Rizky Bayuu "Lamp?x"`, `RizyDr "OrbSlingers/MUZ"` / Mr Update Zuma for 2D Concept Art, UI Art, Music & Sound Design, `JCB Game Studios`, tutorial author `exavity` + interactive `Tutorial` stone button, Beta Testers, and Special Thanks) terminating with side-by-side interactive **`GitHub`** and **`GitLab`** stone buttons (`DialogButton.jpg`) that open the project URLs via `ShellExecuteA`.
- **Multi-Curve Architecture (Up to 10 Paths)**:
  - Bypasses the native 3-curve limitation (`curve`, `curve2`, `curve3`), providing scalable runtime support for up to 10 concurrent active ball curves (`curve4` through `curve10`) per level.
- **Dynamic Multi-Skull Subsystem (10 Holes) & Priority-Aware Rendering**:
  - Native physical hole allocation for up to 10 skulls with automatic multi-curve mouth-opening interpolation (`max` percentage across feeding curves).
  - Priority-aware layering (`Overlay [prio P] -> Skull [prio P] -> Balls [prio P]`) ensuring same-priority cutouts never occlude skulls while higher-priority cutouts cover lower-priority skulls naturally.
- **Official Handcrafted Extra Spheres Mode (High Quality GIFs)**:
  - Official handcrafted 12-ball sprite sheets (`baBallBlack.gif`, `baBallCream.gif`, `baBallCyan.gif`, `baBallNavy.gif`, `baBallOrange.gif`, `baBallBrown.gif`) authored in collaboration with **Jacob / JCB** ([JCB Game Studios](https://www.youtube.com/channel/UCBM_XH5JYb8zZi8RMLl6ysg)), customized and re-shaded in **Blender** by Rizky Bayuu for enhanced **3D shading**.
  - Automated row detection dynamically computes sprite sheet frame counts from actual image dimensions and alphagrid masks, preventing sprite stretching or animation artifacts.
  - Configurable in patcher: **Official** handcrafted spheres (default) or **Legacy** algorithmic palette LUT transformation (`--spheres=official` / `--spheres=legacy`).
- **Dynamic Widescreen Backdrop Auto-Centering & Outscreen Clipping (`zumareshandler.dll`)** *(New in v0.6.1)*:
  - Supports arbitrary custom backdrop dimensions (e.g. 1057x675 or 1200x675 full widescreen) for `loadingscreen.jpg`, `mmscreen.jpg`, and `gauntscreen.jpg`.
  - Dynamically calculates visible width and auto-shrinks tiling brick borders (`outscreen.jpg`): if the backdrop fills the full widescreen, outscreen margins shrink to 0 px.
  - Resolves PopCap widget clipping mask (`w[0x1B] = 0`), eliminating black voids on the right edge of stretched backdrops.
  - Fixes the idle mouse hover black screen bug on `LoadingScreen` by preserving the backbuffer and eliminating full-screen clears inside graphics constructors.
  - Restores `AdventureScreen` composite temple layering (`IMG_ADVTEMPLE1..4`, `IMG_ADVMIDDLE`, `IMG_ADVTEMPLE2V`, `IMG_ADVTEMPLE3V`), removing misaligned layer offsets.
- **Dedicated 12-Color Sidecar (`zumaextracolor.dll` & `.zcol`)**:
  - Expands Zuma's 6 ball colors to 12 colors (`Blue`, `Yellow`, `Red`, `Green`, `Purple`, `White`, `Orange`, `Navy`, `Cyan`, `Black`, `Cream`, `Brown`) with dynamic stage/rank progression (Cream and Brown appearing synchronously in Adventure Stage 13+ and Gauntlet Sun God 8+) and PopCap resource tree walking.
- **Dynamic 2-Layer Unbounded Color Ramp & RAM Balancing (`zumacolorramp.dll`)**:
  - Hooks `CurveMgr::AddPendingBalls` cleanly across VC70 & VC80 (receiving per-level handoff from `zumaextracolor.dll`) to ramp live ball colors alongside Zuma Bar progress (`0..100%`), adjust clump `repeat`/`single` density dynamically per active colors and curve count (`1P..6P+`), and balance `speed`, `start`, `slowfactor`, and powerup frequencies strictly in RAM on `>= 8`-color levels.
  - **Layer 1 (Declarative XML)** parses `<Settings colorramp="..." />` (`"4@0,5@35"`, `"6..10@68"`, `"7..12@75"`, `"off"`/`"flat"`, single values) & `rampbalance="off"` dynamically via `realloc`-backed `levels.xml` lookup; **Layer 2 (Unbounded Fallback)** dynamically computes canonical `4 / 6 / 8 / 10 / 12` ramps across arbitrary stage indices, sub-levels (`1-6..1-100+`, `14+`), Gauntlet tiers, and curve counts (`1P..10P+`) without touching vanilla `levels.xml` in Patch-Only mode.
- **Universal WebP Loader, Animated Playback & Stacked Overlays (`zumawebploader.dll`, `zumawebpplayer.dll`, `zumaoverlay.dll` & `.anim`)**:
  - Replaces legacy `zumawebpbg.dll` + `zumawebpsprite.dll` with three focused, composable modules:
    - **`zumawebploader.dll`**: Hooks `ImageLib::GetImage` across `levels/`, `images/`, and `imagescustomres/` with strict `.webp -> .png -> .jpg -> .gif` priority, `imagescustomres/` directory precedence, re-entry stem protection (`_loadingscreen` / `loadingscreen_`), and native-alpha `.webp` & `.png` protection against legacy `_alpha.*` overrides. (In-PE `.anim` AOB patching also flips PopCap's native ImageLib order from `.jpg -> .png -> .gif` to `.png -> .jpg -> .gif` in both Full and Lite builds.)
    - **`zumawebpplayer.dll`**: Automatically animates all detected multi-frame `.webp` assets across level backgrounds, sprites, cutouts `0..20`, UI screens, buttons, dialogs, and overlays via a streaming RIFF `ANMF` chunk decoder (`zumawebp_player.c`), an asynchronous worker thread with O(1) double-buffered pointer swaps (`wp_update`), `Graphics::DrawImage*` / `ZWP_NotifyDrawn` demand-driven playback that auto-hibernates undrawn slots after `400 ms` (`0` decoder RAM/CPU for preloaded off-screen levels), random-seek / slot-pause exports (`ZWP_GetSlotInfo`, `ZWP_SetSlotFrame`, `ZWP_SetSlotPaused`), and lockless negative/path lookup caches.
    - **`zumaoverlay.dll` + `properties/overlay.xml`**: Dynamically discovers companion `<image>_overlay` / `_overlay1`..`_overlay16` assets over any game image and defaults them to `Normal` blend mode automatically without hardcoded rules, while allowing optional `<OverlayRules>` overrides with Affinity blend modes.
- **Hybrid WebP Screen Transition Engine (`zumatransition.dll` & `properties/transitions.xml`)** *(Full Only)*:
  - Intercepts UI panel switches (`LoadingScreen -> MainMenu`, `MainMenu <-> Adventure / Gauntlet / MoreGames`) via 100% AOB dynamic hooks, preserves vanilla *"Resume Saved Game?"* prompts, suppresses `WidgetMover` horizontal slide animations cleanly, and falls back instantaneously when transition `.webp` assets are absent.
  - Combines the remaining gap `G` to the next 30-frame checkpoint `C` (`0, 30, 60, 90, 120`) + camera motion clip `D` (`30` frames) through smooth Hybrid Time-Warp curves (`front_weighted`, `quintic`, `hermite`, `linear`) starting and landing at `1.0x`, synced with `zumawebpplayer.dll` across `packed` (150-frame), `split` (`_CCC.webp`), or `single` clips.
- **Arbitrary Custom Resolution & Display Engine (`zumadisplay.dll`, `zumareshandler.dll` & `.zres`)** *(New in v0.5.1)*:
  - Decoupled into two specialized sidecars: `zumadisplay.dll` (window subclassing, F11/Alt+Enter fullscreen, 3D acceleration preservation, GPU hardware cursor handling, DirectDraw PrimarySurface letterbox Blt, mouse remapping, and outscreen brick rendering) and `zumareshandler.dll` (dynamic AOB coordinate scanning, screen layout patching, dialog centering, board clip rect expansion, stone menubar HUD margins, and `CreateFileA` asset redirection to `imagescustomres/` with fallback to `images/`).
  - Dynamically scales every screen, dialog, and UI element to any target resolution >= 480x320 at runtime (configured in GUI or via `--res <WxH>` in CLI).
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
- **Procedural 3-Theme Outscreen Brick Border Renderer (`zumadisplay.dll` & `images/outscreen.jpg`)**:
  - Pillarbox/letterbox margins (windowed and fullscreen menu/credits screens) are tiled using pure-C99 procedurally synthesized `480x160` 3-theme Perlin masonry tiles (`images/outscreen.jpg`) generated from retail temple assets at patch time — zero external downloads or static image arrays required.
- **Smart Stone Menubar Generator**:
  - Synthesizes `menubar.jpg` + `_menubar.gif` for any target width from reference tiles in `assets/patch-only/images/`. HUD compartments (Lives, Stage, Score, Zuma Bar, Menu) are always native `1:1` scale; only bridge fill segments are stretched. Bridge alpha smoothstep-blended to zero at narrow widths.
  - Menubar HUD element positions are synchronized with `zumareshandler.dll` coordinate patches.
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
  - Automated self-generating XML template fallbacks inside the native asset patcher (`layout.xml`, `overlay.xml`, and `transitions.xml`).
- **Secret Temple 5 ("The Void") & Stage 13-1 Runtime Integration (`zumatestingkit.dll`)**:
  - Fully interactive Secret Temple 5 on Adventure Map with custom `advtemple5` and glowing door `advdoor5`.
  - Door 12 hover and double-click triggers in `zumatestingkit.dll` allowing DevTester profile to launch Stage 13-1 ("The Void") directly from the Adventure Map.
- **Pure RX Code Caves & Clean PE Compliance**:
  - Zero code caves in `.text` padding, zero writable-executable (W+X) code caves, `.rdata` strictly read-only (`0x40000040`), and authentic PopCap DRM entry point `0x00589000`.
- **Loading-Screen Tips Popup (`zumapopup.dll`)**:
  - Delayed 9-slice loading-screen tips popup (`<LoadingPopup>` in `properties/layout.xml`) with randomized tips, hover-pause, `<` / `>` / `X` controls, gold countdown bar, and a collapsible `? TIPS` Cancun pill on both 4:3 and widescreen displays.
- **Achievements, Reward Trophies & Multi-Mode Adventure (`zumaachievement.dll`, `zumaextraadv.dll`)**:
  - In-game Achievement & Trophy system with custom reward frog skins/VFX/profile titles, trophy card export, and multi-mode `<AdventureMode>` selector (`<StageProgression>`, `<StageProgression2>`, etc.); documented in [docs/achievement_system_specification.md](docs/achievement_system_specification.md).
- **Streaming Stability, Game Mode & 5-OS Native Crash Catcher**:
  - Screen recording and Discord streaming stability (no `singleTask` hijack, `FLAG_KEEP_SCREEN_ON`, EGL swap recovery, `AAUDIO_ALLOW_CAPTURE_BY_ALL`, iOS `MixWithOthers`), Android/iOS Game Mode, ADPF `APerformanceHintManager` (API 33+), `WayPointMgr::CalcPerp` crash guard (`0x004074B4`), and synchronous fault capture across Android (`libsigchain`-safe -> `crash.txt` + `showErrorReportDialog`) and iOS (`UIAlertController`).

---

## Repository Structure

```text
ZuCompleluxe/
├── builder/                     # Native C asset/sidecar build helpers & bundled libwebp
│   ├── libwebp/                 # Bundled 32-bit libwebp headers and static archives (libwebpdemux.a, libwebpdecoder.a)
│   ├── zc_fullgame_gen.c        # Adaptive pure-C assets/full-game/ scanner & Lite WebP->PNG converter
│   └── zc_zdll_pack.c           # Deflate .zdll sidecar bundler & PE timestamp/checksum stamper
├── assets/
│   ├── patch-only/               # Engine & UI assets used by Patch-Only and as base layer
│   │   ├── images/               # Handcrafted spheres, menubar tiles, outscreen.jpg & DevTester media
│   │   └── properties/           # User-editable XML configurations
│   │       ├── layout.xml        # Universal XML layout specification for all aspect ratios
│   │       ├── overlay.xml       # Companion overlay blend mode rules (<OverlayRules>)
│   │       └── transitions.xml   # Hybrid WebP screen transition routes & time-warp curves
│   └── full-game/                # Adaptive Turnkey Full-Game content (auto-scanned by domain)
│       ├── imagescustomres/      # loadingscreen.webp (148f), mmscreen.webp (151f), transitions/, mmbutton.png, mmbutton_trigger.jpg, mmmoregamesbutton.png, mmquitbutton.png, loaderbar.jpg, _loaderbar.jpg
│       ├── levels/               # 20 reconstructed levels (incl. serpents, overunder) + tzompantli + dummy, 21 perm_thumbnails & levels.xml
│       └── properties/           # Full-Game layout.xml overrides (visible="false" for 2D elements & <CompositeButton>)
├── docs/                         # Reverse engineering audits, memory maps, and struct notes
│   ├── ANDROID_COMPAT_BLUEPRINT_AND_HANDOFF.md # Android native runtime blueprint & Multi-ABI roadmap
│   ├── LINUX_COMPAT_BLUEPRINT_AND_HANDOFF.md   # Linux x86_64 AppImage GUI, CLI, Runner & Auto-Root blueprint
│   ├── SIGNING_AND_TRUST.md      # GitLab CI code signing, OS trust & binary verification guide
│   ├── achievement_system_specification.md # Achievements, rewards, trophies & unlock specification
│   ├── blend_modes_specification.md # Complete mathematical & technical specification for 33 Affinity blend modes
│   ├── extravar_skins_specification.md # ExtraVar per-skin <Graphics> variables (<Frog>, <DispName>, <Curve>, etc.)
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
├── compat/                       # Cross-platform native compatibility layer (Linux x86_64 & Android arm64-v8a / x86_64)
│   ├── ARCHITECTURE.md           # Patch-Time AOT ELF64 translator, unique-attribute resolver & native runtime design spec
│   ├── common/                   # Shared VFS, PE/UPX patcher, image scaler, brand icons, edition caps & curve utilities
│   ├── native_runtime/           # Patch-Time AOT ELF64 compiler, signature resolver, Win32/DDraw/BASS/GDI shim, PE loader & blitter
│   ├── pe_runtime/               # Reference PE loader & Win32 runtime shim components
│   ├── linux/                    # Linux build_linux.sh, AppImage builder, Clay GUI, CLI, SDL2 Runner, Checker, Error UI & signing script
│   ├── android/                  # Android build_android_pc.sh, build_android.sh, OpenMPT+AAudio JNI & Unified Single-APK patcher/runner
│   ├── macos/                    # Native macOS Cocoa/SDL2 port (arm64/x86_64/Universal .app, OS X 10.9+ Intel / 11.0+ ARM64)
│   └── ios/                      # Native iOS/iPadOS UIKit/GLES2/CoreAudio port (arm64 .ipa, iOS 13.0+)
├── src/                          # C source files for the 24 modular sidecar DLLs & standalone GUI app
│   ├── zuma_abi.h                # Shared VC70/VC80 edition bias & pre-resolved .zabi header definitions
│   ├── zuma_conf_path.h          # Shared protected-folder zucomplexconf.ini resolver (%LOCALAPPDATA% / POSIX fallback)
│   ├── zuma_hook_util.h          # Shared AOB scanner, on-disk baseline fallback & trampoline utilities
│   ├── zuma_portable_reg.h       # Early ADVAPI32 Registry IAT hook persisting PopCap keys in zucomplexconf.ini
│   ├── zuma_rotator.h            # CPUID-dispatched SSE2 + fixed-point 2x2 bilinear rotated+scaled blitter
│   ├── zumadllchecker.dll.c      # Mandatory pre-launch gatekeeper, PE metadata reader & dependency UI
│   ├── zumaerrorreport.c / .h / .def # Cross-platform Hybrid Clay Crash & Error Reporter + crash.txt writer
│   ├── zumaextraoption.c / .h / .def # Adaptive 3-D Visual Acceleration, OptionsDialog extension, locked checkboxes & INI sync
│   ├── zumacolorblind.c / .h / .def  # Un-thickened alpha + pure-black outline + color-matched glow/shadow symbol engine
│   ├── zumapriority.c / .h / .def # Unified Priority 0..20 layer, curve/ball/sparkle pools & Earthquake Bake
│   ├── zumablends.c / .h / .def  # Standalone 33 Affinity blend modes engine (D3D7 GPU + SSE2 SIMD + global alpha)
│   ├── zumaoverlay.c / .h / .def # Companion stacked _overlay / _overlay1..16 engine (overlay.xml)
│   ├── zumatransition.c / .h / .def # Hybrid Time-Warp animated WebP screen transition engine
│   ├── zumatransition_math.h     # Pure C1/C2 Hybrid Time-Warp curve & checkpoint math
│   ├── zumawebploader.c / .h / .def # Universal WebP -> PNG -> JPG -> GIF loader & directory precedence
│   ├── zumawebpplayer.c / .h / .def # Demand-driven animated WebP player & auto-hibernation engine
│   ├── zrh_layout.c / .h         # XML layout parser and coordinate mapping subsystem for zumareshandler
│   ├── zumaextracurve.dll.c      # Dynamic curve 4..10, 10-hole HoleMgr & skull priority
│   ├── zumaextracolor.dll.c      # 12-ball color progression & PopCap resource tree walker
│   ├── zumacolorramp.c / .h / .def # Dynamic 2-layer unbounded color ramp & RAM balancing engine
│   ├── zumacustommap.dll.c       # Gauntlet Custom Map carousel & progression
│   ├── zumacplxcredit.dll.c      # Standalone Developer Credits, zumacompleluxelogo.png banner & Tutorial/GitHub buttons
│   ├── zumatestingkit.dll.c      # Virtual DevTester profile, Temple 5, MMB cheat & DevTester Guide
│   ├── zumadisplay.dll.c         # Display & window driver, F11 borderless fullscreen, GPU hardware cursor, outscreen border
│   ├── zumareshandler.dll.c      # Resolution & viewport handler, screen repositioning, asset redirection
│   ├── zumapathattr.dll.c / .def # Curve Version 1 float32, ZPV1 trailer & explicit portal teleport driver
│   ├── zumaextraskin.c / .h / .def  # Parameterized level variants (<Variant>, var1..13, <SkinSwitcher>, when="...")
│   ├── zumacustompath.c / .h / .def # Relative forward/backward level asset path resolver (./, ../, /, @/)
│   ├── zumaachievement.c / .h / .def # Achievement, reward trophy, skins/VFX & trophy card export engine
│   ├── zumaextraadv.c / .h / .def # Multi-mode <AdventureMode> progression selector
│   ├── zumapopup.c / .h / .def   # Delayed 9-slice loading-screen tips popup & ? TIPS pill
│   ├── zumawebp_player.c / .h    # Streaming RIFF chunk indexer, async WebP decoder & double-buffered frame timer
│   └── app/                      # Standalone C99 Win32 / Clay UI patcher frontend sources
├── res/                          # Application manifests, icons, embedded fonts & .rc resource scripts
├── build_app_full.bat            # Standalone Native GUI App Builder (ZuCompleluxe.exe)
├── build_app_lite.bat            # Standalone Native GUI App Builder (ZuCompleluxe-lite.exe)
├── CMakeLists.txt                # CMake >= 3.20 build configuration (standalone app & 24 sidecar DLLs)
├── SECURITY.md                   # Code signing policy, clean-room provenance & security disclosure
├── .gitattributes                # Line ending normalizations (*.bat eol=crlf)
├── .gitignore                    # Git exclusion rules
├── LICENSE.md                    # Legal notices, GPLv3 license & interop exception
├── CHANGELOG.md                  # Version release history
└── README.md                     # Project documentation
```

---

## Build & Installation Instructions

### Prerequisites
1. **Supported Operating Systems**:
   - **Windows**: **Windows XP SP3+** (`32-bit x86` or `64-bit x64` via WoW64 / `ARM64` via Prism).
   - **Linux**: Modern `x86_64` distributions (`.AppImage` / `.tar.gz`, SDL2 + OpenGL 2.1 / GLES 2.0).
   - **Android**: **Android 8.0+** (`API 26+`, `arm64-v8a` + `x86_64` Unified Single-APK, `16 KB` aligned).
   - **macOS**: **OS X 10.9+** (Intel `x86_64`) / **macOS 11.0+** (Apple Silicon `arm64`, `.app`).
   - **iOS & iPadOS**: **iOS / iPadOS 13.0+** (`arm64` sideloadable `.ipa`).
2. **Authentic *Zuma Deluxe* Game**: A legally owned working installation of *Zuma Deluxe* v1.0.0.1 (GameHouse, PopCap retail, Steam, RealArcade, or UPX-packed retail build).
3. **Zero Runtime Dependencies**:
   - Standalone `ZuCompleluxe.exe`, `ZuCompleluxe.AppImage`, `ZuCompleluxe.apk`, `ZuCompleluxe.app`, and `ZuCompleluxe.ipa` run out-of-the-box with zero Python, Wine, Box64, or compiler setup.

---

### Recommended: Install via ZuLauncher
For non-destructive isolation (keeping your root *Zuma Deluxe* directory 100% clean Vanilla), install [**ZuLauncher**](https://github.com/rizkybayuu/ZuLauncher/releases) (`v0.2.3+`) on any supported OS, open your *Zuma Deluxe* folder, and use the built-in **ZuCompleluxe Wizard** to download/install Full (`24` DLLs) or Lite (`20` DLLs) directly into `extras/`.

---

### Windows Installation & Patching (`Windows XP SP3+`)

> [!TIP]
> **Separate Folder or Directly Inside Your *Zuma Deluxe* Folder — Both Work!**  
> You can extract `ZuCompleluxe-v0.9.3-windows-x86-32bit.zip` into its own separate folder (e.g. `Downloads\ZuCompleluxe\`) **or directly into your *Zuma Deluxe* folder** alongside `Zuma.exe`. Placing `ZuCompleluxe.exe` inside the game folder is completely safe and lets the patcher auto-detect and pre-select that folder immediately on startup!

1. **Close the Game**: Ensure *Zuma Deluxe* (`Zuma.exe`) is completely closed (or use the built-in **`Quit Game`** button inside ZuCompleluxe).
2. **Run `ZuCompleluxe.exe`**:
   - Launch **`ZuCompleluxe.exe`** (Full Edition, 24 DLLs) or **`ZuCompleluxe-lite.exe`** (Lite Edition, 20 active DLLs).
   - Runs as standard user (`asInvoker`). If your game resides in a protected folder such as `C:\Program Files (x86)\...`, Windows UAC is requested on demand only when clicking **Patch**, **Restore**, **Quit Game**, or **Launch Game**.
3. **Select Your Zuma Deluxe Folder**: Click **Browse...** (or let auto-detection locate your directory) and choose the folder containing `Zuma.exe`.
4. **Choose Mode, Resolution & Spheres**:
   - **Full-Game**: Turnkey `1200x675` HD (16:9) deployment with 20 reconstructed levels, animated WebP screens/transitions, custom layout (`layout.xml`), and bundled overlays/thumbnails.
   - **Patch-Only**: Custom resolution (`640x480` vanilla, `1200x675`, or any custom `W x H >= 480x320`), **Official** vs **Legacy** 6 extra spheres, and granular sidecar toggles.
5. **Patch Automatically**: Click **Patch Zuma Deluxe**. ZuCompleluxe automatically creates a byte-exact vanilla backup in `bak\`, unpacks UPX in-RAM if packed, deploys all 24 sidecar DLLs into `modules\`, syncs `properties\zucomplexconf.ini` (zero Windows Registry writes), injects PE RX code caves (`.zdata`..`.zres`), and generates required visual assets.
6. **Launch & Play**: Click **Launch Game** (or run `Zuma.exe`). In the **ZuCompleluxe Pre-Launch Checker** (`zumadllchecker.dll`), verify all modules show `[OK]` (and customize optional toggles if desired), then click **Run**. Press **`F11`** or **`Alt+Enter`** at any time to toggle borderless fullscreen.
7. **Restore Vanilla**: Click **Restore Original** in `ZuCompleluxe.exe` (or copy `bak\Zuma.exe` back to the game root and remove `modules\` / `imagescustomres\`).

---

### Linux Installation & Patching (`Linux x86_64`)

1. **Extract & Make Executable**:
   ```bash
   tar -xzf ZuCompleluxe-v0.9.3-linux-x86_64-64bit.tar.gz
   chmod +x ZuCompleluxe.AppImage
   ./ZuCompleluxe.AppImage
   ```
2. **Patch Your Retail *Zuma Deluxe* Folder**:
   - Copy your retail *Zuma Deluxe* v1.0.0.1 Windows folder onto your Linux drive. You can run `ZuCompleluxe.AppImage` from anywhere and choose the folder via **Browse...**, or place `ZuCompleluxe.AppImage` right inside the *Zuma Deluxe* folder alongside `Zuma.exe` so it stays in one place.
   - Choose **Full-Game** (`1200x675`) or **Patch-Only** (`>= 480x320`, Official/Legacy spheres, sidecar toggles).
   - Click **Patch**. On protected/root-owned directories, accept the on-demand **Auto-Root (`pkexec` / `kdesu`)** prompt. The patcher backs up vanilla files to `bak/`, injects PE code caves, deploys all 24 sidecars, and builds the native **Patch-Time AOT ELF64** binary (`libzuma_aot.so`, zero Wine / Box64).
   - *(Optional)* Export a standalone **`<App Name>.AppImage`** and desktop launcher (`.desktop`) directly from the GUI for one-click direct game launching.
3. **Launch & Gameplay**:
   - Click **Launch Game** (or launch your exported `<App Name>.AppImage`). The Linux **Pre-Launch Checker** appears before starting the game.
   - Toggle fullscreen via in-game **Options -> Fullscreen** or **`F11`** / **`Alt+Enter`**. Fatal runtime faults open the native Linux Error Reporter and save `<game_dir>/crash.txt`.
   - On narrow windows/screens, submenus (`View -> Theme`, `Help -> Auto-Update`) automatically expand inline below; `DIAGNOSTIC CONSOLE` and Error Reporter support both vertical and horizontal wheel/scrollbar/drag panning.
4. **Restore Vanilla**: Click **Restore Original** in the GUI or run `./ZuCompleluxe.AppImage restore "/path/to/Zuma Deluxe"`.

---

### Android Installation & Patching (`Android 8.0+ / API 26+`, Unified Single-APK)

1. **Copy Retail Game Files**: Copy your legally owned *Zuma Deluxe* v1.0.0.1 desktop folder (containing `Zuma.exe` and retail assets) onto your device storage (e.g. `/sdcard/Games/Zuma Deluxe`).
2. **Install the Single APK**: Extract `ZuCompleluxe-v0.9.3-android-arm64-v8a_x86_64-64bit.zip` and install **`ZuCompleluxe.apk`** (one unified Multi-ABI APK supporting `arm64-v8a` + `x86_64` with `16 KB` page alignment — **no separate Runner APK install required**).
3. **Grant Storage Permission & Select Folder**: Open **ZuCompleluxe**, grant All Files Access (`MANAGE_EXTERNAL_STORAGE`) when prompted so the patcher can back up and patch your external game folder non-destructively, then pick your *Zuma Deluxe* folder.
4. **Configure & Patch**:
   - Select **Full-Game** (`1200x675` HD 16:9) or **Patch-Only** (presets, custom `W x H >= 480x320`, Official/Legacy spheres, module toggles).
   - Tap **Patch**. Pure-C on-device patching backs up vanilla files (`bak/`), unpacks UPX, patches PE sections, compiles/readies native Patch-Time AOT ELF64 (`0` runtime JIT / `0` RWX), scales assets, and deploys all 24 modules into `modules/`.
   - *(UI Tip: In portrait orientation, submenus such as `View -> Theme` and `Help -> Auto-Update` expand cleanly inline below the menu row, and both `DIAGNOSTIC CONSOLE` and the Error Reporter support smooth 2D vertical + horizontal touch-drag scrolling.)*
5. **Launch Directly Inside Unified Runner**:
   - Tap **Launch Game** directly inside the app — the integrated native Runner (`ZumaRunnerActivity`) opens the Android **Pre-Launch Dependency Checker** (8-field `Game & Patch Information` parity + clickable GitHub/GitLab icons + `zucomplexconf.ini` sync), then tap **Run** to play.
6. **Adaptive Dual Controls & Gameplay**:
   - **Touchscreen (6-Gesture Parity) & 3-Button Pause**: Hover on press / left-click on short release, `420 ms` long-press or 2-finger tap for right-click (swap color, zero double-click spam), 2-finger long-press for middle-click, double-tap + drag for movable dialogs, 2-finger swipe for scroll (`WM_MOUSEWHEEL`), 60Hz/120Hz display refresh sync, ADPF performance hints (API 33+), Game Mode / streaming support, and automatic Pause on Android **Back**, **Home**, and **Recents/Overview**.
   - **Hardware OTG Mouse**: Plug-and-play custom 32-bit ARGB Zuma cursors, drag, right/middle click, and wheel input with zero touch crosstalk.
7. **Restore Vanilla**: Open **ZuCompleluxe** and tap **Restore Original** at any time to restore untouched vanilla files from `bak/`.

---

### macOS Installation & Patching (`OS X 10.9+` Intel / `macOS 11.0+` Apple Silicon)

1. Extract **`ZuCompleluxe-v0.9.3-macos-<arch>-64bit.tar.gz`** (`arm64`, `x86_64`, or `universal`) and move `ZuCompleluxe.app` to `/Applications` (or any writable folder).
2. Remove quarantine on first launch (ad-hoc signed bundle, not Apple Developer ID notarized):
   ```bash
   xattr -dr com.apple.quarantine ZuCompleluxe.app
   ```
3. Launch `ZuCompleluxe.app`, select your retail *Zuma Deluxe* folder via the native `NSOpenPanel` picker, choose **Full-Game** or **Patch-Only**, and click **Patch** (deploys all 24 sidecar modules and `.zcaot` runtime). See [compat/macos/README.md](compat/macos/README.md).

---

### iOS & iPadOS Installation & Patching (`iOS / iPadOS 13.0+`, `arm64` `.ipa`)

1. Download **`ZuCompleluxe-v0.9.3-ios-arm64-64bit.ipa`**.
2. Sideload and sign the `.ipa` using **AltStore**, **SideStore**, **Sideloadly**, **TrollStore**, or **Xcode**.
3. Copy your retail *Zuma Deluxe* folder into the Files app, open **ZuCompleluxe**, grant bookmark access via `UIDocumentPickerViewController`, patch on-device, and launch directly inside the unified app (zero-JIT W^X default; optional `MAP_JIT` `.zcaot` under `CS_DEBUGGED`). See [compat/ios/README.md](compat/ios/README.md).

---

### Mobile & Desktop Controls Reference

- **Desktop (Windows / Linux / macOS)**: Mouse aim/shoot, right-click to swap color, **`F11`** / **`Alt+Enter`** for borderless fullscreen, and mouse wheel / scrollbar panning in dialogs and `DIAGNOSTIC CONSOLE`.
- **Mobile (Android & iOS)**:
  - **Patcher & Checker UI**: Single tap (click), `420 ms` long-press or 2-finger tap (right-click), touch/2-finger scroll.
  - **In-Game (6-Gesture Parity)**: Hover on press / left-click on short release, `420 ms` long-press or 2-finger tap (right-click / swap), 2-finger long-press (middle-click), double-tap + drag (move dialogs), 2-finger swipe (scroll), plus hardware OTG mouse/keyboard (`KEYCODE_BACK -> VK_ESCAPE` outside gameplay).
- **Loading-Screen Tips (`zumapopup.dll`)**: Hover to pause the countdown bar, use `<` / `>` / `X` to browse or hide, and tap `? TIPS` to reopen.

---

### Building from Source (Windows, Linux, macOS, iOS & Android)

All platforms build strictly from pure-C99/CMake/NDK native toolchains with zero legacy batch/Python patcher scripts:

#### 1. Windows (`build_app_full.bat` / `CMakeLists.txt`)
Ensure a 32-bit MinGW toolchain is available in `tools\w64devkit\bin\` (or `PATH`), then run:
```bat
build_app_full.bat
```
Or build directly with [CMakeLists.txt](CMakeLists.txt) and [cmake/sources.cmake](cmake/sources.cmake) to compile all 24 32-bit x86 sidecar DLLs (`bin/modules/*.dll`), generate Full-Game resources via `zc_fullgame_gen`, pack `.zdll` bundles via `zc_zdll_pack`, and link `ZuCompleluxe.exe` (`-march=i686 -mno-sse -mno-sse2 -mstackrealign`, PE Subsystem `5.1`):
```bat
cmake -S . -B build -G "MinGW Makefiles"
cmake --build build --parallel
```
*(Pass `-DZUCOMPLELUXE_BUILD_SIDECARS=OFF` to recompile only `ZuCompleluxe.exe` against existing sidecars.)*

#### 2. Linux (`compat/linux/build_linux.sh`)
Builds `ZuCompleluxe.AppImage` and `ZuCompleluxe-v0.9.3-linux-x86_64-64bit.tar.gz` (plus optional Lite edition with `--all`):
```bash
bash compat/linux/build_linux.sh --full --appimage --tarball
```

#### 3. Android Multi-ABI Unified Single-APK (`compat/android/build_android_pc.sh` & `build_android.sh`)
On Linux/WSL PC with Android NDK (`r27c+`) and SDK Build-Tools (`35.0.1`), cross-compile the `16 KB` aligned Multi-ABI (`arm64-v8a` + `x86_64`) APK:
```bash
# Recommended PC cross-build (Full or --all for Full + Lite)
bash compat/android/build_android_pc.sh --full
```
Or from an on-device Android `aarch64` Termux environment via [compat/android/build_android.sh](compat/android/build_android.sh):
```bash
bash compat/android/build_android.sh --full
```

#### 4. macOS (`compat/macos/build_macos.sh`)
```bash
bash compat/macos/build_macos.sh --full --arm64
bash compat/macos/build_macos.sh --full --x86_64 --minos 10.9
bash compat/macos/build_macos.sh --full --universal
```

#### 5. iOS & iPadOS (`compat/ios/build_ios.sh`)
```bash
bash compat/ios/build_ios.sh --full --device
bash compat/ios/build_ios.sh --full --sim
```

---

### Code Signing, Digital Signatures & Binary Verification

Windows Authenticode signing via [SignPath Foundation](https://signpath.org/) (powered by [SignPath.io](https://about.signpath.io/)) is **planned / pending re-application and is NOT yet active** (deferred until broader public community adoption). Current releases are verified via **`SHA256SUMS.txt`**, **GPG2 detached signatures (`.asc`, `KEYS.asc`)**, **Sigstore `cosign`** (Linux), **APK v2+v3** (Android), **ad-hoc `codesign`** (macOS), and **unsigned `.ipa`** (iOS). Full policy and trust portal submission steps are documented in [SECURITY.md](SECURITY.md) and [docs/SIGNING_AND_TRUST.md](docs/SIGNING_AND_TRUST.md).

- **GPG Signing Key Fingerprint:** `6CC86944895CFB3EFF3BE21553A09B141189CCAA`
- **Verify Release Checksums & Signature:**
  ```bash
  gpg --import KEYS.asc
  sha256sum -c SHA256SUMS.txt
  gpg --verify SHA256SUMS.txt.asc SHA256SUMS.txt
  ```

| Platform | Artifact / Package ID | Signature Authority & Scheme | Fingerprint / Verification Command |
| :--- | :--- | :--- | :--- |
| **Windows** (`x86`/`x64`) | `ZuCompleluxe.exe` (24 embedded clean-room DLLs) | **SHA-256 + GPG2 (`.asc`)** *[Active]*; **SignPath Foundation** HSM Authenticode *[Planned / Pending Re-Application]* | `sha256sum -c SHA256SUMS.txt`<br>`gpg --verify *.asc` *(and `Get-AuthenticodeSignature .\ZuCompleluxe.exe` once SignPath is active)* |
| **Linux** (`x86_64`) | `ZuCompleluxe.AppImage`, `SHA256SUMS.txt` | **SHA-256**, **GPG2** (`.asc`), keyless **Sigstore `cosign`** (`.sigstore.json`) | `sha256sum -c SHA256SUMS.txt`<br>`gpg --verify SHA256SUMS.txt.asc SHA256SUMS.txt`<br>`cosign verify-blob --bundle ZuCompleluxe.AppImage.sigstore.json --certificate-oidc-issuer https://gitlab.com --certificate-identity-regexp "^https://gitlab\.com/rizkybayuu/ZuCompleluxe//" ZuCompleluxe.AppImage` |
| **Android** (`arm64-v8a` + `x86_64`) | `ZuCompleluxe.apk` (`com.rizkybayuu.zucompleluxe`) | **APK Signature Scheme v2 + v3** (`v1` JAR disabled) | **Signer DN:** `CN=Rizky Bayuu, OU=ZuCompleluxe, O=ZuCompleluxe, C=ID`<br>**SHA-256:** `2B:00:87:AF:6A:84:59:F2:CE:94:DB:34:8B:87:3E:05:BA:10:B5:E6:AE:AD:B2:CB:5F:A9:57:D3:61:85:41:73`<br>`apksigner verify --print-certs ZuCompleluxe.apk` |
| **macOS** (`arm64` / `x86_64`) | `ZuCompleluxe.app` (`com.rizkybayuu.zucompleluxe`) | **Ad-hoc / self-signed (`Entitlements.plist`)** + **SHA-256 / GPG2 (`.asc`)** | `codesign --verify --deep --strict ZuCompleluxe.app` |
| **iOS & iPadOS** (`arm64`) | `ZuCompleluxe-*-ios-arm64-64bit.ipa` | **Unsigned sideloadable `.ipa`** + **SHA-256 / GPG2 (`.asc`)** | `unzip -l ZuCompleluxe-*-ios-arm64-64bit.ipa` *(signed at install by AltStore / SideStore / Sideloadly / TrollStore / Xcode)* |

**Security & Anti-Dropper Properties:**
- **Unified Single-APK (`0` Nested APKs, `0 REQUEST_INSTALL_PACKAGES`) & Verified Release Downloader:** Android builds bundle all Patcher and Runner ABIs directly inside `lib/<abi>/` with **zero embedded `.apk` files** and **zero `REQUEST_INSTALL_PACKAGES` / `UPDATE_PACKAGES_WITHOUT_USER_ACTION` permissions**, downloading release archives over HTTPS from trusted GitHub/GitLab hosts, validating ZIP/DEX/anti-nested-APK structure + anti-downgrade + signing-certificate SHA-256 pinning, saving the verified `.apk` to `Download/ZuCompleluxe/`, and opening system Downloads for user installation.
- **Strict W^X AOT Execution (`0` RWX):** Linux and Android native execution uses Patch-Time AOT ELF64 translation (`libzuma_aot.so`) with zero runtime JIT RWX pages.
- **Hardened Mobile Manifest & Zero Telemetry:** `usesCleartextTraffic="false"`, `allowBackup="false"`, `ZumaRunnerActivity exported="false"`, zero analytics/ad SDKs, and zero external Windows Credential Manager reads.

---

### Command-Line & Automation Interface (CLI)

#### Official Standalone CLI Examples

```cmd
:: Windows: Patch Full-Game (1200x675) non-interactively
ZuCompleluxe.exe --cli --dir "C:\Games\Zuma Deluxe" --full-game --width 1200 --height 675

:: Windows: Patch Custom Resolution (1080p)
ZuCompleluxe.exe --cli --dir "C:\Games\Zuma Deluxe" --patch-only --res 1920x1080
```

```bash
# Linux AppImage: Headless CLI patch / restore
./ZuCompleluxe.AppImage patch "/path/to/Zuma Deluxe" --full-game --res 1200x675
./ZuCompleluxe.AppImage restore "/path/to/Zuma Deluxe"
```

#### Supported Windows CLI Options (`ZuCompleluxe.exe --cli`):

| Option | Shorthand | Description | Default |
| :--- | :--- | :--- | :--- |
| `--dir <path>` | `-d <path>` | Path to the target Zuma Deluxe installation folder | Interactive Picker |
| `--width <w>` | `-w <w>` | Target game width in pixels (minimum: `480`) | Configured default |
| `--height <h>`| `-h <h>` | Target game height in pixels (minimum: `320`) | Configured default |
| `--res <WxH>`  | | Combined resolution shortcut (e.g. `--res 1200x675`) | Configured default |
| `--cli` | `-c` | Enable headless CLI mode in standalone `ZuCompleluxe.exe` (`-y` / `--non-interactive` also accepted) | GUI Mode |
| `--restore` | | Restore original vanilla game executable and files (supports custom exe names) | Disabled |
| `--full-game` | | Select Full-Game deployment mode (`ZuCompleluxe.exe`) | Configured default |
| `--patch-only` | | Select Patch-Only deployment mode (`ZuCompleluxe.exe`) | Configured default |
| `--spheres=<mode>` | | Choose 6 extra ball spheres pipeline (`--spheres=official` or `--spheres=legacy`) | Configured default |
| `--exe <name>` | | Explicit target executable filename inside `--dir` | Auto-detected |
| `--comp-mask <hex>` | | Hexadecimal 141-bit component toggle bitmask for Patch-Only automation | All enabled |
| `--log-file <path>` | | Append clean diagnostic log output to a file (also used for live UAC streaming) | Console only |

---

### Troubleshooting & FAQ

- **Permission Denied / Access Denied when patching, restoring, or launching**:
  - If your game is in `C:\Program Files`, `C:\Program Files (x86)`, or a root-owned Linux directory, standard users lack write access.
  - *Solutions:*
    1. When clicking **Patch**, **Restore**, **Quit Game**, or **Launch Game**, accept the on-demand Windows Administrator (UAC) or Linux `pkexec`/`kdesu` authentication prompt triggered automatically.
    2. Start `ZuCompleluxe.exe` as Administrator (or run via `sudo` on Linux) manually.
    3. Move your Zuma Deluxe folder to a user-writable folder.
- **Can I re-patch a folder multiple times?**
  - Yes! Because the original vanilla executable is safely archived in `bak\`, the patcher always uses the clean vanilla baseline whenever re-patching.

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

- **Multi-Path**: Curves `curve4` through `curve10` are automatically bound by `zumaextracurve.dll`.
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

## Credits & Acknowledgments

All contributors credited inside **ZuCompleluxe** (`zumacplxcredit.dll`):

- **Project Lead, Software Developer, Reverse Engineer, Concept Designer, Level Designer & 3D Artist**: **Rizky Bayuu (`Lamp?x`)** — [GitHub](https://github.com/rizkybayuu) | [GitLab](https://gitlab.com/rizkybayuu)
- **2D Concept Artist, UI Art Designer, Music Composer & Sound Designer**: **RizyDr (`OrbSlingers/MUZ` / Mr Update Zuma)** — [YouTube](https://www.youtube.com/channel/UCXkXqOU5R7Ft1_x9Vjd5X3A)
- **Sphere Set Designer & Colorblind Symbol Designer**: **Jacob / JCB** — [JCB Game Studios (YouTube)](https://www.youtube.com/channel/UCBM_XH5JYb8zZi8RMLl6ysg)
- **Sphere Set Tutorial Author**: **exavity** — [Sphere Set Tutorial](https://docs.google.com/document/d/1r_KdqZQQsUdAmtNl4gLhT8th3Cg8yfGYHp8cUhTfJVI/)
- **Beta Testers**: Alex Zuma, JCB Game Studios, Scavanger `"Hostile"`, RizyDr `"OrbSlingers/MUZ"`, p6t15, Baldi145, Aizad Md Saleh
- **Special Thanks To**: Teal `"Blitz"`, IMCurseDC

---

## Community & Related Projects

- **Discord Community:** [discord.gg/8cgTdExQUJ](https://discord.gg/8cgTdExQUJ)
- **ZuLauncher (Multi-Platform ModLoader):** [GitHub](https://github.com/rizkybayuu/ZuLauncher) | [GitLab](https://gitlab.com/rizkybayuu/ZuLauncher)
- **ZuCompleluxe Lite (20 DLLs, Zero WebP):** [GitHub](https://github.com/rizkybayuu/ZuCompleluxe-lite) | [GitLab](https://gitlab.com/rizkybayuu/ZuCompleluxe-lite)
- **ZuLuxer (Zuma Luxor Enhanced, 18 DLLs):** [GitHub](https://github.com/rizkybayuu/ZuLuxer) | [GitLab](https://gitlab.com/rizkybayuu/ZuLuxer)
- **ZuPather (Desktop Path & Layout Maker):** [GitHub](https://github.com/rizkybayuu/ZuPather) | [GitLab](https://gitlab.com/rizkybayuu/ZuPather) | [Website](https://rizkybayuu.github.io/projects/ZuPather)

---

## License & Legal Disclaimer

- **Trademarks & Copyrights**: *Zuma* and *Zuma Deluxe* are registered trademarks and copyrights of **PopCap Games, Inc.** (a subsidiary of **Electronic Arts Inc.**). The retail edition analyzed in this project originates from the **GameHouse, Inc.** distribution channel.
- **Non-Commercial Research**: This repository is an independent reverse engineering and software preservation project conducted strictly for educational and interoperability purposes under statutory exemptions (e.g., 17 U.S.C. Section 1201(f)). It is not affiliated with or endorsed by PopCap Games, Electronic Arts, or GameHouse.
- **No Assets Distributed**: This repository does not distribute any proprietary game assets (such as `.pak` archives, audio tracks, or retail executables). Users must legally own an authentic retail copy of *Zuma Deluxe* (v1.0.0.1) to apply the patches.
- **Source License**: All original code, scripts in `builder/`, and sidecar libraries in this repository are authored by [Rizky Bayuu](https://github.com/rizkybayuu) and contributors and licensed under the **GNU General Public License Version 3 (GPLv3)** with an **Additional Permission under GPLv3 Section 7 for Non-Commercial Runtime Interoperability** (automatically revoked upon commercial or closed-source bundling); see [LICENSE.md](LICENSE.md) for full terms and third-party notices.
- **Community Assets & Collaborator Licensing**:
  - Handcrafted 6 extra sphere assets (Black, Cream, Cyan, Navy, Orange, Brown) and colorblind symbol designs by **Jacob / JCB** ([JCB Game Studios](https://www.youtube.com/channel/UCBM_XH5JYb8zZi8RMLl6ysg)), along with 2D Concept Art, UI Art, Music, and Sound Design by **RizyDr (`OrbSlingers/MUZ` / [Mr Update Zuma](https://www.youtube.com/channel/UCXkXqOU5R7Ft1_x9Vjd5X3A))**, remain contributor IP contributed strictly under mutual agreement for free, non-commercial community distribution (see [LICENSE.md](LICENSE.md)).
