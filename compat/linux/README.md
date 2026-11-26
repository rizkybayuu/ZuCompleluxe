# Linux Native Shell (`compat/linux/`)

Thin Linux desktop frontend linking against `compat/common/` and `compat/engine/`.

## Planned Stack
- **Window & Input**: SDL2 (Mouse, Keyboard, F11 borderless fullscreen)
- **Rendering**: OpenGL 3.3 / GLES2 (33 **Affinity blend modes** fragment shaders)
- **Audio**: `libopenmpt` (`.mo3`) + `miniaudio` / PipeWire / ALSA
- **Storage**: Native POSIX paths / XDG folder picker pointing directly to the user's PC *Zuma Deluxe* folder

## Current Status (Milestone 1)
`CMakeLists.txt` currently builds a headless C99 verification target (`zucompleluxe_core_check`) confirming `compat/common/` and `compat/engine/core/` compile cleanly on pure POSIX Linux with zero Android/Windows headers.
