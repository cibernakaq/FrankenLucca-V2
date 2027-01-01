# Core V2 Test & QA Tooling Reuse Inventory (from V1 `Felucca Unleashed`)

> **SPDX / Target License:** `Apache-2.0` (`Copyright 2026 cibernakaq`)
> **Verified Baseline:** `Felucca Unleashed` `HEAD` (`v5.70` LTS) vs. `upstream/main` via `git log` authorship audit.
> **Rule:** Only files verified as `100% ORIGINAL_SOLO_AUTHORED` by `cibernakaq` (`0` upstream/third-party commits) may be decoupled and relicensed to `Apache-2.0` inside `FrankenLucca V2`.

## 1. Executive Summary

| Bucket | Files | LOC | Policy in `FrankenLucca V2` |
|---|---:|---:|---|
| **Solo-authored `tests/` + `tools/`** (`QA-1`, `QA-2`, `QA-3`) | **`167`** | **`80,448`** | **ELIGIBLE** — strip V1 harness includes (`hostsim.c`/`felucca.c`/`core.h`) & relicense to `Apache-2.0` |
| **Inherited upstream `Felucca` GPL-3.0-only** | **`110`** | **`52,483`** | **STRICT RED LIST — NEVER COPY OR TRANSLATE** (incl. `tests/hostsim.c`!) |

## 2. Prioritized Porting Tiers

- **Tier `QA-1` (Audio Quality & Objective Gates):** `master_qc.c` (`BS.1770-4` Dual-Regime), `test_preset_diversity_matrix.c` (20-dim MFCC), `test_engine_clarity_distortion_qa.c` (SFDR/THD/IMD), `test_dsp_cpu_bench.c`, `audit_audio_clarity.py`, `diff_engine_audio_qa.py`, `run_qa.py`.
- **Tier `QA-2` (Sanitizers, SIMD, Fuzzing & Core Subsystems):** `test_fl_orig_kernels_standalone.c`, `test_fl_simd_unit.c`, `test_mc_posix_tsan.c`, `test_parsers_fuzz_asan.c`, `test_userdsp_3abi.cpp`, `test_midi_file_smf.c`, `test_env_lfo_mod_exhaustive.c`, `test_seq_all3_groups_exhaustive.c`, `test_seq_master_battery_qa.c`, `test_fx_all50_exhaustive.c`, `test_stress_chirps.c`, `test_speech_engine_qa.c`, etc.
- **Tier `QA-3` (Remaining Feature QA & Docs/Website Tooling):** all remaining solo-authored `tests/*` and `tools/*` (`sync_website_docs.py`, `dsp2felucca.py`, `render_manual_screens.py`, etc.).

## 3. Complete Table — All Eligible Solo-Authored V1 Core Tests & Tools

Harness coupling counts indicate occurrences of legacy V1 files (`hostsim.c`, `felucca.c`, `core.h`) that **MUST be removed** and replaced with `fl_v2/fl_core.h`.

| Tier | V1 Path (`Felucca Unleashed/`) | LOC | `hostsim.c` | `felucca.c` | `core.h` |
|---|---|---:|---:|---:|---:|
| `QA-1` | `tools/run_qa.py` | 849 | 0 | 0 | 0 |
| `QA-1` | `tests/test_engine_clarity_distortion_qa.c` | 527 | 0 | 0 | 1 |
| `QA-1` | `tests/test_preset_diversity_matrix.c` | 406 | 0 | 0 | 1 |
| `QA-1` | `tests/test_dsp_cpu_bench.c` | 399 | 0 | 0 | 1 |
| `QA-1` | `tools/audit_audio_clarity.py` | 147 | 0 | 0 | 0 |
| `QA-1` | `tools/diff_engine_audio_qa.py` | 136 | 0 | 0 | 0 |
| `QA-2` | `tests/test_env_lfo_mod_exhaustive.c` | 1542 | 0 | 0 | 1 |
| `QA-2` | `tests/test_fl_orig_kernels_standalone.c` | 1418 | 0 | 0 | 1 |
| `QA-2` | `tests/test_seq_all3_groups_exhaustive.c` | 1363 | 0 | 0 | 1 |
| `QA-2` | `tests/test_midi_file_smf.c` | 1136 | 0 | 0 | 1 |
| `QA-2` | `tests/test_fx_all50_exhaustive.c` | 1110 | 0 | 0 | 1 |
| `QA-2` | `tests/test_vocoder_decoders_w3.c` | 1090 | 0 | 0 | 1 |
| `QA-2` | `tests/test_linear_midi_engine.c` | 1029 | 0 | 0 | 0 |
| `QA-2` | `tests/test_userdsp_3abi.cpp` | 936 | 0 | 0 | 0 |
| `QA-2` | `tests/test_stress_chirps.c` | 910 | 0 | 0 | 1 |
| `QA-2` | `tests/test_speech_engine_qa.c` | 824 | 0 | 0 | 1 |
| `QA-2` | `tests/test_seq_master_battery_qa.c` | 792 | 0 | 0 | 1 |
| `QA-2` | `tests/test_multicore_voice_safety.c` | 466 | 0 | 0 | 1 |
| `QA-2` | `tests/test_p5_noclick_release.c` | 432 | 0 | 0 | 1 |
| `QA-2` | `tests/test_all_fx_qa.c` | 347 | 0 | 0 | 1 |
| `QA-2` | `tests/test_parsers_fuzz_asan.c` | 321 | 0 | 0 | 1 |
| `QA-2` | `tests/test_fl_simd_unit.c` | 180 | 0 | 0 | 0 |
| `QA-2` | `tests/test_stress_bench_unit.c` | 169 | 0 | 0 | 1 |
| `QA-2` | `tests/test_parallel_perf_qa.c` | 159 | 0 | 0 | 1 |
| `QA-2` | `tests/test_mc_posix_tsan.c` | 117 | 0 | 0 | 0 |
| `QA-3` | `tools/dsp2felucca.py` | 1596 | 0 | 0 | 0 |
| `QA-3` | `tests/test_v525_anti_whine_poly_qa.c` | 958 | 0 | 0 | 1 |
| `QA-3` | `tests/test_surge_v2_fxp_parity.c` | 950 | 0 | 0 | 1 |
| `QA-3` | `tests/test_fauna_expanded.c` | 901 | 0 | 0 | 1 |
| `QA-3` | `tools/render_manual_screens.py` | 888 | 0 | 0 | 0 |
| `QA-3` | `tools/sync_website_docs.py` | 840 | 0 | 0 | 0 |
| `QA-3` | `tests/test_v100_ui_480_fx_arp.c` | 836 | 0 | 0 | 1 |
| `QA-3` | `tests/test_vapro_trivco.c` | 789 | 0 | 0 | 1 |
| `QA-3` | `tests/test_batch3_dsp_rescues.c` | 786 | 0 | 0 | 1 |
| `QA-3` | `tests/test_lote3_sfz_smat.c` | 781 | 0 | 0 | 1 |
| `QA-3` | `tests/test_v090_fauna_op118.c` | 760 | 0 | 0 | 2 |
| `QA-3` | `tests/test_genlab_theory_suite.c` | 756 | 0 | 0 | 1 |
| `QA-3` | `tests/test_lote1_telemetry_compare.c` | 754 | 0 | 0 | 1 |
| `QA-3` | `tests/test_lote1_v080_route_reset.c` | 754 | 0 | 0 | 1 |
| `QA-3` | `tests/test_vapro_unit.c` | 733 | 0 | 0 | 1 |
| `QA-3` | `tests/test_tape_motion_unit.c` | 728 | 0 | 0 | 1 |
| `QA-3` | `tests/test_audio_quality_master_qc.c` | 720 | 0 | 0 | 1 |
| `QA-3` | `tests/test_smart_mutate.c` | 718 | 0 | 0 | 1 |
| `QA-3` | `tests/test_lote0_hotfixes.c` | 713 | 0 | 0 | 1 |
| `QA-3` | `tests/test_collide_nl_unit.c` | 712 | 0 | 0 | 1 |
| `QA-3` | `tools/sync_github_about.py` | 705 | 0 | 0 | 3 |
| `QA-3` | `tests/test_all_engines_melody_poly_audit.c` | 701 | 0 | 0 | 1 |
| `QA-3` | `tests/test_f12_ulp3_roundtrip.c` | 697 | 0 | 0 | 1 |
| `QA-3` | `tests/test_waypoints_unit.c` | 697 | 0 | 0 | 1 |
| `QA-3` | `tests/test_v530_moog_modular_qa.c` | 692 | 0 | 0 | 1 |
| `QA-3` | `tests/test_seq_academic_and_bugs_qa.c` | 690 | 0 | 0 | 1 |
| `QA-3` | `tests/test_v100_serum2_dsp.c` | 687 | 0 | 0 | 2 |
| `QA-3` | `tests/test_batch1_core_fixes.c` | 686 | 0 | 0 | 1 |
| `QA-3` | `tests/test_track_f_integration.c` | 683 | 0 | 0 | 2 |
| `QA-3` | `tests/test_wave7_wavelet_rave.c` | 673 | 0 | 0 | 1 |
| `QA-3` | `tests/test_sequencer_exhaustive_qa.c` | 672 | 0 | 0 | 1 |
| `QA-3` | `tests/test_voxpro_v2.c` | 666 | 0 | 0 | 1 |
| `QA-3` | `tests/test_hyper8_dahdsr.c` | 658 | 0 | 0 | 1 |
| `QA-3` | `tests/test_nlock_v2.c` | 658 | 0 | 0 | 1 |
| `QA-3` | `tools/pack_soundfont_pack.py` | 657 | 0 | 0 | 0 |
| `QA-3` | `tests/test_seeds_unit.c` | 656 | 0 | 0 | 1 |
| `QA-3` | `tests/test_hyper8_v2.c` | 641 | 0 | 0 | 1 |
| `QA-3` | `tests/test_drone_poly_squeal.c` | 637 | 0 | 0 | 1 |
| `QA-3` | `tests/test_surge_wheel_declick.c` | 635 | 0 | 0 | 1 |
| `QA-3` | `tests/test_swarm_3d_unit.c` | 626 | 0 | 0 | 1 |
| `QA-3` | `tests/test_tapetron_unit.c` | 624 | 0 | 0 | 1 |
| `QA-3` | `tests/test_sample_sf2_pro.c` | 622 | 0 | 0 | 1 |
| `QA-3` | `tests/test_lote2_workstation_crv.c` | 609 | 0 | 0 | 1 |
| `QA-3` | `tests/test_lote5_5c.c` | 608 | 0 | 0 | 1 |
| `QA-3` | `tests/test_lote5_cfw_engines.c` | 607 | 0 | 0 | 1 |
| `QA-3` | `tests/test_lote5_5a_unit.c` | 582 | 0 | 0 | 1 |
| `QA-3` | `tests/test_wave6_brass_subharm.c` | 580 | 0 | 0 | 1 |
| `QA-3` | `tests/test_vitalis_unit.c` | 576 | 0 | 0 | 1 |
| `QA-3` | `tests/test_wave5_wind_bow_unit.c` | 571 | 0 | 0 | 1 |
| `QA-3` | `tests/test_ntrk8_scaling.c` | 565 | 0 | 0 | 1 |
| `QA-3` | `tests/test_batch3_fauna_world_octstack.c` | 560 | 0 | 0 | 1 |
| `QA-3` | `tests/test_lote2_fx_ui_480.c` | 555 | 0 | 0 | 1 |
| `QA-3` | `tests/test_v549_flagship_qa.c` | 549 | 0 | 0 | 1 |
| `QA-3` | `tests/test_wave6_gendyn_cheby.c` | 547 | 0 | 0 | 1 |
| `QA-3` | `tests/test_nstep1024_arp_copy.c` | 546 | 0 | 0 | 1 |
| `QA-3` | `tests/test_v539_targeted_fixes_qa.c` | 540 | 0 | 0 | 1 |
| `QA-3` | `tests/test_wave7_pvoc_plate2d.c` | 538 | 0 | 0 | 1 |
| `QA-3` | `tools/gen_preset_rigs.py` | 537 | 0 | 0 | 0 |
| `QA-3` | `tests/test_plate2d_phasevoc_note_switch.c` | 534 | 0 | 0 | 1 |
| `QA-3` | `tests/test_lk_mk4_core_hooks.c` | 531 | 0 | 0 | 1 |
| `QA-3` | `tests/test_ocarina_phys2.c` | 520 | 0 | 0 | 1 |
| `QA-3` | `tests/test_wave5_textura_unit.c` | 516 | 0 | 0 | 1 |
| `QA-3` | `tests/test_dsp2felucca_midi_abis.py` | 508 | 0 | 2 | 0 |
| `QA-3` | `tests/test_ulp2_universal_browser.c` | 507 | 0 | 0 | 1 |
| `QA-3` | `tests/test_v554_f12_seq_integrity.c` | 500 | 0 | 0 | 1 |
| `QA-3` | `tests/test_float32_bus_parity.c` | 495 | 0 | 0 | 1 |
| `QA-3` | `tests/test_all69_preset_distinctness.c` | 494 | 0 | 0 | 1 |
| `QA-3` | `tests/test_fm6_all118_clean.c` | 475 | 0 | 0 | 1 |
| `QA-3` | `tests/test_batch3_consolidation_aliases.c` | 466 | 0 | 0 | 1 |
| `QA-3` | `tools/build_web_emu.py` | 462 | 0 | 1 | 0 |
| `QA-3` | `tests/test_all64_rms_audit.c` | 458 | 0 | 0 | 1 |
| `QA-3` | `tests/test_wave6_glisson_lpc_bytebeat.c` | 456 | 0 | 0 | 1 |
| `QA-3` | `tests/test_dsp_aliasing_upgrade.c` | 455 | 0 | 0 | 1 |
| `QA-3` | `tests/test_vocal_academic_qa.c` | 453 | 0 | 0 | 1 |
| `QA-3` | `tests/test_all69_noclick_poly_seq.c` | 451 | 0 | 0 | 1 |
| `QA-3` | `tests/test_v554_fx_smat_sss_stability.c` | 446 | 0 | 0 | 1 |
| `QA-3` | `tools/check_versions.py` | 440 | 0 | 7 | 0 |
| `QA-3` | `tools/render_fb800.c` | 438 | 0 | 0 | 0 |
| `QA-3` | `tests/test_lote22_noisepro.c` | 435 | 0 | 0 | 2 |
| `QA-3` | `tests/test_geno_evolve_qa.c` | 432 | 0 | 0 | 1 |
| `QA-3` | `tests/test_unified_gen_architect_qa.c` | 431 | 0 | 0 | 1 |
| `QA-3` | `tests/test_fx_env_lfo_arp_exhaustive_qa.c` | 418 | 0 | 0 | 1 |
| `QA-3` | `tools/forge_packs/tflite_fb_builder.py` | 409 | 0 | 0 | 0 |
| `QA-3` | `tests/test_frontier_v2_genopatch.c` | 405 | 0 | 0 | 1 |
| `QA-3` | `tests/test_wave5_tzfm_unit.c` | 400 | 0 | 0 | 1 |
| `QA-3` | `tools/render_fb480.c` | 400 | 0 | 0 | 0 |
| `QA-3` | `tools/audit_static_invariants.py` | 399 | 0 | 0 | 4 |
| `QA-3` | `tests/test_pitch_monotonicity_qa.c` | 397 | 0 | 0 | 1 |
| `QA-3` | `tests/test_v547_lcd_bridges_qa.c` | 380 | 0 | 0 | 1 |
| `QA-3` | `tests/test_reverb_hall_vs_shimmer.c` | 373 | 0 | 0 | 1 |
| `QA-3` | `tests/test_wave5_engines.c` | 371 | 0 | 0 | 1 |
| `QA-3` | `tests/test_v230_ui_engines.c` | 366 | 0 | 0 | 1 |
| `QA-3` | `tests/test_v548_parity_qa.c` | 350 | 0 | 0 | 1 |
| `QA-3` | `tools/gen_vitalis_ext_wt.py` | 333 | 0 | 0 | 0 |
| `QA-3` | `tests/test_modwheel_default.c` | 332 | 0 | 0 | 1 |
| `QA-3` | `tools/build_preset_taxonomy.py` | 306 | 0 | 0 | 0 |
| `QA-3` | `tools/publish_releases.py` | 306 | 0 | 0 | 0 |
| `QA-3` | `tests/test_midi_lib_qa.c` | 298 | 0 | 0 | 1 |
| `QA-3` | `tests/test_microtonal_sethares_spfrz_qa.c` | 274 | 0 | 0 | 1 |
| `QA-3` | `tests/test_string_artic_qa.c` | 263 | 0 | 0 | 1 |
| `QA-3` | `tests/test_cross_morph_qa.c` | 260 | 0 | 0 | 1 |
| `QA-3` | `tests/test_dsl_qa.c` | 245 | 0 | 0 | 1 |
| `QA-3` | `tests/test_v547_forge_autoload_qa.c` | 236 | 0 | 0 | 1 |
| `QA-3` | `tools/calibrate_preset_loudness.py` | 230 | 0 | 0 | 0 |
| `QA-3` | `tests/test_real_instrument_realism_qa.c` | 222 | 0 | 0 | 1 |
| `QA-3` | `tests/test_electro_charango_genres_qa.c` | 213 | 0 | 0 | 1 |
| `QA-3` | `tests/test_hiphop_beatmaking_qa.c` | 199 | 0 | 0 | 1 |
| `QA-3` | `tests/dsp_examples/fl_dsp_common.h` | 197 | 0 | 0 | 0 |
| `QA-3` | `tests/test_ola5_spatial_fem_qa.c` | 196 | 0 | 0 | 0 |
| `QA-3` | `tools/export_factory_catalog.c` | 187 | 0 | 0 | 1 |
| `QA-3` | `tools/forge_packs/build_p7_symbolic_pack.py` | 180 | 0 | 0 | 0 |
| `QA-3` | `tests/test_faust_examples_wasm3.cpp` | 171 | 0 | 0 | 0 |
| `QA-3` | `tools/audit_provenance.py` | 164 | 0 | 0 | 0 |
| `QA-3` | `tests/test_p7_symbolic_groove_pack.py` | 152 | 0 | 0 | 0 |
| `QA-3` | `tests/test_ola4_dsp_qa.c` | 151 | 0 | 0 | 0 |
| `QA-3` | `tests/dsp_examples/rooster_crow.c` | 131 | 0 | 0 | 0 |
| `QA-3` | `tests/test_fl_auto_vm_qa.c` | 125 | 0 | 0 | 0 |
| `QA-3` | `tools/forge_packs/verify_forge_pack.py` | 124 | 0 | 0 | 0 |
| `QA-3` | `tools/forge_packs/build_p6_singing_pack.py` | 118 | 0 | 0 | 0 |
| `QA-3` | `tests/dsp_examples/bubbling_stream.c` | 116 | 0 | 0 | 0 |
| `QA-3` | `tools/forge_packs/build_p5_microflow_pack.py` | 115 | 0 | 0 | 0 |
| `QA-3` | `tests/dsp_examples/thunder_lightning.c` | 107 | 0 | 0 | 0 |
| `QA-3` | `tools/pack_native_bundle.py` | 105 | 0 | 0 | 0 |
| `QA-3` | `tests/dsp_examples/child_giggle.c` | 101 | 0 | 0 | 0 |
| `QA-3` | `tests/dsp_examples/wood_knock_modal.c` | 99 | 0 | 0 | 0 |
| `QA-3` | `tests/dsp_examples/glass_shatter_shards.c` | 98 | 0 | 0 | 0 |
| `QA-3` | `tools/pack_data_pack.py` | 98 | 0 | 0 | 0 |
| `QA-3` | `tests/test_p0_hardening_unit.c` | 97 | 0 | 0 | 0 |
| `QA-3` | `tests/dsp_examples/exhausted_panting.c` | 95 | 0 | 0 | 0 |
| `QA-3` | `tests/dsp_examples/tin_roof_rain.c` | 93 | 0 | 0 | 0 |
| `QA-3` | `tests/dsp_examples/dog_whimper.c` | 92 | 0 | 0 | 0 |
| `QA-3` | `tests/dsp_examples/creaking_door.c` | 89 | 0 | 0 | 0 |
| `QA-3` | `tests/dsp_examples/leaf_wind_aero.c` | 89 | 0 | 0 | 0 |
| `QA-3` | `tools/build_faust_examples.mjs` | 87 | 0 | 0 | 0 |
| `QA-3` | `tools/forge_packs/build_p4_mosaic_pack.py` | 87 | 0 | 0 | 0 |
| `QA-3` | `tests/dsp_examples/chalkboard_nails.c` | 81 | 0 | 0 | 0 |
| `QA-3` | `tools/gen_factory_catalog.py` | 77 | 0 | 0 | 0 |
| `QA-3` | `tools/audit_speech_intelligibility.py` | 74 | 0 | 0 | 0 |
| `QA-3` | `tools/eval_instrument_realism.py` | 74 | 0 | 0 | 0 |
| `QA-3` | `tests/test_add512_qa.c` | 69 | 0 | 0 | 0 |
| `QA-3` | `tests/test_dsp2felucca.py` | 56 | 0 | 0 | 0 |
| `QA-3` | `tools/forge_packs/build_probe_int8.py` | 54 | 0 | 0 | 0 |

## 4. Strict Red List — Inherited Upstream `Felucca` GPL-3.0-only Files (NEVER COPY)

> **CRITICAL:** `tests/hostsim.c` is inherited upstream `GPL-3.0-only`. Write/use a clean `fl_v2` CMake test harness calling `fl_core_create()` / `fl_core_process()` directly.

| V1 Path (`Felucca Unleashed/`) | LOC | Provenance |
|---|---:|---|
| `tests/ui_test.c` | 10136 | `UPSTREAM` |
| `tests/ui_render.c` | 2566 | `UPSTREAM` |
| `tests/perform_test.c` | 1690 | `UPSTREAM` |
| `tests/drum_test.c` | 1395 | `UPSTREAM` |
| `tests/editor_test.c` | 1356 | `UPSTREAM` |
| `tests/regress.c` | 1313 | `UPSTREAM` |
| `tests/input_test.c` | 1145 | `UPSTREAM` |
| `tests/reverb_test.c` | 1001 | `UPSTREAM` |
| `tests/midi_control_test.c` | 992 | `UPSTREAM` |
| `tests/hostsim.c` | 964 | `UPSTREAM` |
| `tests/sound14_test.c` | 921 | `UPSTREAM` |
| `tests/slice_test.c` | 866 | `UPSTREAM` |
| `tests/motion_test.c` | 844 | `UPSTREAM` |
| `tests/uac_test.c` | 800 | `UPSTREAM` |
| `tests/fun10_test.c` | 771 | `UPSTREAM` |
| `tests/persistence_test.c` | 730 | `UPSTREAM` |
| `tests/seq155_test.c` | 718 | `UPSTREAM` |
| `tests/fm6_test.c` | 702 | `UPSTREAM` |
| `tests/project_test.c` | 690 | `UPSTREAM` |
| `tests/sound15_test.c` | 657 | `UPSTREAM` |
| `tests/mod_test.c` | 637 | `UPSTREAM` |
| `tests/run_tests.sh` | 592 | `UPSTREAM` |
| `tests/fm6bank_test.c` | 575 | `UPSTREAM` |
| `tests/insert_test.c` | 571 | `UPSTREAM` |
| `tests/fold155_test.c` | 523 | `UPSTREAM` |
| `tests/click_test.c` | 521 | `UPSTREAM` |
| `tests/scale_test.c` | 519 | `UPSTREAM` |
| `tools/gen_panel_diagram.py` | 518 | `UPSTREAM` |
| `tests/ui155_test.c` | 502 | `UPSTREAM` |
| `tools/gen_samples.py` | 502 | `UPSTREAM` |
| `tools/fm1_install.py` | 486 | `UPSTREAM` |
| `tests/adpcm_test.c` | 477 | `UPSTREAM` |
| `tools/build.py` | 468 | `UPSTREAM` |
| `tests/noise_test.c` | 461 | `UPSTREAM` |
| `tests/usb_desc_test.c` | 441 | `UPSTREAM` |
| `tests/v156_test.c` | 430 | `UPSTREAM` |
| `tests/backup_test.c` | 425 | `UPSTREAM` |
| `tests/upreset_test.c` | 415 | `UPSTREAM` |
| `tests/fm4_test.c` | 406 | `UPSTREAM` |
| `tests/phys_test.c` | 402 | `UPSTREAM` |
| `tests/slicer_test.c` | 387 | `UPSTREAM` |
| `tests/settings_test.c` | 378 | `UPSTREAM` |
| `tests/ratchet_test.c` | 366 | `UPSTREAM` |
| `tests/fm6_eff_test.c` | 358 | `UPSTREAM` |
| `tests/detail_test.c` | 355 | `UPSTREAM` |
| `tests/chord_test.c` | 326 | `UPSTREAM` |
| `tests/phys_ref.cpp` | 324 | `UPSTREAM` |
| `tests/install_test.py` | 319 | `UPSTREAM` |
| `tests/v16_test.c` | 314 | `UPSTREAM` |
| `tools/gen_aa_icons.py` | 309 | `UPSTREAM` |
| `tests/drumfuzz_test.c` | 308 | `UPSTREAM` |
| `tests/target_budget_test.py` | 301 | `UPSTREAM` |
| `tools/sampleio.py` | 295 | `UPSTREAM` |
| `tests/fm4_div0_test.c` | 290 | `UPSTREAM` |
| `tests/audio_test.c` | 286 | `UPSTREAM` |
| `tools/gen_aa_font.py` | 273 | `UPSTREAM` |
| `tests/sysex_dispatch_test.py` | 272 | `UPSTREAM` |
| `tools/gen_ui_palettes.py` | 268 | `UPSTREAM` |
| `tests/sample_test.c` | 265 | `UPSTREAM` |
| `tests/step15_test.c` | 261 | `UPSTREAM` |
| `tests/ota_test.c` | 260 | `UPSTREAM` |
| `tests/descdump.c` | 245 | `UPSTREAM` |
| `tests/ldr_test.c` | 245 | `UPSTREAM` |
| `tools/fm1pkg_make.py` | 223 | `UPSTREAM` |
| `tests/storage_test.c` | 207 | `UPSTREAM` |
| `tests/text_spacing_test.py` | 207 | `UPSTREAM` |
| `tools/gen_waves.py` | 201 | `UPSTREAM` |
| `tests/target_budget.py` | 193 | `UPSTREAM` |
| `tests/speaker_test.c` | 187 | `UPSTREAM` |
| `tests/uart_dma_test.c` | 184 | `UPSTREAM` |
| `tests/dualcore_test.c` | 183 | `UPSTREAM` |
| `tools/aa_raster.py` | 180 | `UPSTREAM` |
| `tests/timer5_midi_test.c` | 179 | `UPSTREAM` |
| `tests/theme_test.c` | 174 | `UPSTREAM` |
| `tests/swing_test.c` | 173 | `UPSTREAM` |
| `tools/gen_adpcm.py` | 173 | `UPSTREAM` |
| `tests/text_ref_test.c` | 166 | `UPSTREAM` |
| `tests/midi_uart_test.c` | 154 | `UPSTREAM` |
| `tools/fm1_sample_upload.py` | 154 | `UPSTREAM` |
| `tools/gen_fm6_patches.py` | 151 | `UPSTREAM` |
| `tools/gen_aa_keycaps.py` | 147 | `UPSTREAM` |
| `tests/union_test.c` | 143 | `UPSTREAM` |
| `tests/robust_test.c` | 139 | `UPSTREAM` |
| `tests/midi_drift_test.c` | 119 | `UPSTREAM` |
| `tools/fetch_cc0.py` | 105 | `UPSTREAM` |
| `tools/gen_tables.py` | 105 | `UPSTREAM` |
| `tests/fm1pkg_test.py` | 94 | `UPSTREAM` |
| `tests/step_play_test.c` | 94 | `UPSTREAM` |
| `tests/adpcm_ref.cpp` | 91 | `UPSTREAM` |
| `tools/size_fns.py` | 91 | `UPSTREAM` |
| `tests/c1_host.h` | 88 | `UPSTREAM` |
| `tests/old_pack.h` | 84 | `UPSTREAM` |
| `tools/lz4blk.py` | 82 | `UPSTREAM` |
| `tests/ui_render.py` | 72 | `UPSTREAM` |
| `tools/gen_uac_fir.py` | 72 | `UPSTREAM` |
| `tests/adpcm_cases.h` | 68 | `UPSTREAM` |
| `tests/usb_desc_v10.h` | 66 | `UPSTREAM` |
| `tools/uac_tone_check.py` | 66 | `UPSTREAM` |
| `tests/fuzz_smp.c` | 63 | `UPSTREAM` |
| `tests/phys_fixed.c` | 62 | `UPSTREAM` |
| `tests/song_probe.h` | 59 | `UPSTREAM` |
| `tests/slice_loop.py` | 54 | `UPSTREAM` |
| `tests/fuzz_ed.c` | 53 | `UPSTREAM` |
| `tests/trio_retrig_test.c` | 52 | `UPSTREAM` |
| `tests/fuzz_proj.c` | 48 | `UPSTREAM` |
| `tests/signed_audio_scaling_test.c` | 48 | `UPSTREAM` |
| `tests/digital_test.c` | 45 | `UPSTREAM` |
| `tests/phys_signed_test.c` | 22 | `UPSTREAM` |
| `tests/pitch.py` | 17 | `UPSTREAM` |
| `tools/get_toolchain.sh` | 12 | `UPSTREAM` |

## 5. Mandatory Clean-Room Porting Checklist (Per File)

1. Confirm the file is listed in Section 3 (NOT Section 4) and contains no copied code from `hostsim.c` or other Red-List files.
2. Remove all `#include "hostsim.c"`, `#include "felucca.c"`, and `core.h` references; target `fl_v2/fl_core.h` (`fl_core_t*` multi-instance API).
3. Add clean license header in the first 5 lines:
   - C/C++: `/* SPDX-License-Identifier: Apache-2.0 */` and `/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq) */`
   - Python: `# SPDX-License-Identifier: Apache-2.0` and `# FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq)`
4. Compile cleanly under `/W4 /WX` (MSVC) and `-Wall -Wextra -Wpedantic -Werror` (GCC/Clang); ensure `ASan+UBSan` / `TSan` compatibility.
5. Log every ported file (`V1 path -> V2 path`, commit SHA, date) in `docs/TEST_PROVENANCE_PORT_LOG.md`.
6. Run `python tools/audit_zero_gpl.py` (`0 violations`).
