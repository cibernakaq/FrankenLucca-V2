# SPDX-License-Identifier: Apache-2.0
# Isolated Bucket A (MIT) wasm3 core library — zero WASI/libc/FS/network APIs.
add_library(fl_wasm3 STATIC
    source/m3_bind.c
    source/m3_code.c
    source/m3_compile.c
    source/m3_core.c
    source/m3_emit.c
    source/m3_env.c
    source/m3_exec.c
    source/m3_function.c
    source/m3_info.c
    source/m3_module.c
    source/m3_optimize.c
    source/m3_parse.c
)
add_library(fl::wasm3 ALIAS fl_wasm3)

set_target_properties(fl_wasm3 PROPERTIES
    C_STANDARD 11
    C_EXTENSIONS ON
)

target_include_directories(fl_wasm3 PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/source
)

target_compile_definitions(fl_wasm3 PUBLIC
    d_m3HasFloat=1
    d_m3MaxFunctionStackHeight=1024
)

# Silence third-party-only warnings without affecting FrankenLucca V2 targets.
if(MSVC)
    target_compile_options(fl_wasm3 PRIVATE /W0)
else()
    target_compile_options(fl_wasm3 PRIVATE -w)
endif()

if(NOT MSVC)
    target_link_libraries(fl_wasm3 PUBLIC m)
endif()
