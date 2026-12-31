# SPDX-License-Identifier: Apache-2.0
# CMake cross-compilation toolchain for Raspberry Pi 5 / CM5 (Cortex-A76, Linux ARM64).
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

set(CMAKE_C_COMPILER aarch64-linux-gnu-gcc)
set(CMAKE_CXX_COMPILER aarch64-linux-gnu-g++)

set(CMAKE_C_FLAGS_INIT "-mcpu=cortex-a76 -O3")
set(CMAKE_CXX_FLAGS_INIT "-mcpu=cortex-a76 -O3")

set(FL_V2_BUILD_PLUGINS OFF CACHE BOOL "" FORCE)
set(FL_V2_BUILD_SBC_HOST ON CACHE BOOL "" FORCE)
