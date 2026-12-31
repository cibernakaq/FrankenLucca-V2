# SPDX-License-Identifier: Apache-2.0
add_library(fl_wasm_demo_lib STATIC
    fl_wasm_demo_api.c
)
add_library(fl::wasm_demo ALIAS fl_wasm_demo_lib)

target_include_directories(fl_wasm_demo_lib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(fl_wasm_demo_lib
    PUBLIC fl::core fl::seq fl::engines fl::presets
    PRIVATE fl_v2_warnings
)

if(EMSCRIPTEN)
    add_executable(FrankenLuccaV2_demo fl_wasm_demo_api.c)
    target_include_directories(FrankenLuccaV2_demo PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(FrankenLuccaV2_demo PRIVATE fl::core fl::seq fl::engines fl::presets fl_v2_warnings)
    set_target_properties(FrankenLuccaV2_demo PROPERTIES OUTPUT_NAME "frankenlucca_v2_demo" SUFFIX ".js")
    target_link_options(FrankenLuccaV2_demo PRIVATE
        "-sMODULARIZE=1"
        "-sEXPORT_NAME=createFrankenLuccaV2"
        "-sALLOW_MEMORY_GROWTH=1"
        "-sENVIRONMENT=web,worker"
        "-sEXPORTED_RUNTIME_METHODS=['ccall','cwrap','UTF8ToString','stringToUTF8','lengthBytesUTF8']"
        "-sEXPORTED_FUNCTIONS=['_malloc','_free','_fl_demo_create','_fl_demo_destroy','_fl_demo_engine_count','_fl_demo_engine_name','_fl_demo_preset_count','_fl_demo_preset_name','_fl_demo_apply_preset','_fl_demo_set_param','_fl_demo_note_on','_fl_demo_note_off','_fl_demo_all_notes_off','_fl_demo_seq_set_playing','_fl_demo_seq_set_bpm','_fl_demo_gen_track','_fl_demo_set_tuning_preset','_fl_demo_load_tuning_scl','_fl_demo_process_interleaved','_fl_demo_get_momentary_lufs','_fl_demo_get_true_peak_db']"
    )
endif()
