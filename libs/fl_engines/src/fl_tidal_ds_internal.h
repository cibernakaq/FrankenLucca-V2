/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 Lote 11 Dual-Scene DSP core by sole author cibernakaq; 100% original presets and procedural wavetables) */
/* Internal definitions for TIDAL-DS: Dual-Scene 12-Oscillator Hybrid Engine. */

#ifndef FL_TIDAL_DS_INTERNAL_H
#define FL_TIDAL_DS_INTERNAL_H

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_orig_math.h"
#include "fl_v2/fl_simd.h"
#include "fl_v2/fl_zdf_filter.h"

#include <stdint.h>

#define TDS_WT_COUNT     16u
#define TDS_WT_LEN       256u
#define TDS_KS_MAX       2048u
#define TDS_COMB_MAX     1024u
#define TDS_UNISON_LANES 4u
#define TDS_SCENE_COUNT  2u
#define TDS_OSC_PER_SC   3u
#define TDS_SUBBLOCK     64u

typedef enum tds_scene_mode {
    TDS_SCENE_A     = 0,
    TDS_SCENE_B     = 1,
    TDS_SCENE_DUAL  = 2,
    TDS_SCENE_SPLIT = 3,
    TDS_SCENE_MODE_COUNT
} tds_scene_mode_t;

typedef enum tds_osc_type {
    TDS_OSC_CLSC  = 0,
    TDS_OSC_MODRN = 1,
    TDS_OSC_WTBL  = 2,
    TDS_OSC_WINDO = 3,
    TDS_OSC_SINE  = 4,
    TDS_OSC_FM2   = 5,
    TDS_OSC_FM3   = 6,
    TDS_OSC_SHNOI = 7,
    TDS_OSC_STRNG = 8,
    TDS_OSC_TWIST = 9,
    TDS_OSC_ALIAS = 10,
    TDS_OSC_AUDIN = 11,
    TDS_OSC_COUNT
} tds_osc_type_t;

typedef enum tds_flt_type {
    TDS_FLT_LP24    = 0,
    TDS_FLT_LP12    = 1,
    TDS_FLT_HP24    = 2,
    TDS_FLT_HP12    = 3,
    TDS_FLT_BP      = 4,
    TDS_FLT_OBXD    = 5,
    TDS_FLT_K35     = 6,
    TDS_FLT_DIODE   = 7,
    TDS_FLT_NOTCH   = 8,
    TDS_FLT_COMB    = 9,
    TDS_FLT_FORMANT = 10,
    TDS_FLT_COUNT
} tds_flt_type_t;

typedef enum tds_ws_type {
    TDS_WS_BYPASS = 0,
    TDS_WS_TANH   = 1,
    TDS_WS_SOFT   = 2,
    TDS_WS_HARD   = 3,
    TDS_WS_ASYM   = 4,
    TDS_WS_FOLD   = 5,
    TDS_WS_FUZZ   = 6,
    TDS_WS_SINE   = 7,
    TDS_WS_COUNT
} tds_ws_type_t;

typedef enum tds_flt_route {
    TDS_RT_SER1   = 0,
    TDS_RT_SER2   = 1,
    TDS_RT_SER3   = 2,
    TDS_RT_DUAL1  = 3,
    TDS_RT_DUAL2  = 4,
    TDS_RT_STEREO = 5,
    TDS_RT_RING   = 6,
    TDS_RT_WIDE   = 7,
    TDS_RT_COUNT
} tds_flt_route_t;

typedef struct fl_tidal_ds_shared {
    double sample_rate;
    float  g_lut[128];
    float  fc_lut[128];
    float  dc_r;
    float  drift_inc;
    float  wt_bank[TDS_WT_COUNT][TDS_WT_LEN];
} fl_tidal_ds_shared_t;

typedef struct tds_osc_state {
    float         phase[TDS_UNISON_LANES];
    float         sync_ph[TDS_UNISON_LANES];
    float         sh_val;
    float         sh_cnt;
    float         fm_fb;
    float         fm_fb2;
    float         twist_acc;
    float         alias_hold;
    float         alias_cnt;
    flm_hiir_2x_t hiir_m;
    flm_hiir_2x_t hiir_s;
} tds_osc_state_t;

typedef struct tds_flt_state {
    fl_zdf_filter_t zdf_l;
    fl_zdf_filter_t zdf_r;
    fl_zdf_filter_t zdf2_l;
    fl_zdf_filter_t zdf2_r;
    fl_zdf_filter_t fmt_l[3];
    fl_zdf_filter_t fmt_r[3];
    uint32_t        comb_w;
    float           comb_lp_l;
    float           comb_lp_r;
    float           comb_buf_l[TDS_COMB_MAX];
    float           comb_buf_r[TDS_COMB_MAX];
} tds_flt_state_t;

typedef struct tds_scene_state {
    tds_osc_state_t osc[TDS_OSC_PER_SC];
    uint32_t        rng;
    float           pink_b0;
    float           pink_b1;
    float           pink_b2;
    float           ks_buf[TDS_KS_MAX];
    uint32_t        ks_w;
    float           ks_lp_z;
    float           ks_ap_x1;
    float           ks_ap_y1;
    float           ks_pick_z[16];
    uint32_t        ks_pick_w;
    float           ks_excited;
    tds_flt_state_t flt[2];
    flm_adaa2_t     ws_l;
    flm_adaa2_t     ws_r;
    double          ws_d_x1_l, ws_d_x2_l;
    double          ws_d_x1_r, ws_d_x2_r;
    float           fenv;
    float           fenv_alpha;
    float           drift_ph;
    float           dc_x_l, dc_y_l;
    float           dc_x_r, dc_y_r;
} tds_scene_state_t;

typedef struct fl_tidal_ds_voice {
    tds_scene_state_t scene[TDS_SCENE_COUNT];
    double            sample_rate;
    uint32_t          seed;
    float             out_dc_x_l, out_dc_y_l;
    float             out_dc_x_r, out_dc_y_r;
} fl_tidal_ds_voice_t;

typedef struct tds_params {
    int   scene_mode;
    int   osc_type[TDS_OSC_PER_SC];
    int   flt_route;
    int   flt1_type;
    int   flt2_type;
    int   ws_type;
    float cross_mod;
    float scene_mix;
    float osc_shape;
    float wt_mod;
    float unison;
    float cutoff;
    float reso;
    float drive;
    float width;
    float pw;
    float detune_cents;
} tds_params_t;

static inline float tds_clampf(float x, float lo, float hi)
{
    if (!isfinite(x)) {
        return lo;
    }
    if (x < lo) {
        return lo;
    }
    if (x > hi) {
        return hi;
    }
    return x;
}

static inline float tds_clamp01(float x)
{
    return tds_clampf(x, 0.0f, 1.0f);
}

static inline float tds_wrap01(float p)
{
    p -= floorf(p);
    if (p < 0.0f) {
        p += 1.0f;
    }
    return p;
}

static inline float tds_rand_bipolar(uint32_t *rng)
{
    uint32_t x = *rng;
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    *rng = x;
    return ((float)(x & 0x00FFFFFFu) * (1.0f / 8388608.0f)) - 1.0f;
}

static inline float tds_polyblep(float t, float dt)
{
    if (dt <= 0.0f) {
        return 0.0f;
    }
    if (t < dt) {
        float u = t / dt;
        return u + u - u * u - 1.0f;
    }
    if (t > 1.0f - dt) {
        float u = (t - 1.0f) / dt;
        return u * u + u + u + 1.0f;
    }
    return 0.0f;
}

void fl_tidal_ds_init_tables(fl_tidal_ds_shared_t *sh, double sample_rate);
void fl_tidal_ds_osc_init(tds_scene_state_t *sc, double sr, uint32_t seed);
void fl_tidal_ds_osc_note_on(tds_scene_state_t *sc, float freq_hz, double sr,
                             float velocity, uint32_t seed);
void fl_tidal_ds_render_osc_bank(tds_scene_state_t *sc,
                                 const fl_tidal_ds_shared_t *sh,
                                 const fl_engine_render_ctx_t *ctx,
                                 const tds_params_t *p,
                                 float freq_hz,
                                 int scene_idx,
                                 float *out_m,
                                 float *out_s,
                                 uint32_t frames);

void fl_tidal_ds_flt_init(tds_scene_state_t *sc, double sr);
void fl_tidal_ds_flt_reset(tds_scene_state_t *sc);
void fl_tidal_ds_process_filters(tds_scene_state_t *sc,
                                 const fl_tidal_ds_shared_t *sh,
                                 const tds_params_t *p,
                                 float freq_hz,
                                 int scene_idx,
                                 float *buf_l,
                                 float *buf_r,
                                 uint32_t frames);

#endif /* FL_TIDAL_DS_INTERNAL_H */
