/* SPDX-License-Identifier: Apache-2.0 */
/* Zero-global immutable synthesis engine registry (Law #1: .rodata only). */

#include "fl_v2/fl_engines.h"

#include <stddef.h>

static const fl_engine_vtable_t *const k_fl_engine_registry[FL_ENGINE_REGISTRY_COUNT] = {
    &fl_vtable_polyblep,
    &fl_vtable_vapro,
    &fl_vtable_collide_nl,
    &fl_vtable_seeds,
    &fl_vtable_hyper8,
    &fl_vtable_vitalis,
    &fl_vtable_tapetron,
    &fl_vtable_add512,
    &fl_vtable_modularx,
    &fl_vtable_voxpro,
    &fl_vtable_mosaic,
    &fl_vtable_rave_ai,
    &fl_vtable_gendyn,
    &fl_vtable_piano_pm,
    &fl_vtable_plate2d,
    &fl_vtable_wind_bow,
    &fl_vtable_tzfm_lpg,
    &fl_vtable_pulsar,
    &fl_vtable_brass_lip,
    &fl_vtable_swarm3d,
    &fl_vtable_scanned,
    &fl_vtable_chebyshev,
    &fl_vtable_phisem,
    &fl_vtable_quantum,
    &fl_vtable_fauna,
    &fl_vtable_wavelet,
    &fl_vtable_attractor,
    &fl_vtable_portham,
    &fl_vtable_morpho_rd,
    &fl_vtable_subharm,
    &fl_vtable_drumsyn,
    &fl_vtable_drawbar,
    &fl_vtable_lyric_vox,
    &fl_vtable_lpc_bend,
    &fl_vtable_phase_voc,
    &fl_vtable_spectra_sms,
    &fl_vtable_wasserstein,
    &fl_vtable_acid303,
    &fl_vtable_bytebeat,
    &fl_vtable_wguide_k,
    &fl_vtable_glisson,
    &fl_vtable_iter_mod,
    &fl_vtable_textura,
    &fl_vtable_noise_pro,
    &fl_vtable_frodhes,
    &fl_vtable_phase_dist,
    &fl_vtable_vosim_fof,
    &fl_vtable_wavefold_w,
    &fl_vtable_terrain2d,
    &fl_vtable_supersaw7,
    &fl_vtable_modal_bar,
    &fl_vtable_vector4p,
    &fl_vtable_membrane_dr,
    &fl_vtable_symp_sitar,
    &fl_vtable_fbm_drone,
    &fl_vtable_chord_mem,
    &fl_vtable_tidal_ds,
    &fl_vtable_add64,
    &fl_vtable_bs2,
    &fl_vtable_grimm,
    &fl_vtable_grnsm,
    &fl_vtable_fm6_dx,
    &fl_vtable_prophet_r4,
    &fl_vtable_mi_braids,
    &fl_vtable_mi_rings,
    &fl_vtable_mi_warps,
    &fl_vtable_mi_plaits,
    &fl_vtable_mi_elements,
    &fl_vtable_rompler_sf,
    &fl_vtable_wseq,
    &fl_vtable_slice,
    &fl_vtable_mi_beads,
    &fl_vtable_userdsp,
    &fl_vtable_voxsing,
    &fl_vtable_x0x_kit,
    &fl_vtable_sid8580,
    &fl_vtable_string_bbd,
    &fl_vtable_stretch_resyn,
    &fl_vtable_labyrinth
};

uint32_t fl_engines_get_registry(const fl_engine_vtable_t *const **out_list)
{
    if (out_list != NULL) {
        *out_list = k_fl_engine_registry;
    }
    return (uint32_t)FL_ENGINE_REGISTRY_COUNT;
}

void fl_engines_attach_config(fl_core_config_t *cfg)
{
    if (cfg == NULL) {
        return;
    }
    cfg->engines = k_fl_engine_registry;
    cfg->engine_count = (uint32_t)FL_ENGINE_REGISTRY_COUNT;
}
