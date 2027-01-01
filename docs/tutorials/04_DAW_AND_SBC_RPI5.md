<!-- SPDX-License-Identifier: Apache-2.0 -->
# 04 — Desktop `CLAP`/`VST3` & Raspberry Pi 5 SBC Host (🚀 Complex)

Run the exact same **`FrankenLucca V2`** core in your DAW or on dedicated ARM64 hardware:

1. **Desktop `CLAP 1.2.9`:** Build with `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release` and copy `FrankenLuccaV2.clap` to your system CLAP path. Every instance owns its own `fl_core_t*` and resizable `16:10` `CLAP_EXT_GUI`.
2. **Standalone `fl_sbc_host`:**
   ```bash
   ./fl_sbc_host --preset 1120 --bpm 126 --duration 4 --render-wav tidal_demo.wav
   ./fl_sbc_host --render-ui-ppm page_home.ppm --ui-page 0 --ui-palette 0
   ```
3. **Dedicated RPi 5 / CM5 Enclosure:** Connect 8 encoders under a `7"+ 16:10` panel plus 4 Live Quad encoders (`Q1..Q4`). See [Hardware SBC Architecture](../../HARDWARE_SBC_ARCHITECTURE.md) for `PREEMPT_RT` thread pinning and `DRM/KMS + GLES3` setup.

---
**Navigation:** [← 03 — `SEQ 1024` & `GEN LAB`](03_SEQ_1024_AND_GEN_LAB.md) | [Hub](INDEX.md) | [05 — `UserDspWasm` →](05_USER_DSP_WASM.md)
