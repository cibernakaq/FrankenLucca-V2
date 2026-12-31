# SPDX-License-Identifier: Apache-2.0
option(FL_V2_SBC_ALSA "Enable optional ALSA PCM output on Linux SBC" OFF)
option(FL_V2_SBC_DRM_GLES "Enable Linux RPi5 DRM/KMS + GLES3 display backend" OFF)

add_executable(fl_sbc_host
    fl_sbc_main.c
    fl_hw_panel.c
    fl_sbc_display_drm.c
)

target_link_libraries(fl_sbc_host
    PRIVATE fl::core fl::ui_core fl::seq fl::engines fl::presets fl_v2_warnings
)

if(FL_V2_SBC_ALSA)
    find_package(ALSA REQUIRED)
    target_compile_definitions(fl_sbc_host PRIVATE FL_V2_SBC_ALSA=1)
    target_link_libraries(fl_sbc_host PRIVATE ALSA::ALSA)
endif()

if(FL_V2_SBC_DRM_GLES AND UNIX AND NOT APPLE)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(FL_DRM REQUIRED libdrm gbm egl glesv2)
    target_compile_definitions(fl_sbc_host PRIVATE FL_V2_SBC_DRM_GLES=1)
    target_include_directories(fl_sbc_host PRIVATE ${FL_DRM_INCLUDE_DIRS})
    target_link_libraries(fl_sbc_host PRIVATE ${FL_DRM_LIBRARIES})
endif()

if(NOT MSVC)
    target_link_libraries(fl_sbc_host PRIVATE m)
endif()
