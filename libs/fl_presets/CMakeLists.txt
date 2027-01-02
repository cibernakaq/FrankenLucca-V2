# SPDX-License-Identifier: Apache-2.0
add_library(fl_presets STATIC
    src/fl_presets_bank_a.c
    src/fl_presets_bank_b.c
    src/fl_presets_bank_c.c
    src/fl_presets_bank_d.c
    src/fl_presets_bank_e.c
    src/fl_presets_bank_f.c
    src/fl_presets_bank_g.c
    src/fl_presets_bank_h.c
    src/fl_presets_bank_i.c
    src/fl_presets_bank_j.c
    src/fl_presets_bank_k.c
    src/fl_presets_bank_l.c
    src/fl_presets_bank_m.c
    src/fl_presets_bank_n.c
    src/fl_presets_bank_o.c
    src/fl_presets_bank_p.c
    src/fl_presets_bank_q.c
    src/fl_presets_bank_r.c
    src/fl_presets_bank_s.c
    src/fl_presets_bank_t.c
    src/fl_presets_bank_u.c
    src/fl_presets_bank_v.c
    src/fl_presets_bank_w.c
    src/fl_presets_bank_x.c
    src/fl_presets_bank_y.c
    src/fl_presets_bank_z.c
    src/fl_presets_bank_z2.c
    src/fl_presets_bank_v27.c
    src/fl_presets.c
    src/fl_fxp.c
    src/fl_meta_preset.c
)
add_library(fl::presets ALIAS fl_presets)
add_library(fl_v2_presets ALIAS fl_presets)

target_include_directories(fl_presets PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(fl_presets
    PUBLIC fl::core fl::engines fl::fx fl::seq
    PRIVATE fl_v2_warnings
)

if(NOT MSVC)
    target_link_libraries(fl_presets PUBLIC m)
endif()
