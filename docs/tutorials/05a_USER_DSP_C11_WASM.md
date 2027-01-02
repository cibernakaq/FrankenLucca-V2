<!-- SPDX-License-Identifier: Apache-2.0 -->
# 05a — Building C11 UserDSP Modules for WebAssembly

Author custom synthesis oscillators and audio processors in portable **C11** and load them straight into **`FrankenLucca V2`**'s fuel-metered `wasm3` sandbox — zero heap, zero crashes, instant reload on Android, Desktop DAW, and Raspberry Pi 5.

## What You'll Need
- **Clang + LLD** (`wasm32-unknown-unknown`) or **Emscripten (`emsdk`)**
- **`python tools/dsp2v2.py`** (included in this repository)
- Reference chip examples under `tests/dsp_examples/` (optional)

## 1. The Minimal C11 ABI (`fl_dsp`)
Export three tiny functions with zero mutable global pointers to host memory:

```c
#include <stdint.h>

static float phase = 0.0f;
static float g_sr  = 48000.0f;

void fl_dsp_init(float sample_rate) { g_sr = sample_rate > 8000.0f ? sample_rate : 48000.0f; phase = 0.0f; }
void fl_dsp_note_on(uint8_t midi_note, float velocity) { (void)midi_note; (void)velocity; phase = 0.0f; }

void fl_dsp_process(float freq_hz, float m0, float m1, float *out_l, float *out_r, uint32_t frames) {
    float dt = freq_hz / g_sr;
    for (uint32_t i = 0; i < frames; ++i) {
        float s = (2.0f * phase - 1.0f) * (0.2f + 0.6f * m0);
        out_l[i] = s;
        out_r[i] = s * (1.0f - 0.5f * m1);
        phase += dt;
        if (phase >= 1.0f) phase -= 1.0f;
    }
}
```

## 2. Compile to Freestanding `.wasm`
Keep binaries compact (`< 64 KB` recommended) with no WASI imports:

```bash
clang --target=wasm32 -O3 -nostdlib \
  -Wl,--no-entry -Wl,--export-all -Wl,--initial-memory=65536 \
  -o my_saw.wasm my_saw.c
```

## 3. Package & Verify in the Sandbox
1. Wrap metadata (name, macro labels `M0..M7`, license) using `python tools/dsp2v2.py my_saw.wasm`.
2. Run **`ctest -R test_wasm_sandbox`** to verify finite outputs, fuel budget compliance, and capped `memory.grow`.
3. Load the module on **`SYS › ASSETS`** in `FrankenLucca V2` or via **User DSP Loader** in `FrankenLucca Studio Pro`.

> [!TIP]
> Avoid `malloc`, recursive loops, and lookup tables larger than `16 KB`. Every RT block runs under a hard instruction **fuel meter** — exceeding the budget safely mutes the slot without dropping the host audio thread.

---
**Navigation:** [← 05 — UserDSP Hub](05_USER_DSP_WASM.md) | [Hub](INDEX.md) | [05b — Faust & PlugData →](05b_FAUST_AND_PLUGDATA_TO_WASM.md)
