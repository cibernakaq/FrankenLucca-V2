# SPDX-License-Identifier: Apache-2.0
add_library(fl_wasm_demo_lib STATIC
    fl_wasm_demo_api.c
)
add_library(fl::wasm_demo ALIAS fl_wasm_demo_lib)

target_include_directories(fl_wasm_demo_lib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(fl_wasm_demo_lib
    PUBLIC fl::core fl::ui_core fl::seq fl::engines fl::presets
    PRIVATE fl_v2_warnings
)

if(EMSCRIPTEN)
    add_executable(FrankenLuccaV2_demo fl_wasm_demo_api.c)
    target_include_directories(FrankenLuccaV2_demo PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(FrankenLuccaV2_demo PRIVATE fl::core fl::ui_core fl::seq fl::engines fl::presets fl_v2_warnings)
    set_target_properties(FrankenLuccaV2_demo PROPERTIES OUTPUT_NAME "frankenlucca_v2_demo" SUFFIX ".js")
    target_link_options(FrankenLuccaV2_demo PRIVATE
        "-O2"
        "-sMODULARIZE=1"
        "-sSINGLE_FILE=0"
        "-sEXPORT_NAME=createFrankenLuccaV2"
        "-sALLOW_MEMORY_GROWTH=1"
        "-sINITIAL_MEMORY=33554432"
        "-sENVIRONMENT=web,worker"
        "-sEXPORTED_RUNTIME_METHODS=['ccall','cwrap','UTF8ToString','stringToUTF8','lengthBytesUTF8','HEAPU8','HEAPF32']"
        "-sEXPORTED_FUNCTIONS=['_malloc','_free','_fl_demo_create','_fl_demo_destroy','_fl_demo_engine_count','_fl_demo_engine_name','_fl_demo_engine_family','_fl_demo_engine_macro_name','_fl_demo_preset_count','_fl_demo_preset_name','_fl_demo_apply_preset','_fl_demo_meta_preset_count','_fl_demo_meta_preset_name','_fl_demo_apply_meta_preset','_fl_demo_set_param','_fl_demo_get_param','_fl_demo_note_on','_fl_demo_note_off','_fl_demo_all_notes_off','_fl_demo_midi_cc','_fl_demo_midi_pb','_fl_demo_midi_pressure','_fl_demo_midi_poly_at','_fl_demo_midi_clock_byte','_fl_demo_mutate','_fl_demo_undo','_fl_demo_seq_set_playing','_fl_demo_seq_set_bpm','_fl_demo_seq_set_fill','_fl_demo_gen_track','_fl_demo_set_tuning_preset','_fl_demo_load_tuning_scl','_fl_demo_ui_set_page','_fl_demo_ui_press_group_key','_fl_demo_ui_step_page','_fl_demo_ui_toggle_nav_map','_fl_demo_ui_set_draweq_band','_fl_demo_ui_is_phrase_page','_fl_demo_ui_phrase_preview_toggle','_fl_demo_ui_phrase_preview_stop','_fl_demo_ui_phrase_commit_to_seq','_fl_demo_ui_palette_count','_fl_demo_ui_palette_name','_fl_demo_ui_set_palette','_fl_demo_ui_touch','_fl_demo_ui_encoder','_fl_demo_ui_render_rgba','_fl_demo_process_interleaved','_fl_demo_get_momentary_lufs','_fl_demo_get_true_peak_db','_fl_demo_live_gen_apply','_fl_demo_live_gen_text_seed','_fl_demo_live_gen_export_uri','_fl_demo_live_gen_import_uri']"
    )
endif()
