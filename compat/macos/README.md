# macOS Native Shell (`compat/macos/`)

Native macOS desktop host reusing `compat/common/`, `compat/native_runtime/`, and shared Clay/SDL2/OpenGL UI modules.

## Stack
- **Architectures**: `arm64` (Apple Silicon), `x86_64` (Intel), or Universal (`arm64;x86_64`)
- **Minimum OS**: macOS 10.14 Mojave (`LSMinimumSystemVersion=10.14`)
- **Window & Input**: SDL2 + Cocoa Objective-C bridge (`NSOpenPanel`, `NSWorkspace`, dark mode appearance detection)
- **Rendering**: Desktop OpenGL 2.1 Compatibility (shared shaders with `#ifdef GL_ES` precision guards)
- **Runtime / AOT**: W^X `.zcaot` raw bundles loaded via `MAP_JIT` (`pthread_jit_write_protect_np` on `arm64`, `sys_icache_invalidate`) with automatic `zc_x86_patch_exec.c` interpreter fallback
- **Audio**: SDL2 Audio + dynamic `libopenmpt` (`.mo3` BGM)
- **Packaging**: Self-contained `ZuCompleluxe.app` (zero PopCap assets inside bundle)

## Build
```bash
# Install dependencies via Homebrew
brew install cmake pkg-config sdl2 freetype jpeg-turbo libpng giflib webp libopenmpt

# Build Full edition for current architecture
bash compat/macos/build_macos.sh --full

# Build Lite edition
bash compat/macos/build_macos.sh --lite

# Build Universal binary (Apple Silicon + Intel)
bash compat/macos/build_macos.sh --full --universal
```
