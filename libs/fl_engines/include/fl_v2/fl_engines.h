/* SPDX-License-Identifier: Apache-2.0 */
/* FrankenLucca V2 flagship synthesis engine registry (Apache-2.0). */

#ifndef FL_V2_ENGINES_H
#define FL_V2_ENGINES_H

#include "fl_v2/fl_core.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum fl_engine_index {
    FL_ENGINE_POLYBLEP   = 0,
    FL_ENGINE_VAPRO      = 1,
    FL_ENGINE_COLLIDE_NL = 2,
    FL_ENGINE_SEEDS      = 3,
    FL_ENGINE_HYPER8     = 4,
    FL_ENGINE_VITALIS    = 5,
    FL_ENGINE_TAPETRON   = 6,
    FL_ENGINE_ADD512     = 7,
    FL_ENGINE_MODULAR_X  = 8,
    FL_ENGINE_VOXPRO     = 9,
    FL_ENGINE_MOSAIC     = 10,
    FL_ENGINE_RAVE_AI    = 11,
    FL_ENGINE_GENDYN     = 12,
    FL_ENGINE_PIANO_PM   = 13,
    FL_ENGINE_PLATE_2D   = 14,
    FL_ENGINE_WIND_BOW   = 15,
    FL_ENGINE_TZFM_LPG   = 16,
    FL_ENGINE_PULSAR     = 17,
    FL_ENGINE_BRASS_LIP  = 18,
    FL_ENGINE_SWARM_3D   = 19,
    FL_ENGINE_SCANNED    = 20,
    FL_ENGINE_CHEBYSHEV  = 21,
    FL_ENGINE_PHISEM     = 22,
    FL_ENGINE_QUANTUM    = 23,
    FL_ENGINE_FAUNA      = 24,
    FL_ENGINE_WAVELET    = 25,
    FL_ENGINE_ATTRACTOR  = 26,
    FL_ENGINE_PORT_HAM   = 27,
    FL_ENGINE_MORPHO_RD  = 28,
    FL_ENGINE_SUBHARM    = 29,
    FL_ENGINE_DRUM_SYN   = 30,
    FL_ENGINE_DRAWBAR_R  = 31,
    FL_ENGINE_LYRIC_VOX  = 32,
    FL_ENGINE_LPC_BEND   = 33,
    FL_ENGINE_PHASE_VOC  = 34,
    FL_ENGINE_SPECTRA_SMS= 35,
    FL_ENGINE_WASSERSTEIN= 36,
    FL_ENGINE_ACID_303   = 37,
    FL_ENGINE_BYTEBEAT   = 38,
    FL_ENGINE_WGUIDE_K   = 39,
    FL_ENGINE_GLISSON    = 40,
    FL_ENGINE_ITER_MOD   = 41,
    FL_ENGINE_TEXTURA    = 42,
    FL_ENGINE_NOISE_PRO  = 43,
    FL_ENGINE_FRODHES    = 44,
    FL_ENGINE_PHASE_DIST = 45,
    FL_ENGINE_VOSIM_FOF  = 46,
    FL_ENGINE_WAVEFOLD_W = 47,
    FL_ENGINE_TERRAIN_2D = 48,
    FL_ENGINE_SUPERSAW_7 = 49,
    FL_ENGINE_MODAL_BAR  = 50,
    FL_ENGINE_VECTOR_4P  = 51,
    FL_ENGINE_MEMBRANE_DR= 52,
    FL_ENGINE_SYMP_SITAR = 53,
    FL_ENGINE_FBM_DRONE  = 54,
    FL_ENGINE_CHORD_MEM  = 55,
    FL_ENGINE_TIDAL_DS   = 56,
    FL_ENGINE_ADD64      = 57,
    FL_ENGINE_BS2        = 58,
    FL_ENGINE_GRIMM      = 59,
    FL_ENGINE_GRNSM      = 60,
    FL_ENGINE_FM6_DX     = 61,
    FL_ENGINE_PROPHET_R4 = 62,
    FL_ENGINE_MI_BRAIDS  = 63,
    FL_ENGINE_MI_RINGS   = 64,
    FL_ENGINE_MI_WARPS   = 65,
    FL_ENGINE_MI_PLAITS  = 66,
    FL_ENGINE_MI_ELEMENTS= 67,
    FL_ENGINE_ROMPLER_SF = 68,
    FL_ENGINE_WSEQ       = 69,
    FL_ENGINE_SLICE      = 70,
    FL_ENGINE_MI_BEADS   = 71,
    FL_ENGINE_USER_DSP      = 72,
    FL_ENGINE_VOXSING       = 73,
    FL_ENGINE_X0X_KIT       = 74,
    FL_ENGINE_SID8580       = 75,
    FL_ENGINE_STRING_BBD    = 76,
    FL_ENGINE_STRETCH_RESYN = 77,
    FL_ENGINE_LABYRINTH     = 78,
    FL_ENGINE_REGISTRY_COUNT
} fl_engine_index_t;

/* DX7-compatible 6-op FM patch parsed from 128/155/4104-byte .syx buffers. */
typedef struct fl_fm6_patch {
    uint8_t algorithm;
    uint8_t feedback;
    int8_t  transpose;
    char    name[11];
    float   op_level[6];
    float   op_ratio[6];
    float   op_decay[6];
} fl_fm6_patch_t;

/** Schema-validated serializer/parser `fl_fm6_parse_syx`. [Control thread] */
int fl_fm6_parse_syx(const uint8_t *data, size_t len, fl_fm6_patch_t *out_patch);

/** Read-only zone descriptor passed to `fl_rompler_sf_set_bank()`. */
typedef struct fl_rompler_zone_view {
    const float *pcm;
    uint32_t     frames;
    uint32_t     sample_rate;
    uint8_t      lo_key;
    uint8_t      hi_key;
    uint8_t      root_key;
    uint8_t      lo_vel;
    uint8_t      hi_vel;
    uint8_t      loop_enable;
    uint32_t     loop_start;
    uint32_t     loop_end;
    float        tune_cents;
} fl_rompler_zone_view_t;

/** Attach external multi-zone sample bank view to ROMPLER-SF per-instance shared state.
 * Pass zones=NULL or zone_count=0 to detach and revert to built-in instruments. [Control thread] */
int  fl_rompler_sf_set_bank(void *shared, const fl_rompler_zone_view_t *zones,
                            uint32_t zone_count);

/** Configure LABYRINTH per-instance dual shift-register extension state atomically. [Control thread] */
void fl_labyrinth_set_ext(void *shared, uint16_t reg_a, uint16_t reg_b,
                          uint8_t bits_a, uint8_t bits_b,
                          uint8_t chained, uint8_t freeze, float corrupt);

/** Load a custom float wavetable buffer into VITALIS user slot (0..3) and activate it.
 * Pass wt_samples=NULL or len<16 to deactivate user wavetable and return to built-in bank. [Control thread] */
int  fl_vitalis_set_user_wt(void *shared, uint32_t slot,
                            const float *wt_samples, uint32_t len);

extern const fl_engine_vtable_t fl_vtable_vapro;
extern const fl_engine_vtable_t fl_vtable_collide_nl;
extern const fl_engine_vtable_t fl_vtable_seeds;
extern const fl_engine_vtable_t fl_vtable_hyper8;
extern const fl_engine_vtable_t fl_vtable_vitalis;
extern const fl_engine_vtable_t fl_vtable_tapetron;
extern const fl_engine_vtable_t fl_vtable_add512;
extern const fl_engine_vtable_t fl_vtable_modularx;
extern const fl_engine_vtable_t fl_vtable_voxpro;
extern const fl_engine_vtable_t fl_vtable_mosaic;
extern const fl_engine_vtable_t fl_vtable_rave_ai;
extern const fl_engine_vtable_t fl_vtable_gendyn;
extern const fl_engine_vtable_t fl_vtable_piano_pm;
extern const fl_engine_vtable_t fl_vtable_plate2d;
extern const fl_engine_vtable_t fl_vtable_wind_bow;
extern const fl_engine_vtable_t fl_vtable_tzfm_lpg;
extern const fl_engine_vtable_t fl_vtable_pulsar;
extern const fl_engine_vtable_t fl_vtable_brass_lip;
extern const fl_engine_vtable_t fl_vtable_swarm3d;
extern const fl_engine_vtable_t fl_vtable_scanned;
extern const fl_engine_vtable_t fl_vtable_chebyshev;
extern const fl_engine_vtable_t fl_vtable_phisem;
extern const fl_engine_vtable_t fl_vtable_quantum;
extern const fl_engine_vtable_t fl_vtable_fauna;
extern const fl_engine_vtable_t fl_vtable_wavelet;
extern const fl_engine_vtable_t fl_vtable_attractor;
extern const fl_engine_vtable_t fl_vtable_portham;
extern const fl_engine_vtable_t fl_vtable_morpho_rd;
extern const fl_engine_vtable_t fl_vtable_subharm;
extern const fl_engine_vtable_t fl_vtable_drumsyn;
extern const fl_engine_vtable_t fl_vtable_drawbar;
extern const fl_engine_vtable_t fl_vtable_lyric_vox;
extern const fl_engine_vtable_t fl_vtable_lpc_bend;
extern const fl_engine_vtable_t fl_vtable_phase_voc;
extern const fl_engine_vtable_t fl_vtable_spectra_sms;
extern const fl_engine_vtable_t fl_vtable_wasserstein;
extern const fl_engine_vtable_t fl_vtable_acid303;
extern const fl_engine_vtable_t fl_vtable_bytebeat;
extern const fl_engine_vtable_t fl_vtable_wguide_k;
extern const fl_engine_vtable_t fl_vtable_glisson;
extern const fl_engine_vtable_t fl_vtable_iter_mod;
extern const fl_engine_vtable_t fl_vtable_textura;
extern const fl_engine_vtable_t fl_vtable_noise_pro;
extern const fl_engine_vtable_t fl_vtable_frodhes;
extern const fl_engine_vtable_t fl_vtable_phase_dist;
extern const fl_engine_vtable_t fl_vtable_vosim_fof;
extern const fl_engine_vtable_t fl_vtable_wavefold_w;
extern const fl_engine_vtable_t fl_vtable_terrain2d;
extern const fl_engine_vtable_t fl_vtable_supersaw7;
extern const fl_engine_vtable_t fl_vtable_modal_bar;
extern const fl_engine_vtable_t fl_vtable_vector4p;
extern const fl_engine_vtable_t fl_vtable_membrane_dr;
extern const fl_engine_vtable_t fl_vtable_symp_sitar;
extern const fl_engine_vtable_t fl_vtable_fbm_drone;
extern const fl_engine_vtable_t fl_vtable_chord_mem;
extern const fl_engine_vtable_t fl_vtable_tidal_ds;
extern const fl_engine_vtable_t fl_vtable_add64;
extern const fl_engine_vtable_t fl_vtable_bs2;
extern const fl_engine_vtable_t fl_vtable_grimm;
extern const fl_engine_vtable_t fl_vtable_grnsm;
extern const fl_engine_vtable_t fl_vtable_fm6_dx;
extern const fl_engine_vtable_t fl_vtable_prophet_r4;
extern const fl_engine_vtable_t fl_vtable_mi_braids;
extern const fl_engine_vtable_t fl_vtable_mi_rings;
extern const fl_engine_vtable_t fl_vtable_mi_warps;
extern const fl_engine_vtable_t fl_vtable_mi_plaits;
extern const fl_engine_vtable_t fl_vtable_mi_elements;
extern const fl_engine_vtable_t fl_vtable_rompler_sf;
extern const fl_engine_vtable_t fl_vtable_wseq;
extern const fl_engine_vtable_t fl_vtable_slice;
extern const fl_engine_vtable_t fl_vtable_mi_beads;
extern const fl_engine_vtable_t fl_vtable_userdsp;
extern const fl_engine_vtable_t fl_vtable_voxsing;
extern const fl_engine_vtable_t fl_vtable_x0x_kit;
extern const fl_engine_vtable_t fl_vtable_sid8580;
extern const fl_engine_vtable_t fl_vtable_string_bbd;
extern const fl_engine_vtable_t fl_vtable_stretch_resyn;
extern const fl_engine_vtable_t fl_vtable_labyrinth;

const fl_engine_vtable_t *fl_engine_vapro_vtable(void);
const fl_engine_vtable_t *fl_engine_collide_nl_vtable(void);
const fl_engine_vtable_t *fl_engine_seeds_vtable(void);
const fl_engine_vtable_t *fl_engine_hyper8_vtable(void);
const fl_engine_vtable_t *fl_engine_vitalis_vtable(void);
const fl_engine_vtable_t *fl_engine_tapetron_vtable(void);
const fl_engine_vtable_t *fl_engine_add512_vtable(void);
const fl_engine_vtable_t *fl_engine_modularx_vtable(void);
const fl_engine_vtable_t *fl_engine_voxpro_vtable(void);
const fl_engine_vtable_t *fl_engine_mosaic_vtable(void);
const fl_engine_vtable_t *fl_engine_rave_ai_vtable(void);
const fl_engine_vtable_t *fl_engine_gendyn_vtable(void);
const fl_engine_vtable_t *fl_engine_piano_pm_vtable(void);
const fl_engine_vtable_t *fl_engine_plate2d_vtable(void);
const fl_engine_vtable_t *fl_engine_wind_bow_vtable(void);
const fl_engine_vtable_t *fl_engine_tzfm_lpg_vtable(void);
const fl_engine_vtable_t *fl_engine_pulsar_vtable(void);
const fl_engine_vtable_t *fl_engine_brass_lip_vtable(void);
const fl_engine_vtable_t *fl_engine_swarm3d_vtable(void);
const fl_engine_vtable_t *fl_engine_scanned_vtable(void);
const fl_engine_vtable_t *fl_engine_chebyshev_vtable(void);
const fl_engine_vtable_t *fl_engine_phisem_vtable(void);
const fl_engine_vtable_t *fl_engine_quantum_vtable(void);
const fl_engine_vtable_t *fl_engine_fauna_vtable(void);
const fl_engine_vtable_t *fl_engine_wavelet_vtable(void);
const fl_engine_vtable_t *fl_engine_attractor_vtable(void);
const fl_engine_vtable_t *fl_engine_portham_vtable(void);
const fl_engine_vtable_t *fl_engine_morpho_rd_vtable(void);
const fl_engine_vtable_t *fl_engine_subharm_vtable(void);
const fl_engine_vtable_t *fl_engine_drumsyn_vtable(void);
const fl_engine_vtable_t *fl_engine_drawbar_vtable(void);
const fl_engine_vtable_t *fl_engine_lyric_vox_vtable(void);
const fl_engine_vtable_t *fl_engine_lpc_bend_vtable(void);
const fl_engine_vtable_t *fl_engine_phase_voc_vtable(void);
const fl_engine_vtable_t *fl_engine_spectra_sms_vtable(void);
const fl_engine_vtable_t *fl_engine_wasserstein_vtable(void);
const fl_engine_vtable_t *fl_engine_acid303_vtable(void);
const fl_engine_vtable_t *fl_engine_bytebeat_vtable(void);
const fl_engine_vtable_t *fl_engine_wguide_k_vtable(void);
const fl_engine_vtable_t *fl_engine_glisson_vtable(void);
const fl_engine_vtable_t *fl_engine_iter_mod_vtable(void);
const fl_engine_vtable_t *fl_engine_textura_vtable(void);
const fl_engine_vtable_t *fl_engine_noise_pro_vtable(void);
const fl_engine_vtable_t *fl_engine_frodhes_vtable(void);
const fl_engine_vtable_t *fl_engine_phase_dist_vtable(void);
const fl_engine_vtable_t *fl_engine_vosim_fof_vtable(void);
const fl_engine_vtable_t *fl_engine_wavefold_w_vtable(void);
const fl_engine_vtable_t *fl_engine_terrain2d_vtable(void);
const fl_engine_vtable_t *fl_engine_supersaw7_vtable(void);
const fl_engine_vtable_t *fl_engine_modal_bar_vtable(void);
const fl_engine_vtable_t *fl_engine_vector4p_vtable(void);
const fl_engine_vtable_t *fl_engine_membrane_dr_vtable(void);
const fl_engine_vtable_t *fl_engine_symp_sitar_vtable(void);
const fl_engine_vtable_t *fl_engine_fbm_drone_vtable(void);
const fl_engine_vtable_t *fl_engine_chord_mem_vtable(void);
const fl_engine_vtable_t *fl_engine_tidal_ds_vtable(void);
const fl_engine_vtable_t *fl_engine_add64_vtable(void);
const fl_engine_vtable_t *fl_engine_bs2_vtable(void);
const fl_engine_vtable_t *fl_engine_grimm_vtable(void);
const fl_engine_vtable_t *fl_engine_grnsm_vtable(void);
const fl_engine_vtable_t *fl_engine_fm6_dx_vtable(void);
const fl_engine_vtable_t *fl_engine_prophet_r4_vtable(void);
const fl_engine_vtable_t *fl_engine_mi_braids_vtable(void);
const fl_engine_vtable_t *fl_engine_mi_rings_vtable(void);
const fl_engine_vtable_t *fl_engine_mi_warps_vtable(void);
const fl_engine_vtable_t *fl_engine_mi_plaits_vtable(void);
const fl_engine_vtable_t *fl_engine_mi_elements_vtable(void);
const fl_engine_vtable_t *fl_engine_rompler_sf_vtable(void);

/** Query current state or metadata via `fl_engines_get_registry`. [Thread-safe] */
uint32_t    fl_engines_get_registry(const fl_engine_vtable_t *const **out_list);
void        fl_engines_attach_config(fl_core_config_t *cfg);
const char *fl_engine_family_name(uint32_t engine_id);
/** Return static display name string from `fl_engine_macro_name`. [Thread-safe] */
const char *fl_engine_macro_name(uint32_t engine_id, uint32_t macro_idx);
const char *fl_fx_param_name(uint32_t fx_type, uint32_t param_idx);

/* v3.0.0 Acyclic engine-shared control bridges (call from hosts/control thread). */
void fl_engines_sync_labyrinth(fl_core_t *core, uint16_t reg_a, uint16_t reg_b,
                               uint8_t bits_a, uint8_t bits_b,
                               uint8_t chained, uint8_t freeze, float corrupt);
int  fl_engines_vitalis_set_user_wt(fl_core_t *core, uint32_t slot,
                                    const float *pcm, uint32_t len);
int  fl_engines_load_sf2_and_bind(fl_core_t *core, const uint8_t *data, size_t len);
int  fl_engines_load_wav_and_bind(fl_core_t *core, const uint8_t *data, size_t len);
void fl_engines_detach_rompler_bank(fl_core_t *core);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_ENGINES_H */
