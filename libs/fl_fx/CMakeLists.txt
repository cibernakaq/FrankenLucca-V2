# SPDX-License-Identifier: Apache-2.0
# Isolated C++17 bridges over permissive Bucket A third-party headers
# (chowdsp_wdf BSD-3-Clause, signalsmith-dsp MIT, RTNeural BSD-3-Clause STL —
#  zero fl_v2_warnings leakage).
add_library(fl_fx_vendor_bridges STATIC
    src/fl_fx_wdf_bridge.cpp
    src/fl_fx_signalsmith_bridge.cpp
    src/fl_fx_rtneural_bridge.cpp
)
target_compile_features(fl_fx_vendor_bridges PRIVATE cxx_std_17)
target_compile_definitions(fl_fx_vendor_bridges PRIVATE
    RTNEURAL_USE_STL=1
    RTNEURAL_DEFAULT_ALIGNMENT=16
    RTNEURAL_NO_DEBUG=1
)
target_include_directories(fl_fx_vendor_bridges PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/../../libs/fl_simd/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../third_party/chowdsp_wdf/single_include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../third_party/signalsmith-dsp/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../third_party/RTNeural
)
if(MSVC)
    target_compile_options(fl_fx_vendor_bridges PRIVATE /w)
else()
    target_compile_options(fl_fx_vendor_bridges PRIVATE -w)
endif()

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
    src/fl_fx_dynamics_eq.c
    src/fl_fx_mod_time.c
    src/fl_fx_reverb_gran.c
    src/fl_fx_vocoder.c
    src/fl_fx_nn_preamp.c
    src/fl_fx_drive_suite.c
    src/fl_fx_filter_mod.c
    src/fl_fx_dynamics_ext.c
    src/fl_fx_space_ext.c
    src/fl_fx_914_mbsplt.c
    src/fl_fx_microloop.c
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
    PRIVATE fl_fx_vendor_bridges fl_v2_warnings
)

if(NOT MSVC)
    target_link_libraries(fl_fx PUBLIC m)
endif()
