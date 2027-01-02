# FrankenLucca V1 vs. V2 — Primary Reference Parity Matrix

Our primary benchmark for **FrankenLucca V2** and **FrankenLucca Studio Pro** is our own sealed V1 ecosystem: **`Felucca Unleashed` V1** and **`FrankenLucca Studio` V1**. V2 rebuilds the entire architecture clean-room under **`Apache-2.0` + Commercial (`0%` GPL)** while matching and surpassing V1 across sound depth, sequencing, portability, UI craft, and engineering verification.

## Ecosystem Comparison

| Area | `Felucca Unleashed` V1 (Ref) | `FrankenLucca Studio` V1 (Ref) | **`FrankenLucca V2` Core + SBC** | **`FrankenLucca Studio Pro`** |
|---|---|---|---|---|
| **License & Clean-Room** | `GPL-3.0-only` | `GPL-3.0-only` | **`Apache-2.0` · `0%` GPL** | **Commercial · `0%` GPL** |
| **Process Model** | Legacy global MCU/core state | SysEx remote client | **Multi-instance `fl_core_t*` (0 globals)** | Typed opaque JNI over `fl_core_t*` |
| **Synthesis Engines** | ~73 engines (includes overlaps) | Remote patch editor | **78 orthogonal engines** (9 families, 83 citations, incl. `TIDAL-DS`, `VOXSING-G2P`, `X0X-KIT`, `SID-8580`, `STRING-BBD`, `STRETCH-RESYN`, `FM6-DX`, `PROPHET-R4`, `MI-*`, `ROMPLER-SF`) | Shared 78 engines + real macro names |
| **Factory Presets** | Legacy bank | Remote bank browser | **1,641 BS.1770-4 audited presets** (+37 MIT-adapted from Hügelton `Felucca-Engines`, 100 H4, 64 `TIDAL-DS`, 220 W5, 20 `ROMPLER-SF`) | Shared 1,641 + live TLV verify |
| **Meta-Presets / Kits** | Coupled patch+seq | Remote recall | **`FLM2` CRC-32 bundles + 16 factory kits** | **16 `FLM2` kits + live `FLM2` verify** |
| **Multitimbral & Morph** | Multi-track workstation | Remote layer views | **8T (`T1..T8`, `0%` idle), `SSS`, `ENG A+B`, `FLAVOUR`** | Direct `T1..T8` wing + morph controls |
| **Filters, FX & Limiter** | ZDF + FX chain | Remote parameter panels | **Dual ZDF (`9` modes) + `INS 1..3` (`59` FX + `16` Punch-In) + `3` Send Buses + `BS.1770-4` `4×` FIR TP** | Live ZDF curve + 59 FX + `S1..S3` sends |
| **Modulation Matrix** | Legacy cord matrix | Remote mod editor | **`SMAT 40` (curves, polarities, bypass, `VIA`)** | Live concentric mod rings + `JOIN` knobs |
| **Sound Exploration** | Patch randomize / A-B | Remote utility buttons | **Smart `MUTATE` (`8` groups + guardrails) + 4-step `UNDO` + `A/B`** | 1-tap `MUTATE`, `UNDO`, `CMP`, `SNAP` |
| **Sequencer & Triggers** | 1024-step + GEN LAB | Remote step editor | **`1024` steps, `17` Trig Conds, `72` Phrases, `25` GEN LAB, Wotja-inspired Live Gen (`flmix://`), `30`-mode `ARP`, `WORK/FORM`** | **`LIVE / AUTO`, `WORK/FORM`, `FILL`, `17` Trigs, `SKIFF`** |
| **Linear MIDI (`.mid`)** | Linear MIDI playback | Remote control | **SMF Type 0/1 parser (65k ev), tempo map, loop, seek & export** | **Export `.mid` + live RT player + Loop** |
| **Preset Browser** | Single-list bank browser | Legacy list browser | **`1,641` presets + `16` `FLM2` kits + `19` CC0 SF2 banks** | **Multi-col, Favs, Keep Open, live `#XXXX · Name`** |
| **Core Display** | GPL `800×600` framebuffer | `ED_CRV` SysEx bridge | **`libs/fl_ui_core` `16:10` (`960×600`), `11 Groups × 52 Pages`, `[NAV]` map, real 16B Draw-EQ** | **GPU-native Compose renderer + synced `11×52` groups** |
| **Hardware Control Surface** | MCU/SBC host | Touch + USB/BLE MIDI | **`12` encoders (`E1..E8` + Live Quad `Q1..Q4`) · `DRM/KMS+GLES3`** | **`WS` + `DECK`, `14` themes, `4×4` pads, `8` MIDI profiles, `LIVE LOCK`** |
| **Desktop DAW Plugins** | Legacy plugin path | N/A | **`CLAP 1.2.9` + `CLAP_EXT_GUI` (`16:10`) + `VST3`** | N/A |
| **Browser `/demo/`** | Legacy WASM page | N/A | **Real compiled `809 KB` Emscripten WASM + live `fl_ui_core`** | N/A |
| **On-Device AI / NPU** | Host-dependent | Android bridge | Decoupled (`0` Android deps) | **Active QNN Hexagon HTP (223 ms compile, 3.18 ms p50) / NeuroPilot** |
| **Side-by-Side Coexistence** | Base firmware | `org.frankenlucca.studio` | Standalone CMake / SBC | **`org.frankenlucca.studiopro` (safe co-install)** |
| **Automated Quality Gates** | POSIX TSan + detekt | detekt + device tests | **`/W4 /WX`, `-Werror`, `49/49` CTest, ASan/TSan, `MFCC-20`, `SFDR`, format fuzzers, Motion/FL-AUTO TLV** | **R8, `detekt 2.0`, Lint (`0`), Law #8 Release-only (`v2.3.0`)** |

## What V2 Deliberately Improves Over V1
1. **Zero GPL & True Open-Core Freedom:** Every line is `Apache-2.0` (Core) or Commercial (Studio Pro), audited automatically on every commit (`tools/audit_zero_gpl.py`).
2. **Eliminates `800×600` Framebuffer & `ED_CRV` SysEx:** Replaced by one zero-malloc `16:10` vector display list (`libs/fl_ui_core`) shared natively across RPi 5, `CLAP_EXT_GUI`, Android GPU Canvas, and WebAssembly.
3. **Curated Depth Over Redundancy:** 78 mathematically verified, measurably distinct engines (see [ENGINE_GUIDE.md](reference/ENGINE_GUIDE.md)) plus 59 studio FX, 16 Punch-In FX, 3 global send buses, and a Wotja-inspired live generative core (`flmix://`).
4. **Native Multi-Instance Safety:** Zero mutable process globals so multiple DAW plugin or browser instances never cross-talk.
5. **Hardware-Accelerated Android NPU:** Sub-200 ms QNN Hexagon HTP compilation running live on `OPD2514` (`SM8850P`) with graceful GPU/CPU fallback.
6. **v2.2.0 Core-First Ergonomics & Hügelton MIT Preset Tribute:** The 6 Hügelton `Felucca-Engines` DSP engines (`ANALOG`, `LOFI`, `NOISE`, `PHASE`, `TRIO`, `WHEEL`) are intentionally **not** added as separate engines because all 6 are superseded by our 78 orthogonal engines (`VA PRO`, `PROPHET-R4`, `DRAWBAR-R`, `NOISE-PRO`, `PHASE-DIST`, `SID-8580`, `BYTEBEAT`, `CHORD-MEM`); instead, **37 MIT factory presets** are legally adapted into `fl_presets_bank_u.c` (`THIRD_PARTY_NOTICES.md`). `ARP 30` and `LIVE GEN` now live directly on the portable `960×600` Core LCD (no floating Android ARP modal), alongside smooth `StudioRotaryKnob` gestures, accurate `RST` baseline restore, `PR+`/`PR-` live preset name readout, acoustic horseshoe 3D donut + anti-loop touch on `HOME`, native `FL-AUTO` + Motion Lanes TLV (`0x0010`/`0x0011`), and 10× `≥ 400 ms` long-press mode-key quick menus.
7. **v2.3.0 `11×52` Core Display & Dual-Surface `WS | DECK`:** Core Display expands to **11 decoupled signal-flow groups × 52 pages** (`HOME/EDIT/FLT/ENV/LFO/FX/SCL/ARP/SEQ/SAVE/SYS`) with repeated-press cycling, per-group memory, `[NAV]` overview map, dynamic `E1..E8` encoders, real 16-band Draw-EQ biquad DSP, stored `fl_mutate_config_t`, `scale_lock`, preset favorites bitset, `fl_fxp.c`, `fl_smf.c`, `fl_midi_profiles.c`, and `fl_bench.c` (`49/49` CTest PASS). Studio Pro enforces strict **`WS`** (thin hardware surface w/ V1-faithful `< | ENG | >` picker bar + decoupled `3×3` matrix + `SAVE` + `MUTATE` tap/long + `HOME` long `[NAV]`) vs. **`DECK`** (flagship Draw-EQ 16B, Tap-to-Map mod strip, visual 3-slot FX rack + `HOLD=FX` pads, 8ch mixer + BS.1770-4 mastering).
