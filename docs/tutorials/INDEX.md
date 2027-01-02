<!-- SPDX-License-Identifier: Apache-2.0 -->
# FrankenLucca V2 — Tutorials & Cookbook Hub

Step-by-step hands-on guides progressing from 🌱 **Simple** first notes to 🎛️ **Moderate** workstation rigs and 🚀 **Complex** hybrid synthesis, scripting, and embedded hardware.

## Guided Tutorials

| # | Track | Level | Focus |
|---:|---|---|---|
| 01 | [Fundamentals](01_FUNDAMENTALS.md) | 🌱 Simple | Core signal flow, `T1..T8`, Dual ZDF, `fl_ui_core` navigation |
| 02 | [`TIDAL-DS` Dual-Scene Synthesis](02_TIDAL_DS_DUAL_SCENE.md) | 🎛️ Moderate | 12-osc Dual-Scene `A/B/DUAL/SPLIT`, wavetables, ADAA2 & Thiran KS |
| 03 | [`SEQ 1024`, `micro_ticks` & `GEN LAB`](03_SEQ_1024_AND_GEN_LAB.md) | 🎛️ Moderate | Polymeter, 17 Trig Conds, tempo-scaled swing & SMF `.mid` |
| 04 | [`CLAP`/`VST3` & RPi 5 SBC Host](04_DAW_AND_SBC_RPI5.md) | 🚀 Complex | Multi-instance DAW routing, 12 encoders & `DRM/KMS+GLES3` |
| 05 | [Sandboxed `UserDspWasm` (Hub)](05_USER_DSP_WASM.md) | 🚀 Complex | [05a C11 WASM](05a_USER_DSP_C11_WASM.md) & [05b Faust + PlugData](05b_FAUST_AND_PLUGDATA_TO_WASM.md) |
| 06 | [`ROMPLER-SF`, SF2/SFZ & 31 FX Sends](06_ROMPLER_SF2_AND_31_FX_SENDS.md) | 🎛️ Moderate | CC0 SoundFonts, 24-band Vocoder, WDF/NN-Preamp & 3 global sends |
| 07 | [Live Gen, Text Seed & `flmix://`](07_LIVE_GEN_WOTJA_AND_FLMIX.md) | 🎛️ Moderate | 8 live scenes, FOLLOW roles, Cut-Up text seeding & URI sharing |
| 08 | [Motion Lanes, `FL-AUTO` & NPU](08_MOTION_LANES_FLAUTO_AND_NPU.md) | 🚀 Complex | 16-step Step-LFO, 64-pt TLV automation, `ARP 30` & Hexagon NPU |
| 09 | [Installing FrankenLucca Studio Pro](09_INSTALL_STUDIO_PRO.md) | 🌱 Simple | Release APK, `adb` install, side-by-side V1 coexistence & NPU check |
| 10 | [`SYNTH-DSL` & Organic Mod (`TIDE`/`SWARM`)](10_SYNTH_DSL_AND_ORGANIC_MOD.md) | 🚀 Complex | 32-node DSL VM, Sprott RK4, Hurwitz φ & 6-bit `SMAT 39×64` |
| 11 | [`FL-ARCHITECT`, `GEN 54` & `Scene 8×8`](11_FL_ARCHITECT_AND_SCENE_MATRIX.md) | 🎛️ Moderate | 15 styles, `SWAP`/`CMT`/`UNDO`, live streams & `FLS2 v5` |
| 12 | [`RTNeural`, `SignalsmithStretch` & `LZFSE`](12_RTNEURAL_AND_SIGNALSMITH_DSP.md) | 🚀 Complex | Preamp MLP, `shared_destroy` STFT & `"FLLZ"` compression |

## Recipe Cookbook (12 Practical Guides)

- [Cookbook Hub (12 Recipes)](cookbook/INDEX.md) — End-to-end recipes: [Acid/Techno](cookbook/01_TECHNO_ACID_303.md), [Generative Ambient](cookbook/02_GENERATIVE_AMBIENT.md), [Strings](cookbook/03_EXPRESSIVE_STRINGS.md), [Cinematic FM](cookbook/04_CINEMATIC_FM_DUAL_SCENE.md), [Vocal & TTS](cookbook/05_VOCAL_VOXSING_TTS.md), [Microtonal](cookbook/06_MICROTONAL_XENHARMONIC.md), [MPC Slicing](cookbook/07_MPC_BEAT_SLICING.md), [WSEQ Motion](cookbook/08_WSEQ_POLYRHYTHM_MOTION.md), [UserDSP & DSL](cookbook/09_USERDSP_WASM_AND_SYNTH_DSL.md), [NPU Forge](cookbook/10_NPU_HEXAGON_FORGE.md), [FL-ARCHITECT](cookbook/11_MACRO_ARRANGER_AND_ARCHITECT.md), and [Live Stage Rig](cookbook/12_LIVE_PERFORMANCE_WS_SBC.md).

---
**Navigation:** [Manual Hub](../manual/INDEX.md) | **Tutorials Hub** | [01 — Fundamentals →](01_FUNDAMENTALS.md)
