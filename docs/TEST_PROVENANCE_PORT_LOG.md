# FrankenLucca V2 Core — Test & QA Tool Provenance Port Log

> **Target License:** `Apache-2.0` (`Copyright 2026 cibernakaq`)
> **Policy:** Only files verified `100% ORIGINAL_SOLO_AUTHORED` in [TEST_REUSE_INVENTORY.md](TEST_REUSE_INVENTORY.md) (`0` lines from the `110`-file upstream Red List, zero `tests/hostsim.c`, zero `felucca.c`, zero `core.h`) are ported here. Every C test targets `fl_v2/fl_core.h` directly and compiles cleanly under MSVC `/W4 /WX` and GCC/Clang `-Wall -Wextra -Wpedantic -Werror`.

## Ported `QA-1` Core Tests & Quality Gates

| Tier | V1 Path (`Felucca Unleashed/`) | V2 Path (`FrankenLucca V2/`) | Decoupling Notes | Date |
|---|---|---|---|---|
| `QA-1` | `tests/test_engine_clarity_distortion_qa.c` | `tests/test_engine_clarity_distortion_qa.c` | Clean `fl_core_t*` harness, all `56` engines, RMS/TP/DC/NaN/SFDR + `--json` dump | 2026-12-31 |
| `QA-1` | `tests/test_preset_diversity_matrix.c` | `tests/test_preset_diversity_matrix.c` | Clean `fl_core_t*` + `fl_preset_*`, 20-dim MFCC diversity across `56` engines (`112` presets) | 2026-12-31 |
| `QA-1` | `tests/test_dsp_cpu_bench.c` | `tests/test_dsp_cpu_bench.c` | Portable C11 `timespec_get` 4-voice RT CPU% benchmark across all `56` engines | 2026-12-31 |
| `QA-1` | `tools/audit_audio_clarity.py` | `tools/audit_audio_clarity.py` | Validates JSON clarity report (DC/peak/RMS/SFDR) across all `56` engines | 2026-12-31 |
| `QA-1` | `tools/diff_engine_audio_qa.py` | `tools/diff_engine_audio_qa.py` | Baseline vs candidate regression diff (RMS `-3 dB`, SFDR `-4 dB`, DC/clip flags) | 2026-12-31 |
| `QA-1` | `tools/run_qa.py` | `tools/run_qa.py` | Unified Core V2 QA orchestrator (`audit_zero_gpl` + `ctest` + `clarity` audit) | 2026-12-31 |
| `QA-2` | `tests/test_env_lfo_mod_exhaustive.c` | `tests/test_env_lfo_mod_exhaustive.c` | DAHDSR Hold+curves, 8 LFO shapes+BPM sync, SMAT 40 curves/polarity/bypass | 2026-12-31 |
| `QA-2` | `tests/test_seq_all3_groups_exhaustive.c` + `test_seq_master_battery_qa.c` | `tests/test_seq_master_battery_qa.c` | 8T, 15 GEN LAB algos, 17 trig conds, FLS2 v3 round-trip | 2026-12-31 |
| `QA-2` | `tests/test_midi_file_smf.c` | `tests/test_midi_file_smf.c` | SMF Type 0/1 export, load, loop, tempo scale, seek, RT dispatch | 2026-12-31 |
| `QA-2` | `tests/test_fx_all50_exhaustive.c` | `tests/test_fx_all_v2_exhaustive.c` | All 13 V2 FX types at extreme bounds + reset isolation | 2026-12-31 |
| `QA-2` | `tests/test_stress_chirps.c` + `test_p5_noclick_release.c` | `tests/test_stress_chirps_noclick.c` | 57-engine chirp/sweep finite & release de-click | 2026-12-31 |
| `QA-2` | `tests/test_multicore_voice_safety.c` + `test_mc_posix_tsan.c` | `tests/test_multicore_mc_posix.c` | 4-instance concurrent isolation & NPU seqlock safety | 2026-12-31 |
| `QA-2` | `tests/test_speech_engine_qa.c` | `tests/test_speech_engine_qa.c` | VOX PRO, LYRIC-VOX (6-formant+Sundberg), LPC-BEND, VOSIM-FOF | 2026-12-31 |
| `QA-2` | `tools/audit_provenance.py` | `tools/audit_provenance.py` | SPDX header provenance verifier across Core V2 | 2026-12-31 |
| `QA-2` | `tools/audit_static_invariants.py` | `tools/audit_static_invariants.py` | Clean-room modularity (`#include *.c` & TU LOC) audit | 2026-12-31 |
| `P2` | `daw/tests/test_daw_plugins.c` | `tests/test_daw_plugins.c` | Clean-room `fl_daw_gui_ctx` + `fl_ui_core` 16:10 frame test | 2026-12-31 |
| `P2` | `tests/test_userdsp_3abi.cpp` | `tests/test_userdsp_3abi.cpp` | `fl_dsp_common.h` zero-libm math & safety bounds test | 2026-12-31 |
| `QA-3` | `tests/test_engines_*.c` (consolidated clean-room harness) | `tests/test_engines_qa3_regression.c` | All 57 non-Red-List engines + Dual-Engine Morph + Mutate/Undo/A-B + 8-track scaling | 2026-12-31 |
| `QA-3` | `tools/calibrate_preset_loudness.py` | `tools/calibrate_preset_loudness.py` | ITU-R BS.1770-4 loudness trim calculator & audit wrapper | 2026-12-31 |
| `M5` | `tests/` clean-room harness | `tests/test_seq_live_polymetric.c` | All 9 ported seq kernels, 25 GEN LAB algos, live modes & FLS2 v4 round-trip | 2026-12-31 |
| `M5` | `tests/` clean-room harness | `tests/test_macro_arranger.c` | Macro Arranger WORK/FORM 7 forms, blueprint, RT, 1024-step, SMF & FLA2 TLV | 2026-12-31 |
| `W2` | `CLEAN_ROOM_V2` | `tests/test_audio_io_decoders.c` | WAV/MP3/FLAC/OGG detect, PCM16 encode/decode round-trip, corrupt guards | 2027-01-01 |
| `W3` | `CLEAN_ROOM_V2` | `tests/test_mod_arp_w3.c` | MSEG16+BPM sync, LFO adv, SlopeGen quad, SMAT asymmetric slew, ARP 8-mode+FLA3 | 2027-01-01 |
| `W4` | `CLEAN_ROOM_V2` | `tests/test_fx_sends_vocoder_w4.c` | 31 FX types, 24B Vocoder ext mod, WDF/NN/Stretch bridges, 3 Send buses + SMAT SEND1 | 2027-01-01 |
| `W5` | `CLEAN_ROOM_V2` | `tests/test_engines_w5_expansion.c` | 11 new engines (57..67) RMS/peak/DC/multi-instance + DX7 128/155/4104B .syx parser | 2027-01-01 |

## Wave W6 — `ROMPLER-SF`, CC0 WAV, SF2/SFZ & Fuzz QA
- `tests/test_rompler_sf2_sfz_w6.c` — `Apache-2.0` (`CLEAN_ROOM_V2`): real CC0 WAV decode, `GrandPiano.sf2` load, `GrandPiano.sfz` parse, 8-zone `ROMPLER-SF` RMS/DC/peak audit, `69` engines / `1,424` presets check.
- `tests/test_fuzz_parsers.c` — extended with `fl_sf2_load_memory()` (`RIFF/sfbk`) & `fl_sfz_parse_text()` adversarial fuzzing.

## Wave P3-A (`v2.8.0`) — End-to-End Wiring & Ported Solo-Authored QA Tests
- `tests/test_v28_e2e_wiring.c` — `Apache-2.0` (`CLEAN_ROOM_V2`): end-to-end integration test for `fl_deep_parity` (`0x0018`), `fl_organic_mod` (`0x0019`), `fl_architect` + `fl_gen_pro` 54 (`0x001A`), `fl_scene_matrix` `8×8` (`0x001B`), `fl_core_eval_synth_dsl`, `RTNeural` silence DC `= 0`, and `STRETCH-RESYN`.
- `tests/test_pitch_monotonicity_qa.c` — `Apache-2.0` (`ORIGINAL_SOLO_AUTHORED`, adapted from V1 `tests/test_pitch_monotonicity_qa.c`).
- `tests/test_reverb_hall_vs_shimmer.c` — `Apache-2.0` (`ORIGINAL_SOLO_AUTHORED`, adapted from V1 `tests/test_reverb_hall_vs_shimmer.c`).
- `tests/test_all_engines_melody_poly_audit.c` — `Apache-2.0` (`ORIGINAL_SOLO_AUTHORED`, adapted from V1 `tests/test_all_engines_melody_poly_audit.c`) covering all `79` registered engines.
