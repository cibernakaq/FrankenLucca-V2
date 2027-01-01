# SPDX-License-Identifier: Apache-2.0
add_library(fl_fx STATIC
    src/fl_fx_dispr.c
    src/fl_fx_dyneq.c
    src/fl_fx_tube_rack.c
    src/fl_fx_fem3d.c
    src/fl_fx_spfrz.c
    src/fl_fx_htune.c
    src/fl_fx_ambi_vbap.c
    src/fl_fx_fdn8.c
    src/fl_fx_mod_bbd.c
    src/fl_fx_delay.c
    src/fl_fx_ott.c
    src/fl_fx_conv.c
    src/fl_fx_ebur128.c
    src/fl_fx_limiter.c
    src/fl_fx_rack.c
)
add_library(fl::fx ALIAS fl_fx)
add_library(fl_v2_fx ALIAS fl_fx)

target_include_directories(fl_fx PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(fl_fx
    PUBLIC fl::dsp fl::simd
    PRIVATE fl_v2_warnings
)

if(NOT MSVC)
    target_link_libraries(fl_fx PUBLIC m)
endif()
