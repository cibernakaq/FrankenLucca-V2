<!-- SPDX-License-Identifier: Apache-2.0 -->
# 05 — Sandboxed `UserDspWasm` (Hub)

Extend **`FrankenLucca V2`** safely with custom WebAssembly synthesis modules executed inside the fuel-metered **`wasm3`** sandbox — zero heap, zero host leakage, identical across Android, Desktop DAW, WebAssembly, and Raspberry Pi 5.

## Ordered Tutorials
1. **[05a — Building C11 UserDSP Modules for WebAssembly](05a_USER_DSP_C11_WASM.md)** — Write a minimal freestanding C11 oscillator (`fl_dsp_init` / `fl_dsp_note_on` / `fl_dsp_process`), compile with `clang --target=wasm32`, and verify in `test_wasm_sandbox`.
2. **[05b — Compiling Faust & PlugData / PureData to `wasm3`](05b_FAUST_AND_PLUGDATA_TO_WASM.md)** — Convert `.dsp` patches (`faust2wasm` / `faust -lang c`) and visual `.pd` graphs (Heavy `hvcc`) into portable `.wasm` chips ready for `SYS › ASSETS`.

## Core Safety Guarantees
- **Instruction Fuel Budget:** Infinite loops safely mute only the offending chip slot without stalling real-time audio.
- **Capped Memory:** Strictly bounded `memory.grow` and zero filesystem/network/raw-pointer access.
- **Instant Swap:** Load or unload chips live from **`SYS › ASSETS`** or Studio Pro's **User DSP Loader**.

---
**Navigation:** [← 04 — DAW & RPi 5 SBC](04_DAW_AND_SBC_RPI5.md) | [Hub](INDEX.md) | [05a — C11 WASM →](05a_USER_DSP_C11_WASM.md)
