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
| `signalsmith-dsp` | `Signalsmith-Audio/dsp` (`third_party/signalsmith-dsp`) | `MIT` | Wave W2 (ready for W4 FX) |
| `signalsmith-linear` | `Signalsmith-Audio/linear` (`third_party/signalsmith-linear`) | `MIT` | Wave W2 (ready for W4 FX) |
| `signalsmith-stretch` | `Signalsmith-Audio/stretch` (`third_party/signalsmith-stretch`) | `MIT` | Wave W2 (ready for W4 FX) |
| `chowdsp_wdf` | `Chowdhury-DSP/chowdsp_wdf` (`third_party/chowdsp_wdf`) | `BSD-3-Clause` | Wave W2 (ready for W4 FX) |
| `RTNeural` | `jatinchowdhury18/RTNeural` + `nlohmann/json` (`third_party/RTNeural`, headers only) | `BSD-3-Clause` / `MIT` | Wave W2 / W4 (`NN-PREAMP`) |
| `Mutable Instruments` (`stmlib`, `braids`, `plaits`, `rings`, `warps`, `elements`, `clouds`) | Emilie Gillet (`third_party/mi`, upstream pure MIT DSP subdirs only) | `MIT` | Wave W5 (`MI-BRAIDS`, `MI-RINGS`, `MI-WARPS`) |
| `Versilian Studios VCSL & VSCO-2-CE` (CC0 WAV + 19 SF2/SFZ banks) | Sam Gossner (`assets/samples-cc0/`, `assets/soundpacks/sf2_cc0/`) | `CC0-1.0` | Wave W6 (`libs/fl_audio_io` SF2/SFZ + `ROMPLER-SF`) |
| `Inter Tight` typeface | Rasmus Andersson / Google Fonts (`assets/fonts/InterTight[wght].ttf`) | `OFL-1.1` | Wave W6 (shared HiDPI UI font asset) |

## Planned Bucket A Dependencies (Pending — Not Yet Vendored)

| Component | Upstream / Origin | License | Target Phase |
|---|---|---|---|
| `libMTSClient` | `ODDSound/MTS-ESP` (dynamic runtime shim in `libs/fl_hal/src/fl_mts_esp.c`) | `0BSD` | Active shim / Fase 3 |
| Dexed `msfa` (`FM6` core) | Clean-room C11 `FM6-DX` implemented in `libs/fl_engines/src/fl_engine_fm6_dx.c` | `Apache-2.0` | Done (Wave W5) |
| `Felucca-Engines` | Hügelton Instruments (Leo Kuroshita) | `MIT` | Optional |
| `Saadet` (`P5` core) & `keytouch` | Clean-room C11 `PROPHET-R4` implemented in `libs/fl_engines/src/fl_engine_prophet_r4.c` (zero V1 GPL) | `Apache-2.0` | Done (Wave W5) |

## Excluded Legacy V1 Code (Bucket C — Never Port)
No code from `Felucca` core/LCD (`GPL-3.0-only`), `RemoteFM1` Android GPL base, `Surge XT`/`sst-filters`, `Tessera`, `Caravel`, `Stallion`, `Quantum GammaWave`, `Guru-600`, `DUELL`, `Skiff`, `FuMi-1`, or `KARMA/LXR-02` may be copied or translated into this repository.
