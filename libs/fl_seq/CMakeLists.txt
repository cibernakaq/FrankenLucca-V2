# SPDX-License-Identifier: Apache-2.0
add_library(fl_seq STATIC
    src/fl_seq_engine.c
    src/fl_seq_tlv.c
    src/fl_midi_player.c
    src/fl_gen_rhythm.c
    src/fl_gen_harmony.c
    src/fl_gen_frontier.c
    src/fl_gen_priority.c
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
