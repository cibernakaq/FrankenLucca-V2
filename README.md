# FrankenLucca V2

Clean-room, modular, **multi-instance** C11/C++17 synthesizer core (`Apache-2.0`).

- **Core License:** `Apache-2.0` (`LICENSE`, `THIRD_PARTY_NOTICES.md`)
- **Open-Core Companion Host:** `FrankenLucca Studio Pro` (Proprietary Commercial Android + Qualcomm QNN Hexagon NPU / MediaTek NeuroPilot host, `org.frankenlucca.studiopro`)
- **Copyleft Policy:** **0% GPL / AGPL / LGPL** enforced by `tools/audit_zero_gpl.py`

## Current Status — Fase 4, Sprint 4.2 (ZDF + 20 Engines + 400 Presets + WASM `/demo/` V2 + RPi5 SBC)
- **WebAssembly `/demo/` V2** (`apps/wasm_demo/`): explicit-context C ABI bridge (`fl_demo_ctx_t*`), Emscripten build target, `AudioWorkletProcessor` (`web/fl_worklet.js`), and browser UI (`web/index.html`) exposing all 20 engines, 400 presets, `G3:GEN LAB`, and microtuning
- **Linux ARM64 SBC host** (`apps/sbc_host/`, `cmake/toolchains/rpi5-aarch64.cmake`): standalone CLI & WAV renderer with Cortex-A76 NEON toolchain and optional ALSA PCM output (`FL_V2_SBC_ALSA`)
- **Standalone Zavalishin ZDF (TPT) VA Filter Suite** (`libs/fl_dsp/src/fl_zdf_filter.c`): SVF (LP/BP/HP/Notch), 4-pole Transistor Ladder (`NR2`), TB-303 Diode Ladder, nonlinear Sallen-Key LP/HP, and Oberheim SEM morph
- **20 registered synthesis engines** (`fl_engine_vtable_t` ABI v2, live zero-malloc switching): `PolyBLEP Smoke`, `VA PRO`, `COLLIDE-NL`, `SEEDS`, `HYPER8`, `VITALIS`, `TAPE-TRON`, `ADDITIVE-512`, `MODULAR-X`, `VOX PRO`, `MOSAIC`, `RAVE-AI`, `GENDYN`, `PIANO-PM`, `PLATE-2D`, `WIND-BOW`, **`TZFM-LPG`**, **`PULSAR`**, **`BRASS-LIP`**, **`SWARM-3D`**
- **400 immutable `.rodata` factory presets** (`libs/fl_presets`, 20 × 20 engines across 8 categories) with TLV export & automated `BS.1770-4` / `MFCC-20` audit
- Modular CMake static/interface libraries: `libs/fl_simd`, `libs/fl_hal`, `libs/fl_dsp`, `libs/fl_fx`, `libs/fl_wasm`, `libs/fl_core`, `libs/fl_seq`, `libs/fl_engines`, `libs/fl_presets`, `plugins/fl_clap`
- **1024-step × 4-track polymetric RT sequencer** (`libs/fl_seq`): sample-accurate BPM/clock mul-div, odd-step swing, ratchets (`1..8`), deterministic per-instance probability (`xoshiro128+`), parameter locks, and CRC-32 **`FLS2` TLV** serialization + fuzzer
- **`G3:GEN LAB` deterministic generative & editing suite** (`fl_gen_lab.h`, `fl_gen_rhythm.c`, `fl_gen_harmony.c`, `fl_gen_frontier.c`): `Aksak`, `FL-PAT v2` (Bjorklund Euclidean), `Symbolic Groove`, `Polyrhythm`, `Canon`, `ChordCond`, **Neo-Riemannian / Tonnetz Macro Composer** (`P`/`L`/`R`, hexatonic/octatonic cycles up to 1024 steps), `seq_gen_acad` (1st/2nd-order Markov + bounded DOL-system), `seq_gen_frontier` (logistic chaos attractor + p-locks), and non-destructive `gen_editor` (`ROTATE`, `INVERT`, `RETROGRADE`, `DENSITY`, `HUMANIZE`, `MUTATE`, `QUANTIZE_SCALE`)
- **Per-instance microtuning** (`fl_tuning.{h,c}`): 7 built-in temperaments (`12-TET`, `Just 5-Limit`, `Pythagorean`, `19-TET`, `24-TET`, `31-TET`, `Bohlen-Pierce`), zero-malloc **Scala `.scl`** parser, log2 continuous interpolation, lock-free seqlock sync, and optional runtime **`MTS-ESP` (`0BSD`)** client shim (`libs/fl_hal/src/fl_mts_esp.c`)
- Sequencer/microtuning academic references recorded in [`docs/SEQUENCER_ACADEMIC_REFERENCES.md`](docs/SEQUENCER_ACADEMIC_REFERENCES.md)
- 8-module native `float32` stereo FX rack & master meter (`libs/fl_fx`): `DISPR`, `DYNEQ`, `TUBE RACK` (ADAA1/2), `FEM 3D` (16-mode SIMD), `SPFRZ`, `HTUNE` (YIN F0), `AMBI-VBAP` (FOA/HOA2 + MagLS), and `EBU R128 4× FIR True-Peak` lock-free telemetry
- Fuel-metered, memory-capped multi-instance **`UserDspWasm` sandbox** (`libs/fl_wasm` + `wasm3` `MIT`, zero WASI/FS/network) with infinite-loop & `memory.grow` DoS guards
- Portable `fl_simd.h` (NEON / SSE2 / scalar + FTZ/DAZ) and zero-global multi-instance `fl_mc_pool_t` (`fl_mc_posix.c` / `fl_mc_win32.c`)
- 32-voice polyphonic voice manager (pre-allocated slab, click-free steal tail, MPE, portamento, equal-power pan), DADSR/MSEG envelopes, LFOs, and `SMAT` modulation matrix
- Versioned little-endian **TLV** state format with IEEE CRC-32, bounds/enum/`isfinite()` validation, and transactional decode
- **`CLAP` (`MIT`, `1.2.9`) + `clap-wrapper` (`MIT`, `v0.18.0`) + Steinberg `VST3 SDK` (`MIT`, `v3.8.0_build_66`)** emitting self-contained `FrankenLuccaV2.clap` and `FrankenLuccaV2.vst3`
- **`ITU-R BS.1770-4`** Dual-Regime loudness, 20-dim **MFCC** timbre diversity, and **SFDR** aliasing gates (`libebur128`, `MIT`)
- Academic math verification recorded in [`docs/ACADEMIC_REFERENCES.md`](docs/ACADEMIC_REFERENCES.md)
- Unit tests: `test_v2_multi_instance`, `test_spsc_tsan`, `test_simd_parity`, `test_tlv_fuzz`, `test_clap_multi_instance`, `test_bs1770_harness`, `test_audio_quality_gate`, `test_fx_rack`, `test_wasm_sandbox`, `test_preset_bank_audit`, `test_seq_engine`, `test_gen_lab`, `test_zdf_filters`, `test_wasm_demo_api`, `test_sbc_host_cli` under `/W4 /WX` & `-Wall -Wextra -Wpedantic -Werror`
- CI workflow: `zero-gpl-audit`, `linux-x64-strict`, `windows-msvc-strict`, `linux-x64-sanitizers` (`ASan+UBSan` & `TSan`)

## Build, Test & Audit

```powershell
# 1. Zero-GPL & clean-room hygiene audit
python tools/audit_zero_gpl.py

# 2. Configure, build & test (CMake + CTest)
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

## Staged Roadmap (Open-Core)

| Phase | Deliverable | Est. Effort vs. V1 Wave 1 |
|---|---|---:|
| **Fase 0** | Multi-instance `fl_core_t*`, `fl_hal_host_t`, SPSC atomics, `fl_simd.h`, voices/ENV/LFO/SMAT, TLV, `CLAP` + `clap-wrapper`, CI sanitizers | `2.5×–4×` |
| **Fase 1** | `16–20` flagship engines (`fl_orig/` + permissive Bucket A) + FX + `UserDspWasm` + BS.1770-4 audited presets | `2×–3.5×` |
| **Fase 2** | `FrankenLucca Studio Pro` Android MVVM + **active Qualcomm QNN Hexagon NPU** (`OPD2514`) | `5×–8×` |
| **Fase 3** | 1024-step sequencer + `G3:GEN LAB` (`fl_orig/seq/`) + clean-room macro composer + `MTS-ESP` | `2×–3×` |
| **Fase 4+** | Remaining `fl_orig/` kernels, ZDF filters, Wasm `/demo/` V2, Raspberry Pi 5 / CM5 SBC | `1×–2×`/mod |

See [`docs/V2_MASTER_PLAN.md`](docs/V2_MASTER_PLAN.md) and [`AGENTS.md`](AGENTS.md).
