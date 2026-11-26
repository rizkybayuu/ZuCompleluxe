# ZuCompleluxe Android Native Compatibility Blueprint & PC Handoff Guide

> **Branch:** `v0.8-android` (Tag: `v0.8-android-blueprint`)  
> **Base Commit:** `v0.7.4` (`9d6eaa6`, leaving `main` and Windows `src/` 100% untouched)  
> **Status:** Working prototype / engineering blueprint built on Android 15 (aarch64 / Termux) for continuation and cross-device hardening on PC.

---

## 1. Purpose & Repository State

This document provides complete technical context for continuing the **ZuCompleluxe** Android port and shared cross-platform compatibility layer (`compat/`) on a PC workstation.

- **Git isolation guarantees:**
  - All cross-platform and Android work lives strictly inside [`compat/`](file:///storage/emulated/0/Git/ZuCompleluxe/compat), plus root documentation/ignore updates (`.gitignore`, `README.md`, `CHANGELOG.md`, and this handoff file under `docs/`).
  - The Windows codebase (`src/`, `CMakeLists.txt`, `build_*.bat`, `res/`, `builder/`) was **never modified** and `main` stays untouched at `v0.7.4` (`9d6eaa6`).
  - All binary build artifacts (`*.apk`, `*.zip`, `*.so`, `*.o`, `*.a`, `*.dex`, `*.keystore`, `compat/android/build/`) are excluded via `compat/.gitignore` and `.gitignore`.

---

## 2. Core Architecture & Legal Boundary

**ZuCompleluxe Android is NOT a clean-room rewrite and does NOT use external emulators** (zero Wine, Box64, Winlator, QEMU, or static retail machine code bundles).

Instead, it mirrors the Windows patching workflow natively on Android (`arm64-v8a`):

1. **No PopCap IP inside APKs:** Neither the Patcher APKs (`ZuCompleluxe.apk` / `ZuCompleluxe-lite.apk`) nor `runner_template.apk` distribute PopCap executables, images, audio, or hardcoded retail addresses.
2. **Real `Zuma.exe` + 17 Sidecar DLL Execution:** The Patcher APK patches the user's legally owned `Zuma.exe` on-device and deploys the C sidecar DLLs (`17` in Full, `11` in Lite). The Runner APK then loads the user's patched `Zuma.exe` and `modules/*.dll` into a flat 2 GB virtual arena, resolves hooks dynamically at runtime, and translates x86-32 machine code on the fly via an embedded ARM64 JIT + interpreter fallback (`libzumarunner.so`).
3. **100% Authentic Visual & Gameplay Parity:** DirectDraw stays in 32-bit/16-bit system memory (`mIs3D=0`), preserving `ZuCompleluxe`'s rotated/scaled bilinear pipeline, **33 Affinity blend modes** (`zumablends.dll`), layered compositing (`zumapriority.dll`), animated WebP backgrounds/transitions, 12-ball color pipeline (`zumaextracolor.dll`), and multi-path curves (`zumaextrapath.dll`), accelerated directly via ARM64/NEON, `libwebpdecoder`, `libjpeg`, `libpng16`, and `libopenmpt` + AAudio.

---

## 3. Complete `compat/` File & Subsystem Inventory

### A. Shared Cross-Platform Core (`compat/common/`)
- `compat/common/zc_platform.h`: Platform logging and compatibility macros.
- `compat/common/zc_edition_caps.h`: Compile-time Full (`ZUCOMPLELUXE_EDITION_LITE=0`, 17 DLLs) vs Lite (`ZUCOMPLELUXE_EDITION_LITE=1`, 11 DLLs) capability gates.
- `compat/common/zc_vfs.{h,c}`: Case-insensitive virtual filesystem resolving Windows backslash paths (case-folded segments) onto POSIX/Android storage.
- `compat/common/zc_curv.{h,c}`: Shared curve/math helpers.
- `compat/common/zc_ico_extract.{h,c}`: Extracts `RT_ICON` / `RT_GROUP_ICON` RGBA icons directly from retail `Zuma.exe` PE `.rsrc` sections for standalone Runner APK generation.
- `compat/common/zc_android_pe_patcher.{h,c}`: Pure-C on-device PE32 patcher, UPX unpacker, section/import table injector, custom resolution (`.zres` / `.zdata`), and non-destructive backup/restore (`bak/` archives + `.zc_deployed_manifest.txt` / `.zc_created_dirs.txt`).
- `compat/common/zc_android_image_scaler.{h,c}`: Procedural high-resolution image synthesis and `Full-Game` / `Patch-Only` `layout.xml` & `resources.xml` deployment helpers.
- `compat/common/win32_pe_compat/windows.h`: Minimal Win32 PE struct definitions for host compilation.

### B. Embedded Native Compatibility Runtime (`compat/native_runtime/`)
- `zc_native_cpu.{h,c}`: Reserves a contiguous 2 GB flat guest virtual address space (`ZC_ARENA_SIZE = 0x80000000` via `mmap(PROT_NONE)` + demand-committed pages via `mprotect`), x86-32 GPR/EFLAGS/x87/XMM/TLS state, and byte/page dirty tracking (`dirty_page[]`) for self-modifying code and runtime DLL patches.
- `zc_pe_loader_native.{h,c}`: Flat PE32 loader mapping `Zuma.exe` and `modules/*.dll`, processing base relocations (`IMAGE_REL_BASED_HIGHLOW`), and binding IAT imports to host Win32 stub thunks (`0x7F000000+`).
- `zc_guest_resolver.{h,c}`: Dynamic structural byte signature (AOB + VTable + IAT + `.zdata` `ZEP_EngineConfig`) resolver matching **30/30** symbols at runtime across retail builds without hardcoded addresses:
  - Scans vanilla `.text`/`.rdata` while skipping injected `.z*` sections.
  - Dynamically locates `Board::mPauseCount` (`off_board_paused`, e.g., `0xCC`) by finding the `"PAUSED"` string literal xref and scanning backwards for `mov eax, [reg + off32]; test eax, eax; jz ...` (`8B 8x [off32] 85 C0 0F 84`).
- `zc_arm64_jit.{h,c}`:
  - 16 MB RWX dynamic x86-32 -> AArch64 basic-block JIT compiler (`X19 = ZcCpu*`, `X20 = arena->base`, `X21..X28` mapped to x86 `EAX..EDI`, `g_zc_jit_pages[65536]` two-level lookup table).
  - **Shared ARM64 Block Execution Loop Trampoline (`zc_jit_trampoline`)**: Chains translated basic blocks directly in ARM64 assembly until hitting dirty/untranslated code, sentinel addresses, or execution slice budget without C-loop roundtrips.
  - Registers native AOT/hook callbacks (`zc_aot_register_native_hook`) directly into the JIT page table for zero-overhead C/NEON overrides.
- `zc_x86_patch_exec.{h,c}` & `zc_x86_ops.h`: Complete x86-32 / x87 FPU / SSE2 C interpreter fallback handling rare instructions, self-modifying caves, and atomic memory operations (`XCHG` memory operands intentionally exit JIT to execute safely in C without ARM64 `LDAXR`/`STLXR` alignment `SIGBUS`).
- `zc_native_blitter_inject.{h,c}`: Native ARM64/NEON replacements for `DDImage::NormalBlt`, `AdditiveBlt`, `NormalFillRect`, `AdditiveFillRect`, `MemoryImage::Blt`, `MemoryImage::FillRect`, 2x2 bilinear rotators/scalers (`BltRotated`, `Gun::DrawScaled`), **33 Affinity blend modes** (`zumablends.dll`), `libjpeg`/`libpng16` decoders, hardware cursor upload, and Gauntlet thumbnail bilinear scaling.
- `zc_native_webp_inject.{h,c}`: Injects `libwebpdecoder` (`WebPDecodeBGRAInto`), WebP canvas compositor, and unique byte-pattern scanner into `zumawebploader.dll`, `zumawebpplayer.dll`, `zumatransition.dll`, and `zumareshandler.dll`.
- `zc_win32_native.{h,c}` & `zc_native_runner.{h,c}`:
  - Full Win32 API, MSVCRT, DirectDraw7, DirectSound, BASS (`BASS_MusicLoad` / `BASS_MusicPlayEx` -> OpenMPT callbacks), GDI, Registry (`zuma_android_reg.ini`), Shell (`ShellExecuteA`/`W`), and multi-threaded guest `CreateThread` (real POSIX pthreads sharing the flat arena) runtime.
  - **60Hz/120Hz Low-Latency Presentation:** NEON `vst1q_u8` BGRA->RGBA framebuffer converter writing directly into `fb_rgba` under `fb_mtx` and waking the OpenGL ES 2.0 render thread immediately via `pthread_cond_signal(&fb_cond)` + `zc_win32_native_wait_copy_framebuffer()`.
  - Tracks live active gameplay state (`zc_win32_native_is_in_gameplay()`, `zc_win32_native_is_gameplay_paused()`, `zc_win32_native_request_gameplay_pause()`).

### C. Android Patcher APK (`compat/android/patcher/`)
- `compat/android/patcher/AndroidManifest.xml`: Package `com.rizkybayuu.zucompleluxe` (and `.lite` in generated manifest), `minSdkVersion=26`, `targetSdkVersion=34`, `MANAGE_EXTERNAL_STORAGE` + `REQUEST_INSTALL_PACKAGES` + `<queries>`.
- `compat/android/patcher/java/com/rizkybayuu/zucompleluxe/PatcherActivity.java`: Android host activity, All Files Access & Unknown App Install permission checks, Storage Access Framework folder browser, JNI bridge, on-device Runner APK build invocation, and `PackageInstaller` commit workflow.
- `compat/android/patcher/java/com/rizkybayuu/zucompleluxe/ApkBuilderSigner.java`: Pure-Java APK patcher & signer that takes `assets/runner_template.apk`, rewrites `AndroidManifest.xml` (AXML) and `resources.arsc` with the user's custom APK name (default `Zuma Deluxe` -> `com.rizkybayuu.zumadeluxe`; custom name -> deterministic derived package name), embeds the extracted Zuma `.ico` adaptive/legacy icons, writes `assets/zc_launch_config.txt`, aligns entries, and signs with APK Signature Scheme v2 using a persistent per-device signer key.
- `compat/android/patcher/jni/zc_patcher_clay_app.{h,c}`, `zc_clay_gles.{h,c}`, `zuma_patcher_jni.c`, `zc_comp_metas.h`: Declarative `nicbarker/clay` v0.14 OpenGL ES 2.0 Patcher UI with Full/Lite edition parity, `Full-Game` (`1200x675`) & `Patch-Only` modes, resolution presets/custom `W x H`, scrollable Portrait `260px` Diagnostic Console, and unclipped Landscape layout.

### D. Android Runner APK & Audio Engine (`compat/android/runner/`, `compat/android/jni/`)
- `compat/android/runner/java/com/rizkybayuu/zumadeluxe/ZumaRunnerActivity.java`:
  - **Pre-Launch Dependency Checker:** Full-window Portrait & Landscape dialog matching all 8 `Game & Patch Information` fields of Windows `zumadllchecker.dll` (`Product`, `Publisher`, `Version`, `Special Build`, `Patch`, `Developer`, `License`, `Target File` via raw PE `RT_VERSION` + `VS_FIXEDFILEINFO` + `launch.ini` / `partner.xml`), 17 sidecar rows (15 gameplay + 2 `.zres`), All Files Access bar, target folder selector, and `properties/zucomplexconf.inf` `[Sidecars]` sync.
  - **60Hz/120Hz Display Sync:** Selects highest physical-resolution `Display.Mode` (`preferredDisplayModeId` + `preferredRefreshRate`) once without focus-thrashing, and forwards Hz to native `ANativeWindow_setFrameRate()`.
  - **Adaptive Dual Input:** Touchscreen (aim-on-press / shoot-on-release, tap-hold-drag for dialogs, 2/3-finger secondary clicks) + OTG Hardware Mouse (custom 32-bit ARGB Zuma `PointerIcon`, drag, right/middle click) with zero crosstalk.
  - **3-Button Android Pause:** Hardware Back (`onKeyDown(KEYCODE_BACK)`) triggers Pause toggle / double-back exit dialog; Home & Recents/Overview trigger paired `onUserLeaveHint()` + `onPause()` -> lock-free pause/mute and `onResume()` -> unmute & restore.
- `compat/android/runner/jni/zuma_runner_jni.c`:
  - Lock-free atomic `nativeSetAppActive()` (never acquires `g_runner_mtx` on the Android main UI thread), OpenGL ES 2.0 swap-on-frame render thread, and emulator loop (`4000000ULL` quantum, never sleeping during initial boot `frames_presented == 0`).
- `compat/android/jni/zc_audio_openmpt.{h,c}`:
  - Dynamically loads `libopenmpt.so` (+ `libz1`, `libmpg123`, `libogg`, `libvorbis`, `libvorbisfile`, `libc++_shared`) for tracker `.mo3` playback mixed in 44.1 kHz float stereo alongside up to 256 DirectSound SFX voices via AAudio, with atomic `g_app_audio_paused` and automatic stream reopen (`g_stream_needs_reopen`) on foreground resume.

### E. Build Pipeline & Reference/Planned Directories
- `compat/android/build_android.sh`: Termux/SDK build pipeline building `zc_ico_tool`, `dlopen_check`, `runner_template.apk`, `ZuCompleluxe.apk`, `ZuCompleluxe-lite.apk`, and `ZIP_DEFLATED` archives (`ZuCompleluxe-v0.8-android.zip`, `ZuCompleluxe-lite-v0.8-android.zip`) with ELF `RPATH` sanitization, `SONAME` checks (`libz.so.1` -> `libz1.so`, `libjpeg.so.8` -> `libjpeg.so`, `libgif.so.7` -> `libgif.so`), `PT_LOAD` 16 KB page alignment, `dlopen_check`, adaptive icon pixel verification, and `apksigner` v2/v3 signing.
- `compat/pe_runtime/`, `compat/recomp/x86_to_c.py`, and `compat/{linux,macos,ios}/`: Reference runtime and multi-OS scaffolding for desktop/iOS follow-up.

---

## 4. Critical Bugs Diagnosed & Fixed During Termux Prototyping (Do Not Regress!)

When refactoring or extending `compat/` on PC, preserve these exact invariants verified from real device debugging:

1. **Clay v0.14 Scroll Container Axis Sizing (`clay.h:2502`)**
   - *Symptom:* Enabling `.clip = { .vertical = true }` inside a parent container in Landscape caused cards inside `ZCRootScroll` to expand vertically past screen height instead of shrinking/scrolling, clipping the config box.
   - *Invariant:* In `zc_patcher_clay_app.c`, set `ZCRootScroll` `.clip = { .vertical = portrait, .childOffset = ... }` and keep Portrait `ZCCardConsole` at explicit fixed scrollable height (`CLAY_SIZING_FIXED(260)`), never letting Landscape cards fall under off-axis vertical clip expansion.
2. **HyperOS / Android 15 `onWindowFocusChanged(false)` Lifecycle Deadlock & Silence**
   - *Symptom:* Transitioning Portrait (Checker) -> Landscape (`IMMERSIVE_STICKY`) fires transient `onWindowFocusChanged(false)`. Hooking background pause/mute onto `onWindowFocusChanged(false)` plus locking `g_runner_mtx` inside `nativeSetAppActive()` caused audio to stay muted permanently, stalled `emu_thread_main()` at `LoadingScreen`, and blocked the Android UI thread (ANR/crash on Play tap).
   - *Invariant:* **NEVER** call `notifyGameplayFocusLost()`/`nativeSetAppActive(false)` from `onWindowFocusChanged()`. Drive background pause strictly from paired `onUserLeaveHint()` + `onPause()` / `onResume()`, keep `nativeSetAppActive()` 100% lock-free with C11 atomics, always reset `zc_audio_set_app_paused(0)` & `g_app_background = 0` inside `nativeInit()`, and never re-call `getWindow().setAttributes(lp)` on focus changes unless mode/Hz actually changed.
3. **ARM64 `LDAXR`/`STLXR` Alignment Fault (`SIGBUS`) on x86 `0x87` (`XCHG`)**
   - *Symptom:* Emitting AArch64 exclusive load/store pairs (`LDAXR`/`STLXR`) for unaligned x86 `XCHG r32, m32` guest addresses triggers hardware `SIGBUS` on ARM64 CPUs.
   - *Invariant:* In `zc_arm64_jit.c`, only JIT `0x87` register-register (`m.mod == 3u`); let memory operands fall back to `zc_x86_patch_exec.c` (or guard with `(R_EA & 3) == 0`).
4. **Win32 `GetStringTypeW` Stack Argument Indexing**
   - *Symptom:* After tightening `zc_win32_native_handle_stub()` to read only `st->arg_count` dwords from guest stack, `sh_GetStringTypeW` (`arg_count = 4`) read `a[2], a[3], a[4]`, receiving `dst = 0` (corrupting/skipping C runtime character classification).
   - *Invariant:* Win32 `GetStringTypeW(dwInfoType, lpSrcStr, cchSrc, lpCharType)` takes 4 arguments (`src = a[1], cnt = a[2], dst = a[3]`), unlike 5-arg `GetStringTypeA`.
5. **16 KB Page Alignment & `LIBC` Versioning for Android 15+ (`minSdkVersion 26`)**
   - Keep `--no-undefined`, `-z max-page-size=16384` (already satisfied at `0x10000` on custom `.so` libs; check third-party `.so` alignment `>= 0x4000`), and strip all Termux `RPATH`/`RUNPATH` entries.

---

## 5. Cross-Device Hardening Roadmap for PC Antigravity

While the APK is self-contained on modern `arm64-v8a` Android 10–15 devices with internal storage, audit on Termux surfaced **6 high-priority improvements** best completed with full PC Android NDK / CMake / CI tooling:

1. **Replace Termux-Copied Third-Party `.so` Libraries with Clean NDK CMake Builds**
   - Currently `build_android.sh` copies `libopenmpt`, `libwebpdecoder`, `libjpeg`, `libpng16`, `libgif`, `libmpg123`, `libogg`, `libvorbis`, `libvorbisfile`, `libz.so.1`, and `libc++_shared.so` from `/data/data/com.termux/files/usr/lib`. Even with `RPATH` stripped, `.rodata` in several of those prebuilts retains literal `/data/data/com.termux/files/usr/lib` strings and targets API 24+.
   - *PC Action:* Compile all third-party libraries cleanly from source with the official Android NDK + CMake.
2. **Fix `dlopen` Paths in `zc_native_blitter_inject.c` (Remove Termux Fallback Strings)**
   - Lines ~3095 (`libjpeg.so`) and ~3709 (`libpng16.so`) still contain fallback `dlopen("/data/data/com.termux/files/usr/lib/...")` instead of receiving `nativeLibraryDir` + preloading `libz1.so` like `zc_audio_openmpt.c`.
   - *PC Action:* Pass `native_lib_dir` via `zc_native_runner_init()`/`zc_win32_native` and remove all `/data/data/com.termux/...` strings.
3. **Lower `minSdkVersion` from Android 8.0 (API 26) to Android 5.0–7.0 (API 21–24) for Older Phones**
   - Almost all Java UI code already guards modern APIs (`SDK_INT >= 23`, `>= 24`, `>= 26`, `>= 30`, `>= 31`). The blocker for pre-Android 8.0 devices is static linking against `/system/lib64/libaaudio.so` (introduced in API 26) and lack of `READ/WRITE_EXTERNAL_STORAGE` runtime prompt for Android 6.0–10.0 (`API 23–29`).
   - *PC Action:*
     - Load AAudio via `dlopen("libaaudio.so")` on API 26+ (trying `LOW_LATENCY`, falling back to `AAUDIO_PERFORMANCE_MODE_NONE` for buggy HALs) and implement an **OpenSL ES (`libOpenSLES.so`)** mixer backend for API 21–25.
     - Add `requestPermissions()` for `READ_EXTERNAL_STORAGE` / `WRITE_EXTERNAL_STORAGE` on API 23–29.
     - Rebuild third-party `.so` dependencies against NDK API 21 (or 24).
4. **Evaluate Multi-ABI Support (`armeabi-v7a` / `x86_64`)**
   - `x86_64` (tablets/Chromebooks/emulators) can reuse the 2 GB flat arena with either a compact x86-64 JIT/32-bit thunking or direct hardware execution.
   - 32-bit `armeabi-v7a` (very old low-end phones) cannot `mmap` a contiguous 2 GB arena inside a 3 GB 32-bit process VA space; supporting it would require replacing the flat arena with a software page table / relocated base + adding an ARM32/Thumb-2 JIT backend.
5. **External MicroSD Storage Access Framework (SAF) Resolution**
   - `PatcherActivity.java` and `ZumaRunnerActivity.java` currently resolve `primary:` SAF tree URIs to `/storage/emulated/0/...`. Add mapping for secondary UUID volumes (`XXXX-XXXX:` -> `/storage/XXXX-XXXX/...`).
6. **W^X-Strict JIT (`mprotect` / Dual-Mapping) & Release Keystore**
   - Add an optional non-RWX JIT emission mode (`PROT_READ|PROT_WRITE` during compile -> `PROT_READ|PROT_EXEC` via `mprotect`, or dual `memfd` mapping) for strict security-hardened Android kernels.
   - Sign public distributable APKs with a permanent private release keystore rather than the local `debug.keystore`.
