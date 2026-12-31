# SPDX-License-Identifier: Apache-2.0
if(WIN32)
    set(FL_EBUR128_ONCE_SRC ebur128/ebur128/once.windows.c)
else()
    set(FL_EBUR128_ONCE_SRC ebur128/ebur128/once.pthread.c)
endif()

add_library(fl_ebur128 STATIC
    ebur128/ebur128.c
    ${FL_EBUR128_ONCE_SRC}
)
add_library(fl::ebur128 ALIAS fl_ebur128)

target_include_directories(fl_ebur128
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/ebur128
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/ebur128/queue
)

if(MSVC)
    target_compile_definitions(fl_ebur128 PRIVATE _CRT_SECURE_NO_WARNINGS _USE_MATH_DEFINES)
else()
    target_link_libraries(fl_ebur128 PUBLIC m)
endif()
