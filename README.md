# ZuCompleluxe (v0.9.3)

> **Version:** 0.9.3 (Full Edition)  
> **Target Game:** *Zuma Deluxe* v1.0.0.1 (GameHouse / PopCap / Steam / RealArcade / UPX PE Builds)  
> **Architecture:** 32-bit x86 Pure-C Dynamic PE Binary Patching + 24 Modular Sidecar DLLs + Native 5-OS Runtime (`ZC_AOT_BUNDLE_VERSION = 7`)  
> **Project Scope:** Core Engine Framework for **Zuma Compleluxe**  
> **Developer:** [Rizky Bayuu](https://github.com/rizkybayuu)  
> **Lite Edition:** [ZuCompleluxe Lite (20 Active DLLs, Zero WebP)](https://github.com/rizkybayuu/ZuCompleluxe-lite)  
> **Repositories:** [GitHub](https://github.com/rizkybayuu/ZuCompleluxe) | [GitLab](https://gitlab.com/rizkybayuu/ZuCompleluxe)  
> **Website:** [rizkybayuu.github.io/projects/ZuCompleluxe](https://rizkybayuu.github.io/projects/ZuCompleluxe)  
> **Community Discord:** [discord.gg/8cgTdExQUJ](https://discord.gg/8cgTdExQUJ)  
> **Changelog:** [CHANGELOG.md](CHANGELOG.md)  
> **Security & Signing Policy:** [SECURITY.md](SECURITY.md) | [docs/SIGNING_AND_TRUST.md](docs/SIGNING_AND_TRUST.md)  
> **License:** [GPLv3 License (with Interoperability Exception)](LICENSE.md)

**ZuCompleluxe** is a reverse-engineering and modding framework for *Zuma Deluxe* (v1.0.0.1). It modernizes the original 2003 PopCap engine through non-invasive runtime PE code caves, struct memory layout extensions, dynamic signature scanning (AOB + x86 structural analysis), automated asset synthesis, a mandatory pre-launch integrity gatekeeper (`zumadllchecker.dll`), and 23 modular optional feature, display, and diagnostic sidecar DLLs (**24 total sidecars**).

Neither this repository nor its release artifacts contain proprietary PopCap executables, `.pak` archives, audio tracks, or commercial game assets. Users must supply their own legal copy of *Zuma Deluxe* (v1.0.0.1).

> [!NOTE]
> **Full vs Lite Edition:**  
> Both **Full Edition** ([ZuCompleluxe](https://github.com/rizkybayuu/ZuCompleluxe)) and **Lite Edition** ([ZuCompleluxe-lite](https://github.com/rizkybayuu/ZuCompleluxe-lite)) are publicly open-source under GPLv3 (with Section 7 Runtime Interoperability Exception). Full Edition bundles animated WebP backgrounds, stacked companion overlays, and hybrid WebP screen transitions (`24` sidecar DLLs, `~145 MB`), while Lite Edition omits animated WebP assets and `libwebp` (`20` active sidecar DLLs, `~32-52 MB`).

---

## Supported Operating Systems & Minimum / Maximum Specifications

| Platform | Minimum Supported OS | Maximum / Latest Tested OS | CPU / ABI & Binary Packaging | Runtime Engine & Key Requirements |
| :--- | :--- | :--- | :--- | :--- |
| **Windows** | **Windows XP SP3** (`NT 5.1`, 32-bit & 64-bit) | **Windows 11 (`24H2`/`25H2` -- no hard upper cap)**; `x64` via WoW64 & `ARM64` via Prism | **32-bit `x86` (`i686`)** (`ZuCompleluxe.exe` + 24 `modules\*.dll`; `PE Subsystem 5.1`, `-mno-sse -mno-sse2 -mstackrealign`, `-static`) | Native Win32 PE execution, CPUID-dispatched SSE2 + pre-SSE2 scalar fallback, zero Vista+ static imports, embedded BearSSL TLS 1.2 updater, on-demand UAC (`asInvoker`), zero Registry writes (`properties/zucomplexconf.ini`). |
| **Linux** | **`x86_64` glibc `>= 2.31` / CI Ubuntu 24.04 (`glibc 2.39`), Kernel `>= 4.15`**, OpenGL 2.1 / GLES 2.0 | **Latest rolling & LTS `x86_64` distros** (Void `glibc 2.41`, Arch, Fedora 41+, Ubuntu 24.04/25.04+, Debian 12/13, SteamOS -- no hard upper cap) | **`x86_64`** (`ZuCompleluxe.AppImage` Type-2 / `ZuCompleluxe-v0.9.3-linux-x86_64-64bit.tar.gz`) | Native **Patch-Time AOT ELF64** (`libzuma_aot.so`, `0` Wine / Box64 / runtime JIT / RWX), SDL2 + OpenMPT audio, on-demand Auto-Root (`pkexec` / `kdesu`). |
| **Android** | **Android 8.0 Oreo (`API 26`, `minSdkVersion 26`)** *(32-bit & Android `<= 7.1` unsupported)* | **Android 16 (`API 36` & newer -- no hard upper cap)**; `targetSdkVersion 34`, `compileSdk 35`, `16 KB` ELF page-aligned | Unified Single-APK Multi-ABI **`arm64-v8a` + `x86_64`** (`ZuCompleluxe.apk`, `com.rizkybayuu.zucompleluxe`) | Native **Patch-Time AOT ELF64** + OpenGL ES 2.0 + OpenMPT/AAudio (`0` nested APKs, `0 REQUEST_INSTALL_PACKAGES`), ADPF `APerformanceHintManager` (API 33+), Game Mode, `MANAGE_EXTERNAL_STORAGE`. |
| **macOS** | **Intel `x86_64`:** **OS X 10.9 Mavericks**<br>**Apple Silicon `arm64`:** **macOS 11.0 Big Sur** | **macOS 15 Sequoia / macOS 26 Tahoe (latest -- no hard upper cap while OpenGL 2.1 is present)** | **`x86_64`**, **`arm64`**, or **Universal (`arm64;x86_64`)** `.app` (`ZuCompleluxe-v0.9.3-macos-<arch>-64bit.tar.gz`) | Native Cocoa bridge + SDL2 / OpenGL 2.1 + `.zcaot` (`MAP_JIT` on `arm64`) + OpenMPT/SDL2 audio; self-contained `Contents/Frameworks/` (ad-hoc signed). |
| **iOS & iPadOS** | **iOS / iPadOS 13.0** (`MinimumOSVersion 13.0`) | **iOS / iPadOS 18 / 26 (latest -- no hard upper cap)** | **`arm64`** unsigned/sideloadable `.ipa` (`ZuCompleluxe-v0.9.3-ios-arm64-64bit.ipa`) | Unified UIKit / OpenGL ES 2.0 (`CAEAGLLayer`) / CoreAudio (`MixWithOthers`) + Game Mode flags + `UIDocumentPickerViewController` bookmarks; Zero-JIT W^X default, optional `MAP_JIT` `.zcaot` under `CS_DEBUGGED`. |

> **Hardware Guidance:** Minimum ~512 MB RAM (desktop) / 2 GB RAM (Android/iOS) and ~250 MB free disk for Full Edition patched assets (~80 MB Lite). Recommended 2+ CPU cores and hardware OpenGL 2.1 / GLES 2.0 GPU for smooth `1200x675` animated WebP and 33 Affinity blend modes.  
> **Supported Retail *Zuma Deluxe* Builds:** *Zuma Deluxe* v1.0.0.1 across **GameHouse** (with or without `zumares.dll`), **PopCap Retail**, **Steam**, **RealArcade**, and **UPX-packed** executables.

---

## Core Architecture & Engineering Philosophy

### 1. `Zuma.exe`-Exclusive Binary Patching & `modules\` Isolation
- **Exclusive Executable Modifications**: Engine hooks and code caves live inside `Zuma.exe` via native PE sections (`.zdata`, `.zldr`, `.zcol`, `.anim`, `.zep`, `.zep2`, `.zcm`, `.zcc`, `.ztk`, `.zprio`, `.zres`), keeping root game binaries cleanly backed up in `bak\`.
- **Dedicated `modules\` Subdirectory**: All **24** sidecar DLLs live inside `modules\`, leaving third-party commercial dependencies (`bass.dll` and optional `zumares.dll`) untouched. When `zumares.dll` is absent (PopCap retail, Steam, RealArcade, or standalone GameHouse), `ZuCompleluxe` strips `zumares.dll` + `GARR`-scoped thunks and adapts entry directly to `OEP_CRT`.

### 2. Mandatory Gatekeeper (`zumadllchecker.dll`) & Pre-Launch Diagnostics
- Unlike the 23 optional feature and diagnostic sidecars, `modules\zumadllchecker.dll` is a **strictly binding dependency** enforced by `.zldr` (`0x0058C000`). If missing or failing to load, `Zuma.exe` shows a modal error dialog and exits cleanly.
- Dynamically reads PE version metadata (`ProductName`, `CompanyName`, `FileVersion`, `SpecialBuild`, `FileName`), displays `ZuCompleluxe v0.9.3`, developer links (**Rizky Bayuu** with clickable GitHub & GitLab vector icons), `GPLv3 License`, aspect ratio, resolution, and real-time checks for all **24** modules with interactive `[Sidecars]` toggles synced 3-way with the Patcher and `zumaextraoption.dll` via `properties/zucomplexconf.ini`.

### 3. 100% Independent & Optional Feature Sidecars (Zero-Dependency Graceful Degradation)
`DataDirectory[1]` preserves only valid vanilla DLL descriptors; `.zldr` loads optional DLLs dynamically via `LoadLibraryA` + `GetProcAddress`, and every code cave null-checks its `.zdata` IAT slot:
- **Missing `zumaextracolor.dll`**: Copies the 36 vanilla ball/powerup `Image*` globals and clamps curves to `<= 6` colors.
- **Missing `zumacolorramp.dll`**: Falls back to static per-stage `ZEC_NumColors` with vanilla clump density.
- **Missing `zumaextracurve.dll`**: Ignores curves `4..10` (`<= 3` curves) and restores vanilla hole drawing.
- **Missing `zumacustommap.dll`**: Gauntlet falls back to the 12 vanilla stages and stock level pickers.
- **Missing `zumacplxcredit.dll`**: Credits roll falls back to the vanilla credit table (`0x00503A08`).
- **Missing `zumatestingkit.dll`**: User profile dialog, unlocking, Gauntlet defaults, and Help run pure vanilla.
- **Missing `zumawebploader.dll` / `zumawebpplayer.dll` / `zumaoverlay.dll`**: Falls back to PopCap ImageLib (`.png -> .jpg -> .gif`), skipping animated WebP and companion `_overlay` stacks.
- **Missing `zumatransition.dll`**: Executes instant vanilla screen transitions.
- **Missing `zumapriority.dll` / `zumablends.dll`**: Renders vanilla priority layers `0..4` and stock draw modes.
- **Missing or unchecked `zumawebpplayer.dll` / `zumacolorblind.dll`**: Locks the corresponding Options checkbox in stone-gray (`DialogButtonLocked.jpg` style) while preserving saved `properties/zucomplexconf.ini` values.
- **Missing `zumaextraoption.dll` / `zumacolorblind.dll`**: Reverts `OptionsDialog` to vanilla `"3-D Hardware Acceleration"` and disables colorblind symbol overlays.
- **Missing `zumaerrorreport.dll`**: Falls back to PopCap's standard Win32 crash handler without generating `<game_dir>/crash.txt`.
- **Missing `zumaextraskin.dll`**: Conditional `when="..."` elements and `<StageProgression var1..var13>` attributes are ignored cleanly.
- **Missing `zumacustompath.dll`**: Uses stock Zuma directory resolution without relative `./` / `../` / `dir="..."` rewriting.
- **Missing `zumaachievement.dll`**: Skips Achievement & Reward Trophy overlays, trophy cards, and triggers cleanly.
- **Missing `zumaextraadv.dll`**: Uses the single vanilla `<StageProgression>` chain without multi-mode `<AdventureMode>` switching.
- **Missing `zumapopup.dll`**: Loading screens run cleanly without the delayed tips popup or `? TIPS` corner pill.

### 4. Semantic Unique Attributes over Hardcoded Addresses (AOB Scanning)
Replaces brittle hardcoded offsets with dynamic AOB + structural instruction scanning across `.text` (`push 0x12C -> push 0x308`, `push 3 -> push 10`, `DIV12` frog ball divisor, sentinel `mNumColors`, and `ZEP_EngineConfig` v3 injected into `.zdata + 0x400`).

---

## Key Features

- **Standalone Pure-C99 Patcher (`ZuCompleluxe.exe` & Cross-Platform Clay UI)**: Zero Python/Wine/Box64 dependencies, `nicbarker/clay` UI with `Atkinson Hyperlegible` + `JetBrains Mono`, Light/Dark/System themes, resizable adaptive layouts, inline-below portrait submenus, 2D console scrolling, Preferences, Patch Presets, dual GitHub/GitLab auto-updater (`BearSSL` TLS 1.2 on XP/Win7), on-demand elevation (UAC / `pkexec` / `kdesu`), and headless CLI.
- **Dual Modes (`Full-Game` & `Patch-Only`)**:
  - **Full-Game**: Turnkey `1200x675` HD (16:9) experience with 20 reconstructed levels (*Celestial Serpent*, *Sun Monolith*, *Tzompantli*, etc.), animated WebP screens (`loadingscreen.webp` 148f, `mmscreen.webp` 151f, `transitions/loading_to_mainmenu_*.webp`), custom `layout.xml`, handcrafted 3D-shaded spheres, 21 pre-rendered `320x240` `perm_thumbnails/`, and non-destructive `bak/` backups.
  - **Patch-Only**: Default `640x480` vanilla with arbitrary `W x H >= 480x320`, Official vs Legacy extra spheres, and granular `147`-bit component toggles.
- **Native 5-OS Runtime Overhaul (`ZC_AOT_BUNDLE_VERSION = 7`)**: Executes retail `Zuma.exe` + 24 DLLs natively via Patch-Time AOT ELF64 (`libzuma_aot.so` / `.zcaot`, `0` RWX on Android/Linux), separated sidecar `ImageBase` addresses (`0` overlaps), `.reloc` auto-seeding, `DDImage` blitter acceleration, ARM64 NEON `pal8` paths, GLES `.bgr` fragment shader swizzle + double-buffered swap, Android ADPF `APerformanceHintManager` (API 33+), Game Mode, and streaming keep-alive parity.
- **Adaptive 3-D Visual Acceleration & Extended Options (`zumaextraoption.dll`)**: Replaces legacy D3D7 `"3-D Hardware Acceleration"` with CPUID-dispatched SSE2 + scalar fixed-point 2x2 bilinear rotation/scaling (`mIs3D=0`), plus persistent **`Animated WebP`** and **`Colorblind Mode`** checkboxes with dynamic locked stone-gray rendering.
- **12-Color Spheres & Dynamic Color Ramp (`zumaextracolor.dll`, `zumacolorramp.dll`)**: Expands 6 to 12 colors (adding Orange, Navy, Cyan, Black, Cream, Brown — handcrafted by JCB and re-shaded in Blender) with declarative Layer 1 `<Settings colorramp="..." />` and unbounded Layer 2 auto-ramp balancing.
- **Multi-Curve (`4..10`), 10-Hole Skulls & Portal Teleportation (`zumaextracurve.dll`, `zumapathattr.dll`)**: Dynamic curve arrays up to 10 simultaneous tracks, 10 physical skulls (`HoleMgr` `0x308` B), `ZPV1` unconstrained float32 trailers, instant portal teleport snaps, and `WayPointMgr::CalcPerp` crash guard (`0x004074B4`).
- **Universal WebP Loader, Demand-Driven Player, Overlays & Transitions (`zumawebploader.dll`, `zumawebpplayer.dll`, `zumaoverlay.dll`, `zumatransition.dll`)**: `.webp -> .png -> .jpg -> .gif` priority, streaming RIFF `ANMF` decoder with O(1) double-buffered pointer swaps and auto-hibernation when undrawn (`> 600 ms`, ticking while `<= 200 ms`), companion `_overlay`..`_overlay16` rules (`properties/overlay.xml`), and Hybrid Time-Warp screen transitions (`properties/transitions.xml`).
- **Priority `0..20` Layers & 33 Affinity Blend Modes (`zumapriority.dll`, `zumablends.dll`)**: Decoupled `0..20` depth layers + Earthquake Bake and hybrid 33 Affinity blend modes (D3D7 GPU for `HardLight`/`Multiply`/`Screen` when `is_3d == 1`, SSE2 SIMD, and 32-bit `Lock/Unlock`).
- **Custom Resolution, Fullscreen & ARGB Hardware Cursors (`zumadisplay.dll`, `zumareshandler.dll`)**: Aspect-ratio scaling for `>= 480x320`, `F11` / `Alt+Enter` borderless fullscreen, 32-bit ARGB hardware cursors, procedural 3-theme `outscreen.jpg`, smart stone menubar synthesis, dynamic screen centering, and `properties/layout.xml` (`40` toggleable elements, `<MainMenu space="...">`, `<CompositeButton>`).
- **Gauntlet Custom Maps, Skins, Relative Paths & Credits (`zumacustommap.dll`, `zumaextraskin.dll`, `zumacustompath.dll`, `zumacplxcredit.dll`)**: Up to 256 custom Gauntlet maps, 3-tier thumbnails (`perm_thumbnails` -> `zupather_thumbnails` -> `cached_thumbnails`), parameterized `<Variant>` / `when="..."` skins, relative `./` / `../` / `@/` paths, and 70-entry credits roll with GitHub/GitLab/Tutorial buttons.
- **High-Contrast Colorblind Overlays (`zumacolorblind.dll`)**: Pre-baked uncolorized alpha cores with black outline, dual-scale neon additive glow, radial center-faded powerup sheets, and `15x15` `baDotz` symbols.
- **Achievements, Reward Trophies & Multi-Mode Adventure (`zumaachievement.dll`, `zumaextraadv.dll`)**: 85-achievement Trophy system with custom frog skins, VFX, profile titles, trophy card export ([docs/achievement_system_specification.md](docs/achievement_system_specification.md)), and `<AdventureMode>` progression selector.
- **Loading-Screen Tips Popup (`zumapopup.dll`)**: Delayed 9-slice loading-screen tips popup (`<LoadingPopup>` in `properties/layout.xml`) with randomized tips, hover-pause, `<` / `>` / `X` controls, gold timer bar, and collapsible `? TIPS` Cancun pill on 4:3 and widescreen displays.
- **5-OS Native Crash Catcher & DevTester (`zumaerrorreport.dll`, `zumatestingkit.dll`)**: Hybrid Clay crash reporter writing `<game_dir>/crash.txt` (plus Android `libsigchain`-safe `showErrorReportDialog` and iOS `UIAlertController`), and `zumatest.log`-gated virtual `DevTester` profile with Secret Temple 5 ("The Void"), Sun God unlocks, MMB instant win, and DevTester Guide.

---

## Sidecar Modules (24 Total)

All 24 modules match `CMakeLists.txt` (`ZC_FULL_PACK_MODULES`) and [docs/sidecar_dll_overview.md](docs/sidecar_dll_overview.md):

1. `zumadllchecker.dll` (`0x61400000`, *Mandatory*, Full + Lite) -- Pre-launch integrity gatekeeper & interactive `[Sidecars]` toggles.
2. `zumawebploader.dll` (`0x66c00000`, *Full Only*) -- Unified `.webp -> .png -> .jpg -> .gif` asset loader.
3. `zumawebpplayer.dll` (`0x63800000`, *Full Only*) -- Streaming demand-driven animated WebP player (`> 600 ms` auto-hibernation).
4. `zumaoverlay.dll` (`0x62000000`, *Full Only*) -- Companion stacked `_overlay`..`_overlay16` engine (`properties/overlay.xml`).
5. `zumatransition.dll` (`0x66400000`, *Full Only*) -- Hybrid Time-Warp animated WebP screen transitions (`properties/transitions.xml`).
6. `zumaextracurve.dll` (`0x64000000`, Full + Lite) -- Multi-path curves `4..10` and 10-hole `HoleMgr`.
7. `zumaextracolor.dll` (`0x63c00000`, Full + Lite) -- 12-ball color expansion & 30 extra powerups.
8. `zumacolorramp.dll` (`0x61800000`, Full + Lite) -- Dynamic 2-layer unbounded color ramp & RAM balancer.
9. `zumaachievement.dll` (`0x64400000`, Full + Lite) -- Achievement, reward trophy, skins/VFX & trophy card export engine.
10. `zumaextraadv.dll` (`0x65800000`, Full + Lite) -- Multi-mode `<AdventureMode>` progression selector.
11. `zumapopup.dll` (`0x67400000`, Full + Lite) -- Delayed 9-slice loading-screen tips popup & `? TIPS` pill.
12. `zumacustommap.dll` (`0x65400000`, Full + Lite) -- Gauntlet custom map discovery & carousel.
13. `zumacplxcredit.dll` (`0x62800000`, Full + Lite) -- 70-entry developer credits roll & interactive buttons.
14. `zumatestingkit.dll` (`0x63000000`, Full + Lite) -- Virtual `DevTester` profile, Temple 5 & MMB instant win.
15. `zumapriority.dll` (`0x66000000`, Full + Lite) -- Unified Priority `0..20` depth layers & Earthquake Bake.
16. `zumablends.dll` (`0x65c00000`, Full + Lite) -- Standalone 33 Affinity blend modes engine.
17. `zumapathattr.dll` (`0x64c00000`, Full + Lite) -- Curve v1 float32, `ZPV1` trailer, portal teleportation & `CalcPerp` guard.
18. `zumaextraoption.dll` (`0x63400000`, Full + Lite) -- 3-D Visual Acceleration & extended Options checkboxes.
19. `zumacolorblind.dll` (`0x62400000`, Full + Lite) -- High-contrast glowing colorblind symbol overlays.
20. `zumaerrorreport.dll` (`0x65000000`, Full + Lite) -- Hybrid Clay SEH crash reporter & `crash.txt` writer.
21. `zumaextraskin.dll` (`0x66800000`, Full + Lite) -- Parameterized level variants (`<Variant>`, `when="..."`).
22. `zumacustompath.dll` (`0x62c00000`, Full + Lite) -- Relative `./`, `../`, `/`, `@/` level asset path resolver.
23. `zumadisplay.dll` (`0x61000000`, Full + Lite) -- Windowed DirectDraw, `F11` fullscreen, ARGB cursors & outscreen border.
24. `zumareshandler.dll` (`0x61c00000`, Full + Lite) -- Dynamic viewport scaling, `layout.xml` engine & `imagescustomres/` router.

---

## Requirements & Installation (All 5 Operating Systems)

### Prerequisites
- A legally owned installation of **Zuma Deluxe** v1.0.0.1 (GameHouse, PopCap retail, Steam, RealArcade, or UPX-packed retail build).
- Zero Python, Wine, Box64, or compiler setup required at runtime.

### Method A (Recommended): Install via ZuLauncher
For non-destructive isolation (keeping your root *Zuma Deluxe* directory 100% clean Vanilla), install [**ZuLauncher**](https://github.com/rizkybayuu/ZuLauncher/releases) (`v0.2.3+`) for your OS, open your *Zuma Deluxe* folder, and use the built-in **ZuCompleluxe Wizard** to install Full (`24` DLLs) or Lite (`20` DLLs) directly into `extras/`.

### Method B: Standalone Installation

Download from [GitHub Releases](https://github.com/rizkybayuu/ZuCompleluxe/releases) or [GitLab Releases](https://gitlab.com/rizkybayuu/ZuCompleluxe/-/releases).

#### 1. Windows (`Windows XP SP3+`)
1. Close *Zuma Deluxe* (or click **`Quit Game`** inside ZuCompleluxe).
2. Extract **`ZuCompleluxe-v0.9.3-windows-x86-32bit.zip`** into its own folder or directly into your *Zuma Deluxe* folder alongside `Zuma.exe`.
3. Run **`ZuCompleluxe.exe`** (`asInvoker`; UAC is prompted on demand only for protected folders like `C:\Program Files (x86)\...`).
4. Select your *Zuma Deluxe* folder, choose **Full-Game** (`1200x675`) or **Patch-Only** (`>= 480x320`, Official/Legacy spheres, module toggles), and click **Patch Zuma Deluxe**. Original files are backed up to `bak\`, and all **24** sidecar DLLs are deployed into `modules\`.
5. Click **Launch Game** (or run `Zuma.exe`), confirm `[OK]` in `zumadllchecker.dll`, and click **Run**. Press **`F11`** or **`Alt+Enter`** for borderless fullscreen.
6. To revert, click **Restore Original** inside `ZuCompleluxe.exe`.

#### 2. Linux (`x86_64` AppImage)
1. Extract and launch:
   ```bash
   tar -xzf ZuCompleluxe-v0.9.3-linux-x86_64-64bit.tar.gz
   chmod +x ZuCompleluxe.AppImage
   ./ZuCompleluxe.AppImage
   ```
2. Select your retail *Zuma Deluxe* Windows folder, choose **Full-Game** or **Patch-Only**, and click **Patch** (accept `pkexec`/`kdesu` only on root-owned paths). Deploys all **24** DLLs and compiles `libzuma_aot.so`.
3. Optionally export a standalone `<App Name>.AppImage` and `.desktop` launcher. See [compat/linux/README.md](compat/linux/README.md).

#### 3. Android (`Android 8.0+ / API 26+`, Unified Single-APK `arm64-v8a` + `x86_64`)
1. Copy your retail *Zuma Deluxe* desktop folder onto device storage (e.g. `/sdcard/Games/Zuma Deluxe`).
2. Extract **`ZuCompleluxe-v0.9.3-android-arm64-v8a_x86_64-64bit.zip`** and install **`ZuCompleluxe.apk`** (`com.rizkybayuu.zucompleluxe`, `16 KB` page-aligned, zero nested APKs).
3. Grant **All Files Access** (`MANAGE_EXTERNAL_STORAGE`), pick your *Zuma Deluxe* folder, choose **Full-Game** or **Patch-Only**, and tap **Patch** (deploys all **24** modules).
4. Tap **Launch Game** directly inside the unified app (opens the Android Pre-Launch Dependency Checker and launches `ZumaRunnerActivity`).

#### 4. macOS (`OS X 10.9+` Intel / `macOS 11.0+` Apple Silicon)
1. Extract **`ZuCompleluxe-v0.9.3-macos-<arch>-64bit.tar.gz`** (`arm64`, `x86_64`, or `universal`) and move `ZuCompleluxe.app` to `/Applications`.
2. Remove quarantine on first launch (ad-hoc signed bundle):
   ```bash
   xattr -dr com.apple.quarantine ZuCompleluxe.app
   ```
3. Launch `ZuCompleluxe.app`, select your *Zuma Deluxe* folder via `NSOpenPanel`, and patch (deploys all **24** modules and `.zcaot`). See [compat/macos/README.md](compat/macos/README.md).

#### 5. iOS & iPadOS (`iOS / iPadOS 13.0+`, `arm64` `.ipa`)
1. Download **`ZuCompleluxe-v0.9.3-ios-arm64-64bit.ipa`**.
2. Sideload and sign using **AltStore**, **SideStore**, **Sideloadly**, **TrollStore**, or **Xcode**.
3. Copy your *Zuma Deluxe* folder into the Files app, grant bookmark access via `UIDocumentPickerViewController`, patch on-device, and launch inside the unified app. See [compat/ios/README.md](compat/ios/README.md).

---

## Controls & Input Reference

- **Desktop (Windows / Linux / macOS)**: Mouse aim/shoot, right-click to swap color, **`F11`** / **`Alt+Enter`** for borderless fullscreen, and mouse wheel / scrollbar panning in dialogs and `DIAGNOSTIC CONSOLE`.
- **Mobile (Android & iOS)**:
  - **Patcher & Checker UI**: Single tap (click), `420 ms` long-press or 2-finger tap (right-click), touch / 2-finger scroll.
  - **In-Game (6-Gesture Parity)**: Hover on press / left-click on short release, `420 ms` long-press or 2-finger tap (right-click / swap, zero double-click spam), 2-finger long-press (middle-click), double-tap + drag (move dialogs), 2-finger swipe (scroll `WM_MOUSEWHEEL`), plus hardware OTG mouse/keyboard (`KEYCODE_BACK -> VK_ESCAPE` outside gameplay) and 3-button Pause (Back/Home/Recents).
- **Loading-Screen Tips (`zumapopup.dll`)**: Hover to pause the countdown bar, use `<` / `>` / `X` to browse or close tips, and tap `? TIPS` to reopen when hidden.

---

## Command-Line Interface (CLI)

### Windows (`ZuCompleluxe.exe --cli`)
```cmd
:: Patch Full-Game (1200x675) non-interactively
ZuCompleluxe.exe --cli --dir "C:\Games\Zuma Deluxe" --full-game --width 1200 --height 675

:: Patch Patch-Only Custom Resolution (1080p)
ZuCompleluxe.exe --cli --dir "C:\Games\Zuma Deluxe" --patch-only --res 1920x1080

:: Restore original vanilla files from bak\
ZuCompleluxe.exe --cli --dir "C:\Games\Zuma Deluxe" --restore
```

### Linux (`ZuCompleluxe.AppImage`)
```bash
./ZuCompleluxe.AppImage patch "/path/to/Zuma Deluxe" --full-game --res 1200x675
./ZuCompleluxe.AppImage restore "/path/to/Zuma Deluxe"
```

### Supported Windows CLI Options

| Option | Shorthand | Description | Default |
| :--- | :--- | :--- | :--- |
| `--dir <path>` | `-d <path>` | Path to target *Zuma Deluxe* installation folder | Interactive Picker |
| `--width <w>` | `-w <w>` | Target game width in pixels (min: `480`) | Configured default |
| `--height <h>` | `-h <h>` | Target game height in pixels (min: `320`) | Configured default |
| `--res <WxH>` | | Combined resolution shortcut (e.g. `--res 1200x675`) | Configured default |
| `--cli` | `-c` | Enable headless CLI mode (`-y` / `--non-interactive` accepted) | GUI Mode |
| `--restore` | | Restore original vanilla executable and files | Disabled |
| `--full-game` | | Select Full-Game deployment mode | Configured default |
| `--patch-only` | | Select Patch-Only deployment mode | Configured default |
| `--spheres=<mode>` | | Extra ball spheres pipeline (`official` or `legacy`) | Configured default |
| `--exe <name>` | | Explicit target executable filename inside `--dir` | Auto-detected |
| `--comp-mask <hex>` | | Hexadecimal `147`-bit component toggle bitmask (`ZC_COMP_COUNT = 147`) | All enabled |
| `--log-file <path>` | | Append diagnostic log output to a file | Console only |

---

## Building from Source

### 1. Windows (`build_app_full.bat` / `CMakeLists.txt`)
Ensure a 32-bit MinGW toolchain is available in `tools\w64devkit\bin\` (or `PATH`):
```bat
build_app_full.bat
```
Or via [CMakeLists.txt](CMakeLists.txt) and [cmake/sources.cmake](cmake/sources.cmake) (builds all **24** sidecar DLLs, `.zdll` bundles, and `ZuCompleluxe.exe`):
```bat
cmake -S . -B build -G "MinGW Makefiles"
cmake --build build --parallel
```
*(Pass `-DZUCOMPLELUXE_BUILD_SIDECARS=OFF` to rebuild only `ZuCompleluxe.exe` against existing sidecars.)*

### 2. Linux (`compat/linux/build_linux.sh`)
```bash
bash compat/linux/build_linux.sh --full --appimage --tarball
```

### 3. macOS (`compat/macos/build_macos.sh`)
```bash
bash compat/macos/build_macos.sh --full --arm64
bash compat/macos/build_macos.sh --full --x86_64 --minos 10.9
bash compat/macos/build_macos.sh --full --universal
```

### 4. iOS & iPadOS (`compat/ios/build_ios.sh`)
```bash
bash compat/ios/build_ios.sh --full --device
bash compat/ios/build_ios.sh --full --sim
```

### 5. Android Multi-ABI Unified APK (`compat/android/build_android_pc.sh` & `build_android.sh`)
```bash
# PC cross-build (NDK r27c+ & SDK 35.0.1)
bash compat/android/build_android_pc.sh --full

# Or on-device Android Termux build
bash compat/android/build_android.sh --full
```

---

## Code Signing & GPG Verification

Windows Authenticode signing via [SignPath Foundation](https://signpath.org/) (powered by [SignPath.io](https://about.signpath.io/)) is **planned / pending re-application and is NOT yet active**. Current releases are verified via **`SHA256SUMS.txt`**, **GPG2 detached signatures (`.asc`, [KEYS.asc](KEYS.asc))**, **Sigstore `cosign`** (Linux), **APK v2+v3** (Android), **ad-hoc `codesign`** (macOS), and **unsigned `.ipa`** (iOS). Full details: [SECURITY.md](SECURITY.md) and [docs/SIGNING_AND_TRUST.md](docs/SIGNING_AND_TRUST.md).

- **GPG Signing Key Fingerprint:** `6CC86944895CFB3EFF3BE21553A09B141189CCAA`
- **Verify Release Checksums & Signature:**
  ```bash
  gpg --import KEYS.asc
  sha256sum -c SHA256SUMS.txt
  gpg --verify SHA256SUMS.txt.asc SHA256SUMS.txt
  ```

| Platform | Artifact / Package ID | Signature Authority & Scheme | Verification |
| :--- | :--- | :--- | :--- |
| **Windows** (`x86`/`x64`) | `ZuCompleluxe.exe` (24 embedded clean-room DLLs) | **SHA-256 + GPG2 (`.asc`)** *[Active]*; **SignPath Foundation** HSM Authenticode *[Planned / Pending Re-Application]* | `sha256sum -c SHA256SUMS.txt`<br>`gpg --verify SHA256SUMS.txt.asc SHA256SUMS.txt` |
| **Linux** (`x86_64`) | `ZuCompleluxe.AppImage`, `SHA256SUMS.txt` | **SHA-256**, **GPG2** (`.asc`), keyless **Sigstore `cosign`** (`.sigstore.json`) | `cosign verify-blob --bundle ZuCompleluxe.AppImage.sigstore.json --certificate-oidc-issuer https://gitlab.com --certificate-identity-regexp "^https://gitlab\.com/rizkybayuu/ZuCompleluxe//" ZuCompleluxe.AppImage` |
| **Android** (`arm64-v8a` + `x86_64`) | `ZuCompleluxe.apk` (`com.rizkybayuu.zucompleluxe`) | **APK Signature Scheme v2 + v3** (`v1` JAR disabled) | **Signer DN:** `CN=Rizky Bayuu, OU=ZuCompleluxe, O=ZuCompleluxe, C=ID`<br>**SHA-256:** `2B:00:87:AF:6A:84:59:F2:CE:94:DB:34:8B:87:3E:05:BA:10:B5:E6:AE:AD:B2:CB:5F:A9:57:D3:61:85:41:73`<br>`apksigner verify --print-certs ZuCompleluxe.apk` |
| **macOS** (`arm64` / `x86_64`) | `ZuCompleluxe.app` (`com.rizkybayuu.zucompleluxe`) | **Ad-hoc / self-signed (`Entitlements.plist`)** + **SHA-256 / GPG2 (`.asc`)** | `codesign --verify --deep --strict ZuCompleluxe.app` |
| **iOS & iPadOS** (`arm64`) | `ZuCompleluxe-v0.9.3-ios-arm64-64bit.ipa` | **Unsigned sideloadable `.ipa`** + **SHA-256 / GPG2 (`.asc`)** | `unzip -l ZuCompleluxe-v0.9.3-ios-arm64-64bit.ipa` |

**Security & Anti-Dropper Properties:**
- Unified Single-APK (`0` nested APKs, `0 REQUEST_INSTALL_PACKAGES`) with HTTPS/host + ZIP/DEX + anti-downgrade + SHA-256 cert pinning for in-app updates.
- Strict W^X Patch-Time AOT execution (`0` RWX) on Linux and Android.
- `usesCleartextTraffic="false"`, `allowBackup="false"`, `ZumaRunnerActivity exported="false"`, zero telemetry or ads.

---

## Troubleshooting & FAQ

- **Permission Denied when patching, restoring, or launching**: Accept the on-demand Windows UAC or Linux `pkexec`/`kdesu` prompt, run elevated manually, or move *Zuma Deluxe* to a user-writable folder.
- **Re-patching an already patched folder**: Fully supported whenever `bak\Zuma.exe` is present; the patcher always rebuilds cleanly from the archived vanilla baseline.
- **macOS says app is damaged**: Run `xattr -dr com.apple.quarantine ZuCompleluxe.app` after extraction.
- **Android cannot access `/sdcard/Games/...`**: Enable **All Files Access** (`MANAGE_EXTERNAL_STORAGE`) for ZuCompleluxe in Android Settings.
- **Screen recording or Discord stream freezes**: Update to `v0.9.3` (and `ZuLauncher v0.2.3+`) for `AAUDIO_ALLOW_CAPTURE_BY_ALL`, EGL recovery, and Game Mode parity.
- **Developer Testing Mode (`DevTester`)**: Create an empty `zumatest.log` in the *Zuma Deluxe* root folder, launch, select **`DevTester`** under **Change User** (unlocks Stage 13 / Temple 5, Sun God Gauntlet, MMB instant win, and DevTester Guide), and delete `zumatest.log` to return to normal play.
- **Crash reports**: Inspect `<game_dir>/crash.txt` and report issues on [GitHub Issues](https://github.com/rizkybayuu/ZuCompleluxe/issues) or [Discord](https://discord.gg/8cgTdExQUJ).

---

## Repository Structure

```text
ZuCompleluxe/
├── builder/                     # Pure-C asset/sidecar build helpers & bundled libwebp
│   ├── libwebp/                 # Bundled 32-bit libwebp headers and static archives
│   ├── zc_fullgame_gen.c        # Adaptive pure-C assets/full-game/ scanner & Lite WebP->PNG converter
│   └── zc_zdll_pack.c           # Deflate .zdll sidecar bundler & PE timestamp/checksum stamper
├── assets/
│   ├── patch-only/              # Base spheres, colorblind sheets, menubar tiles, outscreen.jpg & XML templates
│   └── full-game/               # 1200x675 WebP screens, transitions/, 20+ levels, 21 perm_thumbnails & layout.xml
├── cmake/sources.cmake          # Explicit C99 source and header manifest
├── compat/                      # Cross-platform native runtime & 4 non-Windows OS ports
│   ├── ARCHITECTURE.md          # Patch-Time AOT ELF64 translator & compatibility boundary spec
│   ├── common/                  # Shared VFS, PE/UPX patcher, scaler, brand icons & edition caps
│   ├── native_runtime/          # AOT compiler (v7), resolver, Win32/DDraw/BASS/GDI shim & blitter
│   ├── pe_runtime/              # Reference PE loader & Win32 runtime shim components
│   ├── linux/                   # x86_64 AppImage GUI, CLI, SDL2 Runner, Checker & Error UI
│   ├── android/                 # Unified Single-APK Multi-ABI build & OpenMPT+AAudio JNI
│   ├── macos/                   # Native macOS Cocoa/SDL2 port (arm64/x86_64/Universal .app)
│   └── ios/                     # Native iOS/iPadOS UIKit/GLES2/CoreAudio port (arm64 .ipa)
├── docs/                        # Reverse engineering specs, signing & platform guides
├── res/                         # Manifests, icons, embedded fonts & .rc resource scripts
├── src/                         # C99 sources for all 24 sidecar DLLs & standalone GUI patcher
│   └── app/                     # Standalone Win32 / Clay UI patcher frontend sources
├── build_app_full.bat           # Standalone Windows Full builder (ZuCompleluxe.exe)
├── build_app_lite.bat           # Standalone Windows Lite builder (ZuCompleluxe-lite.exe)
├── CMakeLists.txt               # CMake >= 3.20 configuration (standalone app & 24 sidecar DLLs)
├── KEYS.asc                     # Public GPG signing key (6CC86944895CFB3EFF3BE21553A09B141189CCAA)
├── SECURITY.md                  # Code signing policy, privacy statement & vulnerability reporting
├── CHANGELOG.md                 # Full version release history
├── LICENSE.md                   # GPLv3 license & Section 7 interoperability exception
└── README.md                    # Project documentation
```

---

## Configuration Example (`levels.xml`)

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

- **Multi-Path**: `curve4`..`curve10` are bound automatically by `zumaextracurve.dll`.
- **Custom Gauntlet Maps**: Any `<Graphics>` map outside Adventure `<StageProgression>` is discovered by `zumacustommap.dll`.
- **Smart Image Priority & Overlays**: `image="bg"` resolves `.webp -> .png -> .jpg -> .gif` via `zumawebploader.dll` (`.png -> .jpg -> .gif` baseline fallback), while `zumaoverlay.dll` attaches companion `<image>_overlay` / `_overlay1..16` layers via `properties/overlay.xml` + `zumablends.dll`.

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
GARR       0x00589000   0x00001000     0x000719   0xE0000060   [RWX/RX] GameHouse stub (adapted -> [RX] OEP_CRT when zumares.dll absent)
.zdata     0x0058A000   0x00002000     0x002000   0xC0000040   [RW]     Sidecar IAT, ZEP_EngineConfig v3, color arrays, ZTable (+0x1800)
.zldr      0x0058C000   0x00001000     0x001000   0x60000020   [RX]     Mandatory gatekeeper check & dynamic sidecar loader
.zcol      0x0058D000   0x00001000     0x001000   0x60000020   [RX]     12-color thunks, vanilla image copy & color clamps
.anim      0x0058E000   0x00001000     0x001000   0x60000020   [RX]     ImageLib PNG->JPG->GIF swap + WebP trampolines
.zep       0x0058F000   0x00001000     0x001000   0x60000020   [RX]     Stage 1: 10-curve Board heap array allocation
.zep2      0x00590000   0x00001000     0x001000   0x60000020   [RX]     Stage 2: Curve 4..10 routing, clamps & skull priority
.zcm       0x00591000   0x00001000     0x001000   0x60000020   [RX]     Gauntlet Custom Map carousel & level picker caves
.zcc       0x00592000   0x00001000     0x001000   0x60000020   [RX]     Developer Credits & interactive button caves
.ztk       0x00593000   0x00001000     0x001000   0x60000020   [RX]     Developer Testing Kit (DevTester) caves
.zprio     0x00594000   0x00001000     0x001000   0x60000020   [RX]     Priority 0..20, Earthquake Bake & 33 Affinity Blends
.zres      0x00595000   0x00001000     0x001000   0x60000020   [RX]     Resolution & viewport handler lazy-loader trampoline
```

### Extended `HoleMgr` Layout (`0x308` bytes, Dynamic Allocation)
```text
+0x000: vtable pointer (0x004FE734)
+0x074: int mNumHoles               (Active hole count)
+0x078: int mCurveToHole[3]         (Vanilla curves 0..2 mapping)
+0x084: Hole mHoles[10]             (10 inline Hole objects @ 0x38 bytes, +0x084..+0x2B4)
        ├─ +0x00: id / flags
        ├─ +0x0C: float x
        ├─ +0x10: float y
        ├─ +0x14: int mFrame        (Skull animation frame)
        ├─ +0x18: int mTimer
        ├─ +0x1C: float mRotation   (Skull rotation angle)
        ├─ +0x20: float mPercent[3]
        └─ +0x2C: int mSomething[3]
+0x2B4..+0x308: Safe buffer headroom (84 bytes padding)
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

## Documentation

- **Sidecars & Toolchain**: [sidecar_dll_overview.md](docs/sidecar_dll_overview.md) | [toolchain_and_dll.md](docs/toolchain_and_dll.md) | [unique_attributes_and_signatures.md](docs/unique_attributes_and_signatures.md)
- **Graphics, Layout & Skins**: [layout_specification.md](docs/layout_specification.md) | [UNMAPPED_AND_EXTENDED_LAYOUT_ELEMENTS.md](docs/UNMAPPED_AND_EXTENDED_LAYOUT_ELEMENTS.md) | [blend_modes_specification.md](docs/blend_modes_specification.md) | [custom_resolution_system.md](docs/custom_resolution_system.md) | [extravar_skins_specification.md](docs/extravar_skins_specification.md) | [repositioning_and_coordinate_spaces.md](docs/repositioning_and_coordinate_spaces.md) | [cached_thumbnail_and_skull_rotation.md](docs/cached_thumbnail_and_skull_rotation.md)
- **Achievements, Progression & Credits**: [achievement_system_specification.md](docs/achievement_system_specification.md) | [achievement_system_roadmap.md](docs/achievement_system_roadmap.md) | [level_progression_roadmap.md](docs/level_progression_roadmap.md) | [credits_system.md](docs/credits_system.md)
- **Maps & Curves**: [map_audit.md](docs/map_audit.md) | [map_curve.md](docs/map_curve.md) | [map_curvecreate.md](docs/map_curvecreate.md) | [map_leveldesc.md](docs/map_leveldesc.md) | [map_limits.md](docs/map_limits.md) | [map_loader.md](docs/map_loader.md) | [map_loops.md](docs/map_loops.md)
- **Deep Traces & Cross-Project**: [ZUMA_ENGINE_MECHANICS_AND_ZUPATHER_INTEGRATION_GUIDE.md](docs/ZUMA_ENGINE_MECHANICS_AND_ZUPATHER_INTEGRATION_GUIDE.md) | [ZUMA_EXE_DEEP_TRACE_AND_LAYOUT_SPECIFICATION.md](docs/ZUMA_EXE_DEEP_TRACE_AND_LAYOUT_SPECIFICATION.md)
- **Ports & Trust**: [compat/ARCHITECTURE.md](compat/ARCHITECTURE.md) | [compat/linux/README.md](compat/linux/README.md) | [compat/macos/README.md](compat/macos/README.md) | [compat/ios/README.md](compat/ios/README.md) | [ANDROID_COMPAT_BLUEPRINT_AND_HANDOFF.md](docs/ANDROID_COMPAT_BLUEPRINT_AND_HANDOFF.md) | [LINUX_COMPAT_BLUEPRINT_AND_HANDOFF.md](docs/LINUX_COMPAT_BLUEPRINT_AND_HANDOFF.md) | [SIGNING_AND_TRUST.md](docs/SIGNING_AND_TRUST.md) | [SECURITY.md](SECURITY.md)

---

## Community & Related Projects

- **Discord Community:** [discord.gg/8cgTdExQUJ](https://discord.gg/8cgTdExQUJ)
- **ZuLauncher (Multi-Platform ModLoader):** [GitHub](https://github.com/rizkybayuu/ZuLauncher) | [GitLab](https://gitlab.com/rizkybayuu/ZuLauncher)
- **ZuCompleluxe Lite (20 DLLs, Zero WebP):** [GitHub](https://github.com/rizkybayuu/ZuCompleluxe-lite) | [GitLab](https://gitlab.com/rizkybayuu/ZuCompleluxe-lite)
- **ZuLuxer (Zuma Luxor Enhanced, 18 DLLs):** [GitHub](https://github.com/rizkybayuu/ZuLuxer) | [GitLab](https://gitlab.com/rizkybayuu/ZuLuxer)
- **ZuPather (Desktop Path & Layout Maker):** [GitHub](https://github.com/rizkybayuu/ZuPather) | [GitLab](https://gitlab.com/rizkybayuu/ZuPather) | [Website](https://rizkybayuu.github.io/projects/ZuPather)

---

## Credits & Acknowledgments

- **Project Lead, Software Developer, Reverse Engineer, Concept Designer, Level Designer & 3D Artist**: **Rizky Bayuu (`Lamp?x`)** -- [GitHub](https://github.com/rizkybayuu) | [GitLab](https://gitlab.com/rizkybayuu)
- **2D Concept Artist, UI Art Designer, Music Composer & Sound Designer**: **RizyDr (`OrbSlingers/MUZ` / Mr Update Zuma)** -- [YouTube](https://www.youtube.com/channel/UCXkXqOU5R7Ft1_x9Vjd5X3A)
- **Sphere Set Designer & Colorblind Symbol Designer**: **Jacob / JCB** -- [JCB Game Studios (YouTube)](https://www.youtube.com/channel/UCBM_XH5JYb8zZi8RMLl6ysg)
- **Sphere Set Tutorial Author**: **exavity** -- [Sphere Set Tutorial](https://docs.google.com/document/d/1r_KdqZQQsUdAmtNl4gLhT8th3Cg8yfGYHp8cUhTfJVI/)
- **Beta Testers**: Alex Zuma, JCB Game Studios, Scavanger `"Hostile"`, RizyDr `"OrbSlingers/MUZ"`, p6t15, Baldi145, Aizad Md Saleh
- **Special Thanks To**: Teal `"Blitz"`, IMCurseDC

---

## License & Legal Disclaimer

- **Trademarks & Copyrights**: *Zuma* and *Zuma Deluxe* are registered trademarks and copyrights of **PopCap Games, Inc.** (a subsidiary of **Electronic Arts Inc.**). Retail builds analyzed originate from **GameHouse, Inc.**, PopCap, RealArcade, and Steam distributions.
- **Non-Commercial Research**: Independent reverse-engineering and software preservation project conducted strictly for educational and interoperability purposes (17 U.S.C. Section 1201(f)). Not affiliated with or endorsed by PopCap Games, Electronic Arts, or GameHouse.
- **No Assets Distributed**: No proprietary game archives (`.pak`), audio tracks, or retail executables are distributed. Users must legally own *Zuma Deluxe* (v1.0.0.1).
- **Source License**: Original code, `builder/` helpers, and sidecar libraries are licensed under **GNU GPLv3** with Section 7 Non-Commercial Runtime Interoperability Exception. See [LICENSE.md](LICENSE.md).
- **Community Assets & Collaborator Licensing**: Handcrafted 6 extra spheres and colorblind symbol designs by **Jacob / JCB** ([JCB Game Studios](https://www.youtube.com/channel/UCBM_XH5JYb8zZi8RMLl6ysg)) and 2D Concept Art, UI Art, Music, and Sound Design by **RizyDr (`OrbSlingers/MUZ` / [Mr Update Zuma](https://www.youtube.com/channel/UCXkXqOU5R7Ft1_x9Vjd5X3A))** are contributed strictly for free, non-commercial community distribution (see [LICENSE.md](LICENSE.md)).
