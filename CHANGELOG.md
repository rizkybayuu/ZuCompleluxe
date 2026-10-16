# Changelog

All notable changes to the **ZuCompleluxe** framework will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

---

## [0.3.0.3] - 2026-10-16

### Added
- **Priority-Aware Skull (Hole) Rendering Subsystem**:
  - Implemented dynamic priority tracking for all skulls (holes): each skull now inherits its rendering priority (`0..4`) from the terminal waypoint (`waypoint[count - 1].priority`) of the curve feeding into it (with multi-curve shared skulls adopting the maximum priority among feeding curves).
  - Implemented strict intra-priority layer ordering: within the same priority level `P`, elements are drawn in the order `Overlay (Cutout/Sprite, prio P)` -> `Skull (prio P)` -> `Balls (prio P)`. Same-priority cutouts and sprites no longer occlude skulls.
  - Seamless inter-priority occlusion: cutouts and sprites with higher priority (`prio > P`) naturally cover skulls with lower priority (`prio P`), while lower-priority elements (`prio < P`) render beneath them.
  - Full screen support: Priority-aware layering operates across gameplay (`Board::Draw`), board rendering, level preview/intro, and level start/completion transitions (`FUN_00407300`).
- **Dynamic Patcher Site Expansion**:
  - Added 4 new Stage 2 hook and write sites to `site_resolver.py` (`STAGE2_OVERLAY_DRAW`, `STAGE2_HOLE_BG_END`, `STAGE2_HOLE_DRAW_LOOP`, `STAGE2_STATIC_BOARD_DRAW`), expanding total resolved sites from 59 to 63 (57 total write sites).
  - All branch targets dynamically extracted via Capstone without hardcoded virtual addresses.
- **Sidecar Hole Storage Expansion**:
  - Expanded `ZepHoleData` in `zumaextrapath.dll` to support up to 32 hole priority entries across 16 round-robin instances to guarantee zero slot exhaustion across long gameplay sessions.
### Fixed
- **Credits Screen HoleMgr Buffer Overflow Crash**:
  - Fixed an Access Violation crash (`0xc0000005` at `0x004017A8`) occurring upon entering the Credits screen (e.g. by clicking the Main Menu UFO easter egg or completing the game).
  - Cause: In vanilla Zuma, `CreditsScreen` (`FUN_00430490`) allocated only `300` bytes (`0x12C`) for its internal `HoleMgr` instance used to render space starfield graphics (`images/nebula1`). With `HOLEMGR_MAX_HOLES` expanded to 10 in Stage 1, `HoleMgr`'s constructor initialized 10 hole objects (`0x2B4` bytes), overflowing the 300-byte allocation and writing into unmapped heap memory.
  - Fix: Added `STAGE1_HOLEMGR_CREDITS_ALLOC` write site (`0x004304E8`), expanding `CreditsScreen`'s `HoleMgr` heap allocation to `HOLEMGR_BUFFER_SIZE` (`0x308` / 776 bytes).
  - Expanded dynamic site resolver from 63 to 64 sites (58 total write sites).

---

## [0.3.0.2] - 2026-10-16

### Added
- **Adaptive Executable Staging in `build.bat`**:
  - Direct folder path ingestion: Users can specify either a direct executable path (`Zuma.exe`) or the parent directory containing the game (e.g., `"D:\...\Zuma800x600"`), with automatic handling of surrounding quotes and trailing slashes.
  - Automatic executable discovery: If a directory is specified, the builder dynamically locates and stages `Zuma.exe`, `Zuma800x600.exe`, or any available `*.exe` without producing corrupt directory metadata files.
- **Polite Compatibility Advisory & Centralized Failure Handling**:
  - Unified error handling across all 5 patch scripts (`patch_imports.py`, `patch_extracolor.py`, `patch_anim_hook.py`, `patch_extrapath.py`, `patch_extrapath_stage2.py`).
  - Added centralized `:PatchFailed` handler in `build.bat` displaying clear technical error details alongside a polite, non-coercive recommendation:
    `(RECOMMENDED: Zuma Deluxe v1.0.0.1 GameHouse / PopCap Retail)`.

### Changed
- **Eliminated Rigid Upfront Byte-Size and Hash Gatekeeping**:
  - Removed rigid `1,292,157` byte-size checks and upfront SHA-256 rejection. The builder now attempts dynamic AOB patching on any valid PE executable provided.
  - Verified 100% full patching compatibility with unpacked DRM-free binaries and widescreen community editions (`Zuma800x600.exe`, 1,290,240 bytes).
- **Eliminated Hardcoded Sibling Directory Sniffing**:
  - Removed automatic background scanning of arbitrary sibling folders (`..\Zuma Deluxe - Vanilla`, `Clean Assets`, `ProgramFiles`, etc.), ensuring explicit, predictable user-controlled input paths.

---

## [0.3.0.1] - 2026-10-15

### Fixed
- **Strict `levels.xml` Asset Resolution in `zumawebp.dll`**:
  - Eliminated automatic folder-to-`bg.webp` redirection in `resolve_webp_path`: previously, any level with `image="<level_id>"` (such as `image="spiral"`) was hijacked to load `bg.webp` if present in the level folder. The loader now strictly follows the declared attribute in `levels.xml`.
  - Removed blind `try_candidate` fallback in `find_bg_path`: non-WebP backgrounds (vanilla JPG/PNG assets) are no longer overridden at runtime by unreferenced `bg.webp` files.
  - Full backward compatibility: levels explicitly specifying `image="bg"` continue to load and animate `bg.webp` as intended.

---

## [0.3.0] - 2026-10-15

### Added
- **Dynamic AOB & Capstone Structural Signature Resolver (`site_resolver.py`)**:
  - Dynamically resolves all 59 engine sites (38 Stage 1, 15 Stage 2, 4 Engine Config symbols, 1 read reference, and 1 count function) from vanilla baseline using signature patterns and Capstone x86 operand inspection.
  - Completely eliminated brittle hardcoded virtual addresses.
- **Dynamic Engine Config v2 (`.zdata` @ +0x400)**:
  - Injected 52-byte runtime engine configuration passing engine RVAs (`Curve::Curve`, `CurveDesc::CurveDesc`, `std::string::assign`, `Curve::Init`, `op_new`, etc.), `sizeof(Curve)=0x84`, and dynamic `max_holes=10`.
  - Single Source of Truth architecture: constants shared directly between patcher and sidecar DLL.
  - Automatic fail-safe fallback to vanilla mode (3 holes, vanilla curves) if config is invalid or out of bounds.
- **10-Hole Skull & Multi-Path Subsystem**:
  - Unlocked `HoleMgr` proxy guards in `zumaextrapath.dll` to support up to 10 distinct skull endpoints.
  - Full visual rendering and independent mouth-opening animation for all 10 paths simultaneously.
- **5-Gate Strict Acceptance Test Suite (`test_aob_scan.py`)**:
  - Gate 1: Cryptographic SHA-256 hash validation across all 4 mod binaries.
  - Gate 2: Nominal VA assertions for all 59 sites.
  - Gate 3: Negative tamper and patched binary rejection tests.
  - Gate 4: Bidirectional byte-by-byte diff audit (proving exactly 263 modified bytes in `.text`, 0 unowned diffs).
  - Gate 5: Zero ghost sites, zero overlapping sites.

### Fixed
- **Definitive Resolution of Ball Waypoint Crash (PageHeap UAF / Out-of-Bounds)**:
  - Repointed `Ball::SetWayPoint` (`0x00401D20`) and `Ball::GetWayPoint` (`0x00401D40`) to dynamic sidecar implementations, eliminating hardcoded 3-curve bounds in the `Ball` struct.
- **Multi-Curve Loop Clamping & Crash Preventions**:
  - Clamped `TreasurePoint` node distance loop (`0x00413D0B` / `0x00413D48`) to `min(mNumCurves, 3)` via pure RX cave in `.zep2`, preventing heap overread beyond the fixed 3-element distance array.
  - Clamped `DescReset` loop (`0x00421BF7` / `0x00421C61`) to `min(mNumCurves, 3)` via `.zep2` cave (`va_clamp_ecx` & `va_clamp_eax`), preventing heap overwrite past `LevelDesc`.
  - Comprehensive audit of all 30+ curve-iterating loops in the engine.
- **Multi-Skull Visual Bug (Missing Skulls on Path 9 & 10)**:
  - Relieved hardcoded `num_holes < 3` and `h >= 3` checks in `zumaextrapath.dll`, allowing distinct curve endpoints to provision physical skull holes and render all skulls in multi-path levels (`spiral`).

---

## [0.2.0] - 2026-10-14

### Added
- **Dedicated 11-Color Sidecar (`zumaextracolor.dll`)**:
  - Implemented dynamic ball color progression across both Adventure and Gauntlet modes.
  - Adventure mode dynamically maps stage progression (4 up to 11 colors), while Gauntlet mode scales by rank (Rabbit: 4, Eagle: 6, Jaguar: 8, Sun God: 10/11).
  - Explicit `colors="X"` attributes in `levels.xml` cleanly override dynamic progression and propagate across all curve slots.
  - Runtime std::map tree walker dynamically extracts mod image assets (`IMAGE_<COLOR>_<KIND>`) directly from PopCap's resource manager without hardcoded pointers.
  - Implemented sentinel constructor patch in `CurveDesc` (`mNumColors = 0`) to distinguish explicit XML overrides from unassigned curves.
- **Pure RX `.zcol` Trampoline Architecture**:
  - Introduced `.zcol` pure executable section (Execute/Read) for trampoline stubs and IAT forwarding.
  - Eliminated raw `.text` padding code caves (formerly 0x4FD900 cave) and abolished all W+X (Writable + Executable) section flags.
  - Preserved `.rdata` read-only characteristics (`0x40000040`) and authentic PopCap DRM entry point `0x00589000`.
- **Clean 4-File Mod Distribution Model**:
  - Removed redundant commercial vanilla libraries (`zumares.dll`, `bass.dll`) from build output and prerequisite checks.
  - Distribution produces strictly the 4 modified files (`Zuma.exe`, `zumawebp.dll`, `zumaextrapath.dll`, `zumaextracolor.dll`).
- **PE Security & Integrity Audit Tool (`verify_pe.py`)**:
  - Validates section permissions (no W+X, `.rdata` read-only, `.zcol` pure RX), entry point authenticity, IAT integrity, and DLL export presence.

### Removed
- Removed legacy monolithic patcher `.builder/build_mod_exe.py` (fully replaced by `.builder/patch_extracolor.py` and `zumaextracolor.dll`).
- Removed obsolete `src/zumares.dll.helper.c` and `src/zumares.dll.def`.

---

## [0.1.1] - 2026-10-14

### Added
- **Smart WebP Asset Resolution**:
  - `zumawebp.dll` now automatically detects and loads `.webp` files even when referenced without file extensions in `levels.xml` (e.g., `image="bg"` and `<Sprite image="sprite" />` seamlessly resolve to `bg.webp` and `sprite.webp`).
- **Format Priority Hierarchy**:
  - Implemented strict format priority: if multiple image formats are present (`bg.webp`, `bg.png`, `bg.jpg`, `bg.bmp`, `bg.img`), WebP is always prioritized as #1.
  - Seamless fallback to Zuma's vanilla asset loader (`.jpg`, `.png`, `.gif`) if no matching WebP asset is located.

### Changed
- Relaxed string length constraints (`size < 1` instead of `size < 6`) in `Anim_LoadImage` to allow short asset names like `bg`.
- Removed hardcoded extension filtering in `Anim_LoadImage` and level memory scanner (`try_explicit_path`).

---

## [0.1.0] - 2026-10-13

Initial milestone release establishing the core binary modification framework engineered to power the upcoming **Zuma Compleluxe** total conversion mod.

### Added
- **Multi-Curve Architecture**:
  - Full support for up to 10 simultaneous ball paths per level (`curve` through `curve10`), overcoming the engine's hardcoded 3-curve limitation.
  - Rewritten Board curve array references across all engine game loops and transition routines for complete runtime stability.
- **Dynamic Skull Hole Subsystem**:
  - Expanded `HoleMgr` heap layout to `0x308` bytes (10 inline `Hole` objects + 7 extra curve maps, percentages, and aux values).
  - Proxy hooking for `HoleMgr::AddHole` (`0x00402860`), `HoleMgr::SetHolePercent` (`0x00402790`), and `HoleMgr::SetHoleSomething` (`0x00402810`) routed via `zumaextrapath.dll`.
  - Automatic hole reuse for curves ending at shared skull endpoints (distance threshold < 20 px).
  - Merged skull mouth opening percentage calculation (`max` across all curves feeding into the hole).
  - Dedicated staging reset synchronization (`ZEP_HoleReset`) ensuring clean level transitions.
- **11-Color Ball Extension**:
  - Custom palette definitions in `levels.xml` allowing levels with up to 11 distinct ball colors.
- **Animated WebP Backgrounds & Multi-Layer Sprites**:
  - `zumawebp.dll` sidecar utilizing `libwebp` to stream animated `bg.webp` backgrounds and dynamic sprite overlays.
  - Runtime hooks on `PreDraw` and `LoadImage` without unpacking `.pak` archives.
- **Automated Build Pipeline**:
  - `build_binary.bat`: One-click master builder detecting toolchains (MSVC / MinGW-w64).
  - Python-based PE injectors in `.builder/` (`build_mod_exe.py`, `patch_anim_hook.py`, `patch_extrapath.py`, `patch_extrapath_stage2.py`).
- **Comprehensive Technical Documentation**:
  - Detailed audit notes, disassemblies, loop indexes, and struct memory maps in `docs/`.
  - Thorough legal disclaimers and licensing documentation in `LICENSE.md`.
- **Production Silent Mode**:
  - Defaulted all sidecar DLLs (`zumaextrapath.dll`, `zumawebp.dll`, `zumares.dll`, `bass.dll`) to silent mode, eliminating disk writes and log file clutter.
