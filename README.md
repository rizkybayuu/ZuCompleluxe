# ZuCompleluxe (v0.3.0.2)

> **Version:** 0.3.0.2  
> **Target Game:** *Zuma Deluxe* v1.0.0.1 (GameHouse / PopCap / Regional PE Builds)  
> **Project Scope:** Core Engine Framework for the upcoming **Zuma Compleluxe** Mod  
> **Changelog:** [CHANGELOG.md](CHANGELOG.md)

**ZuCompleluxe** is an advanced reverse-engineering and modding framework for *Zuma Deluxe* (v1.0.0.1). It modernizes the original 2003 PopCap engine through non-invasive runtime PE code caves, struct memory layout extensions, dynamic signature scanning (AOB + Capstone), and lightweight sidecar DLLs.

This framework represents the foundational engine layer (**v0.3.0.2**) engineered specifically to power **Zuma Compleluxe**—an upcoming, highly ambitious total conversion mod currently in active development.

---

## Core Architecture & Engineering Philosophy

The framework adheres to two primary reverse-engineering principles:

### 1. Zuma.exe-Exclusive Binary Patching (Untouched Vanilla Ecosystem)
Modifications are isolated strictly within `Zuma.exe`:
- **Exclusive Executable Modifications**: All engine modifications, hook stubs, and feature extensions are concentrated 100% within `Zuma.exe` through native PE section injection (`.zdata`, `.zcol`, `.anim`, `.zep`, `.zep2`) and modular sidecar DLL calls.
- **Untouched Commercial Dependencies**: Third-party commercial retail dependencies—specifically `zumares.dll` (GameHouse DRM handshake and CRT startup decoder) and `bass.dll` (Un4seen audio engine)—remain 100% untouched vanilla. They are neither wrapped, patched, nor redistributed.

### 2. Semantic Unique Attributes over Rigid Hardcoded Addresses (AOB Signature Scanning)
Legacy patches rely on brittle hardcoded virtual addresses (`0x00418B15`, `0x00406B20`, etc.) that break across binary re-alignments and distributor releases. ZuCompleluxe replaces static address patching with **Dynamic AOB (Array of Bytes) & Capstone Structural Scanning**:
- **Semantic Instruction Fingerprinting**: The patcher scans raw `.text` opcodes using semantic instruction fingerprints (allocation calls with `push 0x12C`, register swap sequences, unique struct displacements such as `[esi + 0x5C]`, and opcode color divisors) rather than static addresses.
- **In-Place Unique Attribute Modification**: Once matched structurally, the patcher modifies targeted attribute constants in-place:
  - Allocation capacity: `push 0x12C` (300 B) → `push 0x308` (776 B)
  - Vector constructor bounds: `push 3` (`6A 03`) → `push 10` (`6A 0A`)
  - Frog ball color divisor: `6` → `11`
  - Sentinel descriptor status: default `mNumColors` set to `0` to discriminate explicit XML overrides from unassigned slots.
  - Loop redirection: Active and staging curve pointer arrays repointed to dynamic heap arrays.
- **Dynamic Runtime Config Injection (`.zdata`)**: Engine function RVAs (`Curve::Curve`, `CurveDesc`, `std::string::assign`, `Curve::Init`, `op_new`, etc.) and buffer limits (`max_holes`) are resolved at build time and injected into `ZEP_EngineConfig` v2 in section `.zdata` (+0x400). Sidecar C code consumes this table dynamically with zero hardcoded machine addresses.

---

## Resolved Critical Bugs (from v0.2.0 to v0.3.0)

During multi-curve stress testing under Windows *PageHeap* on complex 10-path layouts (`spiral`), several latent architectural limits in PopCap's 2003 engine were diagnosed and resolved in **v0.3.0**:

### 1. `Ball::mNearestWaypoint` UAF / Out-of-Bounds Crash (Access Violation @ `0x00401D46`)
- **Root Cause (v0.2.0)**: In the vanilla binary, each `Ball` struct allocates an array for only 3 curve waypoints (`mNearestWaypoint[3]` at offsets `+0x9C..+0xA4`, chunk size `0xA8`). When processing curve index $\ge 4$ (`EAX >= 3`), the waypoint setter (`0x00401D20`) and getter (`0x00401D40`) read and wrote past the end of the chunk (`+0xA8`), triggering wild writes into neighbor heap chunks (`Gun::Draw`, `RtlFreeHeap`) and causing an immediate PageHeap fault.
- **Resolution (v0.3.0)**: Repointed all waypoint setter and getter call sites to safe, dynamically managed sidecar implementations.

### 2. Latent `TreasurePoint` Coin Distance Loop Crash (`FUN_00413BA0` @ `0x00413D0B` / `0x00413D48`)
- **Root Cause (v0.2.0)**: XML `TreasurePoint` nodes are allocated as 28-byte list nodes (`push 0x1C`), storing distances for only 3 curves (`dist[3]` at `node+0x10..+0x1B`). The coin processing loop in `FUN_00413BA0` iterated up to `mNumCurves` (10 curves). On iteration 5 (`EDI=4`), reading `node+0x20` struck the PageHeap guard page (`0x2BA2B000`), crashing with an Access Violation.
- **Resolution (v0.3.0)**: Installed semantic clamp caves (`min(mNumCurves, 3)`) in `.zep2` (`STAGE2_TREASURE_CLAMP_A` & `CLAMP_B`), safely bounding distance reads.

### 3. Latent `DescReset` Heap Overwrite Loop (`FUN_00421A10` @ `0x00421BF7` / `0x00421C61`)
- **Root Cause (v0.2.0)**: The curve descriptor reset loop wrote `LevelDesc + i * 0x7C` up to `mNumCurves` times. Vanilla `LevelDesc` is allocated as `0x220` bytes (holding only 3 records @ 0x7C bytes). For curves $\ge 4$, iterations wrote beyond chunk bounds.
- **Resolution (v0.3.0)**: Installed semantic clamp caves (`min(mNumCurves, 3)`) on registers `ECX` and `EAX` in `.zep2` (`STAGE2_DESCRESET_CLAMP_A` & `CLAMP_B`).

### 4. Missing Skulls on Path 9 & 10 (`spiral`) and Chaotic Skull Distribution
- **Root Cause (v0.2.0)**: A hardcoded guard `if (num_holes < 3)` inside sidecar DLL blocked hole creation once 3 holes were instantiated, forcing curves 4..10 onto `hole 0`. On 10-curve levels like `spiral` where path endpoints are > 89 px apart and require distinct physical holes, skulls for Path 9 and Path 10 were never instantiated, leaving them invisible and scrambling skull distribution. Furthermore, `h >= 3` in `ZEP_SetHolePercent` blocked mouth opening animations for holes $\ge 3$.
- **Resolution (v0.3.0)**: Expanded physical hole capacity via dynamic `max_holes=10` in `ZEP_EngineConfig` v2. Unlocked `ZEP_AddHole`, `ZEP_SetHolePercent`, and `ZEP_SetHoleSomething` to support up to 10 distinct physical skull endpoints with full mouth animations.

### 5. Elimination of Hardcoded Engine Addresses in Sidecars
- **Root Cause (v0.2.0)**: The sidecar DLL previously contained static address literals (e.g., `0x00414290`, `0x00406B20`).
- **Resolution (v0.3.0)**: Migrated to dynamic runtime symbol discovery via section `.zdata` (+0x400) populated during the build pipeline.

---

## Key Features

- **Multi-Curve Architecture (Up to 10 Paths)**: Bypasses the native 3-curve limitation (`curve`, `curve2`, `curve3`), providing scalable runtime support for up to 10 concurrent active ball curves (`curve4` through `curve10`) per level.
- **Dynamic Multi-Skull Subsystem (10 Holes)**: Native physical hole allocation for up to 10 skulls with automatic multi-curve mouth-opening interpolation (`max` percentage across feeding curves).
- **Dynamic AOB & Capstone Structural Resolver (`site_resolver.py`)**: Resolves all 59 engine sites dynamically from baseline retail PE data without brittle hardcoded offsets.
- **5-Gate Strict Acceptance Test Suite (`test_aob_scan.py`)**: Automated cryptographic validation, nominal VA assertions, negative tampering rejection, and bidirectional byte-diff audit proving **exactly 263 modified bytes in `.text` with 0 unowned diffs**.
- **Pure RX `.zcol` Trampoline & Clean PE Compliance**: Zero code caves in `.text` padding, zero writable-executable (W+X) sections, `.rdata` strictly read-only (`0x40000040`), and authentic PopCap DRM entry point `0x00589000`.
- **Dedicated 11-Color Sidecar (`zumaextracolor.dll`)**: Dynamic ball color progression across Adventure and Gauntlet modes, sentinel descriptor patching, and PopCap resource manager tree walker.
- **Animated WebP Backgrounds & Sprites (`zumawebp.dll`)**: Integrated WebP demuxing and decoding enabling animated backgrounds (`bg.webp`) and multi-layer sprites without modifying original PAK archives.
- **Clean 4-File Mod Distribution**: Generates strictly the modified and custom files needed (`Zuma.exe`, `zumawebp.dll`, `zumaextrapath.dll`, `zumaextracolor.dll`). Untouched commercial files (`zumares.dll` and `bass.dll`) remain in your existing game folder.
- **Adaptive Universal Staging (`build.bat`)**: Ingests direct file or folder paths seamlessly (with/without quotes), bypassing rigid byte-size gates to dynamically patch arbitrary Zuma PE builds (PopCap retail, GameHouse, unpacked DRM-free binaries, widescreen 800x600 mods, and regional releases) using pure semantic AOB validation.

---

## Repository Structure

```
ZuCompleluxe/
├── .builder/                     # Byte-level PE patchers and code cave generators
│   ├── site_resolver.py          # Dynamic AOB & Capstone structural site resolver (59 sites)
│   ├── patch_imports.py          # Static IAT & ZEP_EngineConfig v2 injector into .zdata
│   ├── patch_extracolor.py       # 11-color mod (.zcol RX trampoline, sentinel, and palettes)
│   ├── patch_anim_hook.py        # WebP drawing hooks (PreDraw and LoadImage)
│   ├── patch_extrapath.py        # Stage 1: Board curve heap array expansion (.zep cave)
│   ├── patch_extrapath_stage2.py # Stage 2: Runtime curve 4..10 hooks & loop clamps (.zep2 cave)
│   ├── test_aob_scan.py          # 5-gate acceptance test suite & bidirectional diff audit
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
│   ├── zumaextrapath.dll.c       # Dynamic curve and HoleMgr sidecar implementation
│   ├── zumaextracolor.dll.c      # 11-ball color sidecar (palette lookup, tree walk, color progression)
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
2. **Vanilla Game Executable**: Authentic retail copy of *Zuma Deluxe* v1.0.0.1 (GameHouse / PopCap retail release):
   - Size: `1,292,157` bytes
   - MD5: `54228cda040897265f6dc9e9f9cf2b29`
   - SHA-256: `ec3aaf01a887b8f6093aef7ff7c20d8612f86ebecaabbc35ac18b0d1977eb00d`
3. **Compiler & Python Toolchain (Automated)**:
   - **C Compiler**: MinGW-w64 (GCC), MSVC, Zig (`zig cc`), or Clang. If missing, `build.bat` automatically bootstraps a portable toolchain.
   - **Python 3.8+**: Built with standard library (`struct`, `hashlib`, `os`, `sys`, `pefile`, `capstone`).

### 1-Click Build (`build.bat`)
Place your original vanilla `Zuma.exe` into `base/Zuma.exe`, then run:

```cmd
build.bat
```
*(Or run non-interactively with `build.bat -y`)*.

The build script will:
1. Verify base game asset integrity (`base\Zuma.exe`).
2. Detect 32-bit C compiler and Python runtime adaptively.
3. Compile all 3 sidecar DLLs (`zumawebp.dll`, `zumaextrapath.dll`, `zumaextracolor.dll`).
4. Apply PE section injections (`.zdata`, `.zcol`, `.anim`, `.zep`, `.zep2`) to `binary\Zuma.exe`.
5. Run PE architecture verification and integrity checks.
6. Deploy ready-to-play mod files into `binary\`. Copy these 4 files into your Zuma Deluxe game installation folder to play!

---

## Configuration Example (`levels.xml`)

To define 4 or more curves in a level, add extra curve attributes to the `<Graphics>` tag:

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

Curves from index 4 to 10 (`curve4` through `curve10`) are automatically detected and bound by `zumaextrapath.dll`. Paths with distinct endpoints (> 89 px apart) provision separate skull holes with independent animations, while intersecting paths share endpoints cleanly.

### Smart WebP Asset Resolution & Format Priority (v0.1.1)

Image paths in `levels.xml` do not require explicit `.webp` file extensions:
- Setting `image="bg"` will automatically resolve to `bg.webp` (or `<folder>/bg.webp`).
- Explicit extensions such as `image="bg.webp"` remain supported for backward compatibility.
- **Priority Hierarchy**: If multiple formats exist in the directory (e.g., `bg.webp`, `bg.png`, `bg.jpg`, `bg.bmp`, `bg.img`), the engine prioritizes `.webp` as `#1`. If no `.webp` is found, it cleanly falls back to Zuma's vanilla asset loader (`.jpg`, `.png`, `.gif`).

---

## Technical Details: Memory Layouts

### Extended `HoleMgr` Layout (`0x308` bytes, Dynamic Allocation)
```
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

### Layout `ZEP_EngineConfig` v2 (`.zdata` @ `+0x400`, 52 bytes)
```
[Offset] Type      Field                  Description
+0x00    uint32_t  magic                  0x4350455A ("ZEPC")
+0x04    uint32_t  version                2 (Structure v2)
+0x08    uint32_t  struct_size            52 (0x34 bytes)
+0x0C    uint32_t  rva_curve_ctor         RVA Curve::Curve (0x00414290)
+0x10    uint32_t  rva_curvedesc_ctor     RVA CurveDesc::CurveDesc (0x00406B20)
+0x14    uint32_t  rva_str_assign         RVA std::string::assign (0x00409B00)
+0x18    uint32_t  rva_curve_init         RVA Curve::Init (0x004173E0)
+0x1C    uint32_t  rva_op_new             RVA operator new (0x004D1915)
+0x20    uint32_t  rva_add_hole           RVA HoleMgr::AddHole (0x00402860)
+0x24    uint32_t  rva_set_percent        RVA HoleMgr::SetHolePercent (0x00402790)
+0x28    uint32_t  rva_set_something      RVA HoleMgr::SetHoleSomething (0x00402810)
+0x2C    uint32_t  sizeof_curve           Size of struct Curve (0x84 bytes)
+0x30    uint32_t  max_holes              Maximum HoleMgr capacity (10)
```

---

## License & Legal Disclaimer

- **Trademarks & Copyrights**: *Zuma* and *Zuma Deluxe* are registered trademarks and copyrights of **PopCap Games, Inc.** (a subsidiary of **Electronic Arts Inc.**). The retail edition analyzed in this project originates from the **GameHouse, Inc.** distribution channel.
- **Non-Commercial Research**: This repository is an independent reverse engineering and software preservation project conducted strictly for educational and interoperability purposes under statutory exemptions (e.g., 17 U.S.C. § 1201(f)). It is not affiliated with or endorsed by PopCap Games, Electronic Arts, or GameHouse.
- **No Assets Distributed**: This repository does not distribute any proprietary game assets (such as `.pak` archives, audio tracks, or retail executables). Users must legally own an authentic retail copy of *Zuma Deluxe* (v1.0.0.1) to apply the patches.
- **Source License**: All original code, scripts in `.builder/`, and sidecar libraries in this repository are licensed under the [MIT License](LICENSE.md).
