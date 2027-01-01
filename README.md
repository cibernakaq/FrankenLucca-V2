<!-- SPDX-License-Identifier: Apache-2.0 -->
# FrankenLucca V2

**Clean-room, multi-instance Open-Core synthesizer workstation (`Apache-2.0`, `0%` GPL/AGPL/LGPL).**

`FrankenLucca V2` is a portable C11/C++17 DSP core engineered from the ground up with explicit instance contexts (`fl_core_t*`), zero mutable globals, strict real-time audio isolation, and a shared `16:10` (`960×600`) vector Core Screen (`libs/fl_ui_core`). It drives desktop DAW plugins (`CLAP` / `VST3`), WebAssembly AudioWorklet (`/demo/`), dedicated Linux ARM64 SBC hardware (`Raspberry Pi 5 / CM5`), and the commercial Android + NPU host **`FrankenLucca Studio Pro`**.

## Key Capabilities

| Area | Current State |
|---|---|
| **Synthesis Engines** | **`69` orthogonal clean-room engines**, incl. Dual-Scene 12-osc hybrid **`TIDAL-DS` (#56)**, `ADDITIVE-64`, `BS-MONO`, `GRIMM`, `GRNSM`, `FM6-DX`, `PROPHET-R4`, `MI-BRAIDS/RINGS/WARPS/PLAITS/ELEMENTS`, `ROMPLER-SF` (#68 w/ CC0 SF2/SFZ), `VA PRO`, `HYPER8`, `VITALIS`, `ADDITIVE-512`, `MODULAR-X`, `VOX PRO`, `MOSAIC`, `RAVE-AI` (latent-style DSP), `PIANO-PM`, `PLATE-2D`, `WIND-BOW` |
| **Parameter Bus** | **`67` typed parameters** (`fl_param_id_t`) with bounds-checked little-endian TLV serialization (`FLS2`/`FLM2` + CRC-32) |
| **Factory Presets** | **`1,424` audited presets** (`.rodata`, incl. 64 original `TIDAL-DS` presets `1120..1183` + 220 W5 presets `1184..1403` + 20 `ROMPLER-SF` `1404..1423`) + **`16` `FLM2` Meta-Preset Kits** |
| **Workstation Engine** | **`8` tracks** (`0%` idle DSP), Seamless Sound Switching (`SSS`), Engine Cross-Morph (`A+B`), Voice `FLAVOUR`, `SMAT 40`, Smart `MUTATE` + 4 Undo, Compare `A/B` |
| **Filters & FX** | **Dual ZDF** (`SERIES`/`PARALLEL`/`FLT1`/`SPLIT`), **31 stereo FX types** (`BYPASS` + 30 active incl. 24B `VOCODER`, `WDF CLIP`, `NN-PREAMP`, `STRETCH`, `AIR-VERB`), **3 Global Send/Return buses**, **ITU-R BS.1770-4 `4×` FIR True-Peak Limiter** |
| **Sequencer & Tuning** | **`SEQ 1024`** polymetric engine with **17 Trig Conditions**, sample-accurate `micro_ticks`, Friberg–Sundström (2002) tempo-dependent swing, **SMF Type 0/1 `.mid`** player/exporter, **Scala `.scl`**, optional **MTS-ESP** client |
| **Core Display & Themes** | Portable **`16:10` `960×600`** vector display list (`libs/fl_ui_core`) across **14 themes** synced with Studio Pro |
| **Sandboxed User DSP** | Fuel-metered `wasm3` engine slot with capped memory growth |

## Quick Build & Verification

```bash
# 1. Zero-GPL & catalog sync audits
python tools/audit_zero_gpl.py
python tools/check_v2_sync.py

# 2. Configure & build Release (-Werror / /W4 /WX)
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DFL_V2_BUILD_VST3=OFF
cmake --build build --parallel

# 3. Full CTest suite & objective audio gates
ctest --test-dir build --output-on-failure
python tools/run_qa.py --build-dir build
```

> Enable `-DFL_V2_BUILD_VST3=ON` when online so CMake fetches the Steinberg VST3 SDK.

## Repository Layout

- `libs/fl_hal/` — Single context-bearing host HAL (`fl_hal_host_t`) and thread pool.
- `libs/fl_simd/` — Portable ARM64 NEON / x86 SSE2 / scalar SIMD primitives.
- `libs/fl_core/` — Instance context, typed parameter bus, TLV, voice manager, `SMAT 40`, `MUTATE`, tuning.
- `libs/fl_dsp/` — Envelopes, LFOs, PolyBLEP, standalone Zavalishin ZDF filter suite.
- `libs/fl_engines/` — All `69` modular synthesis engines + registry & metadata.
- `libs/fl_fx/` — Stereo FX rack, Ambisonics/VBAP, EBU R128 `4×` TP meter & limiter.
- `libs/fl_seq/` — `SEQ 1024` polymetric engine, `FLS2` TLV, SMF `.mid` player/exporter.
- `libs/fl_presets/` — `1,424` `.rodata` factory presets + `16` `FLM2` meta-kits.
- `libs/fl_ui_core/` — Zero-malloc `960×600` vector Core Display (`16:10`).
- `plugins/fl_clap/` — Multi-instance `CLAP 1.2.9` plugin (`CLAP_EXT_GUI`) & VST3 wrapper.
- `apps/sbc_host/` — Standalone WAV renderer, 12-encoder hardware panel & `DRM/KMS + GLES3` host.
- `docs/` & `site/` — Manuals, academic references, parity matrix, interactive catalog & WASM `/demo/`.

## Documentation

- [User Manual Hub](docs/manual/INDEX.md)
- [Engines, Parameters & Preset Catalog](docs/reference/ENGINES_AND_PARAMS.md)
- [Academic Mathematical References (72 entries)](docs/ACADEMIC_REFERENCES.md)
- [Env, LFO, Filter & FX Academic Audit](docs/ENV_LFO_FX_ACADEMIC_AUDIT.md)
- [V1 vs. V2 Parity Matrix](docs/V1_VS_V2_PARITY_MATRIX.md)
- [Hardware SBC Architecture (RPi 5 / CM5)](docs/HARDWARE_SBC_ARCHITECTURE.md)

## License

`FrankenLucca V2` is licensed under the **`Apache-2.0`** License (`0%` GPL/AGPL/LGPL). The companion Android + NPU host **`FrankenLucca Studio Pro`** lives in its own repository under `LicenseRef-FrankenLucca-Commercial`.
