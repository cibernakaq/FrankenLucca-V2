/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 52: MEMBRANE-DR — 10-mode Bessel circular acoustic membrane drum. */

#include "fl_v2/fl_engines.h"

#include <math.h>
#include <string.h>

#define FL_MDR_MODES 10u
#define FL_MDR_TAU   6.28318530717958647692f

typedef struct fl_membrane_dr_voice {
    float ph[FL_MDR_MODES];
    float amp[FL_MDR_MODES];
    float pitch_env;
    float exc_env;
    float snare_env;
    float snare_hp_x, snare_hp_y;
    uint32_t rng;
} fl_membrane_dr_voice_t;

static float mdr_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static float mdr_noise(uint32_t *state)
{
    uint32_t x = *state;
    if (x == 0u) { x = 0x7F4A7C15u; }
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    *state = x;
    return (float)(int32_t)(x >> 8u) * (1.0f / 8388608.0f) - 1.0f;
}

static void mdr_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_membrane_dr_voice_t *v = (fl_membrane_dr_voice_t *)state;
    (void)shared;
    (void)sample_rate;
    memset(v, 0, sizeof(*v));
    v->rng = 0x7F4A7C15u;
}

static void mdr_note_on(void *state, const void *shared,
                        const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_membrane_dr_voice_t *v = (fl_membrane_dr_voice_t *)state;
    uint32_t k;
    (void)shared;
    (void)ctx;
    memset(v, 0, sizeof(*v));
    for (k = 0u; k < FL_MDR_MODES; ++k) {
        v->amp[k] = 1.0f / (1.0f + 0.35f * (float)k);
    }
    v->pitch_env = 1.0f;
    v->exc_env = 1.0f;
    v->snare_env = 1.0f;
    v->rng = (seed != 0u) ? seed : 0x7F4A7C15u;
}

static void mdr_render(void *state, const void *shared,
                       const fl_engine_render_ctx_t *ctx,
                       float *out_l, float *out_r, uint32_t frames)
{
    /* Exact circular membrane Bessel-zero ratios j_{m,n} / j_{0,1} */
    static const float k_bessel[FL_MDR_MODES] = {
        1.000f, 1.593f, 2.136f, 2.295f, 2.652f,
        2.917f, 3.155f, 3.500f, 3.600f, 3.652f
    };
    fl_membrane_dr_voice_t *v = (fl_membrane_dr_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float inv_sr = (float)(1.0 / sr);
    float fc = (ctx->freq_hz > 25.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 140.0f;
    float vel = 0.35f + 0.65f * mdr_clamp01(ctx->velocity, 0.85f);
    float m0 = mdr_clamp01(ctx->macro[0], 0.38f); /* Radial strike r0 */
    float m1 = mdr_clamp01(ctx->macro[1], 0.55f); /* Tension / sustain */
    float m2 = mdr_clamp01(ctx->macro[2], 0.48f); /* Pitch bloom */
    float m3 = mdr_clamp01(ctx->macro[3], 0.45f); /* Damping */
    float m4 = mdr_clamp01(ctx->macro[4], 0.32f); /* Snare buzz */
    float m5 = mdr_clamp01(ctx->macro[5], 0.52f); /* Cavity resonance */
    float m6 = mdr_clamp01(ctx->macro[6], 0.30f); /* Rim transient */
    float m7 = mdr_clamp01(ctx->macro[7], 0.58f); /* Stereo width */

    float pitch_decay = expf(-inv_sr / (0.015f + 0.085f * m1));
    float exc_decay = expf(-inv_sr / (0.004f + 0.016f * (1.0f - m6)));
    float snare_decay = expf(-inv_sr / (0.055f + 0.24f * m1));
    float body_floor = 0.14f + 0.20f * m5;
    uint32_t i, k;
    (void)shared;

    for (i = 0u; i < frames; ++i) {
        float p_mult = 1.0f + (0.15f + 1.15f * m2) * v->pitch_env;
        float sum_l = 0.0f;
        float sum_r = 0.0f;
        float n = mdr_noise(&v->rng);
        float hp_sn;
        v->pitch_env *= pitch_decay;
        v->exc_env *= exc_decay;
        v->snare_env *= snare_decay;

        for (k = 0u; k < FL_MDR_MODES; ++k) {
            float f = fc * k_bessel[k] * p_mult;
            if (f < (float)(sr * 0.44)) {
                /* Radial strike Bessel approximation weight */
                float r_weight = fabsf(cosf(3.14159265f * m0 * (float)k * 0.72f));
                float decay = expf(-inv_sr * (0.55f + 3.2f * m3) * (1.0f + 0.28f * (float)k));
                float s;
                v->amp[k] = v->amp[k] * decay + body_floor * inv_sr * (k < 3u ? 1.0f : 0.25f);
                s = sinf(FL_MDR_TAU * v->ph[k]) * v->amp[k] * (0.28f + 0.72f * r_weight);
                if (k == 0u) {
                    sum_l += s * 0.9f;
                    sum_r += s * 0.9f;
                } else if ((k & 1u) == 0u) {
                    sum_l += s * 0.45f;
                    sum_r += s * 0.45f * (1.0f - 0.7f * m7);
                } else {
                    sum_l += s * 0.45f * (1.0f - 0.7f * m7);
                    sum_r += s * 0.45f;
                }
                v->ph[k] += f * inv_sr;
                if (v->ph[k] >= 1.0f) { v->ph[k] -= floorf(v->ph[k]); }
            }
        }

        hp_sn = n - v->snare_hp_x + 0.85f * v->snare_hp_y;
        v->snare_hp_x = n;
        v->snare_hp_y = hp_sn;
        {
            float buzz = hp_sn * (0.045f + 0.38f * v->snare_env) * m4;
            float rim = n * v->exc_env * (0.15f + 0.45f * m6);
            float sl = tanhf((sum_l + buzz + rim) * vel * 1.4f) * 0.72f;
            float sr_out = tanhf((sum_r - buzz * 0.7f * m7 + buzz * (1.0f - 0.7f * m7) + rim) * vel * 1.4f) * 0.72f;
            out_l[i] = isfinite(sl) ? sl : 0.0f;
            out_r[i] = isfinite(sr_out) ? sr_out : 0.0f;
        }
    }
}

const fl_engine_vtable_t fl_vtable_membrane_dr = {
    FL_ENGINE_ABI_VERSION,
    "membrane_dr",
    "MEMBRANE-DR",
    0u,
    sizeof(fl_membrane_dr_voice_t),
    NULL,
    mdr_voice_init,
    mdr_note_on,
    mdr_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_membrane_dr_vtable(void)
{
    return &fl_vtable_membrane_dr;
}
