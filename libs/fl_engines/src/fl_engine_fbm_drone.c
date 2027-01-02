/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 54: FBM-DRONE — 1/f^beta noise exciting 6-band harmonic resonators. */

#include "fl_v2/fl_engines.h"

#include <math.h>
#include <string.h>

#define FL_FBM_BANDS 6u
#define FL_FBM_TAU   6.28318530717958647692f

typedef struct fl_fbm_drone_voice {
    float p0, p1, p2;
    float brown;
    float ic1[FL_FBM_BANDS];
    float ic2[FL_FBM_BANDS];
    float sub_ph;
    float drift_ph;
    uint32_t rng;
} fl_fbm_drone_voice_t;

static float fbm_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static float fbm_noise(uint32_t *state)
{
    uint32_t x = *state;
    if (x == 0u) { x = 0x2C1B3C6Du; }
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    *state = x;
    return (float)(int32_t)(x >> 8u) * (1.0f / 8388608.0f) - 1.0f;
}

static void fbm_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_fbm_drone_voice_t *v = (fl_fbm_drone_voice_t *)state;
    (void)shared;
    (void)sample_rate;
    memset(v, 0, sizeof(*v));
    v->rng = 0x2C1B3C6Du;
}

static void fbm_note_on(void *state, const void *shared,
                        const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_fbm_drone_voice_t *v = (fl_fbm_drone_voice_t *)state;
    (void)shared;
    (void)ctx;
    memset(v, 0, sizeof(*v));
    v->rng = (seed != 0u) ? seed : 0x2C1B3C6Du;
}

static void fbm_render(void *state, const void *shared,
                       const fl_engine_render_ctx_t *ctx,
                       float *out_l, float *out_r, uint32_t frames)
{
    static const float k_chords[6][FL_FBM_BANDS] = {
        { 1.0f, 1.500f, 2.000f, 2.996f, 4.000f, 5.993f }, /* Root/Fifth */
        { 1.0f, 1.189f, 1.498f, 1.782f, 2.245f, 3.000f }, /* Min9 */
        { 1.0f, 1.260f, 1.498f, 1.888f, 2.245f, 2.996f }, /* Maj9 */
        { 1.0f, 1.335f, 1.498f, 2.000f, 2.670f, 3.000f }, /* Sus4 */
        { 1.0f, 1.335f, 1.782f, 2.378f, 3.175f, 4.000f }, /* Quartal */
        { 1.0f, 2.000f, 3.000f, 4.000f, 5.000f, 6.000f }  /* Harmonic */
    };
    fl_fbm_drone_voice_t *v = (fl_fbm_drone_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float inv_sr = (float)(1.0 / sr);
    float fc = (ctx->freq_hz > 25.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 130.81f;
    float vel = 0.35f + 0.65f * fbm_clamp01(ctx->velocity, 0.85f);
    float m0 = fbm_clamp01(ctx->macro[0], 0.42f); /* 1/f slope */
    float m1 = fbm_clamp01(ctx->macro[1], 0.78f); /* Resonator Q */
    float m2 = fbm_clamp01(ctx->macro[2], 0.25f); /* Chord bank */
    float m3 = fbm_clamp01(ctx->macro[3], 0.50f); /* Drift speed */
    float m4 = fbm_clamp01(ctx->macro[4], 0.38f); /* Sub sine */
    float m5 = fbm_clamp01(ctx->macro[5], 0.30f); /* Raw breath */
    float m6 = fbm_clamp01(ctx->macro[6], 0.50f); /* Tilt */
    float m7 = fbm_clamp01(ctx->macro[7], 0.80f); /* Width */

    uint32_t chord_idx = (uint32_t)(m2 * 5.99f);
    float q = 4.0f + 46.0f * m1 * m1;
    float k_damp = 1.0f / q;
    float a1[FL_FBM_BANDS], a2[FL_FBM_BANDS], a3[FL_FBM_BANDS];
    float drift_inc = (0.08f + 0.65f * m3) * inv_sr;
    uint32_t b, i;
    (void)shared;

    for (b = 0u; b < FL_FBM_BANDS; ++b) {
        float bf = fc * k_chords[chord_idx][b];
        float g;
        if (bf < 40.0f) { bf = 40.0f; }
        if (bf > (float)(sr * 0.43)) { bf = (float)(sr * 0.43); }
        g = tanf(3.14159265f * bf * inv_sr);
        a1[b] = 1.0f / (1.0f + g * (g + k_damp));
        a2[b] = g * a1[b];
        a3[b] = g * a2[b];
    }

    for (i = 0u; i < frames; ++i) {
        float w = fbm_noise(&v->rng);
        float pink, n_sig;
        float sum_l = 0.0f, sum_r = 0.0f;
        float sub;

        /* Paul Kellet pink filter */
        v->p0 = 0.99765f * v->p0 + w * 0.0990460f;
        v->p1 = 0.96300f * v->p1 + w * 0.2965164f;
        v->p2 = 0.57000f * v->p2 + w * 1.0526913f;
        pink = (v->p0 + v->p1 + v->p2 + w * 0.1848f) * 0.18f;
        v->brown = v->brown * 0.992f + w * 0.06f;

        if (m0 < 0.5f) {
            float u = m0 * 2.0f;
            n_sig = v->brown * (1.0f - u) + pink * u;
        } else {
            float u = (m0 - 0.5f) * 2.0f;
            n_sig = pink * (1.0f - u) + (w * 0.45f) * u;
        }

        for (b = 0u; b < FL_FBM_BANDS; ++b) {
            float v3 = n_sig - v->ic2[b];
            float v1 = a1[b] * v->ic1[b] + a2[b] * v3;
            float v2 = v->ic2[b] + a2[b] * v->ic1[b] + a3[b] * v3;
            float tilt_w = (0.6f + 0.8f * m6 * ((float)b / 5.0f)) * (1.0f + 0.3f * sinf(FL_FBM_TAU * v->drift_ph + (float)b * 1.05f));
            float bp = v1 * (2.6f * sqrtf(q * 0.2f)) * tilt_w;
            v->ic1[b] = 2.0f * v1 - v->ic1[b];
            v->ic2[b] = 2.0f * v2 - v->ic2[b];
            if (v->ic1[b] > 8.0f) { v->ic1[b] = 8.0f; }
            if (v->ic1[b] < -8.0f) { v->ic1[b] = -8.0f; }
            if (v->ic2[b] > 8.0f) { v->ic2[b] = 8.0f; }
            if (v->ic2[b] < -8.0f) { v->ic2[b] = -8.0f; }

            if ((b & 1u) == 0u) {
                sum_l += bp * 0.28f;
                sum_r += bp * 0.28f * (1.0f - 0.72f * m7);
            } else {
                sum_l += bp * 0.28f * (1.0f - 0.72f * m7);
                sum_r += bp * 0.28f;
            }
        }

        sub = sinf(FL_FBM_TAU * v->sub_ph) * (0.45f * m4);
        {
            float breath = n_sig * (0.18f * m5);
            float sl = tanhf((sum_l + sub + breath) * vel * 1.25f) * 0.70f;
            float sr_out = tanhf((sum_r + sub + breath * (1.0f - 0.5f * m7)) * vel * 1.25f) * 0.70f;
            out_l[i] = isfinite(sl) ? sl : 0.0f;
            out_r[i] = isfinite(sr_out) ? sr_out : 0.0f;
        }
        v->sub_ph += (fc * 0.5f) * inv_sr;
        if (v->sub_ph >= 1.0f) { v->sub_ph -= floorf(v->sub_ph); }
        v->drift_ph += drift_inc;
        if (v->drift_ph >= 1.0f) { v->drift_ph -= floorf(v->drift_ph); }
    }
}

const fl_engine_vtable_t fl_vtable_fbm_drone = {
    FL_ENGINE_ABI_VERSION,
    "fbm_drone",
    "FBM-DRONE",
    0u,
    sizeof(fl_fbm_drone_voice_t),
    NULL,
    fbm_voice_init,
    fbm_note_on,
    fbm_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_fbm_drone_vtable(void)
{
    return &fl_vtable_fbm_drone;
}
