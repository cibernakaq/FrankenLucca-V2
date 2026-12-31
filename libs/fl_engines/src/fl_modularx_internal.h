/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 modular_x_kernel.h) */
/* Internal declarations for #88 MODULAR-X semi-modular TZFM / Wavefolder / LPG synth. */

#ifndef FL_MODULARX_INTERNAL_H
#define FL_MODULARX_INTERNAL_H

#include "fl_v2/fl_orig_dsp.h"
#include "fl_v2/fl_orig_wdf.h"

#include <stdint.h>

#define FL_MODX_POLY      16u
#define FL_MODX_MAX_CORDS 16u

enum {
    FL_MODX_SRC_OFF = 0,
    FL_MODX_SRC_VCO1,
    FL_MODX_SRC_VCO2,
    FL_MODX_SRC_VCO3,
    FL_MODX_SRC_NOISE,
    FL_MODX_SRC_FOLD,
    FL_MODX_SRC_RING,
    FL_MODX_SRC_SH,
    FL_MODX_SRC_SVF,
    FL_MODX_SRC_LPG,
    FL_MODX_SRC_ENV1,
    FL_MODX_SRC_ENV2,
    FL_MODX_SRC_LFO1,
    FL_MODX_SRC_LFO2,
    FL_MODX_SRC_S960,
    FL_MODX_SRC_RUNG,
    FL_MODX_SRC_N
};

enum {
    FL_MODX_DST_OFF = 0,
    FL_MODX_DST_VCO1_FM,
    FL_MODX_DST_VCO2_FM,
    FL_MODX_DST_VCO3_FM,
    FL_MODX_DST_FOLD_IN,
    FL_MODX_DST_FOLD_AMT,
    FL_MODX_DST_RING_A,
    FL_MODX_DST_RING_B,
    FL_MODX_DST_SVF_IN,
    FL_MODX_DST_SVF_CUT,
    FL_MODX_DST_LPG_IN,
    FL_MODX_DST_LPG_STRK,
    FL_MODX_DST_VCA_IN,
    FL_MODX_DST_VCA_CV,
    FL_MODX_DST_FBW,
    FL_MODX_DST_SLIN,
    FL_MODX_DST_N
};

enum {
    FL_MODX_FLT_SVF_LP  = 0u,
    FL_MODX_FLT_SVF_BP  = 1u,
    FL_MODX_FLT_SVF_HP  = 2u,
    FL_MODX_FLT_904A    = 3u,
    FL_MODX_FLT_904C_BP = 4u,
    FL_MODX_FLT_904C_NT = 5u,
    FL_MODX_FLT_N       = 6u
};

enum {
    FL_MODX_LOG_RING  = 0u,
    FL_MODX_LOG_MIN   = 1u,
    FL_MODX_LOG_MAX   = 2u,
    FL_MODX_LOG_XOR   = 3u,
    FL_MODX_LOG_XFADE = 4u,
    FL_MODX_LOG_N     = 5u
};

enum {
    FL_MODX_SCENE_AB = 0u,
    FL_MODX_SCENE_A  = 1u,
    FL_MODX_SCENE_B  = 2u
};

typedef struct fl_modx_cord {
    uint8_t src;
    uint8_t dst;
    int8_t  amt;
    uint8_t flags;
} fl_modx_cord_t;

typedef struct fl_modx_cfg {
    fl_modx_cord_t cords[FL_MODX_MAX_CORDS];
    uint8_t        n_cords;
    uint8_t        last_preset;
    uint8_t        active;
    uint8_t        vco1_oct;
    uint8_t        vco2_oct;
    uint8_t        vco3_oct;
    uint8_t        svf_mode;
    uint8_t        sh_rate;
    uint8_t        lfo2_rate;
    uint8_t        env2_dec;
    uint8_t        cp3_drive;
    uint8_t        vco_cfg;
    uint8_t        slope_cfg;
    uint8_t        rung_cfg;
    uint8_t        seq960_cfg;
    uint8_t        seq960_skip;
} fl_modx_cfg_t;

#if defined(__cplusplus)
static_assert(sizeof(fl_modx_cfg_t) == 80u, "fl_modx_cfg_t must be 80 bytes");
#else
_Static_assert(sizeof(fl_modx_cfg_t) == 80u, "fl_modx_cfg_t must be 80 bytes");
#endif

typedef struct fl_modx_voice {
    float    vco1_ph, vco2_ph, vco3_ph;
    float    lfo1_ph, lfo2_ph;
    float    sh_ph, sh_val;
    float    env1, env2;
    float    slope_v;
    float    svf_s1, svf_s2;
    float    svf_r_s1, svf_r_s2;
    float    lad_s1, lad_s2, lad_s3, lad_s4;
    float    hp_s1, hp_s2;
    float    lpg_env, lpg_lp;
    float    adaa_x1, adaa_F1;
    float    cp3_x1, cp3_F1;
    float    ping_imp;
    float    s960_ph, s960_val;
    float    rung_lp, rung_clk_prev;
    float    v_drift;
    float    z1[FL_MODX_SRC_N];
    float    dc_x, dc_y;
    uint32_t rng;
    uint8_t  s960_step;
    uint8_t  rung_sr;
    uint8_t  inited;
    uint8_t  slope_dir;
} fl_modx_voice_t;

typedef struct fl_modx_frame_in {
    float    fs;
    uint32_t base_inc;
    float    amp0;
    float    amp1;
    float    vfs_scale;
    float    shape_mod;
    float    cut_mod;
    float    bpm;
    float    mw01;
    uint32_t act_v;
    uint32_t vi;
    int32_t  note;
    int16_t  p[8];
} fl_modx_frame_in_t;

void fl_modx_note_on(fl_modx_voice_t *vs, uint32_t vi, uint8_t vel,
                     uint8_t note, uint32_t age, int env_active);
void fl_modx_render_f32(fl_modx_voice_t *vs, const fl_modx_cfg_t *cfg,
                        const fl_modx_frame_in_t *in,
                        float *out_l, float *out_r, uint32_t n);

#endif /* FL_MODULARX_INTERNAL_H */
