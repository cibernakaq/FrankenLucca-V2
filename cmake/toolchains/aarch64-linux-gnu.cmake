# SPDX-License-Identifier: Apache-2.0
# FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq)
# CMake cross-compilation toolchain for ARM64 Linux SBCs (Raspberry Pi 5 / CM5 / RK3588)
# Usage: cmake --preset linux-arm64-sbc && cmake --build --preset linux-arm64-sbc

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

set(FL_TARGET_TRIPLE "aarch64-linux-gnu" CACHE STRING "Cross-compiler target triple")

if(NOT CMAKE_C_COMPILER)
    set(CMAKE_C_COMPILER "${FL_TARGET_TRIPLE}-gcc")
endif()
if(NOT CMAKE_CXX_COMPILER)
    set(CMAKE_CXX_COMPILER "${FL_TARGET_TRIPLE}-g++")
endif()
if(NOT CMAKE_AR)
    find_program(CMAKE_AR "${FL_TARGET_TRIPLE}-ar")
endif()
if(NOT CMAKE_RANLIB)
    find_program(CMAKE_RANLIB "${FL_TARGET_TRIPLE}-ranlib")
endif()

option(FL_V2_SBC_PI5 "Optimize for Raspberry Pi 5 / CM5 (Cortex-A76 NEON)" ON)

set(_FL_ARM64_FLAGS "-O3 -march=armv8-a+simd")
if(FL_V2_SBC_PI5)
    set(_FL_ARM64_FLAGS "${_FL_ARM64_FLAGS} -mcpu=cortex-a76 -DFL_V2_SBC_PI5=1")
endif()

set(CMAKE_C_FLAGS_INIT   "${_FL_ARM64_FLAGS}")
set(CMAKE_CXX_FLAGS_INIT "${_FL_ARM64_FLAGS}")

if(DEFINED ENV{AARCH64_SYSROOT} AND NOT "$ENV{AARCH64_SYSROOT}" STREQUAL "")
    set(CMAKE_SYSROOT "$ENV{AARCH64_SYSROOT}")
    set(CMAKE_FIND_ROOT_PATH "$ENV{AARCH64_SYSROOT}")
endif()

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
