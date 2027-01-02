# SPDX-License-Identifier: Apache-2.0
add_library(fl_dsp STATIC
    src/fl_polyblep.c
    src/fl_env.c
    src/fl_lfo.c
    src/fl_slope_gen.c
    src/fl_zdf_filter.c
    src/fl_zdf_oversample.c
)
add_library(fl::dsp ALIAS fl_dsp)

target_include_directories(fl_dsp PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(fl_dsp
    PRIVATE fl_v2_warnings
    PUBLIC fl::simd
)

if(NOT MSVC)
    target_link_libraries(fl_dsp PUBLIC m)
endif()
