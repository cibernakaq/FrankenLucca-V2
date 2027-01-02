# SPDX-License-Identifier: Apache-2.0
add_executable(test_v2_multi_instance
    test_v2_multi_instance.c
)
target_link_libraries(test_v2_multi_instance PRIVATE fl::core fl::engines fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_v2_multi_instance PRIVATE m)
endif()
add_test(NAME test_v2_multi_instance COMMAND test_v2_multi_instance)

add_executable(test_spsc_tsan
    test_spsc_tsan.c
)
target_link_libraries(test_spsc_tsan PRIVATE fl::core fl::hal fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_spsc_tsan PRIVATE m)
endif()
add_test(NAME test_spsc_tsan COMMAND test_spsc_tsan)

add_executable(test_simd_parity
    test_simd_parity.c
    test_simd_scalar_ref.c
)
set_source_files_properties(test_simd_scalar_ref.c PROPERTIES
    COMPILE_DEFINITIONS FL_SIMD_FORCE_SCALAR=1
)
target_link_libraries(test_simd_parity PRIVATE fl::simd fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_simd_parity PRIVATE m)
endif()
add_test(NAME test_simd_parity COMMAND test_simd_parity)

add_executable(test_tlv_fuzz
    test_tlv_fuzz.c
)
target_link_libraries(test_tlv_fuzz PRIVATE fl::core fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_tlv_fuzz PRIVATE m)
endif()
add_test(NAME test_tlv_fuzz COMMAND test_tlv_fuzz)

add_executable(test_bs1770_harness
    test_bs1770_harness.c
)
target_link_libraries(test_bs1770_harness PRIVATE fl::core fl::ebur128 fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_bs1770_harness PRIVATE m)
endif()
add_test(NAME test_bs1770_harness COMMAND test_bs1770_harness)

add_executable(test_audio_quality_gate
    test_audio_quality_gate.c
)
target_link_libraries(test_audio_quality_gate PRIVATE fl::core fl::engines fl::ebur128 fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_audio_quality_gate PRIVATE m)
endif()
add_test(NAME test_audio_quality_gate COMMAND test_audio_quality_gate)

add_executable(test_fx_rack
    test_fx_rack.c
)
target_link_libraries(test_fx_rack PRIVATE fl::core fl::engines fl::fx fl::ebur128 fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_fx_rack PRIVATE m)
endif()
add_test(NAME test_fx_rack COMMAND test_fx_rack)

add_executable(test_wasm_sandbox
    test_wasm_sandbox.c
)
target_link_libraries(test_wasm_sandbox PRIVATE fl::wasm fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_wasm_sandbox PRIVATE m)
endif()
add_test(NAME test_wasm_sandbox COMMAND test_wasm_sandbox)

add_executable(test_preset_bank_audit
    test_preset_bank_audit.c
)
target_link_libraries(test_preset_bank_audit PRIVATE fl::core fl::engines fl::presets fl::ebur128 fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_preset_bank_audit PRIVATE m)
endif()
add_test(NAME test_preset_bank_audit COMMAND test_preset_bank_audit)

add_executable(test_seq_engine
    test_seq_engine.c
)
target_link_libraries(test_seq_engine PRIVATE fl::seq fl::core fl::hal fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_seq_engine PRIVATE m)
endif()
add_test(NAME test_seq_engine COMMAND test_seq_engine)

add_executable(test_seq_exhaustive_behavior
    test_seq_exhaustive_behavior.c
)
target_link_libraries(test_seq_exhaustive_behavior PRIVATE fl::seq fl::core fl::hal fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_seq_exhaustive_behavior PRIVATE m)
endif()
add_test(NAME test_seq_exhaustive_behavior COMMAND test_seq_exhaustive_behavior)

add_executable(test_gen_lab
    test_gen_lab.c
)
target_link_libraries(test_gen_lab PRIVATE fl::seq fl::core fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_gen_lab PRIVATE m)
endif()
add_test(NAME test_gen_lab COMMAND test_gen_lab)

add_executable(test_zdf_filters
    test_zdf_filters.c
)
target_link_libraries(test_zdf_filters PRIVATE fl::core fl::dsp fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_zdf_filters PRIVATE m)
endif()
add_test(NAME test_zdf_filters COMMAND test_zdf_filters)

add_executable(test_v2_workstation_a1
    test_v2_workstation_a1.c
    ${CMAKE_SOURCE_DIR}/apps/sbc_host/fl_hw_panel.c
)
target_include_directories(test_v2_workstation_a1 PRIVATE
    ${CMAKE_SOURCE_DIR}/apps/sbc_host
)
target_link_libraries(test_v2_workstation_a1 PRIVATE fl::core fl::engines fl::fx fl::seq fl::presets fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_v2_workstation_a1 PRIVATE m)
endif()
add_test(NAME test_v2_workstation_a1 COMMAND test_v2_workstation_a1)

add_executable(test_ui_core
    test_ui_core.c
)
target_link_libraries(test_ui_core PRIVATE fl::ui_core fl::core fl::engines fl::presets fl::seq fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_ui_core PRIVATE m)
endif()
add_test(NAME test_ui_core COMMAND test_ui_core)

add_executable(test_v2_sprint_a2
    test_v2_sprint_a2.c
)
target_link_libraries(test_v2_sprint_a2 PRIVATE fl::core fl::engines fl::fx fl::seq fl::presets fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_v2_sprint_a2 PRIVATE m)
endif()
add_test(NAME test_v2_sprint_a2 COMMAND test_v2_sprint_a2)

add_executable(test_engine_clarity_distortion_qa
    test_engine_clarity_distortion_qa.c
)
target_link_libraries(test_engine_clarity_distortion_qa PRIVATE fl::core fl::engines fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_engine_clarity_distortion_qa PRIVATE m)
endif()
add_test(NAME test_engine_clarity_distortion_qa COMMAND test_engine_clarity_distortion_qa)

add_executable(test_preset_diversity_matrix
    test_preset_diversity_matrix.c
)
target_link_libraries(test_preset_diversity_matrix PRIVATE fl::core fl::engines fl::presets fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_preset_diversity_matrix PRIVATE m)
endif()
add_test(NAME test_preset_diversity_matrix COMMAND test_preset_diversity_matrix)

add_executable(test_dsp_cpu_bench
    test_dsp_cpu_bench.c
)
target_link_libraries(test_dsp_cpu_bench PRIVATE fl::core fl::engines fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_dsp_cpu_bench PRIVATE m)
endif()
add_test(NAME test_dsp_cpu_bench COMMAND test_dsp_cpu_bench)

add_executable(test_tidal_ds_engine
    test_tidal_ds_engine.c
)
target_link_libraries(test_tidal_ds_engine PRIVATE fl::core fl::engines fl::presets fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_tidal_ds_engine PRIVATE m)
endif()
add_test(NAME test_tidal_ds_engine COMMAND test_tidal_ds_engine)

add_executable(test_voxpro_clarity
    test_voxpro_clarity.c
)
target_link_libraries(test_voxpro_clarity PRIVATE fl::core fl::engines fl::presets fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_voxpro_clarity PRIVATE m)
endif()
add_test(NAME test_voxpro_clarity COMMAND test_voxpro_clarity)

add_executable(test_gen_lab_pro
    test_gen_lab_pro.c
)
target_link_libraries(test_gen_lab_pro PRIVATE fl::seq fl::core fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_gen_lab_pro PRIVATE m)
endif()
add_test(NAME test_gen_lab_pro COMMAND test_gen_lab_pro)

if(FL_V2_BUILD_WASM_DEMO)
    add_executable(test_wasm_demo_api
        test_wasm_demo_api.c
    )
    target_link_libraries(test_wasm_demo_api PRIVATE fl::wasm_demo fl_v2_warnings)
    if(NOT MSVC)
        target_link_libraries(test_wasm_demo_api PRIVATE m)
    endif()
    add_test(NAME test_wasm_demo_api COMMAND test_wasm_demo_api)
endif()

if(FL_V2_BUILD_SBC_HOST)
    add_test(NAME test_sbc_host_cli COMMAND $<TARGET_FILE:fl_sbc_host> --self-test)
endif()

add_executable(test_fuzz_parsers
    test_fuzz_parsers.c
)
target_link_libraries(test_fuzz_parsers PRIVATE fl::core fl::seq fl::audio_io fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_fuzz_parsers PRIVATE m)
endif()
add_test(NAME test_fuzz_parsers COMMAND test_fuzz_parsers)

# Wave P1 QA-2 ported solo-authored exhaustive batteries (0 hostsim.c / 0 core.h).
foreach(qa2_test
    test_env_lfo_mod_exhaustive
    test_seq_master_battery_qa
    test_midi_file_smf
    test_fx_all_v2_exhaustive
    test_stress_chirps_noclick
    test_multicore_mc_posix
    test_speech_engine_qa
)
    add_executable(${qa2_test} ${qa2_test}.c)
    target_link_libraries(${qa2_test} PRIVATE fl::core fl::dsp fl::engines fl::fx fl::seq fl_v2_warnings)
    if(NOT MSVC)
        target_link_libraries(${qa2_test} PRIVATE m)
    endif()
    add_test(NAME ${qa2_test} COMMAND ${qa2_test})
endforeach()

# Wave P2 DAW GUI & UserDSP math parity tests.
add_executable(test_daw_plugins
    test_daw_plugins.c
    ${CMAKE_SOURCE_DIR}/plugins/fl_clap/gui/fl_daw_gui_shared.c
)
target_link_libraries(test_daw_plugins PRIVATE fl::core fl::engines fl::ui_core fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_daw_plugins PRIVATE m)
endif()
add_test(NAME test_daw_plugins COMMAND test_daw_plugins)

add_executable(test_userdsp_3abi
    test_userdsp_3abi.cpp
)
target_link_libraries(test_userdsp_3abi PRIVATE fl_v2_warnings)
add_test(NAME test_userdsp_3abi COMMAND test_userdsp_3abi)

# Wave P5 QA-3 comprehensive 57-engine + morph + mutate/undo/AB + 8-track regression.
add_executable(test_engines_qa3_regression
    test_engines_qa3_regression.c
)
target_link_libraries(test_engines_qa3_regression PRIVATE fl::core fl::engines fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_engines_qa3_regression PRIVATE m)
endif()
add_test(NAME test_engines_qa3_regression COMMAND test_engines_qa3_regression)

# Wave M5: 9 ported solo-authored seq kernels + 25 algos + live modes + Macro Arranger (WORK/FORM).
add_executable(test_seq_live_polymetric
    test_seq_live_polymetric.c
)
target_link_libraries(test_seq_live_polymetric PRIVATE fl::seq fl::core fl::hal fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_seq_live_polymetric PRIVATE m)
endif()
add_test(NAME test_seq_live_polymetric COMMAND test_seq_live_polymetric)

add_executable(test_macro_arranger
    test_macro_arranger.c
)
target_link_libraries(test_macro_arranger PRIVATE fl::seq fl::core fl::hal fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_macro_arranger PRIVATE m)
endif()
add_test(NAME test_macro_arranger COMMAND test_macro_arranger)

# Wave W2 + W3: Multi-format audio I/O + MSEG16/LFO/SlopeGen/SMAT slew/ARP 8-mode.
add_executable(test_audio_io_decoders
    test_audio_io_decoders.c
)
target_link_libraries(test_audio_io_decoders PRIVATE fl::audio_io fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_audio_io_decoders PRIVATE m)
endif()
add_test(NAME test_audio_io_decoders COMMAND test_audio_io_decoders)

add_executable(test_mod_arp_w3
    test_mod_arp_w3.c
)
target_link_libraries(test_mod_arp_w3 PRIVATE fl::seq fl::core fl::dsp fl::hal fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_mod_arp_w3 PRIVATE m)
endif()
add_test(NAME test_mod_arp_w3 COMMAND test_mod_arp_w3)

# Wave W4: 31 FX types, 24-band Vocoder, WDF/NN/signalsmith bridges & 3 Send buses.
add_executable(test_fx_sends_vocoder_w4
    test_fx_sends_vocoder_w4.c
)
target_link_libraries(test_fx_sends_vocoder_w4 PRIVATE fl::core fl::engines fl::fx fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_fx_sends_vocoder_w4 PRIVATE m)
endif()
add_test(NAME test_fx_sends_vocoder_w4 COMMAND test_fx_sends_vocoder_w4)

# Wave W5: 11 new synthesis engines (57..67) + DX7 .syx parser + multi-instance.
add_executable(test_engines_w5_expansion
    test_engines_w5_expansion.c
)
target_link_libraries(test_engines_w5_expansion PRIVATE fl::core fl::engines fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_engines_w5_expansion PRIVATE m)
endif()
add_test(NAME test_engines_w5_expansion COMMAND test_engines_w5_expansion)

# Wave W6: CC0 WAV + real SF2/SFZ parse + 8-zone ROMPLER-SF engine (73 eng / 1504 presets).
add_executable(test_rompler_sf2_sfz_w6
    test_rompler_sf2_sfz_w6.c
)
target_link_libraries(test_rompler_sf2_sfz_w6 PRIVATE fl::core fl::engines fl::presets fl::audio_io fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_rompler_sf2_sfz_w6 PRIVATE m)
endif()
add_test(NAME test_rompler_sf2_sfz_w6 COMMAND test_rompler_sf2_sfz_w6 WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# Wave INT-2/3/5: End-to-end integration (ARP, SlopeGen/NPU, TLV ext, loaders, PerfLayer, 9x23 subpages).
add_executable(test_end_to_end_integration_int2
    test_end_to_end_integration_int2.c
)
target_link_libraries(test_end_to_end_integration_int2 PRIVATE fl::core fl::engines fl::presets fl::seq fl::ui_core fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_end_to_end_integration_int2 PRIVATE m)
endif()
add_test(NAME test_end_to_end_integration_int2 COMMAND test_end_to_end_integration_int2)

if(FL_V2_BUILD_PLUGINS)
    add_executable(test_clap_multi_instance
        test_clap_multi_instance.c
    )
    target_link_libraries(test_clap_multi_instance PRIVATE fl::core clap fl_v2_warnings)
    if(NOT MSVC)
        target_link_libraries(test_clap_multi_instance PRIVATE m ${CMAKE_DL_LIBS})
    endif()
    add_dependencies(test_clap_multi_instance FrankenLuccaV2_clap)
    if(FL_V2_BUILD_VST3)
        add_dependencies(test_clap_multi_instance FrankenLuccaV2_vst3)
        add_test(NAME test_clap_multi_instance
                 COMMAND test_clap_multi_instance
                     $<TARGET_FILE:FrankenLuccaV2_clap>
                     $<TARGET_FILE:FrankenLuccaV2_vst3>)
    else()
        add_test(NAME test_clap_multi_instance
                 COMMAND test_clap_multi_instance
                     $<TARGET_FILE:FrankenLuccaV2_clap>)
    endif()
endif()

# Wave G3: 24-PPQN MIDI Clock Sync (0xF8/FA/FB/FC) & FLC1 CC Learn TLV.
add_executable(test_midi_clock_and_cc_learn
    test_midi_clock_and_cc_learn.c
)
target_link_libraries(test_midi_clock_and_cc_learn PRIVATE fl::core fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_midi_clock_and_cc_learn PRIVATE m)
endif()
add_test(NAME test_midi_clock_and_cc_learn COMMAND test_midi_clock_and_cc_learn)

# Wave G4: FLZ1 lossless state/pack compression (CRC-32, bounds-checked).
add_executable(test_compress_flz1
    test_compress_flz1.c
)
target_link_libraries(test_compress_flz1 PRIVATE fl::core fl_v2_warnings)
add_test(NAME test_compress_flz1 COMMAND test_compress_flz1)

# Wave H2: Deterministic malformed-input fuzzer (.syx/.sf2/.sfz/.mid/.wasm).
add_executable(test_fuzz_formats
    test_fuzz_formats.c
)
target_link_libraries(test_fuzz_formats PRIVATE fl::engines fl::audio_io fl::seq fl::wasm fl::core fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_fuzz_formats PRIVATE m)
endif()
add_test(NAME test_fuzz_formats COMMAND test_fuzz_formats)

# Wave H3: Wotja-inspired live generative music engine.
add_executable(test_live_gen_wotja
    test_live_gen_wotja.c
)
target_link_libraries(test_live_gen_wotja PRIVATE fl::seq fl::core fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_live_gen_wotja PRIVATE m)
endif()
add_test(NAME test_live_gen_wotja COMMAND test_live_gen_wotja)

# v2.2.0: 16-step Motion Lanes, 64-pt FL-AUTO interpolation & TLV 0x0010/0x0011.
add_executable(test_motion_auto_tlv
    test_motion_auto_tlv.c
)
target_link_libraries(test_motion_auto_tlv PRIVATE fl::core fl::engines fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_motion_auto_tlv PRIVATE m)
endif()
add_test(NAME test_motion_auto_tlv COMMAND test_motion_auto_tlv)

# v2.3.0: 11-Group x 52-Page Core Display, [NAV] map, Draw-EQ, Mutate, Scale-Lock & Favorites.
add_executable(test_ui_groups_52pages
    test_ui_groups_52pages.c
)
target_link_libraries(test_ui_groups_52pages PRIVATE fl::ui_core fl::core fl::engines fl::seq fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_ui_groups_52pages PRIVATE m)
endif()
add_test(NAME test_ui_groups_52pages COMMAND test_ui_groups_52pages)

# v2.3.0: Core-First FXP parser, SMF codec, MIDI controller profiles + JOIN, and C bench.
add_executable(test_fxp_smf_profiles
    test_fxp_smf_profiles.c
)
target_link_libraries(test_fxp_smf_profiles PRIVATE fl::core fl::presets fl::seq fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_fxp_smf_profiles PRIVATE m)
endif()
add_test(NAME test_fxp_smf_profiles COMMAND test_fxp_smf_profiles)

# v2.4.0: SMAT 32x64, MICRO 77 + .kbm, 61 FX (914FB/MB-SPLT), FLAV_LOCK, FL-SCRIPT & SYNTH-DSL.
add_executable(test_v24_core_parity
    test_v24_core_parity.c
)
target_link_libraries(test_v24_core_parity PRIVATE fl::core fl::fx fl::engines fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_v24_core_parity PRIVATE m)
endif()
add_test(NAME test_v24_core_parity COMMAND test_v24_core_parity)

# v2.4.0 Wave 5: GEN LAB 31, Scene Matrix 4x4, 32 Live Cords, 16-Ch GM, VITALIS ext, Guitar10 & 2501 presets.
add_executable(test_v25_wave5_parity
    test_v25_wave5_parity.c
)
target_link_libraries(test_v25_wave5_parity PRIVATE fl::core fl::seq fl::engines fl::presets fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_v25_wave5_parity PRIVATE m)
endif()
add_test(NAME test_v25_wave5_parity COMMAND test_v25_wave5_parity)

# v2.5.0: MASTER 66% decoupled, 78 engine loudness trims, Harmony Brain & Control All.
add_executable(test_v25_flagship_loudness
    test_v25_flagship_loudness.c
)
target_link_libraries(test_v25_flagship_loudness PRIVATE fl::core fl::seq fl::engines fl::presets fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_v25_flagship_loudness PRIVATE m)
endif()
add_test(NAME test_v25_flagship_loudness COMMAND test_v25_flagship_loudness)

# v2.6.0 Wave 2: 1024-pt FFT Donut accuracy, 33 palettes (DUSK SLATE default), MODERN/CLASSIC & 7 animated ARP vis.
add_executable(test_vis_fft_and_arp_v26
    test_vis_fft_and_arp_v26.c
)
target_link_libraries(test_vis_fft_and_arp_v26 PRIVATE fl::core fl::seq fl::ui_core fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_vis_fft_and_arp_v26 PRIVATE m)
endif()
add_test(NAME test_vis_fft_and_arp_v26 COMMAND test_vis_fft_and_arp_v26)

# v2.6.0 Wave 3: 14 string articulations, keyswitch, Note Repeat, 2 ms Flam, HH Choke & TLV.
add_executable(test_play_artic_v26
    test_play_artic_v26.c
)
target_link_libraries(test_play_artic_v26 PRIVATE fl::core fl::engines fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_play_artic_v26 PRIVATE m)
endif()
add_test(NAME test_play_artic_v26 COMMAND test_play_artic_v26)

# v2.6.0 Wave 4: 90 fixed + 6 contextual = 96 Core LCD pages, Piano Roll & 16 SEQ views.
add_executable(test_seq_pro_pages_v26
    test_seq_pro_pages_v26.c
)
target_link_libraries(test_seq_pro_pages_v26 PRIVATE fl::core fl::seq fl::ui_core fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_seq_pro_pages_v26 PRIVATE m)
endif()
add_test(NAME test_seq_pro_pages_v26 COMMAND test_seq_pro_pages_v26)

# v2.6.0 Wave 5: Flagship Synth Learnings (Dual Route, Binaural, VOICE_ID, ARP Entropy, FLAV_LOCK TLV, SPICE&DICE).
add_executable(test_v26_flagship_dsp
    test_v26_flagship_dsp.c
)
target_link_libraries(test_v26_flagship_dsp PRIVATE fl::core fl::seq fl::engines fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_v26_flagship_dsp PRIVATE m)
endif()
add_test(NAME test_v26_flagship_dsp COMMAND test_v26_flagship_dsp)

# v2.8.0 Wave P3-A: End-to-end wiring + 3 ported solo-authored QA tests (zero hostsim.c / core.h).
foreach(v28_test
    test_v28_e2e_wiring
    test_pitch_monotonicity_qa
    test_reverb_hall_vs_shimmer
    test_all_engines_melody_poly_audit
)
    add_executable(${v28_test} ${v28_test}.c)
    target_link_libraries(${v28_test} PRIVATE fl::core fl::dsp fl::engines fl::fx fl::seq fl_v2_warnings)
    if(NOT MSVC)
        target_link_libraries(${v28_test} PRIVATE m)
    endif()
    add_test(NAME ${v28_test} COMMAND ${v28_test})
endforeach()

# v2.9.0 Wave Q1: shared_destroy+STFT, 6-bit SMAT, MIDI Loop A/B+GM16 mask, Apple LZFSE.
add_executable(test_v29_deep_finish
    test_v29_deep_finish.c
)
target_link_libraries(test_v29_deep_finish PRIVATE fl::core fl::dsp fl::engines fl::fx fl::seq fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_v29_deep_finish PRIVATE m)
endif()
add_test(NAME test_v29_deep_finish COMMAND test_v29_deep_finish)

# v2.10.0 Flagship Visual Suite: 8 HOME modes, 79 engines, 62 FX, MASTER LUFS/GR, real DSP mod_vis.
add_executable(test_vis_modern_pro
    test_vis_modern_pro.c
)
target_link_libraries(test_vis_modern_pro PRIVATE fl::ui_core fl::core fl::dsp fl::engines fl::fx fl::seq fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_vis_modern_pro PRIVATE m)
endif()
add_test(NAME test_vis_modern_pro COMMAND test_vis_modern_pro)

# v3.0.0 Deep Coherence: GM Bus, UMP 1.1, Poly AT, LZFSE, 2x halfband OS, acyclic bridges, MIDI UI.
add_executable(test_v30_deep_coherence
    test_v30_deep_coherence.c
)
target_link_libraries(test_v30_deep_coherence PRIVATE fl::ui_core fl::core fl::dsp fl::engines fl::fx fl::seq fl_v2_warnings)
if(NOT MSVC)
    target_link_libraries(test_v30_deep_coherence PRIVATE m)
endif()
add_test(NAME test_v30_deep_coherence COMMAND test_v30_deep_coherence)
