/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 seeds_kernel.h) */
/* Internal declarations for #57 SEEDS Waypoint Sub-Oscillator Synthesizer. */

#ifndef FL_SEEDS_INTERNAL_H
#define FL_SEEDS_INTERNAL_H

#include "fl_v2/fl_orig_dsp.h"

#include <stdint.h>

#define FL_SEEDS_OSC_N 4u

enum {
    FL_SEEDS_TOPO_ADD = 0,
    FL_SEEDS_TOPO_RM,
    FL_SEEDS_TOPO_FM,
    FL_SEEDS_TOPO_HYBRD,
    FL_SEEDS_TOPO_N
};

enum {
    FL_SEEDS_WAVE_SINE = 0,
    FL_SEEDS_WAVE_TRI,
    FL_SEEDS_WAVE_SSAW,
    FL_SEEDS_WAVE_HARM,
    FL_SEEDS_WAVE_N
};

enum {
    FL_SEEDS_ENV_CLOUD = 0,
    FL_SEEDS_ENV_PLUCK,
    FL_SEEDS_ENV_SWELL,
    FL_SEEDS_ENV_SPARK,
    FL_SEEDS_ENV_N
};

typedef struct fl_seeds_wp {
    float ratio[FL_SEEDS_OSC_N];
    float amp[FL_SEEDS_OSC_N];
    float mod_depth;
    float color;
} fl_seeds_wp_t;

typedef struct fl_seeds_cfg {
    uint8_t       custom_wp_en;
    uint8_t       wp_auto_traj;
    uint8_t       wp_loop;
    uint8_t       seed_env_mode;
    uint8_t       seed_decay;
    uint8_t       stereo_spread;
    uint16_t      wp_ms[4];
    fl_seeds_wp_t wp[4];
    uint8_t       inited;
} fl_seeds_cfg_t;

typedef struct fl_seeds_vst {
    float         ph[FL_SEEDS_OSC_N];
    float         seed_env[FL_SEEDS_OSC_N];
    float         svf_s1, svf_s2;
    float         side_s1, side_s2;
    float         dust_s1, dust_s2;
    float         fb_z, fb_dc_x, fb_dc_y;
    float         dc_x, dc_y;
    float         morph_prev;
    float         traj_phase;
    uint32_t      rng;
    uint8_t       inited;
    uint8_t       traj_dir;
    float         rms_sq;
    float         agc_g;
    float         agc_tgt;
    flm_hiir_2x_t hiir;
    flm_adaa2_t   adaa_out;
    flm_adaa2_t   adaa_fold;
} fl_seeds_vst_t;

extern const fl_seeds_wp_t FL_SEEDS_WP[FL_SEEDS_TOPO_N][4];

void       fl_seeds_cfg_default(fl_seeds_cfg_t *sc);
void       fl_seeds_eval_wp_cfg(const fl_seeds_cfg_t *sc, uint32_t topo,
                                float morph01, fl_seeds_wp_t *out);
fl_f32x4_t fl_seeds_wave4(fl_f32x4_t ph, fl_f32x4_t dt, uint32_t wave);
float      fl_seeds_wave_fast(float ph, float dt, uint32_t wave);
void       fl_seeds_tanh_adaa2_pair(float x0, float x1,
                                    float *s_x1, float *s_x2,
                                    float *s_F1_1, float *s_F1_2,
                                    float *y_prev,
                                    float *out0, float *out1);

static inline float fl_seeds_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float fl_seeds_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f)) {
        return 0.0f;
    }
    return flm_flush(x);
}

static inline uint32_t fl_seeds_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x5EED5057u;
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    *s = x;
    return x;
}

static inline float fl_seeds_wrap01(float p)
{
    return p - flm_floorf(p);
}

static inline float fl_seeds_sin_turns(float ph)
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

static inline float fl_seeds_fast_tanhf(float x)
{
    if (x >= 4.5f) { return 1.0f; }
    if (x <= -4.5f) { return -1.0f; }
    {
        float x2 = x * x;
        float num = x * (945.0f + x2 * (105.0f + x2));
        float den = 945.0f + x2 * (420.0f + 15.0f * x2);
        return fl_seeds_clampf(num / den, -1.0f, 1.0f);
    }
}

#endif /* FL_SEEDS_INTERNAL_H */
