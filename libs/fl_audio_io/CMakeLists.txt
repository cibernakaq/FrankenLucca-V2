# SPDX-License-Identifier: Apache-2.0
# Isolated vendored decoder translation units (no fl_v2_warnings leakage).
add_library(fl_audio_decoders_vendor STATIC
    src/fl_audio_decoders_impl.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../third_party/audio_decoders/stb_vorbis.c
)
target_include_directories(fl_audio_decoders_vendor PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/../../third_party/audio_decoders
)
target_compile_definitions(fl_audio_decoders_vendor PRIVATE
    STB_VORBIS_NO_STDIO
    DR_WAV_NO_STDIO
    DR_MP3_NO_STDIO
    DR_FLAC_NO_STDIO
)
if(MSVC)
    target_compile_options(fl_audio_decoders_vendor PRIVATE /w)
else()
    target_compile_options(fl_audio_decoders_vendor PRIVATE -w)
endif()

add_library(fl_audio_io STATIC
    src/fl_audio_io.c
    src/fl_sf2_sfz.c
)
add_library(fl::audio_io ALIAS fl_audio_io)

target_include_directories(fl_audio_io PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(fl_audio_io
    PRIVATE fl_audio_decoders_vendor fl_v2_warnings
)

if(NOT MSVC)
    target_link_libraries(fl_audio_io PUBLIC m)
endif()
