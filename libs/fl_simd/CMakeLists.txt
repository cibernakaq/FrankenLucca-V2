# SPDX-License-Identifier: Apache-2.0
add_library(fl_simd INTERFACE)
add_library(fl::simd ALIAS fl_simd)

target_include_directories(fl_simd INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

if(NOT MSVC)
    target_link_libraries(fl_simd INTERFACE m)
endif()
