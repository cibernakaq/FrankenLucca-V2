/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 vitalis_spectral_kernel.h) */
/* Internal declarations for #61 VITALIS spectral morphing & PADsynth engine. */

#ifndef FL_VITALIS_INTERNAL_H
#define FL_VITALIS_INTERNAL_H

#include "fl_v2/fl_orig_dsp.h"

#include <stdint.h>

#define FL_VTL_WT_N        256u
#define FL_VTL_FFT_M       128u
#define FL_VTL_HARM        64u
#define FL_VTL_UNISON_MAX  8u
#define FL_VTL_BANK_FRAMES 8u

enum {
    FL_VTL_SPCT_NONE = 0,
    FL_VTL_SPCT_VOCODE,
    FL_VTL_SPCT_FORMNT,
    FL_VTL_SPCT_HARM,
    FL_VTL_SPCT_INHARM,
    FL_VTL_SPCT_SMEAR,
    FL_VTL_SPCT_PHASE,
    FL_VTL_SPCT_SHEPRD,
    FL_VTL_SPCT_PADSNT,
    FL_VTL_SPCT_N
};

enum {
    FL_VTL_WARP_NONE = 0,
    FL_VTL_WARP_SYNC,
    FL_VTL_WARP_FM_SLF,
    FL_VTL_WARP_BEND,
    FL_VTL_WARP_SQUEEZ,
    FL_VTL_WARP_PWM,
    FL_VTL_WARP_QUANT,
    FL_VTL_WARP_FM_OSC,
    FL_VTL_WARP_RM_OSC,
    FL_VTL_WARP_N
};

enum {
    FL_VTL_MOD_OFF = 0,
    FL_VTL_MOD_FM_OSC,
    FL_VTL_MOD_RM_OSC,
    FL_VTL_MOD_N
};

enum {
    FL_VTL_D2_OFF = 0,
    FL_VTL_D2_LAYER,
    FL_VTL_D2_MORPH,
    FL_VTL_D2_SUB,
    FL_VTL_D2_N
};

typedef struct fl_vitalis_shared {
    int16_t bank_q14[FL_VTL_BANK_FRAMES * FL_VTL_HARM * 2u];
} fl_vitalis_shared_t;

typedef struct fl_vitalis_voice {
    float         wt[2][FL_VTL_WT_N];
    float         uni_ph[FL_VTL_UNISON_MAX];
    float         mod_ph;
    float         osc2_ph;
    float         svf_s1, svf_s2;
    float         dc_x, dc_y, dc_lp;
    float         rms_sq;
    float         adaa_x1, adaa_F1;
    float         adaa_svf_x1, adaa_svf_F1;
    float         side_svf1, side_svf2;
    float         side_dc_x, side_dc_y;
    uint16_t      agc_g16;
    uint8_t       wt_cur_idx;
    uint8_t       spec_valid;
    float         last_frame;
    uint32_t      last_spct_m;
    float         last_spct_amt;
    uint32_t      last_max_h;
    float         last_warp_amt;
    flm_hiir_2x_t hiir;
} fl_vitalis_voice_t;

typedef struct fl_vtl_svf_coef {
    float   a1;
    float   a2;
    float   a3;
    float   k;
    float   res01;
    uint8_t ftype;
} fl_vtl_svf_coef_t;

typedef struct fl_vtl_render_cfg {
    const float      *wt_cur;
    const float      *wt_prev;
    const float      *dt_u;
    const float      *u_norm;
    uint32_t          uni_n;
    float             uni_gain;
    uint32_t          warp_m;
    uint32_t          sample_warp_m;
    float             warp_prev;
    float             warp_tgt;
    uint8_t           crossfade;
    int               use_dual_warp;
    uint32_t          wb_m;
    float             wb_w;
    uint32_t          chain_ord;
    int               use_osc_mod;
    float             dt_mod;
    uint8_t           aux_mod_mode;
    float             aux_mod_amt;
    uint8_t           d2_mode;
    float             d2_mix;
    float             dt_osc2;
    float             d2_pan;
    int               stereo_un;
    fl_vtl_svf_coef_t svf;
} fl_vtl_render_cfg_t;

typedef struct fl_vtl_render_state {
    float         *uni_ph;
    float         *mod_ph;
    float         *osc2_ph;
    float         *svf_s1;
    float         *svf_s2;
    float         *dc_x;
    float         *dc_y;
    float         *dc_lp;
    float         *rms_sq;
    float         *adaa_x1;
    float         *adaa_F1;
    float         *adaa_svf_x1;
    float         *adaa_svf_F1;
    float         *side_svf1;
    float         *side_svf2;
    float         *side_dc_x;
    float         *side_dc_y;
    uint16_t      *agc_g16;
    flm_hiir_2x_t *hiir;
} fl_vtl_render_state_t;

static inline float fl_vtl_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float fl_vtl_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f)) {
        return 0.0f;
    }
    return flm_flush(x);
}

static inline float fl_vtl_wrap01(float p)
{
    return p - flm_floorf(p);
}

static inline float fl_vtl_u16_agc(uint16_t v)
{
    return (float)v * (1.0f / 2048.0f);
}

static inline uint16_t fl_vtl_agc_u16(float x)
{
    if (x < 0.5f) { x = 0.5f; }
    else if (x > 15.0f) { x = 15.0f; }
    return (uint16_t)(x * 2048.0f + 0.5f);
}

/* FFT / spectral morph / wavetable bank (fl_vitalis_fft.c) */
void fl_vitalis_build_default_bank(int16_t bank_q14[FL_VTL_BANK_FRAMES * FL_VTL_HARM * 2u]);
void fl_vitalis_ifft256(const float *spec_re, const float *spec_im, float *out);
void fl_vtl_eval_bank_q14(const int16_t *bank_q14, uint32_t total_frames, float frame01,
                          int smooth_cubic,
                          float out_re[FL_VTL_HARM + 1u], float out_im[FL_VTL_HARM + 1u]);
void fl_vitalis_spectral_morph(uint32_t spct_m, float amt, uint32_t max_h,
                               const float in_re[FL_VTL_HARM + 1u],
                               const float in_im[FL_VTL_HARM + 1u],
                               float out_re[FL_VTL_FFT_M], float out_im[FL_VTL_FFT_M]);

#endif /* FL_VITALIS_INTERNAL_H */
