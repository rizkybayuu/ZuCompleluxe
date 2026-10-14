# ZuCompleluxe (v0.2.0)

> **Version:** 0.2.0  
> **Target Game:** *Zuma Deluxe* v1.0.0.1 (GameHouse / PopCap)  
> **Project Scope:** Core Engine Framework for the upcoming **Zuma Compleluxe** Mod  
> **Changelog:** [CHANGELOG.md](CHANGELOG.md)

**ZuCompleluxe** is an advanced reverse-engineering and modding framework for *Zuma Deluxe* (v1.0.0.1). It modernizes the original 2003 PopCap engine through runtime PE code caves, struct memory layout extensions, and lightweight sidecar DLLs.

This framework represents the foundational engine layer (**v0.2.0**) engineered specifically to power **Zuma Compleluxe**—an upcoming, highly ambitious total conversion mod currently in active development.

---

## Upcoming Project: Zuma Compleluxe (In Development)

While **ZuCompleluxe** provides the low-level binary hooks and runtime enhancements, the upcoming full mod **Zuma Compleluxe** builds upon this foundation to introduce:

- **High-Resolution Support (800×600)**: Upgrading the native viewport from the legacy 640×480 resolution to 800×600 for enhanced visual clarity on modern displays.
- **Complex Multi-Path Level Design**: Introducing intricate, high-difficulty level geometry featuring multiple intersecting paths (utilizing the new 4..10 curve architecture) and multi-skull configurations.
- **Comprehensive Visual Redesign**: Overhauled textures, refined graphical assets, and animated WebP stage backgrounds and sprite layers.
- **Expanded Gameplay Mechanics**: Full deployment of 11-color ball sequences, custom difficulty progressions, and rebalanced level tempos.

---

## Key Features

- **Clean 4-File Mod Distribution**: Generates strictly the modified and custom files needed to play the mod (`Zuma.exe`, `zumawebp.dll`, `zumaextrapath.dll`, `zumaextracolor.dll`). Untouched vanilla commercial files (`zumares.dll` and `bass.dll`) remain in your existing game folder and are neither copied nor distributed.
- **Pure RX `.zcol` Trampoline & Clean PE Compliance**: Zero code caves in `.text` padding, zero writable-executable (W+X) sections, `.rdata` strictly read-only (`0x40000040`), and authentic PopCap DRM entry point `0x00589000`. Clean PE structure with zero Windows Defender false-positive triggers.
- **Dedicated 11-Color Sidecar (`zumaextracolor.dll`)**:
  - Full dynamic color progression: Adventure mode scales with stage progression (4 up to 11 colors), Gauntlet auto-scales with rank (Rabbit: 4, Eagle: 6, Jaguar: 8, Sun God: 10/11), and explicit `colors="X"` attributes in `levels.xml` override progression cleanly.
  - Sentinel constructor patch (`mNumColors = 0`) enabling exact discrimination between XML-specified values and unassigned slots.
  - Runtime std::map tree walker dynamically resolving extra ball and powerup image assets (`IMAGE_<COLOR>_<KIND>`) directly from PopCap's resource manager without hardcoded offsets.
  - Native palette tables (RGB, spark, shadow, projectile) repointed to `.zdata` cave; frog-dots divisor extended from 6 to 11.
- **Multi-Curve Architecture (Up to 10 Paths)**: Bypasses the native hardcoded 3-curve limit (`curve`, `curve2`, `curve3`), providing scalable support for up to 10 concurrent active ball curves (`curve4` through `curve10`) per level.
- **Dynamic Skull Hole Management**: Expanded `HoleMgr` allocation (`0x308` bytes) supporting up to 10 distinct skull endpoints. Proxies `AddHole`, `SetHolePercent`, and `SetHoleSomething` through `zumaextrapath.dll`, allowing curves to share mouth animations seamlessly or use separate endpoints.
- **Animated WebP Backgrounds & Sprites**: Integrated WebP demuxing and decoding via `zumawebp.dll`, enabling frame-by-frame animated backgrounds (`bg.webp`) and multi-layer sprites without modifying original PAK archives. Features smart asset resolution (omit `.webp` extension in XML) and prioritized loading hierarchy.
- **Zero-Pollution Logging**: All sidecar DLLs operate in silent mode by default, preventing unnecessary disk I/O and log clutter during gameplay.

---

## Repository Structure

```
ZuCompleluxe/
├── .builder/                     # Byte-level PE patchers and code cave generators
│   ├── patch_imports.py          # Static IAT & .zdata descriptor injector
│   ├── patch_extracolor.py       # 11-color mod (.zcol RX trampoline, sentinel, and palettes)
│   ├── patch_anim_hook.py        # WebP drawing hooks (PreDraw and LoadImage)
│   ├── patch_extrapath.py        # Stage 1: Board curve heap array expansion and transition loops
│   ├── patch_extrapath_stage2.py # Stage 2: LevelDesc extension and HoleMgr proxy caves
│   ├── pe_util.py                # Pure-Python PE parser and section manipulator
│   └── verify_pe.py              # Automated PE security and integrity audit
├── docs/                         # Reverse engineering audits, memory maps, and struct notes
│   ├── map_audit.md
│   ├── map_curve.md
│   ├── map_curvecreate.md
│   ├── map_leveldesc.md
│   ├── map_limits.md
│   ├── map_loader.md
│   ├── map_loops.md
│   └── toolchain_and_dll.md
├── src/                          # C source files, sidecars, and headers
│   ├── zumaextracolor.dll.c      # 11-ball color sidecar (palette lookup, tree walk, color progression)
│   ├── zumaextrapath.dll.c       # Dynamic curve and HoleMgr sidecar implementation
│   ├── zumawebp.dll.c            # Animated WebP renderer and sprite manager
│   └── zumawebp_player.c / .h    # libwebp demuxer and frame timer
├── base/                         # Local vanilla game executable (git-ignored)
│   └── Zuma.exe                  # Vanilla Zuma Deluxe 1.0.0.1 retail executable
├── binary/                       # Output build directory for mod files (git-ignored)
│   ├── Zuma.exe                  # Patched game executable
│   ├── zumawebp.dll              # Animated WebP sidecar
│   ├── zumaextrapath.dll         # Multi-curve sidecar
│   └── zumaextracolor.dll        # 11-color sidecar
├── build.bat                     # 1-Click master builder and asset verifier
├── .gitignore                    # Git exclusion rules
├── LICENSE.md                    # Legal notices and MIT license
├── CHANGELOG.md                  # Version release history
└── README.md                     # Project documentation
```

---

## Build Instructions

### Prerequisites
1. **Windows OS** (Windows 7 / 8 / 10 / 11).
2. **Vanilla Game Executable**: Authentic retail copy of *Zuma Deluxe* v1.0.0.1:
   - Size: `1,292,157` bytes
   - MD5: `54228cda040897265f6dc9e9f9cf2b29`
   - SHA-256: `ec3aaf01a887b8f6093aef7ff7c20d8612f86ebecaabbc35ac18b0d1977eb00d`
3. **Compiler & Python Toolchain (Automated)**:
   - **C Compiler**: MinGW-w64 (GCC), Zig (`zig cc`), Clang, or MSVC. If none are present, `build.bat` automatically downloads a portable 32-bit w64devkit toolchain.
   - **Python 3.8+**: Built with 100% pure standard library (`struct`, `re`, `os`, `sys`, `hashlib`). Zero pip packages needed. If not installed on the system, `build.bat` automatically offers package-manager installation or downloads an isolated portable embedded Python runtime.

### 1-Click Build (`build.bat`)
Due to intellectual property protections (PopCap Games / Electronic Arts), proprietary game assets are **not distributed** in this repository. You must provide the original game executable from your own legal retail copy of *Zuma Deluxe* (v1.0.0.1 GameHouse retail release):
- Place vanilla `Zuma.exe` into `base/Zuma.exe`.
*(Note: bass.dll and zumares.dll are untouched vanilla files already in your game directory; they do not need to be in `base/` or `binary/`)*.

Run the master build script:
```cmd
build.bat
```
*(Or run non-interactively in automated environments with `build.bat /yes`)*.

The script automatically:
1. **Verifies base game asset**: Checks `base\Zuma.exe`, auto-detects existing local installations if missing, prompts if needed, and validates file size, MD5, and integrity.
2. **Detects 32-bit C compiler**: Automatically searches MSVC, system PATH, MSYS2 MinGW, active drives, or portable toolchains.
3. **Detects Python runtime**: Adaptively detects system Python 3.8+, sweeps active drives, or bootstraps a portable embedded runtime.
4. **Compiles sidecar DLLs**: Builds `zumawebp.dll`, `zumaextrapath.dll`, and `zumaextracolor.dll`.
5. **Patches Zuma.exe**: Applies static sidecar imports in `.zdata`, 11-ball colors via `.zcol`, animated WebP hooks, and multi-curve runtime sidecars.
6. **Outputs ready-to-play mod**: All 4 mod binaries are deployed directly to `binary\` and validated with `verify_pe.py`. Copy these 4 files into your Zuma Deluxe game installation folder to play!

---

## Configuration Example (`levels.xml`)

To define 4 or more curves in a level, add extra curve attributes to the `<Graphics>` tag:

```xml
<Graphics id="spiral" 
          curve="spiral-1" 
          curve2="spiral-2" 
          curve3="spiral-3" 
          curve4="spiral-4" 
          image="bg" 
          dispname="Spiral of Doom" 
          gx="327" 
          gy="233">
```

Curves from index 4 to 10 (`curve4` through `curve10`) are automatically detected and loaded by `zumaextrapath.dll`. If path coordinates end within 20 pixels of an existing skull hole, the engine reuses the endpoint and combines mouth open percentages across all feeding curves.

### Smart WebP Asset Resolution & Format Priority (v0.1.1)

Starting with **v0.1.1**, image paths in `levels.xml` no longer require explicit `.webp` file extensions:
- Setting `image="bg"` will automatically resolve to `bg.webp` (or `<folder>/bg.webp`).
- Explicit extensions such as `image="bg.webp"` remain fully supported for backward compatibility.
- **Priority Hierarchy**: If multiple formats exist in the directory (e.g., `bg.webp`, `bg.png`, `bg.jpg`, `bg.bmp`, `bg.img`), the engine prioritizes `.webp` as `#1`. If no `.webp` is found, it cleanly falls back to Zuma's vanilla asset loader (`.jpg`, `.png`, `.gif`).

---

## Technical Details: Memory Layouts

### Extended `HoleMgr` Layout (`0x308` bytes)
```
+0x74: int mNumHoles
+0x78: int mCurveToHole[3]        (Curves 0..2 mapping)
+0x84: Hole mHoles[10]            (10 * 0x38 bytes, ends at +0x2B4)
+0x2B4: int xmap[7]               (Curves 3..9 -> hole index mapping)
+0x2D0: float xpct[7]             (Curves 3..9 hole approach percentage)
+0x2EC: int xval[7]               (Curves 3..9 auxiliary value)
```

### Extended `LevelDesc` Layout (`0x588` bytes)
```
+0x000..+0x0AB: Header and metadata
+0x0AC..+0x583: CurveRecord[10] (10 records * 0x7C bytes)
+0x584: int extra_bound_count   (Count of successfully bound curves >= 4)
```

---

## License & Legal Disclaimer

- **Trademarks & Copyrights**: *Zuma* and *Zuma Deluxe* are registered trademarks and copyrights of **PopCap Games, Inc.** (a subsidiary of **Electronic Arts Inc.**). The retail edition analyzed in this project originates from the **GameHouse, Inc.** (RealNetworks, Inc.) distribution channel.
- **Non-Commercial Research**: This repository is an independent reverse engineering and software preservation project conducted strictly for educational and interoperability purposes under statutory exemptions (e.g., 17 U.S.C. § 1201(f) and Directive 2009/24/EC). It is not affiliated with or endorsed by PopCap Games, Electronic Arts, or GameHouse.
- **No Assets Distributed**: This repository does not distribute any proprietary game assets (such as `.pak` resource archives, `.dat` curve files, audio tracks, or retail executables). Users must legally own an authentic retail copy of *Zuma Deluxe* (v1.0.0.1) to apply the patches.
- **Source License**: All original code, scripts in `.builder/`, and sidecar libraries in this repository are licensed under the [MIT License](LICENSE.md). See [LICENSE.md](LICENSE.md) for full legal terms.

