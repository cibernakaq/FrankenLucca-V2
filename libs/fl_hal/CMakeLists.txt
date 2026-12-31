# SPDX-License-Identifier: Apache-2.0
find_package(Threads REQUIRED)

if(WIN32)
    set(FL_HAL_MC_SRC src/fl_mc_win32.c src/fl_gui_win32.c)
else()
    set(FL_HAL_MC_SRC src/fl_mc_posix.c src/fl_gui_stub.c)
endif()

add_library(fl_hal STATIC
    src/fl_hal_bind.c
    src/fl_mts_esp.c
    ${FL_HAL_MC_SRC}
)
add_library(fl::hal ALIAS fl_hal)

target_include_directories(fl_hal PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(fl_hal
    PRIVATE fl_v2_warnings fl::simd
    PUBLIC Threads::Threads
)

if(WIN32)
    target_link_libraries(fl_hal PUBLIC user32 gdi32)
else()
    target_link_libraries(fl_hal PRIVATE ${CMAKE_DL_LIBS})
endif()
