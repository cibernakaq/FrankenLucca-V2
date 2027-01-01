# SPDX-License-Identifier: Apache-2.0
cmake_minimum_required(VERSION 3.21)
if(POLICY CMP0091)
    cmake_policy(SET CMP0091 NEW)
endif()
project(FrankenLuccaV2 VERSION 2.2.0 LANGUAGES C CXX)

if(MSVC AND NOT DEFINED CMAKE_MSVC_RUNTIME_LIBRARY)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL" CACHE STRING "MSVC runtime library")
endif()

include(CheckCCompilerFlag)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(FL_V2_BUILD_TESTS "Build FrankenLucca V2 unit tests" ON)
option(FL_V2_ENABLE_ASAN "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(FL_V2_ENABLE_TSAN "Enable ThreadSanitizer" OFF)

if(ANDROID OR EMSCRIPTEN OR CMAKE_SYSTEM_NAME STREQUAL "Android")
    set(FL_V2_DEFAULT_PLUGINS OFF)
else()
    set(FL_V2_DEFAULT_PLUGINS ON)
endif()

option(FL_V2_BUILD_PLUGINS "Build CLAP / VST3 DAW plugins" ${FL_V2_DEFAULT_PLUGINS})
option(FL_V2_BUILD_VST3 "Build VST3 wrapper via clap-wrapper + MIT VST3 SDK v3.8.0" ${FL_V2_DEFAULT_PLUGINS})
option(FL_V2_BUILD_WASM_DEMO "Build WebAssembly /demo/ V2 bridge" ON)
if(ANDROID OR EMSCRIPTEN OR CMAKE_SYSTEM_NAME STREQUAL "Android")
    option(FL_V2_BUILD_SBC_HOST "Build Linux ARM64 SBC / standalone CLI host" OFF)
else()
    option(FL_V2_BUILD_SBC_HOST "Build Linux ARM64 SBC / standalone CLI host" ON)
endif()

add_library(fl_v2_warnings INTERFACE)
if(MSVC)
    target_compile_options(fl_v2_warnings INTERFACE /W4 /WX)
    target_compile_definitions(fl_v2_warnings INTERFACE _CRT_SECURE_NO_WARNINGS)
    if(MSVC_VERSION GREATER_EQUAL 1936)
        target_compile_options(fl_v2_warnings INTERFACE
            $<$<COMPILE_LANGUAGE:C>:/std:c11>
            $<$<COMPILE_LANGUAGE:C>:/experimental:c11atomics>
        )
    else()
        set(CMAKE_REQUIRED_FLAGS "/std:c11")
        check_c_compiler_flag("/experimental:c11atomics" FL_MSVC_HAS_C11_ATOMICS)
        unset(CMAKE_REQUIRED_FLAGS)
        if(FL_MSVC_HAS_C11_ATOMICS)
            target_compile_options(fl_v2_warnings INTERFACE
                $<$<COMPILE_LANGUAGE:C>:/std:c11>
                $<$<COMPILE_LANGUAGE:C>:/experimental:c11atomics>
            )
        endif()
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

# Vendored permissive Bucket A (MIT) dependencies
add_subdirectory(third_party/libebur128)
add_subdirectory(third_party/wasm3)
if(FL_V2_BUILD_PLUGINS)
    add_subdirectory(third_party/clap EXCLUDE_FROM_ALL)
endif()

add_subdirectory(libs/fl_simd)
add_subdirectory(libs/fl_hal)
add_subdirectory(libs/fl_audio_io)
add_subdirectory(libs/fl_dsp)
add_subdirectory(libs/fl_fx)
add_subdirectory(libs/fl_wasm)
add_subdirectory(libs/fl_core)
add_subdirectory(libs/fl_seq)
add_subdirectory(libs/fl_engines)
add_subdirectory(libs/fl_presets)
add_subdirectory(libs/fl_ui_core)

if(FL_V2_BUILD_WASM_DEMO)
    add_subdirectory(apps/wasm_demo)
endif()

if(FL_V2_BUILD_SBC_HOST)
    add_subdirectory(apps/sbc_host)
endif()

if(FL_V2_BUILD_PLUGINS)
    add_subdirectory(plugins/fl_clap)
endif()

if(FL_V2_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
