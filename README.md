# ZuCompleluxe

ZuCompleluxe is an advanced reverse-engineering and modding framework for *Zuma Deluxe* (v1.0.0.1). It modernizes the original 2003 PopCap engine through runtime PE code caves, struct memory layout extensions, and lightweight sidecar DLLs.

---

## Key Features

- **Multi-Curve Architecture (Up to 10 Paths)**: Bypasses the native hardcoded 3-curve limit (`curve`, `curve2`, `curve3`), providing scalable support for up to 10 concurrent active ball curves (`curve4` through `curve10`) per level.
- **Dynamic Skull Hole Management**: Expanded `HoleMgr` allocation (`0x308` bytes) supporting up to 10 distinct skull endpoints. Proxies `AddHole`, `SetHolePercent`, and `SetHoleSomething` through `zumaextrapath.dll`, allowing curves to share mouth animations seamlessly or use separate endpoints.
- **11-Color Ball Support**: Expands the game's native ball color palette to support up to 11 discrete ball colors configured via `levels.xml`.
- **Animated WebP Backgrounds & Sprites**: Integrated WebP demuxing and decoding via `zumawebp.dll`, enabling frame-by-frame animated backgrounds (`bg.webp`) and multi-layer sprites without modifying original PAK archives.
- **Custom Resource and Audio Hooks**: Clean wrappers for `zumares.dll` and `bass.dll` ensuring compatibility with modern Windows environments.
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
├── binary/                       # Pre-compiled binaries and sidecar DLLs
│   ├── Zuma.exe
│   ├── zumaextrapath.dll
│   ├── zumawebp.dll
│   ├── zumares.dll
│   └── bass.dll
├── Zuma.exe.c / Zuma.exe.h       # Full decompiled source reference
├── zumaextrapath.dll.c           # Dynamic curve and HoleMgr sidecar implementation
├── zumawebp.dll.c                # Animated WebP renderer and sprite manager
├── zumawebp_player.c / .h        # libwebp demuxer and frame timer
├── zumares.dll.*                 # Resource interceptor DLL
├── bass.dll.*                    # Audio wrapper DLL
├── build_binary.bat              # One-click master build script for Windows
├── .imports.txt                  # Vanilla PE import directory dump
├── .strings.txt                  # Vanilla string reference dump
├── .gitignore                    # Git exclusion rules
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

### Building the Project
Run the automated build script:
```cmd
build_binary.bat
```
The script automatically:
1. Detects available 32-bit toolchains (MSVC or MinGW).
2. Compiles `zumawebp.dll`, `zumaextrapath.dll`, `zumares.dll`, and `bass.dll`.
3. Patches vanilla `Zuma.exe` sequentially through Stages 1, 2, and 3.
4. Outputs all ready-to-run binaries directly into the `binary\` directory.

---

## Configuration Example (`levels.xml`)

To define 4 or more curves in a level, add extra curve attributes to the `<Graphics>` tag:

```xml
<Graphics id="spiral" 
          curve="spiral-1" 
          curve2="spiral-2" 
          curve3="spiral-3" 
          curve4="spiral-4" 
          image="bg.webp" 
          dispname="Spiral of Doom" 
          gx="327" 
          gy="233">
```

Curves from index 4 to 10 (`curve4` through `curve10`) are automatically detected and loaded by `zumaextrapath.dll`. If path coordinates end within 20 pixels of an existing skull hole, the engine reuses the endpoint and combines mouth open percentages across all feeding curves.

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

## License & Disclaimer
This project is an independent reverse engineering and modding initiative for educational and preservation purposes. Zuma Deluxe is a trademark of PopCap Games / Electronic Arts. All rights to the original game assets remain with their respective copyright holders.
