<!-- SPDX-License-Identifier: Apache-2.0 -->
# FrankenLucca V2 Core — Provenance & Port Log

> **Target License:** `Apache-2.0` (`Copyright 2026 cibernakaq`)
> **Catalog Reference:** [V1_SOLO_AUTHORED_ASSET_CATALOG.md](V1_SOLO_AUTHORED_ASSET_CATALOG.md)
> **Rule:** Every non-test/non-UI asset ported from `Felucca Unleashed` (`100% ORIGINAL_SOLO_AUTHORED` by `cibernakaq`) must be logged below with exact mapping, license header, and verification date. Zero Red-List files permitted.

| Wave | V1 Path (`Felucca Unleashed/`) | V2 Path (`FrankenLucca V2/`) | Notes | Date |
|---|---|---|---|---|
| `Pre` | `firmware/src/unleashed/lote11/eng_surge.c` (L1–1474 ONLY) | `libs/fl_engines/src/fl_tidal_ds_*.c` + `fl_engine_tidal_ds.c` | Clean-room Dual-Scene 12-osc hybrid renamed `TIDAL-DS`, zero presets/`.wt`/`sst-filters` (`02a4c23`) | 2026-12-31 |
| `D-1` | `.agents/plugins/frankenlucca-devkit/` | `.agents/plugins/frankenlucca-v2-devkit/` | Adapted to 12 Clean-Room Laws, `Apache-2.0`, `audit_zero_gpl.py`, active Hexagon NPU (`baca11a`) | 2026-12-31 |
| `P0` | V1 catalog baseline | `docs/V1_SOLO_AUTHORED_ASSET_CATALOG.md` + `AGENTS.md` + `pre_tool_guard.py` | Permanent catalog consultation rule & Red-List guard hook | 2026-12-31 |
| `P2` | `daw/gui/fl_daw_gui.{h,shared}` | `plugins/fl_clap/gui/fl_daw_gui.{h,shared.c}` | Clean-room DAW GUI ctx over `fl_core_t*` + `fl_ui_core` (zero `fl_daw_core.c`) | 2026-12-31 |
| `P2` | `tests/dsp_examples/*.{c,h}` (13 files) | `examples/user_dsp/*.{c,h}` | All 13 zero-libm procedural UserDSP chips relicensed to `Apache-2.0` | 2026-12-31 |
| `P2` | `tools/dsp2felucca.py` | `tools/dsp2v2.py` | Clean-room V2 UserDSP C→WASM compiler helper | 2026-12-31 |
| `P2` | `tools/forge_packs/*.py` (7 files) | `tools/forge_packs/*.py` | Offline `.tflite` Forge pack builders & validator relicensed to `Apache-2.0` | 2026-12-31 |
| `P2` | `ul_smat_ui.c` + `ui_gen.c` (Bucket B layouts) | `libs/fl_ui_core/src/fl_ui_pages_deep.c` | `SMAT` curve/polarity badges & `8T/15G` GEN LAB indicator | 2026-12-31 |
| `P5` | `tools/sync_website_docs.py` + `site/docs_config.json` + `docs/assets/frankenlucca-studio-icon.svg` | `tools/sync_website_docs.py` + `site/docs_config.json` + `site/assets/frankenlucca-studio-icon.svg` | Website doc/asset sync automation (`9` 960×600 PNGs) & solo-authored branding icon | 2026-12-31 |
| `M1` | `firmware/src/fl_orig/seq/{aksak,polyrhythm,canon,chord_cond,symbolic_groove}_kernel.h` | `libs/fl_seq/{include/fl_v2/fl_seq_kernels.h,src/fl_seq_kernels.c}` | Relicensed to `Apache-2.0`; zero globals/heap, 0 `tessera`/`skiff` | 2026-12-31 |
| `M1` | `firmware/src/fl_orig/seq/{flpat,gen_editor}_kernel.h` | `libs/fl_seq/{include/fl_v2/fl_gen_editor.h,src/fl_gen_editor.c}` | Full `FL-PAT v2`, Xenakis Sieve, `CA1D`, `LIFE2D`, `L-SYS` & 16-sec `FORM` parser | 2026-12-31 |
| `M1` | `firmware/src/fl_orig/seq/{seq_gen_acad,seq_gen_frontier}_kernel.h` | `libs/fl_seq/src/{fl_gen_acad_ext,fl_gen_frontier_ext}.c` | Expands `fl_gen_lab` `15→25` algos (`VITER`, `PCFG`, `SCHIL`, `HAWKS`, `XENAK`, `VOSS1F`, `MAPEL`, `CHIMR`, `HILBR`, `PETRI`) | 2026-12-31 |
| `W0` | `CMakePresets.json` + `cmake/toolchains/aarch64-linux-gnu.cmake` | `CMakePresets.json` + `cmake/toolchains/aarch64-linux-gnu.cmake` | Adapted for `linux-arm64-sbc` (RPi 5 Cortex-A76 NEON + DRM/KMS+GLES3 + ALSA) & `win-msvc-release` | 2026-12-31 |
| `W0` | `examples/plugdata/*` (8 files) | `examples/plugdata/*` | 4 Heavy/PlugData `.pd` patches + 4 generated zero-libm C chips (`Apache-2.0`) | 2026-12-31 |
| `W4` | `RemoteFM1Android/native/rfmcore/RtNeuralInsert.cpp` (`MIT`) | `libs/fl_fx/src/fl_fx_nn_preamp.c` | Pure C11 1->8->1 GRU Tube/Tape preamp relicensed to `Apache-2.0`, zero heap/globals | 2027-01-01 |
| `W4` | `CLEAN_ROOM_V2` + `chowdsp_wdf` (`BSD-3`) + `signalsmith-dsp` (`MIT`) | `libs/fl_fx/src/fl_fx_{dynamics_eq,mod_time,reverb_gran,vocoder}.c` + `fl_fx_{wdf,signalsmith}_bridge.cpp` + `libs/fl_core/src/fl_send_bus.c` | Expanded FX suite `13->31` + 24-band ZDF Vocoder + 3 global Send/Return buses (zero V1 GPL) | 2027-01-01 |
| `W5` | `firmware/src/fl_orig/kernels/{additive64,bs2,grimm,grnsm}_kernel.h` | `libs/fl_engines/src/fl_engine_{add64,bs2,grimm,grnsm}.c` | 4 solo-authored kernels relicensed to `Apache-2.0` (engines `57..60`), zero globals/heap | 2027-01-01 |
| `W5` | `unleashed/mi/{stmlib,braids,plaits,rings,warps,elements,clouds}` (`MIT`) | `third_party/mi/*` + `fl_engine_mi_{braids,rings,warps}.cpp` + clean-room `fl_engine_mi_{plaits,elements}.c` | Pure MIT upstream MI modules (0 GPL hits) + engines `63..67` | 2027-01-01 |
| `W5` | `CLEAN_ROOM_V2` | `libs/fl_engines/src/fl_engine_{fm6_dx,prophet_r4}.c` + `fl_presets_bank_{p,q,r}.c` | Clean-room `FM6-DX` (32 algs + `.syx`), `PROPHET-R4` (zero GPL `p5_dsp.c`), `+220` presets (`1184->1404`) | 2027-01-01 |

## Wave W6 — Clean-Room SF2/SFZ, CC0 Sample Pack & `ROMPLER-SF` (#68)
- `libs/fl_audio_io/include/fl_v2/fl_sf2_sfz.h` — `Apache-2.0` (`CLEAN_ROOM_V2`): bounds-checked RIFF/`sfbk` SF2 & SFZ metadata API.
- `libs/fl_audio_io/src/fl_sf2_sfz.c` — `Apache-2.0` (`CLEAN_ROOM_V2`): zero-global SF2 `shdr`/`smpl`/`ibag`/`igen` + SFZ `<global>`/`<group>`/`<region>` parser.
- `libs/fl_engines/src/fl_engine_rompler_sf.c` — `Apache-2.0` (`CLEAN_ROOM_V2`): Engine #68 `ROMPLER-SF` (8 built-in multi-zone instruments, Hermite cubic interpolation, body resonator, post-`tanh` 45 Hz DC blocker).
- `assets/samples-cc0/` & `assets/soundpacks/sf2_cc0/` — `CC0-1.0` (Versilian Studios VCSL & VSCO-2-CE, Sam Gossner; verified via `ATTRIBUTION.txt`).
- `assets/fonts/InterTight[wght].ttf` & `OFL.txt` — `OFL-1.1`.
- `libs/fl_presets/src/fl_presets_bank_r.c` — 20 original `ROMPLER-SF` presets (`1404..1423`; total `1,424`).

## Wave W7 — Law #3 Native X11 GUI Backend
- `libs/fl_hal/src/fl_gui_x11.c` — `Apache-2.0` (`CLEAN_ROOM_V2`): zero-global multi-instance X11 `XCreateSimpleWindow` + `XPutImage` BGRA/RGBA blit + pointer/wheel bridge to `fl_hal_gui_callbacks_t` (selected automatically via `find_package(X11 QUIET)` in `libs/fl_hal/CMakeLists.txt`).

## Wave G1 — 72 Pattern Phrases, 4 New Engines (`69 → 73`), Deep Mod & 30-Mode ARP
- `libs/fl_seq/include/fl_v2/fl_seq_phrases.h` + `libs/fl_seq/src/fl_seq_phrases.c` + `fl_seq_phrases_data_{a,b,c}.c` — `Apache-2.0` (`ORIGINAL_SOLO_AUTHORED`, relicensed from V1 `Felucca Unleashed/firmware/src/unleashed/ul_seq_phrases.h` by sole author `cibernakaq`): 72 multi-bar phrases across 8 genres (32..128 steps), strictly engine/preset-agnostic.
- `libs/fl_engines/src/fl_engine_{wseq,slice,userdsp}.c` + `fl_engine_mi_beads.c` — `Apache-2.0` (`CLEAN_ROOM_V2`): Engines `#69 WSEQ`, `#70 SLICE`, `#71 MI-BEADS`, `#72 USER-DSP` (+80 original presets in `libs/fl_presets/src/fl_presets_bank_s.c`, total `1,504`).
- `libs/fl_dsp/src/fl_zdf_filter.c`, `libs/fl_core/include/fl_v2/fl_smat.h`, `libs/fl_core/src/fl_voice_{mgr,render}.c`, `libs/fl_core/src/fl_arp.c` — `Apache-2.0` (`CLEAN_ROOM_V2`): `LFO3`, `ENV3`, 2× 16-step Motion Lanes, audio-rate ZDF filter FM, and 30-mode ARP (`FLA3 v2` accepting `v1`).

## Wave H3 — Wotja-Inspired Live Generative Music Engine
- `libs/fl_seq/include/fl_v2/fl_gen_rules.h` + `libs/fl_seq/src/fl_gen_rules.c` — `Apache-2.0` (`CLEAN_ROOM_V2`): global mix rules, Tonnetz P/L/R transformations, Markov pitch weights, `avoid_pc_mask`, `evolve_drift`, `seed_lock`, `xorshift64*`.
- `libs/fl_seq/include/fl_v2/fl_live_gen.h` + `libs/fl_seq/src/fl_live_gen.c` — `Apache-2.0` (`CLEAN_ROOM_V2`): live generative voice roles (`FREE`/`FOLLOW_PITCH`/`FOLLOW_CHORD`/`FOLLOW_RHYTHM`), styles (`PATTERN`/`AMBIENT`/`DRONE`/`RHYTHMIC`/`REPEATER`), loop-then-mutate, 8 bar-quantized scenes.
- `libs/fl_seq/include/fl_v2/fl_text_seed.h` + `libs/fl_seq/src/fl_text_seed.c` — `Apache-2.0` (`CLEAN_ROOM_V2`): deterministic Text-to-Music + Burroughs/Eno cut-up generator.
- `libs/fl_seq/src/fl_live_gen_tlv.c` — `Apache-2.0` (`CLEAN_ROOM_V2`): compact `144 B` `FLMX` TLV + IEEE CRC-32 + Base64URL `flmix://` URI codec.
- `tests/test_live_gen_wotja.c` — `Apache-2.0` (`CLEAN_ROOM_V2`): determinism, follow rules, drift, cut-up, TLV/URI round-trip, corrupt CRC rejection.

## Wave H4 — 5 New Clean-Room Synthesis Engines (`73 → 78`, `1,504 → 1,604` Presets)
- `libs/fl_engines/src/fl_engine_voxsing.c` — `Apache-2.0` (`CLEAN_ROOM_V2`): `#73 VOXSING-G2P` (PolyBLEP glottis, 4 parallel ZDF formants, G2P syllable sequencer, choir spread).
- `libs/fl_engines/src/fl_engine_x0x_kit.c` — `Apache-2.0` (`CLEAN_ROOM_V2`): `#74 X0X-KIT` (12-piece note-mapped analog/FM drum kit with choked hats).
- `libs/fl_engines/src/fl_engine_sid8580.c` — `Apache-2.0` (`CLEAN_ROOM_V2`): `#75 SID-8580` (3-voice chiptune, 23-bit LFSR noise, ring/sync, chip arp, 8580-style ZDF filter).
- `libs/fl_engines/src/fl_engine_string_bbd.c` — `Apache-2.0` (`CLEAN_ROOM_V2`): `#76 STRING-BBD` (divide-down string/choir machine + 3-phase 120° BBD ensemble chorus).
- `libs/fl_engines/src/fl_engine_stretch_resyn.c` — `Apache-2.0` (`CLEAN_ROOM_V2`): `#77 STRETCH-RESYN` (harmonic+residual SMS time-stretch/freeze/formant-shift resynthesizer).
- `libs/fl_presets/src/fl_presets_bank_t.c` — `Apache-2.0` (`CLEAN_ROOM_V2`): 100 original calibrated factory presets (`1504..1603`, 20 per engine `#73..#77`; total `1,604`).
- `tests/test_fuzz_formats.c` — `Apache-2.0` (`CLEAN_ROOM_V2`): 1,600 deterministic malformed `.syx`/`.sf2`/`.sfz`/`.mid`/`.wasm` fuzz tests.

## v2.2.0 — Legal MIT Factory Preset Adaptation (`hugelton/Felucca-Engines`) & Core-First Cohesion
- `libs/fl_presets/src/fl_presets_bank_u.c` — `Apache-2.0` (`ADAPTED_FROM_MIT`, `hugelton/Felucca-Engines` MIT License, Copyright (c) 2026 Leo Kuroshita `@kurogedelic`, Hügelton Instruments): 37 curated presets adapted from `ANALOG` (12), `LOFI` (5), `NOISE` (4), `PHASE` (6), `TRIO` (5), and `WHEEL` (5) to V2 orthogonal engines (`VA PRO #01`, `PROPHET-R4 #62`, `DRAWBAR-R #31`, `BYTEBEAT #38`, `NOISE-PRO #43`, `PHASE-DIST #45`, `CHORD-MEM #55`, `SID-8580 #75`). The 6 engine implementations themselves are intentionally excluded as superseded by our 78 orthogonal engines. Total factory bank: `1,604 → 1,641`.
- `libs/fl_core/{include/fl_v2/fl_auto_lane.h,src/fl_auto_lane.c}` + `tests/test_motion_auto_tlv.c` — `Apache-2.0` (`CLEAN_ROOM_V2`): 64-pt BPM-synced `FL-AUTO` lane, native Motion Lanes 1–2 API, backward-compatible TLV tags `0x0010`/`0x0011`.
- `libs/fl_ui_core/src/{fl_ui_page_arp.c,fl_ui_page_livegen.c}` — `Apache-2.0` (`CLEAN_ROOM_V2`): Core-First interactive `ARP 30` and `LIVE GEN` subpages.
