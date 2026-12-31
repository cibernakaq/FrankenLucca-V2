# SPDX-License-Identifier: Apache-2.0
option(FL_V2_SBC_ALSA "Enable optional ALSA PCM output on Linux SBC" OFF)

add_executable(fl_sbc_host
    fl_sbc_main.c
    fl_hw_panel.c
)

target_link_libraries(fl_sbc_host
    PRIVATE fl::core fl::ui_core fl::seq fl::engines fl::presets fl_v2_warnings
)

if(FL_V2_SBC_ALSA)
    find_package(ALSA REQUIRED)
    target_compile_definitions(fl_sbc_host PRIVATE FL_V2_SBC_ALSA=1)
    target_link_libraries(fl_sbc_host PRIVATE ALSA::ALSA)
endif()

if(NOT MSVC)
    target_link_libraries(fl_sbc_host PRIVATE m)
endif()
