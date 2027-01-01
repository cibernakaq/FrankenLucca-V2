# SPDX-License-Identifier: Apache-2.0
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
    src/fl_engine_meta.c
    src/fl_engine_registry.c
)
add_library(fl::engines ALIAS fl_engines)
add_library(fl_v2_engines ALIAS fl_engines)

target_include_directories(fl_engines PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(fl_engines
    PUBLIC fl::core fl::dsp fl::simd
    PRIVATE fl_v2_warnings
)

if(NOT MSVC)
    target_link_libraries(fl_engines PUBLIC m)
endif()
