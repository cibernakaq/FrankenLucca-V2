# SPDX-License-Identifier: Apache-2.0
cmake_minimum_required(VERSION 3.21)
project(FrankenLuccaV2 VERSION 2.0.0 LANGUAGES C CXX)

include(CheckCCompilerFlag)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(FL_V2_BUILD_TESTS "Build FrankenLucca V2 unit tests" ON)
option(FL_V2_ENABLE_ASAN "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(FL_V2_ENABLE_TSAN "Enable ThreadSanitizer" OFF)

add_library(fl_v2_warnings INTERFACE)
if(MSVC)
    target_compile_options(fl_v2_warnings INTERFACE /W4 /WX)
    target_compile_definitions(fl_v2_warnings INTERFACE _CRT_SECURE_NO_WARNINGS)
    check_c_compiler_flag("/experimental:c11atomics" FL_MSVC_HAS_C11_ATOMICS)
    if(FL_MSVC_HAS_C11_ATOMICS)
        target_compile_options(fl_v2_warnings INTERFACE
            $<$<COMPILE_LANGUAGE:C>:/experimental:c11atomics>
        )
    endif()
else()
    target_compile_options(fl_v2_warnings INTERFACE -Wall -Wextra -Wpedantic -Werror)
endif()

if(FL_V2_ENABLE_ASAN AND FL_V2_ENABLE_TSAN)
    message(FATAL_ERROR "FL_V2_ENABLE_ASAN and FL_V2_ENABLE_TSAN are mutually exclusive")
endif()

if(FL_V2_ENABLE_ASAN)
    if(MSVC)
        target_compile_options(fl_v2_warnings INTERFACE /fsanitize=address)
    else()
        target_compile_options(fl_v2_warnings INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(fl_v2_warnings INTERFACE -fsanitize=address,undefined)
    endif()
endif()

if(FL_V2_ENABLE_TSAN)
    if(NOT MSVC)
        target_compile_options(fl_v2_warnings INTERFACE -fsanitize=thread -fno-omit-frame-pointer)
        target_link_options(fl_v2_warnings INTERFACE -fsanitize=thread)
    endif()
endif()

add_subdirectory(libs/fl_simd)
add_subdirectory(libs/fl_hal)
add_subdirectory(libs/fl_dsp)
add_subdirectory(libs/fl_core)

if(FL_V2_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
