# FrankenLucca V2 — User Manual Hub

Welcome to **FrankenLucca V2**, a clean-room, multi-instance synthesizer workstation built on a permissive **`Apache-2.0`** C11/C++17 DSP core—designed for hardware portability, commercial DAWs, and proprietary NPU SDKs without copyleft barriers. It powers four dedicated surfaces from one shared engine and portable `16:10` Core Display (`libs/fl_ui_core`).

## System Architecture

```mermaid
flowchart LR
    CORE["FrankenLucca V2 Core (Apache-2.0)\n79 Engines · 72 Params · 62 FX · 96 LCD Pages\n33 Palettes (Dusk Slate) · 54 GEN LAB PRO"]
    DAW["Desktop DAW Plugins\nCLAP 1.2.9 + CLAP_EXT_GUI + VST3"]
    PRO["FrankenLucca Studio Pro\nAndroid WS+DECK + Hexagon HTP NPU"]
    WEB["WebAssembly /demo/ V2\nReal 809 KB AudioWorklet + Core LCD"]
    SBC["Linux ARM64 SBC Host\nRPi 5 / CM5 · DRM/KMS+GLES3 · 12 Enc"]

    CORE --> DAW
    CORE --> PRO
    CORE --> WEB
    CORE --> SBC
```

## Chapters

| Chapter | What You Learn | Read Time |
|---|---|---:|
| [01 — Quick Start](01_QUICK_START.md) | Build, launch, and play your first sound on Desktop, Android, Web, or RPi 5 | 4 min |
| [02 — Synthesis & Master ZDF](02_SYNTHESIS_AND_ZDF.md) | Explore all 79 engines & **2,597** presets (incl. `LABYRINTH` #78, `TIDAL-DS` 64-WT, `WSEQ 2.0`, `VOX PRO` clean-calibrated, `VOXSING-G2P`, `X0X-KIT`, `SID-8580`, `STRING-BBD`, `STRETCH-RESYN`, `SLICE`, `MI-BEADS`, `USER-DSP`, `FM6-DX`, `PROPHET-R4`, `MI-*`, `ROMPLER-SF`), 62 FX (incl. `MICRO-LOOP`), 16 Punch-In FX, 8 tracks, Dual ZDF, SMAT 32×64 & Limiter | 6 min |
| [03 — Sequencer, G3:GEN LAB, Live Gen & Tuning](03_SEQUENCER_GENLAB_TUNING.md) | Program 1024 steps, Wotja-inspired live generative core (`flmix://`), 17 Trig Conditions, `.mid` playback, FLM2 kits & Scala `.scl` | 6 min |
| [04 — Studio Pro & On-Device NPU](04_STUDIO_PRO_AND_NPU.md) | Master the `WS` & `DECK` faceplate, 14 chassis themes, PlayBay & Hexagon HTP NPU | 5 min |
| [05 — UserDspWasm & Development](05_USER_DSP_WASM_AND_DEV.md) | Write sandboxed WASM DSP modules, run sanitizers & verify audio quality gates | 5 min |
| [06 — Cookbook & Recipes](06_COOKBOOK_AND_RECIPES.md) | Build 5 real-world sounds, grooves, and live performance rigs step by step | 6 min |
| [Install Studio Pro (Tutorial 09)](../tutorials/09_INSTALL_STUDIO_PRO.md) | Install the signed Android APK side-by-side with V1, check NPU & audio ([Studio Pro `INSTALL.md`](https://github.com/cibernakaq/FrankenLucca-Studio-Pro/blob/main/docs/INSTALL.md)) | 3 min |

## Reference Sheets & Benchmarks

- [V1 vs. V2 Parity Matrix](../V1_VS_V2_PARITY_MATRIX.md) — Direct benchmark against **Felucca Unleashed V1** and **FrankenLucca Studio V1**.
- [Synthesis Engine Specification Guide](../reference/ENGINE_GUIDE.md) — Sumilla, key features, best instruments & musical uses, 8 macros, and limitations for all 79 engines.
- [Engines, Parameters & Preset Catalog](../reference/ENGINES_AND_PARAMS.md) — Exact IDs, families, TLV tags, 72 parameters, 62 FX, and all 79 engines (2,597 presets).
- [UserDSP WASM Tutorials (05a C11 / 05b Faust & PlugData)](../tutorials/05_USER_DSP_WASM.md) — Build portable sandboxed `wasm3` chips from C11, Faust `.dsp`, or PlugData/Heavy `.pd`.
- [Hardware SBC Architecture](../HARDWARE_SBC_ARCHITECTURE.md) — Raspberry Pi 5 / CM5 `PREEMPT_RT`, 12 encoders & `DRM/KMS + GLES3`.
- [Academic References](../ACADEMIC_REFERENCES.md) — 88 peer-reviewed DSP verification entries and stability guards.
- [Env, LFO, Filter & FX Academic Audit](../ENV_LFO_FX_ACADEMIC_AUDIT.md) — Verification of `fl_env`, `fl_lfo`, `fl_zdf_filter` & all `fl_fx` processors.

## Try This Right Now

Open the interactive [Website & Engine Explorer](../../site/index.html), jump into the live [WASM /demo/ Workstation](../../site/demo/index.html), or start with [01 — Quick Start](01_QUICK_START.md).
