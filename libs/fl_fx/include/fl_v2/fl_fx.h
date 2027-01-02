/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 fl_orig/fx/) */
/* Pure C11 multi-instance stereo FX rack & ITU-R BS.1770-4 / 4x FIR TP meter. */
#ifndef FL_V2_FX_H
#define FL_V2_FX_H

#include <stdint.h>

#include "fl_v2/fl_simd.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum fl_fx_type {
    FL_FX_BYPASS    = 0,
    FL_FX_DISPR     = 1,
    FL_FX_DYNEQ     = 2,
    FL_FX_TUBE_RACK = 3,
    FL_FX_FEM_3D    = 4,
    FL_FX_SPFRZ     = 5,
    FL_FX_HTUNE       = 6,
    FL_FX_AMBI_VBAP   = 7,
    FL_FX_FDN8_REVERB = 8,
    FL_FX_BBD_MOD     = 9,
    FL_FX_TAPE_DELAY  = 10,
    FL_FX_OTT3B       = 11,
    FL_FX_UPOLS_CONV  = 12,
    FL_FX_EQ4B        = 13,
    FL_FX_BUS_COMP    = 14,
    FL_FX_BITCRUSH    = 15,
    FL_FX_RING_HILB   = 16,
    FL_FX_TRANSIENT   = 17,
    FL_FX_ROTARY      = 18,
    FL_FX_MS_WIDTH    = 19,
    FL_FX_PHASER_ST   = 20,
    FL_FX_FLANGER_TZ  = 21,
    FL_FX_CHORUS_DIM  = 22,
    FL_FX_PINGPONG    = 23,
    FL_FX_SHIMMER     = 24,
    FL_FX_HOUSEHOLDER = 25,
    FL_FX_VOCODER     = 26,
    FL_FX_WDF_DIODE   = 27,
    FL_FX_NN_PREAMP   = 28,
    FL_FX_PITCH_STR   = 29,
    FL_FX_GRAN_CLOUD  = 30,
    FL_FX_OVERDRIVE   = 31,
    FL_FX_FUZZ        = 32,
    FL_FX_WAVEFOLDER  = 33,
    FL_FX_AMP_CAB     = 34,
    FL_FX_EXCITER     = 35,
    FL_FX_SUB_BASS    = 36,
    FL_FX_ADAA_CLIP   = 37,
    FL_FX_TAPE_PLUS   = 38,
    FL_FX_AUTO_WAH    = 39,
    FL_FX_FORMANT     = 40,
    FL_FX_COMB        = 41,
    FL_FX_AUTOPAN_TREM= 42,
    FL_FX_VIBRATO     = 43,
    FL_FX_STEP_GATE   = 44,
    FL_FX_FREQ_SHIFT  = 45,
    FL_FX_LOFI_VINYL  = 46,
    FL_FX_DE_ESSER    = 47,
    FL_FX_NOISE_GATE  = 48,
    FL_FX_MB_SAT      = 49,
    FL_FX_PAR_COMP    = 50,
    FL_FX_TRANSIENT_PRO = 51,
    FL_FX_STEREO_IMG  = 52,
    FL_FX_SPRING_REV  = 53,
    FL_FX_PLATE_DATT  = 54,
    FL_FX_REV_DELAY   = 55,
    FL_FX_JUNO_CHORUS = 56,
    FL_FX_SPACE_ECHO  = 57,
    FL_FX_DUB_DELAY   = 58,
    FL_FX_914FB       = 59,
    FL_FX_MB_SPLT     = 60,
    FL_FX_TYPE_COUNT
} fl_fx_type_t;

/* ----------------------------------------------------- #60 DISPR --- */
#define FL_DISPR_MAX_STAGES 32u

typedef struct fl_dispr_st {
    float   z1[FL_DISPR_MAX_STAGES];
    float   z2[FL_DISPR_MAX_STAGES];
    float   b1_sm;
    float   b2_sm;
    uint8_t inited;
    uint8_t rsv[3];
} fl_dispr_st_t;

/** Reset `fl_dispr_reset` internal states without reallocating. [RT-safe] */
void  fl_dispr_reset(fl_dispr_st_t *st);
void  fl_dispr_params_from_abc(int32_t a_freq, int32_t b_pnch, int32_t c_stag,
                               float fs, float *fc_out, float *r_out, uint32_t *m_out);
/** Core API `fl_dispr_group_delay_ms` (see header contract & docs/ACADEMIC_REFERENCES.md). */
float fl_dispr_group_delay_ms(float fc_hz, float r, uint32_t stages, float freq_hz, float fs);
void  fl_dispr_process_f32(fl_dispr_st_t *st, float *buf, uint32_t n, float fs,
                           int32_t a_freq, int32_t b_pnch, int32_t c_stag, float wet_mix);

/* ----------------------------------------------------- #61 DYNEQ --- */
#define FL_DYNEQ_BANDS 8u

typedef struct fl_dyneq_st {
    float   bp_z1[FL_DYNEQ_BANDS];
    float   bp_z2[FL_DYNEQ_BANDS];
    float   bp_b0[FL_DYNEQ_BANDS];
    float   bp_a1[FL_DYNEQ_BANDS];
    float   bp_a2[FL_DYNEQ_BANDS];
    float   env[FL_DYNEQ_BANDS];
    float   eq_z1[FL_DYNEQ_BANDS];
    float   eq_z2[FL_DYNEQ_BANDS];
    float   eq_b0[FL_DYNEQ_BANDS];
    float   eq_b1[FL_DYNEQ_BANDS];
    float   eq_b2[FL_DYNEQ_BANDS];
    float   eq_a1[FL_DYNEQ_BANDS];
    float   eq_a2[FL_DYNEQ_BANDS];
    float   gain_db[FL_DYNEQ_BANDS];
    int32_t last_freq;
    int32_t last_shrp;
    uint8_t inited;
    uint8_t rsv[3];
} fl_dyneq_st_t;

/** Reset `fl_dyneq_reset` internal states without reallocating. [RT-safe] */
void fl_dyneq_reset(fl_dyneq_st_t *st);
void fl_dyneq_process_f32(fl_dyneq_st_t *st, float *buf, uint32_t n, float fs,
                          int32_t a_dpth, int32_t b_freq, int32_t c_shrp, float wet_mix);
/** Query current state or metadata via `fl_dyneq_get_telemetry`. [Thread-safe] */
void fl_dyneq_get_telemetry(const fl_dyneq_st_t *st, float out_gr_db[FL_DYNEQ_BANDS],
                            uint8_t *act_mask);

/* --------------------------------------------------- TUBE RACK --- */
enum {
    FL_TUBE_OFF        = 0u,
    FL_TUBE_12AX7_WARM = 1u,
    FL_TUBE_EL34_PENT  = 2u,
    FL_TUBE_6L6_GRID   = 3u,
    FL_TUBE_STARVED    = 4u,
    FL_TUBE_CASCODE    = 5u,
    FL_TUBE_N
};

enum {
    FL_HR_MACRO_ABYSS    = 0u,
    FL_HR_MACRO_WARP     = 1u,
    FL_HR_MACRO_FRACTURE = 2u,
    FL_HR_MACRO_SPYRAL   = 3u,
    FL_HR_MACRO_N
};

typedef struct fl_tube_rack {
    uint8_t model;
    uint8_t adaa2;
    uint8_t drive;
    uint8_t bias;
    uint8_t sag;
    uint8_t mix;
    uint8_t rsv[2];
    double  x1[2];
    double  x2[2];
    double  F1_1[2];
    double  F2_1[2];
    double  F2_2[2];
    float   v_sag[2];
} fl_tube_rack_t;

/** Reset `fl_tube_rack_reset` internal states without reallocating. [RT-safe] */
void fl_tube_rack_reset(fl_tube_rack_t *tr);
void fl_tube_apply_macro(fl_tube_rack_t *tr, uint32_t macro, uint8_t amt);
void fl_tube_rack_process_f32(fl_tube_rack_t *tr, uint32_t ch, float *buf, uint32_t n, float drv_mod);

/* ------------------------------------------------------ FEM 3D --- */
#define FL_FEM_MODES    16u
#define FL_FEM_CAVITIES 6u

enum {
    FL_CAV_VIOLIN      = 0u,
    FL_CAV_DREADNOUGHT = 1u,
    FL_CAV_BELL        = 2u,
    FL_CAV_ORGAN_PIPE  = 3u,
    FL_CAV_CONCERT     = 4u,
    FL_CAV_MARIMBA     = 5u
};

typedef struct fl_fem_cavity_state {
    float a1[FL_FEM_MODES];
    float a2[FL_FEM_MODES];
    float b0[FL_FEM_MODES];
    float y1[FL_FEM_MODES];
    float y2[FL_FEM_MODES];
    float mode_rms[FL_FEM_MODES];
} fl_fem_cavity_state_t;

typedef struct fl_fem_trk_cfg {
    uint8_t               enabled;
    uint8_t               cav_id;
    uint8_t               scale_q7;
    uint8_t               damp_q7;
    uint8_t               mix;
    uint8_t               dirty;
    uint8_t               rsv[2];
    fl_fem_cavity_state_t st[2];
} fl_fem_trk_cfg_t;

/** Reset `fl_fem_trk_reset` internal states without reallocating. [RT-safe] */
void fl_fem_trk_reset(fl_fem_trk_cfg_t *c, uint32_t default_cav);
void fl_fem_cavity_cfg(fl_fem_cavity_state_t *st, uint32_t cav_id,
                       float size_scale, float mat_damping, float fs);
/** Process stereo audio in-place via `fl_fem_cavity_process_f32` with wet/dry mix (`0..1`). [RT-safe] */
void fl_fem_cavity_process_f32(fl_fem_cavity_state_t *st, const float *in, float *out, uint32_t n);
void fl_fem_cavity_track_f32(fl_fem_trk_cfg_t *c, uint32_t ch_idx, float *buf, uint32_t n,
                             float fs, float size_mod);

/* ----------------------------------------------------- #58 SPFRZ --- */
#define FL_SPFRZ_BANDS 16u

typedef struct fl_spfrz_st {
    float   bp_y1[FL_SPFRZ_BANDS];
    float   bp_y2[FL_SPFRZ_BANDS];
    float   env[FL_SPFRZ_BANDS];
    float   held[FL_SPFRZ_BANDS];
    float   ph[FL_SPFRZ_BANDS];
    float   dc_x;
    float   dc_y;
    uint8_t inited;
    uint8_t rsv[3];
} fl_spfrz_st_t;

/** Reset `fl_spfrz_reset` internal states without reallocating. [RT-safe] */
void fl_spfrz_reset(fl_spfrz_st_t *st);
void fl_spfrz_process_f32(fl_spfrz_st_t *st, float *buf, uint32_t n, float fs,
                          int32_t a_frez, int32_t b_blur, int32_t c_shft, float wet_mix);

/* ----------------------------------------------------- #59 HTUNE --- */
#define FL_HT_BUF_LEN  1024u
#define FL_HT_BUF_MASK (FL_HT_BUF_LEN - 1u)
#define FL_HT_WIN      256u

typedef struct fl_htune_state {
    float    buf[FL_HT_BUF_LEN];
    uint32_t wp;
    uint32_t hop;
    float    f0_hz;
    float    target_ratio;
    float    cur_ratio;
    float    phase;
    float    voiced_fade;
    uint8_t  voiced;
    uint8_t  rsv[3];
} fl_htune_state_t;

/** Reset `fl_htune_reset` internal states without reallocating. [RT-safe] */
void     fl_htune_reset(fl_htune_state_t *s);
uint16_t fl_htune_scale_mask(int sc);
void     fl_htune_process_f32(fl_htune_state_t *s, float *io_l, float *io_r, uint32_t n,
                              float sr, float retune01, float humanize01, float mix01,
                              int root_pc, uint16_t scale_mask);

/* -------------------------------------------------- AMBI / VBAP --- */
typedef struct fl_foa {
    float w, y, z, x;
} fl_foa_t;

typedef struct fl_hoa2 {
    float ch[9];
} fl_hoa2_t;

typedef struct fl_magls_state {
    float    itd_buf[2][64];
    uint32_t wpos;
    float    lp_l;
    float    lp_r;
} fl_magls_state_t;

/** Reset `fl_ambi_reset` internal states without reallocating. [RT-safe] */
void      fl_ambi_reset(fl_magls_state_t *st);
fl_foa_t  fl_foa_encode(float mono, float az_rad, float el_rad);
fl_hoa2_t fl_hoa2_encode(float mono, float az_rad, float el_rad);
/** Core API `fl_foa_decode_magls_stereo_sr` (see header contract & docs/ACADEMIC_REFERENCES.md). */
void      fl_foa_decode_magls_stereo_sr(const fl_foa_t *f, fl_magls_state_t *st,
                                        float fs, float *out_l, float *out_r);
int       fl_vbap_2d(float px, float py, float l1x, float l1y, float l2x, float l2y,
                     float *g1_out, float *g2_out);
/** Core API `fl_vbap_3d` (see header contract & docs/ACADEMIC_REFERENCES.md). */
int       fl_vbap_3d(const float p[3], const float l1[3], const float l2[3], const float l3[3],
                     float g_out[3]);
void      fl_ambi_vbap_process_f32(fl_magls_state_t *st, float *io_l, float *io_r, uint32_t n,
                                   float fs, float az01, float el01, float width01, float wet_mix);

/* ----------------------------------------- EBU R128 + 4x FIR TP --- */
#define FL_LUFS_RING_N    30u
#define FL_LUFS_HIST_BINS 1000u

typedef struct fl_biquad_f64 {
    double b0, b1, b2, a1, a2;
    double z1, z2;
} fl_biquad_f64_t;

typedef struct fl_tp4x {
    float    z[2][24];
    uint32_t wp[2];
} fl_tp4x_t;

typedef struct fl_lufs_state {
    fl_biquad_f64_t kw_shelf[2];
    fl_biquad_f64_t kw_rlb[2];
    fl_tp4x_t       tp;
    double          blk_sum_sq;
    uint32_t        blk_frames;
    uint32_t        blk_target;
    double          ring[FL_LUFS_RING_N];
    uint32_t        ring_w;
    uint32_t        ring_cnt;
    uint32_t        hist[FL_LUFS_HIST_BINS];
    uint32_t        hist_total;
    float           momentary_lufs;
    float           short_term_lufs;
    float           integrated_lufs;
    float           true_peak_lin;
    float           true_peak_db;
    float           true_peak_hold_lin;
    float           true_peak_hold_db;
    float           gr_db;
    uint32_t        sample_rate;
} fl_lufs_state_t;

/** Initialize `fl_lufs_init` state for the given sample rate. [Control thread] */
void fl_lufs_init(fl_lufs_state_t *st, uint32_t sr);
void fl_lufs_process_stereo_f32(fl_lufs_state_t *st, const float *l, const float *r, uint32_t n);

/* ------------------------------------ Wave 5 Studio FX Pack (8..12) --- */
#define FL_FDN8_MAX_DLY  1536u
#define FL_BBD_MAX_DLY   2048u
#define FL_TDLY_MAX_SAMP 16384u
#define FL_CONV_IR_TAPS  256u

typedef struct fl_fdn8_st {
    float    buf[8][FL_FDN8_MAX_DLY];
    float    lp[8];
    uint32_t wp[8];
    float    lfo_ph;
} fl_fdn8_st_t;

typedef struct fl_bbd_mod_st {
    float    buf[2][FL_BBD_MAX_DLY];
    float    ap_z[2][6];
    float    fb_l;
    float    fb_r;
    uint32_t wp;
    float    lfo_ph;
} fl_bbd_mod_st_t;

typedef struct fl_tape_delay_st {
    int16_t  buf[2][FL_TDLY_MAX_SAMP];
    float    lp_l;
    float    lp_r;
    uint32_t wp;
    float    wow_ph;
} fl_tape_delay_st_t;

typedef struct fl_ott3b_st {
    float lp1_l, lp1_r;
    float lp2_l, lp2_r;
    float env[3];
} fl_ott3b_st_t;

typedef struct fl_upols_conv_st {
    float    ir[FL_CONV_IR_TAPS];
    float    hist[2][FL_CONV_IR_TAPS];
    uint32_t wp;
    uint32_t ir_id;
    float    last_damp;
    uint8_t  inited;
    uint8_t  custom_ir;
    uint8_t  rsv[2];
} fl_upols_conv_st_t;

/* ---------------------------------- Wave W4 Studio FX Suite (13..30) --- */
#define FL_VOC_BANDS       24u
#define FL_PP_MAX_SAMP     16384u
#define FL_ROT_MAX_SAMP    512u
#define FL_HAAS_MAX_SAMP   256u
#define FL_FLG_MAX_SAMP    1024u
#define FL_CHD_MAX_SAMP    2048u
#define FL_SHIM_MAX_DLY    1536u
#define FL_SHIM_PT_BUF     1024u
#define FL_HH_STAGES       4u
#define FL_HH_LINES        4u
#define FL_HH_MAX_DLY      512u
#define FL_PSTR_BUF        4096u
#define FL_GCLOUD_BUF      8192u
#define FL_GCLOUD_GRAINS   8u

typedef struct fl_eq4b_bq {
    float b0, b1, b2, a1, a2;
    float z1[2], z2[2];
} fl_eq4b_bq_t;

typedef struct fl_eq4b_st {
    fl_eq4b_bq_t b[4];
    float        last_p0, last_p1, last_p2, last_fs;
    uint8_t      inited;
    uint8_t      rsv[3];
} fl_eq4b_st_t;

typedef struct fl_bus_comp_st {
    float sc_lp_l, sc_lp_r;
    float env_db;
} fl_bus_comp_st_t;

typedef struct fl_bitcrush_st {
    float hold_l, hold_r;
    float phase;
    float prev_x_l, prev_x_r;
} fl_bitcrush_st_t;

typedef struct fl_ring_hilb_st {
    float ap_i_z1[3], ap_i_z2[3];
    float ap_q_z1[3], ap_q_z2[3];
    float ap_ir_z1[3], ap_ir_z2[3];
    float ap_qr_z1[3], ap_qr_z2[3];
    float osc_ph;
} fl_ring_hilb_st_t;

typedef struct fl_transient_st {
    float fast_l, slow_l;
    float fast_r, slow_r;
} fl_transient_st_t;

typedef struct fl_rotary_st {
    float    horn_buf[2][FL_ROT_MAX_SAMP];
    float    lp_l, lp_r;
    uint32_t wp;
    float    horn_ph;
    float    drum_ph;
} fl_rotary_st_t;

typedef struct fl_ms_width_st {
    float    haas[FL_HAAS_MAX_SAMP];
    float    lp_l, lp_r;
    uint32_t wp;
} fl_ms_width_st_t;

typedef struct fl_phaser_st {
    float z[2][8];
    float fb_l, fb_r;
    float lfo_ph;
} fl_phaser_st_t;

typedef struct fl_flanger_tz_st {
    float    buf[2][FL_FLG_MAX_SAMP];
    float    fb_l, fb_r;
    uint32_t wp;
    float    lfo_ph;
} fl_flanger_tz_st_t;

typedef struct fl_chorus_dim_st {
    float    buf[2][FL_CHD_MAX_SAMP];
    uint32_t wp;
    float    lfo_ph;
} fl_chorus_dim_st_t;

typedef struct fl_pingpong_st {
    int16_t  buf[2][FL_PP_MAX_SAMP];
    float    lp_l, lp_r;
    float    hp_l, hp_r;
    uint32_t wp;
} fl_pingpong_st_t;

typedef struct fl_shimmer_st {
    float    buf[4][FL_SHIM_MAX_DLY];
    float    lp[4];
    uint32_t wp[4];
    float    pt_buf[2][FL_SHIM_PT_BUF];
    uint32_t pt_wp;
    float    pt_ph;
} fl_shimmer_st_t;

typedef struct fl_householder_st {
    int16_t  buf[2][FL_HH_STAGES][FL_HH_LINES][FL_HH_MAX_DLY];
    float    lp[2][FL_HH_LINES];
    uint32_t wp[FL_HH_STAGES][FL_HH_LINES];
} fl_householder_st_t;

typedef struct fl_vocoder_st {
    float   mod_s1[FL_VOC_BANDS], mod_s2[FL_VOC_BANDS];
    float   car_s1[2][FL_VOC_BANDS], car_s2[2][FL_VOC_BANDS];
    float   env[FL_VOC_BANDS];
    float   in_env;
    float   proxy_ph;
    float   dc_l, dc_r;
    uint32_t rng;
    uint8_t inited;
    uint8_t rsv[3];
} fl_vocoder_st_t;

typedef struct fl_wdf_diode_st {
    double cap_z[2];
    float  lp[2];
} fl_wdf_diode_st_t;

typedef struct fl_nn_preamp_st {
    float h[2][8];
    float lp[2];
} fl_nn_preamp_st_t;

typedef struct fl_pitch_str_st {
    float    buf[2][FL_PSTR_BUF];
    uint32_t wp;
    float    ph;
} fl_pitch_str_st_t;

typedef struct fl_gc_grain {
    float    pos;
    float    rate;
    float    phase;
    float    inc;
    float    pan;
    uint8_t  active;
    uint8_t  rsv[3];
} fl_gc_grain_t;

typedef struct fl_gran_cloud_st {
    int16_t       buf[2][FL_GCLOUD_BUF];
    fl_gc_grain_t grains[FL_GCLOUD_GRAINS];
    uint32_t      wp;
    uint32_t      rng;
    float         spawn_acc;
} fl_gran_cloud_st_t;

/* Wave G2 compact state structs (31..58). */
typedef struct fl_fx_drive_st {
    float    lp[2];
    float    lp2[2];
    float    dc_x[2];
    float    dc_y[2];
    float    x1[2];
    float    wow_ph;
    uint32_t phase;
    float    delay_l[256];
    float    delay_r[256];
} fl_fx_drive_st_t;

typedef struct fl_fx_fmod_st {
    float    ic1[6];
    float    ic2[6];
    float    ap_a[8];
    float    ap_b[8];
    float    env;
    float    phase;
    uint32_t wpos;
    uint32_t rng;
    float    buf_l[2048];
    float    buf_r[2048];
} fl_fx_fmod_st_t;

typedef struct fl_fx_dyn_ext_st {
    float    lp1[2];
    float    lp2[2];
    float    env_f;
    float    env_s;
    uint32_t wpos;
    uint8_t  gate_open;
    uint8_t  rsv[3];
    float    haas_r[1024];
} fl_fx_dyn_ext_st_t;

typedef struct fl_fx_space_st {
    float    ap_buf[6][128];
    uint32_t ap_idx[6];
    float    dl_l[4096];
    float    dl_r[4096];
    float    lp[2];
    float    fb[2];
    float    phase;
    uint32_t wpos[2];
} fl_fx_space_st_t;

typedef struct fl_fx_v24_st {
    float ic1[2][12];
    float ic2[2][12];
    float lp_ic1[2], lp_ic2[2];
    float hp_ic1[2], hp_ic2[2];
    float lr_z1[2][8], lr_z2[2][8];
} fl_fx_v24_st_t;

void fl_fx_914fb_process_f32(fl_fx_v24_st_t *st, float *io_l, float *io_r,
                             uint32_t frames, float fs,
                             float p0, float p1, float p2, float wet_mix);
void fl_fx_mb_splt_process_f32(fl_fx_v24_st_t *st, float *io_l, float *io_r,
                               uint32_t frames, float fs,
                               float p0, float p1, float p2, float wet_mix);

typedef union fl_fx_studio_mem {
    fl_fdn8_st_t        fdn8;
    fl_bbd_mod_st_t     bbd;
    fl_tape_delay_st_t  tdly;
    fl_ott3b_st_t       ott;
    fl_upols_conv_st_t  conv;
    fl_eq4b_st_t        eq4b;
    fl_bus_comp_st_t    bcomp;
    fl_bitcrush_st_t    crush;
    fl_ring_hilb_st_t   rhilb;
    fl_transient_st_t   trans;
    fl_rotary_st_t      rot;
    fl_ms_width_st_t    msw;
    fl_phaser_st_t      phaser;
    fl_flanger_tz_st_t  flng;
    fl_chorus_dim_st_t  cdim;
    fl_pingpong_st_t    ppong;
    fl_shimmer_st_t     shim;
    fl_householder_st_t hhold;
    fl_vocoder_st_t     voc;
    fl_wdf_diode_st_t   wdf;
    fl_nn_preamp_st_t   nnp;
    fl_pitch_str_st_t   pstr;
    fl_gran_cloud_st_t  gcld;
    fl_fx_drive_st_t    drv;
    fl_fx_fmod_st_t     fmod;
    fl_fx_dyn_ext_st_t  dyne;
    fl_fx_space_st_t    spc;
    fl_fx_v24_st_t      v24;
} fl_fx_studio_mem_t;

/** Reset `fl_fdn8_reset` internal states without reallocating. [RT-safe] */
void fl_fdn8_reset(fl_fdn8_st_t *st);
void fl_fdn8_process_f32(fl_fdn8_st_t *st, float *io_l, float *io_r,
                         uint32_t frames, float fs,
                         float size01, float damp01, float mod01, float wet_mix);

/** Reset `fl_bbd_mod_reset` internal states without reallocating. [RT-safe] */
void fl_bbd_mod_reset(fl_bbd_mod_st_t *st);
void fl_bbd_mod_process_f32(fl_bbd_mod_st_t *st, float *io_l, float *io_r,
                            uint32_t frames, float fs,
                            float mode01, float rate01, float depth01, float wet_mix);

/** Reset `fl_tape_delay_reset` internal states without reallocating. [RT-safe] */
void fl_tape_delay_reset(fl_tape_delay_st_t *st);
void fl_tape_delay_process_f32(fl_tape_delay_st_t *st, float *io_l, float *io_r,
                               uint32_t frames, float fs,
                               float time01, float fb01, float tone01, float wet_mix);

/** Reset `fl_ott3b_reset` internal states without reallocating. [RT-safe] */
void fl_ott3b_reset(fl_ott3b_st_t *st);
void fl_ott3b_process_f32(fl_ott3b_st_t *st, float *io_l, float *io_r,
                          uint32_t frames, float fs,
                          float depth01, float time01, float tilt01, float wet_mix);

/** Reset `fl_upols_conv_reset` internal states without reallocating. [RT-safe] */
void fl_upols_conv_reset(fl_upols_conv_st_t *st);
void fl_upols_conv_set_custom_ir(fl_upols_conv_st_t *st, const float *ir, uint32_t frames);
void fl_upols_conv_process_f32(fl_upols_conv_st_t *st, float *io_l, float *io_r,
                               uint32_t frames, float fs,
                               float ir01, float damp01, float width01, float wet_mix);

/* Wave W4 Studio FX declarations (13..30). */
void fl_eq4b_process_f32(fl_eq4b_st_t *st, float *io_l, float *io_r,
                         uint32_t frames, float fs,
                         float p0, float p1, float p2, float wet_mix);
/** Process stereo audio in-place via `fl_bus_comp_process_f32` with wet/dry mix (`0..1`). [RT-safe] */
void fl_bus_comp_process_f32(fl_bus_comp_st_t *st, float *io_l, float *io_r,
                             uint32_t frames, float fs,
                             float p0, float p1, float p2, float wet_mix);
/** Process stereo audio in-place via `fl_transient_process_f32` with wet/dry mix (`0..1`). [RT-safe] */
void fl_transient_process_f32(fl_transient_st_t *st, float *io_l, float *io_r,
                              uint32_t frames, float fs,
                              float p0, float p1, float p2, float wet_mix);
/** Process stereo audio in-place via `fl_ms_width_process_f32` with wet/dry mix (`0..1`). [RT-safe] */
void fl_ms_width_process_f32(fl_ms_width_st_t *st, float *io_l, float *io_r,
                             uint32_t frames, float fs,
                             float p0, float p1, float p2, float wet_mix);

/** Process stereo audio in-place via `fl_bitcrush_process_f32` with wet/dry mix (`0..1`). [RT-safe] */
void fl_bitcrush_process_f32(fl_bitcrush_st_t *st, float *io_l, float *io_r,
                             uint32_t frames, float fs,
                             float p0, float p1, float p2, float wet_mix);
/** Process stereo audio in-place via `fl_ring_hilb_process_f32` with wet/dry mix (`0..1`). [RT-safe] */
void fl_ring_hilb_process_f32(fl_ring_hilb_st_t *st, float *io_l, float *io_r,
                              uint32_t frames, float fs,
                              float p0, float p1, float p2, float wet_mix);
/** Process stereo audio in-place via `fl_rotary_process_f32` with wet/dry mix (`0..1`). [RT-safe] */
void fl_rotary_process_f32(fl_rotary_st_t *st, float *io_l, float *io_r,
                           uint32_t frames, float fs,
                           float p0, float p1, float p2, float wet_mix);
/** Process stereo audio in-place via `fl_phaser_st_process_f32` with wet/dry mix (`0..1`). [RT-safe] */
void fl_phaser_st_process_f32(fl_phaser_st_t *st, float *io_l, float *io_r,
                              uint32_t frames, float fs,
                              float p0, float p1, float p2, float wet_mix);
/** Process stereo audio in-place via `fl_flanger_tz_process_f32` with wet/dry mix (`0..1`). [RT-safe] */
void fl_flanger_tz_process_f32(fl_flanger_tz_st_t *st, float *io_l, float *io_r,
                               uint32_t frames, float fs,
                               float p0, float p1, float p2, float wet_mix);
/** Process stereo audio in-place via `fl_chorus_dim_process_f32` with wet/dry mix (`0..1`). [RT-safe] */
void fl_chorus_dim_process_f32(fl_chorus_dim_st_t *st, float *io_l, float *io_r,
                               uint32_t frames, float fs,
                               float p0, float p1, float p2, float wet_mix);
/** Process stereo audio in-place via `fl_pingpong_process_f32` with wet/dry mix (`0..1`). [RT-safe] */
void fl_pingpong_process_f32(fl_pingpong_st_t *st, float *io_l, float *io_r,
                             uint32_t frames, float fs,
                             float p0, float p1, float p2, float wet_mix);

/** Process stereo audio in-place via `fl_shimmer_process_f32` with wet/dry mix (`0..1`). [RT-safe] */
void fl_shimmer_process_f32(fl_shimmer_st_t *st, float *io_l, float *io_r,
                            uint32_t frames, float fs,
                            float p0, float p1, float p2, float wet_mix);
/** Process stereo audio in-place via `fl_householder_process_f32` with wet/dry mix (`0..1`). [RT-safe] */
void fl_householder_process_f32(fl_householder_st_t *st, float *io_l, float *io_r,
                                uint32_t frames, float fs,
                                float p0, float p1, float p2, float wet_mix);
/** Process stereo audio in-place via `fl_gran_cloud_process_f32` with wet/dry mix (`0..1`). [RT-safe] */
void fl_gran_cloud_process_f32(fl_gran_cloud_st_t *st, float *io_l, float *io_r,
                               uint32_t frames, float fs,
                               float p0, float p1, float p2, float wet_mix);

/** Process stereo audio in-place via `fl_vocoder_process_ext_f32` with wet/dry mix (`0..1`). [RT-safe] */
void fl_vocoder_process_ext_f32(fl_vocoder_st_t *st, float *car_l, float *car_r,
                                const float *mod_mono, uint32_t frames, float fs,
                                float shift01, float rel01, float bright01, float wet_mix);
/** Process stereo audio in-place via `fl_wdf_diode_process_f32` with wet/dry mix (`0..1`). [RT-safe] */
void fl_wdf_diode_process_f32(fl_wdf_diode_st_t *st, float *io_l, float *io_r,
                              uint32_t frames, float fs,
                              float drive01, float tone01, float asym01, float wet_mix);
/** Process stereo audio in-place via `fl_nn_preamp_process_f32` with wet/dry mix (`0..1`). [RT-safe] */
void fl_nn_preamp_process_f32(fl_nn_preamp_st_t *st, float *io_l, float *io_r,
                              uint32_t frames, float fs,
                              float model01, float drive01, float bias01, float wet_mix);
/** Process stereo audio in-place via `fl_pitch_str_process_f32` with wet/dry mix (`0..1`). [RT-safe] */
void fl_pitch_str_process_f32(fl_pitch_str_st_t *st, float *io_l, float *io_r,
                              uint32_t frames, float fs,
                              float pitch01, float grain01, float diff01, float wet_mix);

/* Wave G2 FX declarations (31..58). */
void fl_fx_overdrive_process_f32(fl_fx_drive_st_t *st, float *io_l, float *io_r, uint32_t frames, float fs, float p0, float p1, float p2, float wet_mix);
void fl_fx_fuzz_process_f32(fl_fx_drive_st_t *st, float *io_l, float *io_r, uint32_t frames, float fs, float p0, float p1, float p2, float wet_mix);
void fl_fx_wavefolder_process_f32(fl_fx_drive_st_t *st, float *io_l, float *io_r, uint32_t frames, float fs, float p0, float p1, float p2, float wet_mix);
/** Process stereo audio in-place via `fl_fx_amp_cab_process_f32` with wet/dry mix (`0..1`). [RT-safe] */
void fl_fx_amp_cab_process_f32(fl_fx_drive_st_t *st, float *io_l, float *io_r, uint32_t frames, float fs, float p0, float p1, float p2, float wet_mix);
void fl_fx_exciter_process_f32(fl_fx_drive_st_t *st, float *io_l, float *io_r, uint32_t frames, float fs, float p0, float p1, float p2, float wet_mix);
void fl_fx_sub_bass_process_f32(fl_fx_drive_st_t *st, float *io_l, float *io_r, uint32_t frames, float fs, float p0, float p1, float p2, float wet_mix);
/** Process stereo audio in-place via `fl_fx_adaa_clip_process_f32` with wet/dry mix (`0..1`). [RT-safe] */
void fl_fx_adaa_clip_process_f32(fl_fx_drive_st_t *st, float *io_l, float *io_r, uint32_t frames, float fs, float p0, float p1, float p2, float wet_mix);
void fl_fx_tape_plus_process_f32(fl_fx_drive_st_t *st, float *io_l, float *io_r, uint32_t frames, float fs, float p0, float p1, float p2, float wet_mix);
void fl_fx_auto_wah_process_f32(fl_fx_fmod_st_t *st, float *io_l, float *io_r, uint32_t frames, float fs, float p0, float p1, float p2, float wet_mix);
/** Process stereo audio in-place via `fl_fx_formant_process_f32` with wet/dry mix (`0..1`). [RT-safe] */
void fl_fx_formant_process_f32(fl_fx_fmod_st_t *st, float *io_l, float *io_r, uint32_t frames, float fs, float p0, float p1, float p2, float wet_mix);
void fl_fx_comb_process_f32(fl_fx_fmod_st_t *st, float *io_l, float *io_r, uint32_t frames, float fs, float p0, float p1, float p2, float wet_mix);
void fl_fx_autopan_trem_process_f32(fl_fx_fmod_st_t *st, float *io_l, float *io_r, uint32_t frames, float fs, float p0, float p1, float p2, float wet_mix);
/** Process stereo audio in-place via `fl_fx_vibrato_process_f32` with wet/dry mix (`0..1`). [RT-safe] */
void fl_fx_vibrato_process_f32(fl_fx_fmod_st_t *st, float *io_l, float *io_r, uint32_t frames, float fs, float p0, float p1, float p2, float wet_mix);
void fl_fx_step_gate_process_f32(fl_fx_fmod_st_t *st, float *io_l, float *io_r, uint32_t frames, float fs, float p0, float p1, float p2, float wet_mix);
void fl_fx_freq_shift_process_f32(fl_fx_fmod_st_t *st, float *io_l, float *io_r, uint32_t frames, float fs, float p0, float p1, float p2, float wet_mix);
/** Process stereo audio in-place via `fl_fx_lofi_vinyl_process_f32` with wet/dry mix (`0..1`). [RT-safe] */
void fl_fx_lofi_vinyl_process_f32(fl_fx_fmod_st_t *st, float *io_l, float *io_r, uint32_t frames, float fs, float p0, float p1, float p2, float wet_mix);
void fl_fx_de_esser_process_f32(fl_fx_dyn_ext_st_t *st, float *io_l, float *io_r, uint32_t frames, float fs, float p0, float p1, float p2, float wet_mix);
void fl_fx_noise_gate_process_f32(fl_fx_dyn_ext_st_t *st, float *io_l, float *io_r, uint32_t frames, float fs, float p0, float p1, float p2, float wet_mix);
/** Process stereo audio in-place via `fl_fx_mb_sat_process_f32` with wet/dry mix (`0..1`). [RT-safe] */
void fl_fx_mb_sat_process_f32(fl_fx_dyn_ext_st_t *st, float *io_l, float *io_r, uint32_t frames, float fs, float p0, float p1, float p2, float wet_mix);
void fl_fx_par_comp_process_f32(fl_fx_dyn_ext_st_t *st, float *io_l, float *io_r, uint32_t frames, float fs, float p0, float p1, float p2, float wet_mix);
void fl_fx_transient_pro_process_f32(fl_fx_dyn_ext_st_t *st, float *io_l, float *io_r, uint32_t frames, float fs, float p0, float p1, float p2, float wet_mix);
/** Process stereo audio in-place via `fl_fx_stereo_img_process_f32` with wet/dry mix (`0..1`). [RT-safe] */
void fl_fx_stereo_img_process_f32(fl_fx_dyn_ext_st_t *st, float *io_l, float *io_r, uint32_t frames, float fs, float p0, float p1, float p2, float wet_mix);
void fl_fx_spring_rev_process_f32(fl_fx_space_st_t *st, float *io_l, float *io_r, uint32_t frames, float fs, float p0, float p1, float p2, float wet_mix);
void fl_fx_plate_datt_process_f32(fl_fx_space_st_t *st, float *io_l, float *io_r, uint32_t frames, float fs, float p0, float p1, float p2, float wet_mix);
/** Process stereo audio in-place via `fl_fx_rev_delay_process_f32` with wet/dry mix (`0..1`). [RT-safe] */
void fl_fx_rev_delay_process_f32(fl_fx_space_st_t *st, float *io_l, float *io_r, uint32_t frames, float fs, float p0, float p1, float p2, float wet_mix);
void fl_fx_juno_chorus_process_f32(fl_fx_space_st_t *st, float *io_l, float *io_r, uint32_t frames, float fs, float p0, float p1, float p2, float wet_mix);
void fl_fx_space_echo_process_f32(fl_fx_space_st_t *st, float *io_l, float *io_r, uint32_t frames, float fs, float p0, float p1, float p2, float wet_mix);
/** Process stereo audio in-place via `fl_fx_dub_delay_process_f32` with wet/dry mix (`0..1`). [RT-safe] */
void fl_fx_dub_delay_process_f32(fl_fx_space_st_t *st, float *io_l, float *io_r, uint32_t frames, float fs, float p0, float p1, float p2, float wet_mix);

/* -------------------------------------------------- Unified Rack --- */
typedef struct fl_fx_insert {
    double             sample_rate;
    uint32_t           active_type;
    fl_dispr_st_t      dispr[2];
    fl_dyneq_st_t      dyneq[2];
    fl_tube_rack_t     tube;
    fl_fem_trk_cfg_t   fem;
    fl_spfrz_st_t      spfrz[2];
    fl_htune_state_t   htune;
    fl_magls_state_t   ambi;
    fl_fx_studio_mem_t studio;
} fl_fx_insert_t;

typedef struct fl_tp_limiter {
    fl_tp4x_t tp;
    float     env_gain;
    float     ceiling_lin;
    float     gr_db;
    float     release_coeff;
    double    sample_rate;
} fl_tp_limiter_t;

typedef struct fl_fx_rack {
    double             sample_rate;
    uint32_t           active_type;
    fl_dispr_st_t      dispr[2];
    fl_dyneq_st_t      dyneq[2];
    fl_tube_rack_t     tube;
    fl_fem_trk_cfg_t   fem;
    fl_spfrz_st_t      spfrz[2];
    fl_htune_state_t   htune;
    fl_magls_state_t   ambi;
    fl_fx_studio_mem_t studio;
    fl_lufs_state_t    lufs;
} fl_fx_rack_t;

/** Return static display name string from `fl_fx_type_name`. [Thread-safe] */
const char *fl_fx_type_name(fl_fx_type_t type);
void        fl_fx_insert_init(fl_fx_insert_t *ins, double sample_rate);
void        fl_fx_insert_reset(fl_fx_insert_t *ins);
/** Process an audio block through `fl_fx_insert_process_stereo`. [RT-safe] */
void        fl_fx_insert_process_stereo(fl_fx_insert_t *ins, fl_fx_type_t type,
                                        float mix01, float p0, float p1, float p2,
                                        float *io_l, float *io_r, uint32_t frames);
/** Initialize `fl_tp_limiter_init` state for the given sample rate. [Control thread] */
void        fl_tp_limiter_init(fl_tp_limiter_t *lim, double sample_rate, float ceiling_dbtp);
void        fl_tp_limiter_reset(fl_tp_limiter_t *lim);
void        fl_tp_limiter_process_stereo(fl_tp_limiter_t *lim,
                                         float *io_l, float *io_r, uint32_t frames);
/** Initialize `fl_fx_rack_init` state for the given sample rate. [Control thread] */
void        fl_fx_rack_init(fl_fx_rack_t *rack, double sample_rate);
void        fl_fx_rack_reset(fl_fx_rack_t *rack);
void        fl_fx_rack_process_stereo(fl_fx_rack_t *rack, fl_fx_type_t type,
                                      float mix01, float p0, float p1, float p2,
                                      float *io_l, float *io_r, uint32_t frames);
/** Core API `fl_fx_rack_meter_stereo` (see header contract & docs/ACADEMIC_REFERENCES.md). */
void        fl_fx_rack_meter_stereo(fl_fx_rack_t *rack, const float *in_l,
                                    const float *in_r, uint32_t frames);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_FX_H */
