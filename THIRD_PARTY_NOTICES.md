# Third-Party Notices & Provenance Policy (`FrankenLucca V2`)

`FrankenLucca V2` is licensed under the **Apache License, Version 2.0** (`Apache-2.0`).
**Strict Policy:** **0% GPL / AGPL / LGPL** code is permitted anywhere in this repository.

## Permitted Dependency Licenses (Bucket A)
- `Apache-2.0`
- `MIT`
- `BSD-2-Clause` / `BSD-3-Clause`
- `ISC`
- `0BSD`
- `CC0-1.0`
- `Zlib`
- File-level `MPL-2.0` (kept unmodified in separate files with clear attribution)

## Vendored / Active Bucket A Dependencies

| Component | Upstream / Version | License | Target |
|---|---|---|---|
| `CLAP` ABI | `free-audio/clap` (`1.2.9`, `third_party/clap`) | `MIT` | Fase 0 (Sprint 0.2B) |
| `clap-wrapper` | `free-audio/clap-wrapper` (`v0.18.0`, `third_party/clap-wrapper`) | `MIT` | Fase 0 (Sprint 0.2B) |
| `VST3 SDK` | `steinbergmedia/vst3sdk` (`v3.8.0_build_66`, fetched on demand when `FL_V2_BUILD_VST3=ON`) | `MIT` | Fase 0 (Sprint 0.2B) |
| `libebur128` | `jiixyj/libebur128` (`third_party/libebur128`) | `MIT` | Fase 0 (Sprint 0.2B) |
| `wasm3` | `wasm3/wasm3` (`0.5.0`, `third_party/wasm3`, minimal patch: fuel metering & `maxMemoryPages`, zero WASI) | `MIT` | Fase 1 (Sprint 1.5) |
| `audio_decoders` (`dr_wav`, `dr_mp3`, `dr_flac`, `stb_vorbis`) | `mackron/dr_libs` & `nothings/stb` (`third_party/audio_decoders`, `NO_STDIO`) | `MIT-0` / `PD` | Wave W2 (`libs/fl_audio_io`) |
| `signalsmith-dsp` | `Signalsmith-Audio/dsp` (`third_party/signalsmith-dsp`) | `MIT` | Active (`libs/fl_fx/src/fl_fx_signalsmith_bridge.cpp`) |
| `signalsmith-linear` | `Signalsmith-Audio/linear` (`third_party/signalsmith-linear`, © 2025 Signalsmith Audio) | `MIT` | Active (`libs/fl_engines/src/fl_stretch_bridge.cpp`) |
| `signalsmith-stretch` | `Signalsmith-Audio/stretch` (`third_party/signalsmith-stretch`, © 2022 Geraint Luff / Signalsmith Audio Ltd.) | `MIT` | Active (`libs/fl_engines/src/fl_stretch_bridge.cpp`, `STRETCH-RESYN`) |
| `chowdsp_wdf` | `Chowdhury-DSP/chowdsp_wdf` (`third_party/chowdsp_wdf`) | `BSD-3-Clause` | Active (`libs/fl_fx/src/fl_fx_wdf_bridge.cpp`) |
| `RTNeural` | `jatinchowdhury18/RTNeural` + `nlohmann/json` (`third_party/RTNeural`, © 2020 jatinchowdhury18, pure STL backend) | `BSD-3-Clause` / `MIT` | Active (`libs/fl_fx/src/fl_fx_rtneural_bridge.cpp`, `NN-PREAMP`) |
| `lzfse` | `lzfse/lzfse` (`https://github.com/lzfse/lzfse`, commit `e634ca5`, `third_party/lzfse`, © 2015–2016 Apple Inc.) | `BSD-3-Clause` | Active (`fl_lzfse_vendor` → `libs/fl_core/src/fl_compress.c`, `FLLZ` codec) |
| `Mutable Instruments` (`stmlib`, `braids`, `plaits`, `rings`, `warps`, `elements`, `clouds`) | Emilie Gillet (`third_party/mi`, upstream pure MIT DSP subdirs only) | `MIT` | Wave W5 (`MI-BRAIDS`, `MI-RINGS`, `MI-WARPS`) |
| `Versilian Studios VCSL & VSCO-2-CE` (CC0 WAV + 19 SF2/SFZ banks) | Sam Gossner (`assets/samples-cc0/`, `assets/soundpacks/sf2_cc0/`) | `CC0-1.0` | Wave W6 (`libs/fl_audio_io` SF2/SFZ + `ROMPLER-SF`) |
| `Inter Tight` typeface | Rasmus Andersson / Google Fonts (`assets/fonts/InterTight[wght].ttf`) | `OFL-1.1` | Wave W6 (shared HiDPI UI font asset) |
| `Felucca-Engines` factory preset bank (37 patches adapted) | Leo Kuroshita (`@kurogedelic`), Hügelton Instruments (`hugelton/Felucca-Engines`, `src/eng_*.c` preset tables only; engines excluded as superseded) | `MIT` | v2.2.0 (`libs/fl_presets/src/fl_presets_bank_u.c`) |

## Planned Bucket A Dependencies (Pending — Not Yet Vendored)

| Component | Upstream / Origin | License | Target Phase |
|---|---|---|---|
| `libMTSClient` | `ODDSound/MTS-ESP` (dynamic runtime shim in `libs/fl_hal/src/fl_mts_esp.c`) | `0BSD` | Active shim / Fase 3 |
| Dexed `msfa` (`FM6` core) | Clean-room C11 `FM6-DX` implemented in `libs/fl_engines/src/fl_engine_fm6_dx.c` | `Apache-2.0` | Done (Wave W5) |
| `Felucca-Engines` (presets only) | Hügelton Instruments (Leo Kuroshita) — 37 MIT presets adapted to V2 engines; 6 engines excluded as superseded | `MIT` | Done (v2.2.0) |
| `Saadet` (`P5` core) & `keytouch` | Clean-room C11 `PROPHET-R4` implemented in `libs/fl_engines/src/fl_engine_prophet_r4.c` (zero V1 GPL) | `Apache-2.0` | Done (Wave W5) |

## Excluded Legacy V1 Code (Bucket C — Never Port)
No code from `Felucca` core/LCD (`GPL-3.0-only`), `RemoteFM1` Android GPL base, `Surge XT`/`sst-filters`, `Tessera`, `Caravel`, `Stallion`, `Quantum GammaWave`, `Guru-600`, `DUELL`, `Skiff`, `FuMi-1`, or `KARMA/LXR-02` may be copied or translated into this repository.

## MIT License Notice — `hugelton/Felucca-Engines` (Preset Adaptations Only)
```
MIT License

Copyright (c) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```
