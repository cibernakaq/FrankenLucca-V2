/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 tapetron_kernel.h) */
/* Internal declarations for #85 TAPE-TRON mechanical tape-replay synthesizer. */

#ifndef FL_TAPETRON_INTERNAL_H
#define FL_TAPETRON_INTERNAL_H

#include "fl_v2/fl_orig_dsp.h"
#include "fl_v2/fl_orig_wdf.h"

#include <stdint.h>

#define FL_TT_POLY    16u
#define FL_TT_STRIP_N 10u
#define FL_TT_PLAY_N  3u

enum {
    FL_TT_STRIP_0 = 0,
    FL_TT_STRIP_1,
    FL_TT_STRIP_2,
    FL_TT_STRIP_3,
    FL_TT_STRIP_4,
    FL_TT_STRIP_5,
    FL_TT_STRIP_6,
    FL_TT_STRIP_7,
    FL_TT_STRIP_8,
    FL_TT_STRIP_9
};

enum {
    FL_TT_PLAY_LOOP = 0,
    FL_TT_PLAY_8S_STOP,
    FL_TT_PLAY_8S_FADE
};

typedef struct fl_tt_strip_spec {
    float   det_st[3];
    float   saw_amt;
    float   pls_amt;
    float   pls_pw;
    float   tri_amt;
    float   oct_amt;
    float   f_hz[3];
    float   f_q[3];
    float   f_gain[3];
    float   dry_body;
    float   chiff_hz;
    float   chiff_amt;
    float   chiff_tau;
    float   air_amt;
    float   swell_tau;
    float   decay_tau;
    float   trem_depth;
    float   gain_trim;
    uint8_t layers;
    uint8_t is_mallet;
    uint8_t is_oct_up;
    uint8_t rsv;
} fl_tt_strip_spec_t;

typedef struct fl_tapetron_vst {
    float           ph_a[3];
    float           ph_b[3];
    float           svf_a[3][2];
    float           svf_b[3][2];
    float           noise_svf_a[2];
    float           noise_svf_b[2];
    float           eq_hpf_x1, eq_hpf_y1;
    float           eq_lpf_s1, eq_lpf_s2;
    float           eq_box_s1, eq_box_s2;
    float           hiss_lp, hiss_hp_x, hiss_hp_y;
    float           wow_ph, flt_ph;
    float           wow_rw, flt_rw, az_rw;
    float           tape_pos_s;
    float           tape_gain;
    float           note_elapsed_s;
    float           trem_ph;
    float           mech_env, mech_ph, splice_env;
    float           off_thump_env, off_thump_ph, dropout_env, dropout_tgt;
    float           head_bump_s1, head_bump_s2;
    float           az_lp_l, az_lp_r;
    float           dc_xl, dc_yl, dc_xr, dc_yr;
    float           adaa_l_x1, adaa_l_F1;
    float           adaa_r_x1, adaa_r_F1;
    fl_tpt_smooth_t sm_mix;
    fl_tpt_smooth_t sm_tone;
    fl_tpt_smooth_t sm_wow;
    fl_tpt_smooth_t sm_hiss;
    uint32_t        rng;
    uint32_t        last_splice_idx;
    float           vel01;
    uint8_t         inited;
    uint8_t         tape_stopped;
    uint8_t         prev_gate;
    uint8_t         rsv;
} fl_tapetron_vst_t;

typedef struct fl_tt_strip_coef {
    float a1[3];
    float a2[3];
    float a3[3];
    float n_a1;
    float n_a2;
    float n_a3;
} fl_tt_strip_coef_t;

typedef struct fl_tt_strip_env {
    float swell_e, swell_r;
    float dec_e,   dec_r;
    float br_e,    br_r;
    float chf_e,   chf_r;
} fl_tt_strip_env_t;

typedef struct fl_tt_strip_reg {
    fl_f32x4_t v_a1, v_a2, v_a3, v_fg;
    fl_f32x4_t svf_s1, svf_s2;
    fl_f32x4_t v_rat, v_amp;
    fl_f32x4_t v_dp, v_dp_r;
    float      ph[3];
    float      nsvf0, nsvf1;
    float      mul[3];
    float      inv_mul[3];
    float      norm;
    int        has_saw, has_pls, has_oct;
    int        has_swell, has_decay, has_chiff;
} fl_tt_strip_reg_t;

static inline float fl_tt_flushf(float x)
{
    if (!(x >= -32.0f && x <= 32.0f)) { return 0.0f; }
    return flm_flush(x);
}

static inline float fl_tt_wrap01(float x)
{
    x -= flm_floorf(x);
    if (x < 0.0f) { x += 1.0f; }
    if (x >= 1.0f) { x -= 1.0f; }
    return x;
}

static inline float fl_tt_wrap01_inc(float x)
{
    return (x >= 1.0f) ? (x - 1.0f) : x;
}

static inline float fl_tt_rand_bi(uint32_t *rng)
{
    uint32_t s = *rng;
    if (s == 0u) { s = 0x9E3779B9u; }
    s ^= s << 13u;
    s ^= s >> 17u;
    s ^= s << 5u;
    *rng = s;
    return ((float)(int32_t)(s >> 8u) * (1.0f / 8388608.0f)) - 1.0f;
}

static inline float fl_tt_sin_turns_f(float ph)
{
    float x = (ph - flm_floorf(ph + 0.5f)) * FLM_TAU;
    float x2 = x * x;
    float p = 1.345176048e-10f;
    p = p * x2 - 2.467706523e-08f;
    p = p * x2 + 2.752946668e-06f;
    p = p * x2 - 1.984015614e-04f;
    p = p * x2 + 8.333310417e-03f;
    p = p * x2 - 1.666666459e-01f;
    p = p * x2 + 9.999999946e-01f;
    return p * x;
}

static inline float fl_tt_tanh_f(float x)
{
    float x2, num, den;
    if (x >= 5.0f) { return 1.0f; }
    if (x <= -5.0f) { return -1.0f; }
    x2 = x * x;
    num = x * (((x2 + 378.0f) * x2 + 17325.0f) * x2 + 135135.0f);
    den = ((28.0f * x2 + 3150.0f) * x2 + 62370.0f) * x2 + 135135.0f;
    return flm_clampf(num / den, -1.0f, 1.0f);
}

/* Strip tables & fast SIMD evaluation (fl_tapetron_tables.c) */
extern const fl_tt_strip_spec_t FL_TT_STRIPS[FL_TT_STRIP_N];
void  fl_tt_build_strip_coef(const fl_tt_strip_spec_t *sp, float fs, float inv_fs,
                             fl_tt_strip_coef_t *c);
void  fl_tt_strip_env_init(fl_tt_strip_env_t *e, const fl_tt_strip_spec_t *sp,
                           float note_t, float inv_fs);
void  fl_tt_strip_reg_load(fl_tt_strip_reg_t *sr, const fl_tt_strip_spec_t *sp,
                           const fl_tt_strip_coef_t *sc, const fl_tt_strip_env_t *ev,
                           const float ph[3], const float svf[3][2], const float nsvf[2],
                           float note_t, float inv_fs);
void  fl_tt_strip_reg_store(const fl_tt_strip_reg_t *sr, float ph[3],
                            float svf[3][2], float nsvf[2]);
float fl_tt_eval_strip_fast(const fl_tt_strip_spec_t *sp, const fl_tt_strip_coef_t *sc,
                            fl_tt_strip_env_t *ev, fl_tt_strip_reg_t *sr,
                            float dt_base, float inv_dt_base, float wn,
                            float chf_mech_scale, float trem_lfo, float *out_side);

#endif /* FL_TAPETRON_INTERNAL_H */
