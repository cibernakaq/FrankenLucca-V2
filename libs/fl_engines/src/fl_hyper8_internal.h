/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 hyper8_kernel.h) */
/* Internal declarations for #55 HYPER8 v2 8-operator FM/PM/PW/Sync/PD synthesizer. */

#ifndef FL_HYPER8_INTERNAL_H
#define FL_HYPER8_INTERNAL_H

#include "fl_v2/fl_orig_dsp.h"

#include <stdint.h>

#define FL_H8_NOP         8u
#define FL_H8_NALG        32u
#define FL_H8_MORPH_SLOTS 8u
#define FL_H8_GRP_ENV_N   5u
#define FL_H8_LFO_N       3u
#define FL_H8_LFO_STEPS   8u
#define FL_H8_COMB_LEN    128u
#define FL_H8_EXT_WT_OFF  14u
#define FL_H8_EXT_WT_N    82u
#define FL_H8_W_N         96u

enum {
    FL_H8M_PM = 0,
    FL_H8M_FM,
    FL_H8M_PW,
    FL_H8M_SYNC,
    FL_H8M_PD1,
    FL_H8M_PD2,
    FL_H8M_PD3,
    FL_H8M_N
};

enum {
    FL_H8W_SINE = 0,
    FL_H8W_TRI,
    FL_H8W_SAW,
    FL_H8W_SQR,
    FL_H8W_HALF,
    FL_H8W_ABS,
    FL_H8W_QUART,
    FL_H8W_PULSE,
    FL_H8W_BENT,
    FL_H8W_HOLLOW,
    FL_H8W_SUPERSW,
    FL_H8W_NOISE,
    FL_H8W_KFOLD,
    FL_H8W_KHYPR,
    FL_H8W_TX2 = 14,
    FL_H8W_TX3,
    FL_H8W_TX4,
    FL_H8W_TX5,
    FL_H8W_TX6,
    FL_H8W_TX7,
    FL_H8W_TX8,
    FL_H8W_PARAB,
    FL_H8W_ORG84,
    FL_H8W_ORG822,
    FL_H8W_ORGFULL,
    FL_H8W_REED,
    FL_H8W_FLUTE,
    FL_H8W_CHIME,
    FL_H8W_BELL17,
    FL_H8W_METCL,
    FL_H8W_SUBOCT,
    FL_H8W_FIFTH,
    FL_H8W_VOW_A,
    FL_H8W_VOW_E,
    FL_H8W_VOW_I,
    FL_H8W_VOW_O,
    FL_H8W_VOW_U,
    FL_H8W_FORM_N,
    FL_H8W_FORM_C,
    FL_H8W_FORM_B,
    FL_H8W_CHEB2,
    FL_H8W_CHEB3,
    FL_H8W_CHEB4,
    FL_H8W_CHEB5,
    FL_H8W_SYNCPK,
    FL_H8W_SAWWRM,
    FL_H8W_SAWFAT,
    FL_H8W_PLS25,
    FL_H8W_PLS12,
    FL_H8W_TRIFLD,
    FL_H8W_SINFOLD,
    FL_H8W_HARD,
    FL_H8W_RESPK,
    FL_H8W_RESNT,
    FL_H8W_BIT4,
    FL_H8W_STAIR8,
    FL_H8W_BELLRG,
    FL_H8W_GONG,
    FL_H8W_PINK,
    FL_H8W_CRISP,
    FL_H8W_WARPS,
    FL_H8W_OCTSAW,
    FL_H8W_GLASSH,
    FL_H8W_HYPR,
    FL_H8W_ORG_B3 = 64,
    FL_H8W_ORG_CHURCH,
    FL_H8W_STR_ENSEM,
    FL_H8W_STR_CELLO,
    FL_H8W_HARP_PLK,
    FL_H8W_CLAV_RICH,
    FL_H8W_CLARINET,
    FL_H8W_OBOE,
    FL_H8W_BASSOON,
    FL_H8W_SAX_WARM,
    FL_H8W_HORN_FR,
    FL_H8W_BELL_TINE,
    FL_H8W_MARIMBA_W,
    FL_H8W_VIBES,
    FL_H8W_GONG_DEEP,
    FL_H8W_GAMELAN,
    FL_H8W_VOX_SOP,
    FL_H8W_VOX_ALTO,
    FL_H8W_VOX_TENOR,
    FL_H8W_VOX_BASS,
    FL_H8W_FOLD_SIN2,
    FL_H8W_FOLD_SIN3,
    FL_H8W_CHEB_ODD,
    FL_H8W_CHEB_EVEN,
    FL_H8W_NOISE_LP,
    FL_H8W_NOISE_BP,
    FL_H8W_NOISE_AIR,
    FL_H8W_NOISE_VELV,
    FL_H8W_ASYM_SIN1,
    FL_H8W_ASYM_SIN2,
    FL_H8W_TYNE_CORE,
    FL_H8W_GLASS_PURE,
    FL_H8W_N = 96
};

enum {
    FL_H8F_BYPASS = 0,
    FL_H8F_LP12,
    FL_H8F_BP12,
    FL_H8F_HP12,
    FL_H8F_NOTCH,
    FL_H8F_LP24,
    FL_H8F_HP24,
    FL_H8F_PEAK,
    FL_H8F_COMB_POS,
    FL_H8F_COMB_NEG,
    FL_H8F_FORMANT_VOW,
    FL_H8F_MORPH_LP_HP,
    FL_H8F_N
};

enum {
    FL_H8_FLT_SERIES = 0,
    FL_H8_FLT_PARALLEL,
    FL_H8_FLT_1_ONLY,
    FL_H8_FLT_SPLIT_OP_03_47,
    FL_H8_FLT_ROUTE_N
};

enum {
    FL_H8_FLT2_BYPASS = 0,
    FL_H8_FLT2_LP24,
    FL_H8_FLT2_LP12,
    FL_H8_FLT2_HP24,
    FL_H8_FLT2_BP24,
    FL_H8_FLT2_N
};

enum {
    FL_H8G_DST_NONE = 0,
    FL_H8G_DST_FLT1_CUT,
    FL_H8G_DST_FLT2_CUT,
    FL_H8G_DST_PITCH,
    FL_H8G_DST_FM_DEPTH,
    FL_H8G_DST_FOLD_MORPH,
    FL_H8G_DST_PAN_WIDTH,
    FL_H8G_DST_N
};

enum {
    FL_H8L_SIN = 0,
    FL_H8L_TRI,
    FL_H8L_SAW,
    FL_H8L_SQR,
    FL_H8L_SH,
    FL_H8L_RND_SMOOTH,
    FL_H8L_EXP_DEC,
    FL_H8L_STEP8,
    FL_H8L_SHAPE_N
};

enum {
    FL_H8L_DST_NONE = 0,
    FL_H8L_DST_FLT1_CUT,
    FL_H8L_DST_FLT2_CUT,
    FL_H8L_DST_PITCH,
    FL_H8L_DST_FM_DEPTH,
    FL_H8L_DST_MORPH,
    FL_H8L_DST_PW_SYNC,
    FL_H8L_DST_AMP,
    FL_H8L_DST_N
};

typedef uint32_t (*fl_h8_env_lut_fn)(int32_t idx);
typedef float    (*fl_h8_legacy_wave_fn)(void *ctx, uint32_t w, uint32_t ph_u, uint8_t band, uint32_t *rnd);
typedef uint8_t  (*fl_h8_mip_band_fn)(uint32_t inc);

typedef struct fl_h8_op {
    uint8_t wave;
    uint8_t mode;
    uint8_t coarse;
    uint8_t fine;
    uint8_t level;
    uint8_t env_lvl;
    uint8_t adsr[4];
    uint8_t vel_sens;
    uint8_t delay;
    uint8_t hold;
    uint8_t env_loop;
    uint8_t env_quant;
    uint8_t dec_shape;
    int8_t  kbd_scale;
    uint8_t fb_amt;
    uint8_t pan;
} fl_h8_op_t;

typedef struct fl_h8_grp_env {
    uint8_t delay;
    uint8_t atk;
    uint8_t hold;
    uint8_t dec;
    uint8_t sus;
    uint8_t rel;
    int8_t  amt;
    uint8_t dst;
    uint8_t vel_sens;
} fl_h8_grp_env_t;

typedef struct fl_h8_lfo {
    uint8_t shape;
    uint8_t rate;
    int8_t  depth;
    uint8_t dst;
    uint8_t phase_mode;
    uint8_t fade_in;
} fl_h8_lfo_t;

typedef struct fl_h8_shared {
    int16_t ext_wt[FL_H8_EXT_WT_N][256];
    int16_t op_lvl_lut[128];
} fl_h8_shared_t;

typedef struct fl_h8_voice_state {
    flm_hiir_2x_t hiir;
    flm_hiir_2x_t hiir_r;
    flm_hiir_2x_t hiir_hi_l;
    flm_hiir_2x_t hiir_hi_r;
    float         fb_adaa[FL_H8_NOP][4];
    float         flt2_adaa_l[4];
    float         flt2_adaa_r[4];
    float         y1_f[FL_H8_NOP], y2_f[FL_H8_NOP];
    float         g_f[FL_H8_NOP];
    float         sync_prev[FL_H8_NOP];
    float         n_lp[FL_H8_NOP];
    int32_t       grp_env[FL_H8_GRP_ENV_N];
    uint16_t      grp_tmr[FL_H8_GRP_ENV_N];
    uint8_t       grp_st[FL_H8_GRP_ENV_N];
    float         grp_g[FL_H8_GRP_ENV_N];
    float         lfo_ph[FL_H8_LFO_N];
    float         lfo_fade[FL_H8_LFO_N];
    float         lfo_sh[FL_H8_LFO_N];
    float         lfo_prev[FL_H8_LFO_N];
    float         lfo_val[FL_H8_LFO_N];
    uint32_t      lfo_rnd[FL_H8_LFO_N];
    float         svf1_ic1_l, svf1_ic2_l, svf1_ic1_r, svf1_ic2_r;
    float         svf2_ic1_l, svf2_ic2_l, svf2_ic1_r, svf2_ic2_r;
    float         flt2_s_l[4], flt2_s_r[4];
    float         dc_x_l, dc_y_l, dc_x_r, dc_y_r;
    float         comb_l[FL_H8_COMB_LEN], comb_r[FL_H8_COMB_LEN];
    float         f1_cut_prev, f2_cut_prev;
    uint16_t      fade_pos, fade_len;
    uint8_t       comb_w;
    uint8_t       flt_slew_init;
} fl_h8_voice_state_t;

typedef struct fl_h8_voice {
    uint32_t            ph[FL_H8_NOP];
    int32_t             env[FL_H8_NOP];
    int32_t             g[FL_H8_NOP];
    uint16_t            env_tmr[FL_H8_NOP];
    uint8_t             st[FL_H8_NOP];
    uint32_t            rnd;
    fl_h8_voice_state_t vs;
} fl_h8_voice_t;

typedef struct fl_h8_voice_io {
    uint32_t            *ph;
    int32_t             *env;
    int32_t             *g;
    uint16_t            *env_tmr;
    uint8_t             *st;
    uint32_t            *rnd;
    fl_h8_voice_state_t *vs;
} fl_h8_voice_io_t;

typedef struct fl_h8_render_cfg {
    const fl_h8_op_t      *op;
    const fl_h8_grp_env_t *grp_env;
    const fl_h8_lfo_t     *lfo;
    const int8_t          *lfo3_step;
    const uint8_t         *morph_algs;
    uint8_t              (*mat)[FL_H8_NOP];
    const uint8_t         *direct_out;
    const uint8_t         *n_src;
    uint8_t              (*src)[FL_H8_NOP];
    int16_t              (*amt)[FL_H8_NOP];
    const int16_t         *outg;
    const uint32_t        *ratio;
    const uint8_t         *wave;
    const uint8_t         *mode;
    uint8_t              (*adsr)[4];
    const int16_t         *e_cache;
    int32_t                elvl_bias;
    int32_t                pw_bias;
    float                  gain_f;
    float                  kfb_norm;
    uint8_t                active_custom;
    uint8_t                v2_flags;
    uint8_t                flt_mode, flt_cut, flt_res, flt_env;
    uint8_t                flt2_mode, flt2_cut, flt2_res, flt2_drive, flt2_env;
    uint8_t                flt_route, flt_mix;
    const int16_t         *op_lvl_lut;
    const int16_t        (*ext_wt)[256];
    fl_h8_env_lut_fn       env_lin_fn;
    fl_h8_env_lut_fn       env_exp_fn;
    fl_h8_legacy_wave_fn   legacy_wave_fn;
    void                  *legacy_wave_ctx;
    fl_h8_mip_band_fn      mip_band_fn;
} fl_h8_render_cfg_t;

typedef struct fl_h8_frame_in {
    float    fs;
    uint32_t block_ctl;
    uint32_t base_inc;
    float    vel01;
    float    note;
    int      gate;
    int      has_mod;
    int32_t  mod_shape;
    int32_t  mod_cutoff;
    float    amp0;
    float    amp1;
    float    vfs_scale;
    uint8_t  ws_on;
    uint8_t  ws0;
    uint8_t  ws1;
    float    wmu;
} fl_h8_frame_in_t;

typedef struct fl_h8_flt1_coeff {
    uint8_t mode;
    float g1, k1, a1_1, a2_1, a3_1;
    float g2, k2, a1_2, a2_2, a3_2;
    float morph_m;
    float comb_dly, comb_fb;
} fl_h8_flt1_coeff_t;

typedef struct fl_h8_dag_ctx {
    const fl_h8_render_cfg_t *cfg;
    const fl_h8_frame_in_t   *in;
    fl_h8_voice_io_t         *vio;
    const uint8_t            *n_mod;
    uint8_t                  (*src_mod)[FL_H8_NOP];
    float                    (*amt_f)[FL_H8_NOP];
    const uint8_t            *has_fb;
    const float              *g0_f;
    const float              *dg_f;
    const uint32_t           *inc_os_u32;
    const float              *dt_os;
    const float              *inv_dt_os;
    const uint8_t            *band_s;
    const float              *mod_taper_k;
    const float              *nyq_bl_k;
    const int16_t *const     *wt_ptr;
    const float              *outg_l;
    const float              *outg_r;
    const fl_h8_flt1_coeff_t *flt1_c;
    uint8_t                   flt2_mode;
    float f2_G, f2_G2, f2_G3, f2_inv_den, f2_k, f2_drv, f2_comp;
    uint8_t                   flt_route;
    float                     flt_mix01;
    uint32_t                  act;
    uint32_t                  os_n;
    int                       has_stereo;
    float                     gain_f;
    float                     amp0;
    float                     d_amp;
    float                     vfs_scale;
    float                     lfo_amp_mul;
    float                    *fade_f;
    float                    *fade_df;
    float                    *op_pre_ws;
    uint32_t                  op_pre_stride;
    uint32_t                  n;
} fl_h8_dag_ctx_t;

/* Tables & LUT builders (fl_hyper8_tables.c) */
extern const uint16_t FL_H8_ALGS[FL_H8_NALG][9];
void     fl_h8_build_ext_tables(int16_t ext_wt[FL_H8_EXT_WT_N][256]);
void     fl_h8_build_op_lvl_lut(int16_t lut[128]);
uint32_t fl_h8_env_lin_rate(int32_t idx);
uint32_t fl_h8_env_exp_rate(int32_t idx);

/* DSP primitives (fl_hyper8_dsp.c) */
float      fl_h8_softclip_adaa2_4f(float x, float st[4]);
void       fl_h8_voice_state_init(fl_h8_voice_state_t *vs, uint32_t note, uint32_t age);
int32_t    fl_h8_dahdsr_step(int32_t *e, uint8_t *st, uint16_t *tmr,
                             const uint8_t adsr[4], uint8_t dly, uint8_t hld,
                             uint8_t lp, uint8_t qnt, uint8_t dsh, int gate,
                             uint32_t fs, uint32_t ctl,
                             fl_h8_env_lut_fn env_lin_fn,
                             fl_h8_env_lut_fn env_exp_fn);
float      fl_h8_wrap01_f32(float p);
fl_f32x4_t fl_h8_polyblep4_f32(fl_f32x4_t t, fl_f32x4_t dt, fl_f32x4_t inv_dt);
fl_f32x4_t fl_h8_tri_blamp4_f32(fl_f32x4_t p, fl_f32x4_t dt, fl_f32x4_t inv_dt);
float      fl_h8_soft_knee_f32(float y, float k);
float      fl_h8_warp_phase_f32(uint32_t mode, float ph01, float mod_acc,
                                float pw_bias, float dt, float inv_dt);
float      fl_h8_wave_slow_f32(uint32_t w, uint32_t ph_u, float dt, uint8_t band,
                               uint32_t *rnd, float *n_lp,
                               fl_h8_legacy_wave_fn legacy_fn, void *legacy_ctx);
float      fl_h8_wave_eval_f32(uint32_t w, uint32_t ph_u, float dt, uint8_t band,
                               uint32_t *rnd, float *n_lp,
                               const int16_t (*ext_wt)[256],
                               fl_h8_legacy_wave_fn legacy_fn, void *legacy_ctx);
float      fl_h8_lfo_eval_shape(const fl_h8_lfo_t *lf, const int8_t *step8,
                                float ph01, float sh, float prev_sh);
void       fl_h8_flt1_calc(uint8_t mode, float cut_norm, float res01,
                           float env_oct, float mod_oct, float fs,
                           fl_h8_flt1_coeff_t *c);
void       fl_h8_finish_sample(fl_h8_voice_state_t *x, const fl_h8_flt1_coeff_t *flt1_c,
                               uint8_t flt2_mode, float f2_G, float f2_G2, float f2_G3,
                               float f2_inv_den, float f2_k, float f2_drv, float f2_comp,
                               uint8_t flt_route, uint8_t cfg_flt_mix, float flt_mix01,
                               uint32_t os_n, int has_stereo, float gain_f,
                               float amp_cur, float fade_f,
                               const float lo_os_l[2], const float lo_os_r[2],
                               const float hi_os_l[2], const float hi_os_r[2],
                               float *out_l, float *out_r);

/* Feedforward DAG SIMD pre-renderer (fl_hyper8_dag.c) */
uint32_t fl_h8_dag_prerender(const fl_h8_dag_ctx_t *dc, uint8_t is_pre[FL_H8_NOP]);
void     fl_h8_dag_reduce_all_pre(const fl_h8_dag_ctx_t *dc, const uint8_t is_pre[FL_H8_NOP],
                                  float *out_l, float *out_r);

/* Main voice render (fl_hyper8_render.c) */
void fl_hyper8_render_f32(const fl_h8_render_cfg_t *cfg,
                          const fl_h8_frame_in_t *in,
                          fl_h8_voice_io_t *vio,
                          float *op_pre_ws,
                          uint32_t op_pre_stride,
                          float *out_l, float *out_r, uint32_t n);

#endif /* FL_HYPER8_INTERNAL_H */
