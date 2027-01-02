# SPDX-License-Identifier: Apache-2.0
add_library(fl_ui_core STATIC
    src/fl_ui_core.c
    src/fl_ui_midi_pages.c
    src/fl_ui_encoders.c
    src/fl_ui_palettes.c
    src/fl_ui_fft.c
    src/fl_ui_pages_main.c
    src/fl_ui_pages_deep.c
    src/fl_ui_grp_home_edit.c
    src/fl_ui_grp_flt.c
    src/fl_ui_grp_env_lfo.c
    src/fl_ui_grp_fx.c
    src/fl_ui_grp_scl_arp.c
    src/fl_ui_grp_seq.c
    src/fl_ui_grp_save.c
    src/fl_ui_grp_sys.c
    src/fl_ui_seq_pianoroll.c
    src/fl_ui_seq_pro_pages.c
    src/fl_ui_grp_parity_ext.c
    src/fl_ui_grp_parity_ext2.c
    src/fl_ui_v28_deep_pages.c
    src/fl_ui_page_arranger.c
    src/fl_ui_page_arp.c
    src/fl_ui_page_livegen.c
    src/fl_ui_arp_vis.c
    src/fl_ui_vis_modern.c
    src/fl_ui_vis_engines.c
    src/fl_ui_vis_engines_ext.c
    src/fl_ui_vis_fx.c
    src/fl_ui_vis_master.c
    src/fl_ui_vis_gen.c
    src/fl_ui_vis3d.c
    src/fl_ui_raster.c
)
add_library(fl::ui_core ALIAS fl_ui_core)
add_library(fl_v2_ui_core ALIAS fl_ui_core)

target_include_directories(fl_ui_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(fl_ui_core
    PUBLIC fl::core fl::engines fl::presets fl::seq fl::fx fl::dsp
    PRIVATE fl_v2_warnings
)

if(NOT MSVC)
    target_link_libraries(fl_ui_core PUBLIC m)
endif()
