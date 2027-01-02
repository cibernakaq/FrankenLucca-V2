# SPDX-License-Identifier: Apache-2.0
# Isolated pure MIT Mutable Instruments DSP vendor library (zero GPL, zero warning leakage).
set(FL_MI_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../third_party/mi)

add_library(fl_mi_vendor STATIC
    ${FL_MI_DIR}/stmlib/dsp/units.cc
    ${FL_MI_DIR}/stmlib/utils/random.cc
    ${FL_MI_DIR}/braids/analog_oscillator.cc
    ${FL_MI_DIR}/braids/digital_oscillator.cc
    ${FL_MI_DIR}/braids/macro_oscillator.cc
    ${FL_MI_DIR}/braids/resources.cc
    ${FL_MI_DIR}/rings/dsp/fm_voice.cc
    ${FL_MI_DIR}/rings/dsp/resonator.cc
    ${FL_MI_DIR}/rings/dsp/string.cc
    ${FL_MI_DIR}/rings/resources.cc
    ${FL_MI_DIR}/warps/dsp/filter_bank.cc
    ${FL_MI_DIR}/warps/dsp/modulator.cc
    ${FL_MI_DIR}/warps/dsp/oscillator.cc
    ${FL_MI_DIR}/warps/dsp/vocoder.cc
    ${FL_MI_DIR}/warps/resources.cc
)
target_include_directories(fl_mi_vendor PUBLIC ${FL_MI_DIR})
target_compile_definitions(fl_mi_vendor PUBLIC TEST=1 _USE_MATH_DEFINES NOMINMAX)
if(MSVC)
    target_compile_options(fl_mi_vendor PRIVATE /w)
else()
    target_compile_options(fl_mi_vendor PRIVATE -w)
endif()

# Isolated C++17 bridge over MIT signalsmith-stretch + signalsmith-linear
# (zero warning leakage into fl_v2_warnings).
add_library(fl_engines_vendor_bridges STATIC
    src/fl_stretch_bridge.cpp
)
target_compile_features(fl_engines_vendor_bridges PRIVATE cxx_std_17)
target_compile_definitions(fl_engines_vendor_bridges PRIVATE _USE_MATH_DEFINES NOMINMAX)
target_include_directories(fl_engines_vendor_bridges PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/../../third_party/signalsmith-stretch/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../third_party/signalsmith-linear/include
)
if(MSVC)
    target_compile_options(fl_engines_vendor_bridges PRIVATE /w)
else()
    target_compile_options(fl_engines_vendor_bridges PRIVATE -w)
endif()

add_library(fl_engines STATIC
    src/fl_engine_vapro.c
    src/fl_collide_nl_tables.c
    src/fl_engine_collide_nl.c
    src/fl_seeds_tables.c
    src/fl_engine_seeds.c
    src/fl_hyper8_tables.c
    src/fl_hyper8_dsp.c
    src/fl_hyper8_dag.c
    src/fl_hyper8_render.c
    src/fl_engine_hyper8.c
    src/fl_vitalis_fft.c
    src/fl_engine_vitalis.c
    src/fl_eng_vitalis_ext.c
    src/fl_eng_guitar_art.c
    src/fl_tapetron_tables.c
    src/fl_engine_tapetron.c
    src/fl_engine_add512.c
    src/fl_modularx_dsp.c
    src/fl_engine_modularx.c
    src/fl_voxpro_tables.c
    src/fl_voxpro_dsp.c
    src/fl_engine_voxpro.c
    src/fl_mosaic_corpus.c
    src/fl_engine_mosaic.c
    src/fl_engine_rave_ai.c
    src/fl_engine_gendyn.c
    src/fl_engine_piano_pm.c
    src/fl_plate2d_fdtd.c
    src/fl_engine_plate2d.c
    src/fl_engine_wind_bow.c
    src/fl_engine_tzfm_lpg.c
    src/fl_engine_pulsar.c
    src/fl_engine_brass_lip.c
    src/fl_engine_swarm3d.c
    src/fl_engine_scanned.c
    src/fl_engine_chebyshev.c
    src/fl_engine_phisem.c
    src/fl_engine_quantum.c
    src/fl_engine_fauna.c
    src/fl_engine_wavelet.c
    src/fl_engine_attractor.c
    src/fl_engine_portham.c
    src/fl_engine_morpho_rd.c
    src/fl_engine_subharm.c
    src/fl_engine_drumsyn.c
    src/fl_engine_drawbar.c
    src/fl_engine_lyric_vox.c
    src/fl_engine_lpc_bend.c
    src/fl_engine_phase_voc.c
    src/fl_engine_spectra_sms.c
    src/fl_engine_wasserstein.c
    src/fl_engine_acid303.c
    src/fl_engine_bytebeat.c
    src/fl_engine_wguide_k.c
    src/fl_engine_glisson.c
    src/fl_engine_iter_mod.c
    src/fl_engine_textura.c
    src/fl_engine_noise_pro.c
    src/fl_engine_frodhes.c
    src/fl_engine_phase_dist.c
    src/fl_engine_vosim_fof.c
    src/fl_engine_wavefold_w.c
    src/fl_engine_terrain2d.c
    src/fl_engine_supersaw7.c
    src/fl_engine_modal_bar.c
    src/fl_engine_vector4p.c
    src/fl_engine_membrane_dr.c
    src/fl_engine_symp_sitar.c
    src/fl_engine_fbm_drone.c
    src/fl_engine_chord_mem.c
    src/fl_tidal_ds_osc.c
    src/fl_tidal_ds_flt.c
    src/fl_engine_tidal_ds.c
    src/fl_engine_add64.c
    src/fl_engine_bs2.c
    src/fl_engine_grimm.c
    src/fl_engine_grnsm.c
    src/fl_engine_fm6_dx.c
    src/fl_engine_prophet_r4.c
    src/fl_engine_mi_braids.cpp
    src/fl_engine_mi_rings.cpp
    src/fl_engine_mi_warps.cpp
    src/fl_engine_mi_plaits.c
    src/fl_engine_mi_elements.c
    src/fl_engine_rompler_sf.c
    src/fl_engine_wseq.c
    src/fl_engine_slice.c
    src/fl_engine_mi_beads.c
    src/fl_engine_userdsp.c
    src/fl_engine_voxsing.c
    src/fl_engine_x0x_kit.c
    src/fl_engine_sid8580.c
    src/fl_engine_string_bbd.c
    src/fl_engine_stretch_resyn.c
    src/fl_engine_labyrinth.c
    src/fl_engine_meta.c
    src/fl_engine_registry.c
    src/fl_engines_v30_bridge.c
)
add_library(fl::engines ALIAS fl_engines)
add_library(fl_v2_engines ALIAS fl_engines)

target_include_directories(fl_engines PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(fl_engines
    PUBLIC fl::core fl::dsp fl::simd
    PRIVATE fl::audio_io fl_mi_vendor fl_engines_vendor_bridges fl_v2_warnings
)

if(NOT MSVC)
    target_link_libraries(fl_engines PUBLIC m)
endif()
