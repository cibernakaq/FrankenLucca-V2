---
globs: "**/libs/fl_hal/**,**/apps/**,**/plugins/**,**/cmake/**,**/CMakeLists.txt"
---
# Platform HAL, DAW Plugins, WASM & SBC Rules (`FrankenLucca V2`)

- **Single Context-Bearing HAL:** All audio, MIDI, clock, logging, storage, and threading flow through `fl_hal_host_t` (`void *ctx`). Keep OS-specific headers strictly inside platform backend `.c`/`.cpp` files (`libs/fl_hal/src/*_posix*`, `*_win32*`, `apps/`, `plugins/`), never inside `libs/fl_hal/include/` or portable DSP libraries.
- **Multi-Target Parity:** Preserve simultaneous clean builds across:
  - `apps/sbc_host` (`aarch64` Linux ARM64 / Raspberry Pi 5 DRM/KMS + GLES3 + `fl_ui_core` `960×600`).
  - `apps/wasm_demo` (Emscripten WASM + live `fl_ui_core`).
  - `plugins/fl_clap` (`CLAP 1.2.9` + `VST3` + `AUv2` via MIT `clap-wrapper`).
- **Strict Warnings & Zero Copyleft:** Enforce `-Wall -Wextra -Wpedantic -Werror` / `/W4 /WX` and verify `python tools/audit_zero_gpl.py` (`0` violations) plus `THIRD_PARTY_NOTICES.md` attribution for permissive dependencies.
