# ZuCompleluxe (v0.1.1)

> **Version:** 0.1.1  
> **Target Game:** *Zuma Deluxe* v1.0.0.1 (GameHouse / PopCap)  
> **Project Scope:** Core Engine Framework for the upcoming **Zuma Compleluxe** Mod  
> **Changelog:** [CHANGELOG.md](CHANGELOG.md)

**ZuCompleluxe** is an advanced reverse-engineering and modding framework for *Zuma Deluxe* (v1.0.0.1). It modernizes the original 2003 PopCap engine through runtime PE code caves, struct memory layout extensions, and lightweight sidecar DLLs.

This framework represents the foundational engine layer (**v0.1.1**) engineered specifically to power **Zuma Compleluxe**—an upcoming, highly ambitious total conversion mod currently in active development.

---

## Upcoming Project: Zuma Compleluxe (In Development)

While **ZuCompleluxe** provides the low-level binary hooks and runtime enhancements, the upcoming full mod **Zuma Compleluxe** builds upon this foundation to introduce:

- **High-Resolution Support (800×600)**: Upgrading the native viewport from the legacy 640×480 resolution to 800×600 for enhanced visual clarity on modern displays.
- **Complex Multi-Path Level Design**: Introducing intricate, high-difficulty level geometry featuring multiple intersecting paths (utilizing the new 4..10 curve architecture) and multi-skull configurations.
- **Comprehensive Visual Redesign**: Overhauled textures, refined graphical assets, and animated WebP stage backgrounds and sprite layers.
- **Expanded Gameplay Mechanics**: Full deployment of 11-color ball sequences, custom difficulty progressions, and rebalanced level tempos.

---

## Key Features

- **Multi-Curve Architecture (Up to 10 Paths)**: Bypasses the native hardcoded 3-curve limit (`curve`, `curve2`, `curve3`), providing scalable support for up to 10 concurrent active ball curves (`curve4` through `curve10`) per level.
- **Dynamic Skull Hole Management**: Expanded `HoleMgr` allocation (`0x308` bytes) supporting up to 10 distinct skull endpoints. Proxies `AddHole`, `SetHolePercent`, and `SetHoleSomething` through `zumaextrapath.dll`, allowing curves to share mouth animations seamlessly or use separate endpoints.
- **11-Color Ball Support**: Expands the game's native ball color palette to support up to 11 discrete ball colors configured via `levels.xml`.
- **Animated WebP Backgrounds & Sprites**: Integrated WebP demuxing and decoding via `zumawebp.dll`, enabling frame-by-frame animated backgrounds (`bg.webp`) and multi-layer sprites without modifying original PAK archives. Features smart asset resolution (omit `.webp` extension in XML) and prioritized loading hierarchy.
- **Custom Resource and Audio Subsystems**: Rebuilt registration stub for `zumares.dll` and clean deployment of authentic `bass.dll` without reflective memory loaders.
- **Zero-Pollution Logging**: All sidecar DLLs operate in silent mode by default, preventing unnecessary disk I/O and log clutter during gameplay.

---

## Repository Structure

```
ZuCompleluxe/
├── .builder/                     # Byte-level PE patchers and code cave generators
│   ├── build_mod_exe.py          # Core binary modification (11 colors, writable .rdata, data caves)
│   ├── patch_anim_hook.py        # WebP drawing hooks (PreDraw and LoadImage)
│   ├── patch_extrapath.py        # Stage 1: Board curve heap array expansion and transition loops
│   └── patch_extrapath_stage2.py # Stage 2: LevelDesc extension and HoleMgr proxy caves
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
│   ├── zumaextrapath.dll.c       # Dynamic curve and HoleMgr sidecar implementation
│   ├── zumawebp.dll.c            # Animated WebP renderer and sprite manager
│   ├── zumawebp_player.c / .h    # libwebp demuxer and frame timer
│   ├── zumares.dll.helper.c      # Resource & registration helper
│   └── zumares.dll.def           # Export definitions for zumares.dll
├── base/                         # Local authentic game binaries (git-ignored)
│   ├── Zuma.exe                  # Vanilla Zuma Deluxe 1.0.0.1 retail executable
│   └── bass.dll                  # Authentic BASS audio engine library
├── binary/                       # Output build directory (git-ignored)
├── build.bat                     # 1-Click master builder and asset verifier
├── .gitignore                    # Git exclusion rules
├── LICENSE.md                    # Legal notices and MIT license
├── CHANGELOG.md                  # Version release history
└── README.md                     # Project documentation
```

---

## Build Instructions

### Prerequisites
1. **Windows OS** (Windows 7 / 10 / 11).
2. **MinGW-w64 32-bit (i686)**: Required for compiling 32-bit sidecar DLLs (`gcc.exe`). Recommended via MSYS2:
   ```bash
   pacman -S mingw-w64-i686-gcc mingw-w64-i686-libwebp
   ```
3. **Python 3.8+**: With `capstone` and `pefile` packages:
   ```bash
   pip install capstone pefile
   ```

### 1-Click Build (`build.bat`)
Due to copyright protections (PopCap Games / Electronic Arts), proprietary game assets are **not distributed** in this repository. You must provide the original game binaries from your own legal retail copy of *Zuma Deluxe* (v1.0.0.1 GameHouse retail release):
- `base/Zuma.exe` (1,292,157 bytes, MD5: `54228cda040897265f6dc9e9f9cf2b29`)
- `base/bass.dll` (102,196 bytes)

Run the master build script:
```cmd
build.bat
```
The script automatically:
1. **Verifies / Sets up base game assets**: Checks `base\Zuma.exe` and `base\bass.dll`, auto-detects existing local installations if missing, prompts if needed, and strictly validates file sizes and MD5 hashes.
2. **Detects 32-bit C compiler**: Automatically searches MSVC, system PATH, MSYS2 MinGW, or portable toolchains.
3. **Compiles sidecar DLLs**: Builds `zumawebp.dll`, `zumaextrapath.dll`, `zumares.dll`, and copies authentic `bass.dll`.
4. **Patches Zuma.exe**: Applies 11-ball colors mod, animated WebP hooks, and multi-curve runtime sidecars.
5. **Outputs ready-to-play mod**: All 5 binaries are deployed directly to `binary\`.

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

