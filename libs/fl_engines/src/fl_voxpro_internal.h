/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 voxpro_kernel.h) */
/* Internal declarations for #52 VOX PRO v2 formant/FOF & AUTO-SATB choir synth. */

#ifndef FL_VOXPRO_INTERNAL_H
#define FL_VOXPRO_INTERNAL_H

#include "fl_v2/fl_orig_dsp.h"
#include "fl_v2/fl_orig_wdf.h"

#include <stdint.h>

#define FL_VXP_POLY 16u

enum {
    FL_VXT_SOPR = 0,
    FL_VXT_ALTO,
    FL_VXT_TENR,
    FL_VXT_BASS,
    FL_VXT_CHLD,
    FL_VXT_ROBT,
    FL_VXT_CYBG,
    FL_VXT_BARITN,
    FL_VXT_CONTRL,
    FL_VXT_MONSTR,
    FL_VXT_SPECTR,
    FL_VXT_N
};

enum {
    FL_VXP2_REG_AUTO     = 0,
    FL_VXP2_REG_CHEST    = 1,
    FL_VXP2_REG_MIXED    = 2,
    FL_VXP2_REG_HEAD     = 3,
    FL_VXP2_REG_FALSETTO = 4,
    FL_VXP2_REG_FRY      = 5,
    FL_VXP2_REG_N        = 6
};

enum {
    FL_VXP2_ARTIC_NONE     = 0,
    FL_VXP2_ARTIC_NASAL    = 1,
    FL_VXP2_ARTIC_LIQUID   = 2,
    FL_VXP2_ARTIC_SIB      = 3,
    FL_VXP2_ARTIC_UNV_PLOS = 4,
    FL_VXP2_ARTIC_VOI_PLOS = 5,
    FL_VXP2_ARTIC_BREATHY  = 6,
    FL_VXP2_ARTIC_N        = 7
};

enum {
    FL_VXP2_DIPH_OFF = 0,
    FL_VXP2_DIPH_AI,
    FL_VXP2_DIPH_EI,
    FL_VXP2_DIPH_OI,
    FL_VXP2_DIPH_AU,
    FL_VXP2_DIPH_OU,
    FL_VXP2_DIPH_IA,
    FL_VXP2_DIPH_UA,
    FL_VXP2_DIPH_N
};

enum {
    FL_VXP2_MEL_IN_OFF = 0,
    FL_VXP2_MEL_IN_SCOOP,
    FL_VXP2_MEL_IN_GRACE_UP,
    FL_VXP2_MEL_IN_GRACE_DN,
    FL_VXP2_MEL_IN_TURN,
    FL_VXP2_MEL_IN_N
};

enum {
    FL_VXP2_MEL_OUT_OFF = 0,
    FL_VXP2_MEL_OUT_FALL_OFF,
    FL_VXP2_MEL_OUT_TRAILING_VIB,
    FL_VXP2_MEL_OUT_FLIP_UP,
    FL_VXP2_MEL_OUT_N
};

enum {
    FL_VXP2_POLY_SOLO = 0,
    FL_VXP2_POLY_SATB,
    FL_VXP2_POLY_SATB_OCT,
    FL_VXP2_POLY_N
};

typedef struct fl_vxp2_cfg {
    uint8_t reg_mode;
    uint8_t artic_type;
    uint8_t diphthong_id;
    uint8_t melisma_in;
    uint8_t melisma_out;
    uint8_t melisma_amt;
    uint8_t poly_mode;
    uint8_t stage_pan;
    uint8_t vib_delay;
    uint8_t vib_rate;
    uint8_t vib_depth;
    uint8_t humanize;
} fl_vxp2_cfg_t;

typedef struct fl_vxp2_voice {
    uint8_t  inited;
    uint32_t rng;
    float ph, ph_ch1, ph_ch2, ph_oct;
    float sub_ph, rob_ph;
    float vib_ph, drift_ph;
    float drift_g0, drift_g1;
    float fof_p1, fof_p2, fof_e1, fof_e2;
    float ot_ph;
    float s1[5], s2[5];
    float nas_s1, nas_s2;
    float sib_s1, sib_s2, sib2_s1, sib2_s2;
    float ch_s1, ch_s2, ch_lp;
    float tilt_lp, br_lp;
    float pink0, pink1, pink2;
    float rms_env;
    float dc_x, dc_y;
    float fry_x1, fry_F1;
    float adaa_l_x1, adaa_l_F1;
    float adaa_r_x1, adaa_r_F1;
    float age_sec, rel_sec;
    float stagger_sec;
    float pitch_st_cur;
    float vib_env;
    float dip_q;
    float prev_f[5], prev_k[5], prev_w[5];
    uint8_t svf_primed;
    fl_tpt_smooth_t sm_tilt;
    fl_tpt_smooth_t sm_oq;
} fl_vxp2_voice_t;

extern const uint16_t FL_VXP_F[8][5];
extern const uint16_t FL_VXP_TRACT_SCL[FL_VXT_N];
extern const uint16_t FL_VXP_TRACT_BW[FL_VXT_N];
extern const uint16_t FL_VXP_TRACT_OQ[FL_VXT_N];
extern const uint16_t FL_VXP_BASE_BW[5];
extern const uint8_t  FL_VXP2_DIPH_V[FL_VXP2_DIPH_N][2];

static inline uint32_t fl_vxp_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x71D34B9Au;
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    *s = x;
    return x;
}

static inline float fl_vxp2_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f)) { return 0.0f; }
    return flm_flush(x);
}

static inline float fl_vxp2_bipo(uint32_t *s)
{
    return (float)(fl_vxp_rng(s) >> 8u) * (1.0f / 8388608.0f) - 1.0f;
}

static inline float fl_vxp2_sin_turns(float ph)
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

/* Tables & LF/ADAA helpers (fl_voxpro_tables.c) */
float      fl_vxp2_perlin(float *ph, float *g0, float *g1, float inc, uint32_t *rng);
void       fl_vxp2_svf_coef(float fc_hz, float bw_hz, float fs,
                            float *a1, float *a2, float *a3, float *kq);
void       fl_vxp2_svf_step(float in, float a1, float a2, float a3,
                            float *s1, float *s2, float *lp, float *bp);
float      fl_vxp2_fast_exp2f(float x);
float      fl_vxp2_fast_expf(float x);
double     fl_vxp2_tanh_F1_d(double x);
void       fl_vxp2_tanh_adaa1_pair(float xl, float xr,
                                   float *lx1, float *lF1,
                                   float *rx1, float *rF1,
                                   float *yl, float *yr);
float      fl_vxp2_asym_tanh_adaa1_hoisted(float x, float bias,
                                           double tb, double inv_d0, double lb,
                                           float *x1, double *F1_prev);
float      fl_vxp2_lf_pulse_fast(float ph, float dt, float tp, float te, float ta,
                                 float inv_tp, float inv_te_tp, float inv_ta, float a_pos);
fl_f32x4_t fl_vxp2_lf_pulse4(fl_f32x4_t v_ph, float dt, float tp, float te, float ta,
                             float inv_tp, float inv_te_tp, float inv_ta, float a_pos);
uint32_t   fl_vxp2_resolve_tract(uint32_t base_tract, uint32_t poly_mode, uint8_t note);
uint32_t   fl_vxp2_resolve_reg(const fl_vxp2_cfg_t *cfg, uint32_t eff_tract,
                               uint8_t note, uint8_t vel, int32_t growl);
void       fl_vxp2_interp_vowel(float pos07, float f_out[5]);

/* DSP core (fl_voxpro_dsp.c) */
void fl_vxp2_default_cfg(fl_vxp2_cfg_t *cfg);
void fl_vxp2_note_on(fl_vxp2_voice_t *vs, const fl_vxp2_cfg_t *cfg,
                     const fl_orig_voice_in_t *in, uint32_t age,
                     uint32_t ti, uint32_t vi);
void fl_vxp2_render_core(fl_vxp2_voice_t *vs, const fl_vxp2_cfg_t *cfg,
                         const fl_orig_voice_in_t *in,
                         float f0_base_hz, float amp0, float amp1,
                         float mw01, uint32_t act_voices, uint32_t ti, uint32_t vi,
                         float *out_l, float *out_r, uint32_t n);

#endif /* FL_VOXPRO_INTERNAL_H */
