<!-- SPDX-License-Identifier: Apache-2.0 -->
# FrankenLucca V2 Core (`v3.0.0`)

**Permissive Open-Core (`Apache-2.0`), multi-instance C11/C++17 synthesizer workstation core — Hardware, DAW & NPU Ready.**

[![License: Apache-2.0](https://img.shields.io/badge/License-Apache--2.0-blue.svg)](LICENSE)
[![Engines](https://img.shields.io/badge/Engines-79-00b894.svg)](docs/reference/ENGINE_GUIDE.md)
[![Presets](https://img.shields.io/badge/Presets-2%2C597-0984e3.svg)](docs/reference/ENGINES_AND_PARAMS.md)
[![Studio FX](https://img.shields.io/badge/Studio%20FX-62%20%2B%2016%20Punch--In-fdcb6e.svg)](docs/ACADEMIC_REFERENCES.md)
[![SPDX Verified](https://img.shields.io/badge/SPDX%20Permissive-Verified-2ecc71.svg)](tools/audit_zero_gpl.py)

🌐 **Website & Live Interactive Browser Demo:** [cibernakaq.github.io/FrankenLucca-V2](https://cibernakaq.github.io/FrankenLucca-V2/) · [Try WASM `/demo/`](https://cibernakaq.github.io/FrankenLucca-V2/demo/)  
📱 **Commercial Android + Hexagon NPU Host:** `FrankenLucca Studio Pro` (`org.frankenlucca.studiopro`, sibling repo) · [Install Tutorial](docs/tutorials/09_INSTALL_STUDIO_PRO.md) · [Studio Pro `INSTALL.md`](https://github.com/cibernakaq/FrankenLucca-Studio-Pro/blob/main/docs/INSTALL.md)

---

## Executive Summary

**FrankenLucca V2** is a portable, hardware-ready synthesizer workstation engine designed from the ground up around **12 Clean-Room Day-1 Laws**: zero mutable process globals, zero heap/locks on real-time audio threads, formal C11 `_Atomic` acquire/release concurrency, modular TUs (`< 800 LOC`), strict `-Wall -Wextra -Wpedantic -Werror` / `/W4 /WX`, and permissive `Apache-2.0` licensing without copyleft barriers.

### Continuity V1 → V2 (Same Mission, Unlocked Platform Freedom)

**FrankenLucca V2** shares the exact same goals, musical philosophy, signal-flow discipline, and workstation ambition as **`FrankenLucca Unleashed` V1**: zero mute `INIT` defaults on boot, academic DSP rigor, immediate live ergonomics, and hardware portability (Raspberry Pi 5 / CM5 / DIY synths). The clean-room `Apache-2.0` rebuild removes restrictive copyleft barriers so the workstation integrates freely with commercial DAWs, dedicated hardware enclosures, and modern proprietary NPU SDKs (**Qualcomm QNN Hexagon HTP** and **MediaTek NeuroPilot**).

One shared core (`libs/fl_*`) + portable `16:10` `960×600` vector Core Display (`libs/fl_ui_core`) powers:
- **Desktop DAW Plugins:** Multi-instance `CLAP 1.2.9` (+ native resizable `CLAP_EXT_GUI` `16:10`) & `VST3` via `clap-wrapper`.
- **Android Flagship Workstation:** `FrankenLucca Studio Pro` (thin Kotlin/Compose host over typed JNI + **Qualcomm QNN Hexagon HTP NPU**).
- **Web Browser Workstation:** WebAssembly + AudioWorklet `/demo/` (`site/demo/`).
- **Dedicated Hardware / SBC:** Linux ARM64 host (`apps/sbc_host`, Raspberry Pi 5 / CM5, `PREEMPT_RT`, `DRM/KMS + GLES3`, 12 physical encoders).

---

## Natural Signal Flow Architecture

Every subsystem, UI page, and manual chapter follows the acoustic signal flow:

```text
MIDI / CLOCK (0xF8) / ARP (30 modes) / SEQ 1024 (8T, 72 Phrases, 54 GEN LAB PRO, FL-ARCHITECT, Scene Matrix 8×8, WORK/FORM)
  → OSC / ENGINE A+B (79 clean-room engines incl. LABYRINTH #78, TIDAL-DS 64-WT, WSEQ 2.0, VITALIS, ROMPLER-SF 19 CC0 .sf2)
  → FILTERS (Dual ZDF 1–2, 9 topologies, audio-rate FM, MICRO 77 + .kbm, FLAV_LOCK)
  → AMP & ENVS (ADSR, ENV3, MSEG)
  → MOD (LFO1–3, TIDE1–3 RK4, SWARM φ, Motion Lanes x4, 32 Live Cords, SMAT 39×64, NPU Latent XY)
  → INS FX 1–3 (62 Studio FX incl. RTNeural NN-PREAMP, chowdsp_wdf, 914FB, MB-SPLT & MICRO-LOOP) & 3 Global Send/Return Buses + 16 HOLD=FX Punch-In
  → MIXER (T1–T8 w/ 8 distinct palette colors, 16-Ch GM Backing Bus, 7-mode PARTS+PARTS 2, SSS, Smart Mutate / Undo / Compare A/B)
  → MASTER BUS (EQ, Comp, ITU-R BS.1770-4 4× FIR True-Peak Limiter, optional HOA2 9ch aux)
```

---

## Key Specifications (`v3.0.0` — Deep Coherence, MIDI 2.0 UMP & RT Hardening)

| Subsystem | Spec |
|---|---|
| **Synthesis Engines** | **79** orthogonal engines (see [ENGINE_GUIDE.md](docs/reference/ENGINE_GUIDE.md) — incl. `LABYRINTH` #78, `TIDAL-DS` 64-WT, `WSEQ 2.0`, `VOX PRO` clean-calibrated, `VOXSING-G2P`, `X0X-KIT`, `SID-8580`, `STRING-BBD`, `STRETCH-RESYN`, `SLICE`, `MI-BEADS`, `USER-DSP`, `FM6-DX`, `PROPHET-R4`, `MI-*`, `ROMPLER-SF`) |
| **Factory Presets** | **2,597** BS.1770-4 leveled presets (+96 v2.7.0: 64 `TIDAL-DS`, 12 `WSEQ 2.0`, 20 `LABYRINTH`) + **16** `FLM2` multi-track meta-presets |
| **CC0 Acoustic Assets** | **19** CC0 `.sf2` SoundFonts (`assets/soundpacks/sf2_cc0/`) + CC0 WAV samples (`PIANO`, `FLUTE`, `SAX`) |
| **Studio FX & Live Perf** | **62** stereo FX processors (incl. **`RTNeural` STL**, `chowdsp_wdf`, `signalsmith-dsp`/`signalsmith-stretch`, `914FB`, `MB-SPLT`, `MICRO-LOOP` #61) + **3** Send/Return buses + **16** momentary `HOLD=FX` Punch-In FX |
| **Sequencer & Arranger** | **8 tracks × 1,024 steps**, **17** Trig Conditions, `micro_ticks`, **54** `GEN LAB PRO` algos, **`FL-ARCHITECT`** (15 styles, persistent RT + `FLS2 v5` TLV `0x001Au`), **72** Pattern Phrases w/ preview, **`Scene Matrix 8×8`** (`0x001Bu`), `fl_macro_arranger` (`WORK/FORM`), `Harmony Brain`, SMF `.mid` In/Out w/ **RT Seek, Loop A/B & GM16 mute mask** |
| **Arpeggiator & Mod** | **30** RT ARP modes (`FLA3 v2` TLV), `LFO1–3`, **`TIDE 1..3` RK4** & **`SWARM 1..8` φ** (persistent RT + `0x0019u`), `ENV3`, 4× 16-step `Motion Lanes`, `32` Live Cords, **full 6-bit `SMAT 39×64` (`src`/`dst`/`via`)**, `SYNTH-DSL` VM (`fl_core_eval_synth_dsl`), audio-rate ZDF FM |
| **MIDI & Persistence** | 24-PPQN MIDI Clock Sync (`0xF8/FA/FB/FC` PLL In/Out), `MPE` + Poly/Channel AT, `FLC1` MIDI CC Learn TLV, **`FLZ1` + Apple `lzfse` (`"FLLZ"`, `BSD-3`, CRC-32)**, `TLV 0x0018u..0x001Bu` |
| **Core Display** | Portable `16:10` `960×600` vector Display List (`libs/fl_ui_core`), **11 Groups × 106 fixed + 6 ctx = 112 Zero-Stub Pages** (incl. `SCENE8x8`, `GENLAB 3/4`, `ARCHITCT`, `LABY SEQ`, `GEN LIVE`, `WSEQ 4L`, `SLICE 32`, `LABYRNTH`, `B3/SUBH`, `VEC ENV`, `TIDE 1-3`, `SWARM 8`, `RTNEURAL`, `SYNTHDSL`, `AUDIO/WT`, `BENCH QC`), `[NAV]` map, 1024-pt Hann FFT Donut, **33** palettes (default **`DUSK SLATE`**) |
| **Playing Techniques** | **14** string articulations (`NORMAL..REPIQUE`), opt-in `C1–C#2` keyswitches, `AT→Palm Mute`, `MW→Pinch Harmonic`, RT **Note Repeat** (`OFF..1/64`), **`2 ms` Flam**, **`HH CHK*`** (`42/44→46`), `16-Levels` & TLV `0x0012u` |
| **Flagship DSP (v2.6.1)** | MiniFreak `DUAL_ROUTE` (`MORPH/RING/FM/SERIES`), Leviasynth `VOICE_BINAURAL`, `FL_MOD_SRC_VOICE_ID`, `ARP_ENTROPY`, real `FM_ALG_MORPH` (`FM6-DX`/`HYPER8`), `MI-BEADS` per-grain, `RAVE-AI` DDSP mode, `MOTION 1..4`, parallel `FX_ROUTING`, Iridium MK2 sparse `FLAV_LOCK` (`0x0013u`), unified `SPICE & DICE` |
| **Audio QA & Bench** | Worst CPU = **`20.83% RT`** (`TIDAL-DS` < `35%` budget); BS.1770-4 parity within `0.04 LU` of `libebur128`; MFCC-20 diversity & no-click verified |

---

## Documentation Hub

- 📘 **User Manual, 12 Deep Tutorials & 12 Cookbooks:** [Manual INDEX](docs/manual/INDEX.md) · [Tutorials 01–12](docs/tutorials/INDEX.md) · [12 Practical Cookbooks](docs/tutorials/cookbook/INDEX.md) · [01 Quick Start](docs/manual/01_QUICK_START.md) · [02 Synthesis & ZDF](docs/manual/02_SYNTHESIS_AND_ZDF.md) · [03 Sequencer & Tuning](docs/manual/03_SEQUENCER_GENLAB_TUNING.md) · [04 Studio Pro & NPU](docs/manual/04_STUDIO_PRO_AND_NPU.md) · [05 UserDspWasm & Dev](docs/manual/05_USER_DSP_WASM_AND_DEV.md)
- 📱 **Install Studio Pro (Android):** [Tutorial 09](docs/tutorials/09_INSTALL_STUDIO_PRO.md) · [Full Install Guide](https://github.com/cibernakaq/FrankenLucca-Studio-Pro/blob/main/docs/INSTALL.md) · [Studio Pro Releases](https://github.com/cibernakaq/FrankenLucca-Studio-Pro/releases)
- 📊 **Catalog & Parity:** [Engines & Params Reference](docs/reference/ENGINES_AND_PARAMS.md) · [V1 vs V2 Parity Matrix](docs/V1_VS_V2_PARITY_MATRIX.md)
- 🔬 **Academic & Legal Audits:** [Academic References (Sections 1–78)](docs/ACADEMIC_REFERENCES.md) · [Env/LFO/FX Audit](docs/ENV_LFO_FX_ACADEMIC_AUDIT.md) · [V1 Solo-Authored Asset Catalog](docs/V1_SOLO_AUTHORED_ASSET_CATALOG.md) · [Third-Party Notices](THIRD_PARTY_NOTICES.md)
- 🛠 **Hardware & Port Logs:** [Hardware SBC Architecture](docs/HARDWARE_SBC_ARCHITECTURE.md) · [Core Provenance Port Log](docs/CORE_PROVENANCE_PORT_LOG.md)

---

## Build, Test & Verify

```bash
# Configure & build Release with strict warnings (-Werror / /W4 /WX)
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DFL_V2_BUILD_VST3=OFF
cmake --build build --parallel

# Run full CTest QA battery (multi-instance, BS.1770-4, MFCC-20, CPU bench, 59 FX, SEQ, MIDI Clock, FLZ1)
ctest --test-dir build --output-on-failure

# Mandatory compliance & modularity gates
python tools/audit_zero_gpl.py
python tools/audit_static_invariants.py
python tools/gen_docs_catalog.py
python tools/check_v2_sync.py
```

### WebAssembly `/demo/` Build (`emsdk`)
```bash
emcmake cmake -S apps/wasm_demo -B build-wasm -DCMAKE_BUILD_TYPE=Release
cmake --build build-wasm --parallel
```

---

## Roadmap & Status

- [x] **Fase 0–1:** Clean-room C11 core, `fl_hal_host_t`, `fl_simd.h`, CLAP/VST3, `wasm3`, BS.1770-4 harness
- [x] **Wave G0:** 27 LCD palettes (`DAYLIGHT` default), SEQ LCD overlap fix, Policies `(a)–(f)`, exhaustive SEQ QA
- [x] **Wave G1:** 72 Pattern Phrases, 4 new engines (`73` / `1,504`), ZDF FM, `LFO3`/`ENV3`/`Motion Lanes`, 30-mode ARP
- [x] **Wave G2:** Complete 59-FX studio suite + 16 momentary Live Punch-In FX + academic refs (Section 78)
- [x] **Wave G3:** 24-PPQN MIDI Clock Sync (`0xF8/FA/FB/FC`), `FLC1` CC Learn TLV, CLAP Poly AT / CC 120
- [x] **Wave G4:** 19 CC0 `.sf2` SoundFonts + `FLZ1` lossless state/pack compression
- [x] **Wave G5–G6:** READMEs, mobile-responsive `site/`, WASM `/demo/` rebuild, automated GitHub Releases (`v2.0.0 Gold`)
- [x] **Wave H1–H6 (`v2.1.0`):** `WS | DECK` topbar rule, `<= 800 LOC` modularization + Doxygen `99.6%` + format fuzzers, Wotja-inspired live generative core (`flmix://` URI + cut-up text seed), 5 new engines (`78` / `1,604`), `46/46` CTest PASS, full [`ENGINE_GUIDE.md`](docs/reference/ENGINE_GUIDE.md) & interactive sticky website inspector
- [x] **v2.2.0 — Core-First Coherence, Live Ergonomics & Green CI:** Core-First `ARP 30` & `LIVE GEN` LCD subpages, native 16-step Motion Lanes & 64-pt `FL-AUTO` TLV (`0x0010`/`0x0011`), 37 MIT factory presets (`1,641` total), acoustic horseshoe 3D donut + anti-loop touch, `RST` baseline fix, live preset readout, 10× long-press quick menus, WASM Live Gen `/demo/`, UserDSP Chip Hub ([USERDSP_CHIP_HUB.md](docs/USERDSP_CHIP_HUB.md)), multi-OS `release.yml`, tutorials `07–08`, and bilingual ES/EN flyers
- [x] **v2.3.0 — `11 Groups × 52 Pages` Core Display & Core-First Parity:** Full V1-inspired decoupled `11×52` Core LCD (`HOME/EDIT/FLT/ENV/LFO/FX/SCL/ARP/SEQ/SAVE/SYS`), real 16-band Draw-EQ biquad DSP, `fl_fxp.c`, `fl_smf.c`, `fl_midi_profiles.c`, `fl_bench.c`
- [x] **v2.4.0 — `11×53`, `PARTS+PARTS 2`, `72 PHR` preview, `61 FX`, `SMAT 32×64`, `GEN LAB 31`, `Scene Matrix 4×4`, `2,501` presets & WASM `/demo/`**
- [x] **v2.5.0 — BS.1770-4 leveling (`-16 LUFS`), `MASTER = 66%` decoupled from presets, `Harmony Brain`, `Control All`, ZDF auto-gain, Studio Pro install guide & green CI**
- [ ] **Post-2.0:** Hardware enclosure & `PREEMPT_RT` field kit on Raspberry Pi 5 / CM5, community WASM chip hub

---

## License

Licensed under the [Apache License, Version 2.0](LICENSE). All third-party permissive components (`MIT`, `BSD-3-Clause`, `0BSD`, `CC0-1.0`, `OFL-1.1`) are documented in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). **Permissive Open-Core — Hardware, DAW & NPU Ready.**
