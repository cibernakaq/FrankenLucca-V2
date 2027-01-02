# SPDX-License-Identifier: Apache-2.0
add_library(fl_clap_obj OBJECT
    src/fl_clap_plugin.c
    src/fl_clap_gui.c
    src/fl_hoa2_aux.c
)
target_link_libraries(fl_clap_obj PUBLIC fl::core fl::hal fl::engines fl::ui_core fl::seq fl::presets clap PRIVATE fl_v2_warnings)
set_target_properties(fl_clap_obj PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Native CLAP plugin (.clap)
add_library(FrankenLuccaV2_clap MODULE
    $<TARGET_OBJECTS:fl_clap_obj>
)
target_link_libraries(FrankenLuccaV2_clap PRIVATE fl::core fl::hal fl::engines fl::ui_core fl::seq fl::presets clap fl_v2_warnings)
set_target_properties(FrankenLuccaV2_clap PROPERTIES
    OUTPUT_NAME "FrankenLuccaV2"
    PREFIX ""
    SUFFIX ".clap"
    C_VISIBILITY_PRESET hidden
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
)
if(UNIX AND NOT APPLE)
    target_link_options(FrankenLuccaV2_clap PRIVATE "-Wl,--no-undefined")
endif()

# Self-contained VST3 wrapper (.vst3) via clap-wrapper v0.18.0 (MIT) + VST3 SDK v3.8.0 (MIT)
if(FL_V2_BUILD_VST3)
    if(NOT VST3_SDK_ROOT)
        include(FetchContent)
        if(POLICY CMP0169)
            cmake_policy(SET CMP0169 OLD)
        endif()
        FetchContent_Declare(
            fl_vst3sdk
            GIT_REPOSITORY https://github.com/steinbergmedia/vst3sdk.git
            GIT_TAG v3.8.0_build_66
            GIT_SHALLOW TRUE
            GIT_SUBMODULES base pluginterfaces public.sdk
        )
        FetchContent_Populate(fl_vst3sdk)
        set(VST3_SDK_ROOT "${fl_vst3sdk_SOURCE_DIR}" CACHE PATH "Steinberg VST3 SDK (MIT v3.8.0+)" FORCE)
    endif()

    # Enforce strict ZERO_GPL_STRICT license gate on VST3 SDK (must be MIT v3.8.0+).
    if(EXISTS "${VST3_SDK_ROOT}/LICENSE.txt")
        file(READ "${VST3_SDK_ROOT}/LICENSE.txt" FL_VST3_LICENSE_TEXT)
        if(FL_VST3_LICENSE_TEXT MATCHES "GNU General Public License|GPLv3|GPL-3")
            message(FATAL_ERROR "ZERO_GPL_STRICT: VST3 SDK at ${VST3_SDK_ROOT} contains GPL license text; use v3.8.0+ (MIT)!")
        endif()
    endif()

    set(CLAP_WRAPPER_DONT_ADD_TARGETS ON CACHE BOOL "" FORCE)
    set(CLAP_WRAPPER_DOWNLOAD_DEPENDENCIES OFF CACHE BOOL "" FORCE)
    set(CLAP_WRAPPER_OUTPUT_NAME "FrankenLuccaV2" CACHE STRING "" FORCE)
    set(CLAP_SDK_ROOT "${CMAKE_SOURCE_DIR}/third_party/clap" CACHE PATH "" FORCE)

    add_subdirectory("${CMAKE_SOURCE_DIR}/third_party/clap-wrapper" "${CMAKE_CURRENT_BINARY_DIR}/clap-wrapper" EXCLUDE_FROM_ALL)

    add_library(FrankenLuccaV2_vst3 MODULE
        $<TARGET_OBJECTS:fl_clap_obj>
    )
    target_link_libraries(FrankenLuccaV2_vst3 PRIVATE fl::core fl::hal fl::engines fl::ui_core fl::seq fl::presets clap)
    target_add_vst3_wrapper(
        TARGET FrankenLuccaV2_vst3
        OUTPUT_NAME "FrankenLuccaV2"
        SUPPORTS_ALL_NOTE_EXPRESSIONS ON
        BUNDLE_IDENTIFIER "org.frankenlucca.v2.vst3"
        BUNDLE_VERSION "2.5.0"
    )
    if(MSVC AND TARGET base-sdk-vst3)
        target_compile_definitions(base-sdk-vst3 PUBLIC NOMINMAX)
    endif()
endif()

# Optional macOS AUv2 wrapper via MIT clap-wrapper (OFF by default for offline builds).
option(FL_V2_BUILD_AUV2 "Build macOS AUv2 wrapper via MIT clap-wrapper" OFF)
option(FL_V2_DAW_AMBISONICS "Expose optional HOA2 9ch ACN/SN3D DAW aux bus & binaural fold-down" OFF)
if(FL_V2_DAW_AMBISONICS)
    target_compile_definitions(fl_clap_obj PRIVATE FL_V2_DAW_AMBISONICS=1)
endif()
if(APPLE AND FL_V2_BUILD_AUV2)
    set(CLAP_WRAPPER_DONT_ADD_TARGETS ON CACHE BOOL "" FORCE)
    if(NOT DEFINED CLAP_WRAPPER_DOWNLOAD_DEPENDENCIES)
        set(CLAP_WRAPPER_DOWNLOAD_DEPENDENCIES OFF CACHE BOOL "" FORCE)
    endif()
    set(CLAP_WRAPPER_OUTPUT_NAME "FrankenLuccaV2" CACHE STRING "" FORCE)
    set(CLAP_SDK_ROOT "${CMAKE_SOURCE_DIR}/third_party/clap" CACHE PATH "" FORCE)
    add_subdirectory("${CMAKE_SOURCE_DIR}/third_party/clap-wrapper" "${CMAKE_CURRENT_BINARY_DIR}/clap-wrapper-auv2" EXCLUDE_FROM_ALL)
    add_library(FrankenLuccaV2_auv2 MODULE $<TARGET_OBJECTS:fl_clap_obj>)
    target_link_libraries(FrankenLuccaV2_auv2 PRIVATE fl::core fl::hal fl::engines fl::ui_core fl::seq fl::presets clap)
    if(COMMAND target_add_auv2_wrapper)
        target_add_auv2_wrapper(
            TARGET FrankenLuccaV2_auv2
            OUTPUT_NAME "FrankenLuccaV2"
            BUNDLE_IDENTIFIER "org.frankenlucca.v2.auv2"
            BUNDLE_VERSION "2.5.0"
            MANUFACTURER_NAME "FrankenLucca"
            MANUFACTURER_CODE "FLuc"
            SUBTYPE_CODE "FLv2"
            INSTRUMENT_TYPE "aumu"
        )
    endif()
endif()
