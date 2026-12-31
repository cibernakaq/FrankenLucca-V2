# SPDX-License-Identifier: Apache-2.0
add_library(fl_wasm STATIC
    src/fl_wasm_host_math.c
    src/fl_wasm_dsp.c
)
add_library(fl::wasm ALIAS fl_wasm)
add_library(fl_v2_wasm ALIAS fl_wasm)

target_include_directories(fl_wasm PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(fl_wasm
    PUBLIC fl::dsp
    PRIVATE fl::wasm3 fl_v2_warnings
)

if(NOT MSVC)
    target_link_libraries(fl_wasm PUBLIC m)
endif()
