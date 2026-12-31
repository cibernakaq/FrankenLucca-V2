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

## Planned Bucket A Dependencies (Fases 0–3 — Not Yet Vendored on Day-0)

| Component | Upstream / Origin | License | Target Phase |
|---|---|---|---|
| `CLAP` ABI | `free-audio/clap` | `MIT` | Fase 0 (Sprint 0.2) |
| `clap-wrapper` | `free-audio/clap-wrapper` (`VST3`/`AUv2`/Standalone) | `MIT` | Fase 0 (Sprint 0.2) |
| `wasm3` | `wasm3/wasm3` (`UserDspWasm` sandbox) | `MIT` | Fase 1 |
| `RTNeural` | `jatinchowdhury18/RTNeural` | `BSD-3-Clause` | Fase 1 |
| `signalsmith-dsp` / `linear` / `stretch` | `Signalsmith-Audio` | `MIT` | Fase 1 |
| `chowdsp_wdf` | `Chowdhury-DSP/chowdsp_wdf` | `BSD-3-Clause` | Fase 1 |
| `libebur128` | `jiixyj/libebur128` | `MIT` | Fase 0 / Fase 1 |
| `libMTSClient` | `ODDSound/MTS-ESP` | `0BSD` | Fase 3 |
| Mutable Instruments (`eurorack` / `stmlib`) | Emilie Gillet | `MIT` | Fase 1 |
| Dexed `msfa` (`FM6` core) | Google Inc. / Pascal Gauthier | `Apache-2.0` | Fase 1 |
| `Felucca-Engines` | Hügelton Instruments (Leo Kuroshita) | `MIT` | Fase 1 |
| `Saadet` (`P5` core) & `keytouch` | Kerem Kilic / Charles Vestal | `MPL-2.0` | Fase 1 |

## Excluded Legacy V1 Code (Bucket C — Never Port)
No code from `Felucca` core/LCD (`GPL-3.0-only`), `RemoteFM1` Android GPL base, `Surge XT`/`sst-filters`, `Tessera`, `Caravel`, `Stallion`, `Quantum GammaWave`, `Guru-600`, `DUELL`, `Skiff`, `FuMi-1`, or `KARMA/LXR-02` may be copied or translated into this repository.
