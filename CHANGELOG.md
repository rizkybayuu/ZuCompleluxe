# Changelog

All notable changes to the **ZuCompleluxe** framework will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

---

## [0.1.0] - 2026-10-13

### Added
- **Multi-Curve Architecture**: Full support for up to 10 simultaneous ball paths per level (`curve` through `curve10`), overcoming the engine's hardcoded 3-curve limitation.
- **Dynamic Skull Hole Subsystem**:
  - Expanded `HoleMgr` heap layout to `0x308` bytes (10 inline `Hole` objects + 7 extra curve maps, percentages, and aux values).
  - Proxy hooking for `HoleMgr::AddHole` (`0x00402860`), `HoleMgr::SetHolePercent` (`0x00402790`), and `HoleMgr::SetHoleSomething` (`0x00402810`) routed via `zumaextrapath.dll`.
  - Automatic hole reuse for curves ending at shared skull endpoints (distance threshold < 20 px).
  - Merged skull mouth opening percentage calculation (`max` across all curves feeding into the hole).
- **11-Color Ball Extension**: Custom palette definitions in `levels.xml` allowing levels with up to 11 distinct ball colors.
- **Animated WebP Backgrounds & Multi-Layer Sprites**:
  - `zumawebp.dll` sidecar utilizing `libwebp` to stream animated `bg.webp` backgrounds and dynamic sprite overlays.
  - Runtime hooks on `PreDraw` and `LoadImage` without unpacking `.pak` archives.
- **Automated Build Pipeline**:
  - `build_binary.bat`: One-click master builder detecting toolchains (MSVC / MinGW-w64).
  - Python-based PE injectors in `.builder/` (`build_mod_exe.py`, `patch_anim_hook.py`, `patch_extrapath.py`, `patch_extrapath_stage2.py`).
- **Comprehensive Technical Documentation**:
  - Detailed audit notes, disassemblies, loop indexes, and struct memory maps in `docs/`.
  - Thorough legal disclaimers and licensing documentation in `LICENSE.md`.

### Fixed
- **Access Violation Crash `0x00411C51`**: Resolved heap corruption in 4 transition and visual effect loops that assumed curve pointers were stored inline at `Board+0x5C`.
- **Level Load Reset Race Condition**: Ensured `ZEP_HoleReset` executes immediately after staging `HoleMgr` initialization and prior to curve registration.

### Security & Optimization
- **Silent Production Logging**: Defaulted all sidecar DLLs (`zumaextrapath.dll`, `zumawebp.dll`, `zumares.dll`, `bass.dll`) to silent mode, eliminating disk writes and log file clutter.
- **Clean Untracked Binaries**: Isolated compilation output into `.gitignore` to maintain a clean source repository.
