<!-- SPDX-License-Identifier: Apache-2.0 -->
# 05 — Sandboxed `UserDspWasm` (🚀 Complex)

Extend **`FrankenLucca V2`** safely with custom WebAssembly synthesis modules executed inside the fuel-metered `wasm3` sandbox:

1. **Determinism & Safety Limits:** Every block executes under a strict instruction **fuel budget** and capped `memory.grow`, preventing infinite loops or OOM inside real-time audio callbacks.
2. **Zero Host Leakage:** Modules only see sanitized pitch, gate, macro `0..7`, and sample-rate scalars — zero filesystem, network, or raw memory pointers.
3. **Verify Before Loading:** Validate new modules against `test_wasm_sandbox` (`CTest`) to confirm finite output, denormal flushing, and CPU headroom under worst-case macro sweeps.

---
**Navigation:** [← 04 — DAW & RPi 5 SBC](04_DAW_AND_SBC_RPI5.md) | [Hub](INDEX.md) | [Cookbook Hub →](cookbook/INDEX.md)
