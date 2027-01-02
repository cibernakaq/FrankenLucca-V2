# SPDX-License-Identifier: Apache-2.0
# Isolated vendor target for Apple lzfse (BSD-3-Clause) — zero fl_v2_warnings leakage.
add_library(fl_lzfse_vendor STATIC
    ../../third_party/lzfse/lzfse_fse.c
    ../../third_party/lzfse/lzfse_encode_base.c
    ../../third_party/lzfse/lzfse_decode_base.c
    ../../third_party/lzfse/lzfse_encode.c
    ../../third_party/lzfse/lzfse_decode.c
    ../../third_party/lzfse/lzvn_decode_base.c
    ../../third_party/lzfse/lzvn_encode_base.c
)
target_include_directories(fl_lzfse_vendor PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../../third_party/lzfse
)
if(MSVC)
    target_compile_options(fl_lzfse_vendor PRIVATE /w)
else()
    target_compile_options(fl_lzfse_vendor PRIVATE -w)
endif()

add_library(fl_core STATIC
    src/fl_params.c
    src/fl_engine_loudness_trim.c
    src/fl_engine_polyblep.c
    src/fl_smat.c
    src/fl_tuning.c
    src/fl_tuning_micro77.c
    src/fl_flav_lock.c
    src/fl_script.c
    src/fl_synth_dsl.c
    src/fl_live_cords.c
    src/fl_gm_bus.c
    src/fl_voice_mgr.c
    src/fl_voice_render.c
    src/fl_track_dsp.c
    src/fl_send_bus.c
    src/fl_arp.c
    src/fl_auto_lane.c
    src/fl_midi_clock.c
    src/fl_midi_profiles.c
    src/fl_cc_learn.c
    src/fl_bench.c
    src/fl_compress.c
    src/fl_core_ext.c
    src/fl_core_mod_sync.c
    src/fl_ump.c
    src/fl_deep_parity.c
    src/fl_organic_mod.c
    src/fl_play_artic.c
    src/fl_perf_layer.c
    src/fl_mutate.c
    src/fl_tlv.c
    src/fl_core.c
    src/fl_core_process.c
    src/fl_core_v28.c
    src/fl_core_v30.c
)
add_library(fl::core ALIAS fl_core)
add_library(fl_v2_core ALIAS fl_core)

target_include_directories(fl_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_include_directories(fl_core SYSTEM PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../../third_party/lzfse
)

target_link_libraries(fl_core
    PUBLIC fl::hal fl::simd fl::dsp fl::fx
    PRIVATE fl::audio_io fl::wasm fl_lzfse_vendor fl_v2_warnings
)

if(NOT MSVC)
    target_link_libraries(fl_core PUBLIC m)
endif()
