# SPDX-License-Identifier: Apache-2.0
add_library(fl_seq STATIC
    src/fl_seq_engine.c
    src/fl_seq_live.c
    src/fl_seq_tlv.c
    src/fl_seq_kernels.c
    src/fl_midi_player.c
    src/fl_midi_player_mix.c
    src/fl_smf.c
    src/fl_gen_rhythm.c
    src/fl_gen_harmony.c
    src/fl_gen_frontier.c
    src/fl_gen_priority.c
    src/fl_gen_editor.c
    src/fl_gen_acad_ext.c
    src/fl_gen_frontier_ext.c
    src/fl_macro_arranger.c
    src/fl_macro_arranger_render.c
    src/fl_macro_arranger_tlv.c
    src/fl_seq_phrases.c
    src/fl_seq_phrases_data_a.c
    src/fl_seq_phrases_data_b.c
    src/fl_seq_phrases_data_c.c
    src/fl_gen_rules.c
    src/fl_live_gen.c
    src/fl_text_seed.c
    src/fl_live_gen_tlv.c
    src/fl_gen_lab_ext.c
    src/fl_gen_live_streams.c
    src/fl_gen_classic_spatial.c
    src/fl_architect.c
    src/fl_scene_matrix.c
    src/fl_harmony_brain.c
    src/fl_seq_v28.c
)
add_library(fl::seq ALIAS fl_seq)

target_include_directories(fl_seq PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(fl_seq
    PUBLIC fl::core
    PRIVATE fl_v2_warnings
)

if(NOT MSVC)
    target_link_libraries(fl_seq PUBLIC m)
endif()
