# FrankenLucca V2 — User Manual Hub

Welcome to **FrankenLucca V2**, a clean-room, multi-instance synthesizer workstation built on an `Apache-2.0` C11/C++17 DSP core with `0%` GPL/AGPL/LGPL code.

## System Architecture

```mermaid
flowchart LR
    CORE["FrankenLucca V2 Core (Apache-2.0)\n40 Engines · 800 Presets · ZDF · fl_seq · WASM3"]
    DAW["Desktop DAW Plugins\nCLAP 1.2.9 + VST3"]
    PRO["FrankenLucca Studio Pro\nAndroid MVVM + Hexagon HTP NPU"]
    WEB["WebAssembly /demo/ V2\nAudioWorklet Browser UI"]
    SBC["Linux ARM64 SBC Host\nRaspberry Pi 5 / CM5"]

    CORE --> DAW
    CORE --> PRO
    CORE --> WEB
    CORE --> SBC
```

## Chapters

| Chapter | What You Learn | Read Time |
|---|---|---:|
| [01 — Quick Start](01_QUICK_START.md) | Build, launch, and play your first sound on Desktop, Android, Web, or RPi5 | 4 min |
| [02 — Synthesis & Master ZDF](02_SYNTHESIS_AND_ZDF.md) | Explore 40 engines, 8 Macros, 9-mode ZDF filter, MSEG, SMAT, and 8-FX rack | 6 min |
| [03 — Sequencer, G3:GEN LAB & Tuning](03_SEQUENCER_GENLAB_TUNING.md) | Program 1024-step polymetric tracks, generate riffs, and tune with Scala `.scl` | 6 min |
| [04 — Studio Pro & On-Device NPU](04_STUDIO_PRO_AND_NPU.md) | Master the tablet deck, A/B compare, live ZDF curve, MIDI Learn, and Hexagon NPU | 5 min |
| [05 — UserDspWasm & Development](05_USER_DSP_WASM_AND_DEV.md) | Write sandboxed WASM DSP modules, run sanitizers, and verify audio quality gates | 5 min |

## Auto-Generated Reference Sheets

- [Engines, Parameters & Preset Catalog](../reference/ENGINES_AND_PARAMS.md) — Exact IDs, ranges, TLV tags, and all 40 synthesis engines.
- [Academic References](../ACADEMIC_REFERENCES.md) — Peer-reviewed equations and stability proofs for every DSP model.
- [Sequencer & Microtuning References](../SEQUENCER_ACADEMIC_REFERENCES.md) — Literature behind `fl_seq`, `G3:GEN LAB`, and microtuning.

## Try This Right Now

Open the interactive [Website & Engine Explorer](../../site/index.html) or start with [01 — Quick Start](01_QUICK_START.md).
