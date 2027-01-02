/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 17: PULSAR — Curtis Roads pulsar formant synthesis + ZDF SVF shaper. */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_zdf_filter.h"

#include <math.h>
#include <string.h>

#define FL_PLS_TAU 6.28318530717958647692f

typedef struct fl_pulsar_voice {
    float           phase;
    uint32_t        pulse_cnt;
    uint32_t        rng;
    float           jitter_mul;
    fl_zdf_filter_t svf_l;
    fl_zdf_filter_t svf_r;
} fl_pulsar_voice_t;

static float pls_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static uint32_t pls_xorshift(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x504C5352u;
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    *s = x;
    return x;
}

static float pls_window(float u, float shape)
{
    if (shape < 0.5f) {
        /* Hann -> Gaussian blend */
        float t = shape * 2.0f;
        float hann = 0.5f * (1.0f - cosf(FL_PLS_TAU * u));
        float d = (u - 0.5f) * 3.8f;
        float gauss = expf(-0.5f * d * d);
        return hann * (1.0f - t) + gauss * t;
    }
    {
        /* Gaussian -> exponential percussive pulsaret */
        float t = (shape - 0.5f) * 2.0f;
        float d = (u - 0.5f) * 3.8f;
        float gauss = expf(-0.5f * d * d);
        float ex = expf(-5.2f * u) * (u < 0.08f ? (u / 0.08f) : 1.0f);
        return gauss * (1.0f - t) + ex * t;
    }
}

static float pls_waveform(float u, float morph)
{
    float s1 = sinf(FL_PLS_TAU * u);
    float s2 = 0.65f * sinf(FL_PLS_TAU * u) + 0.35f * sinf(FL_PLS_TAU * 2.0f * u) +
               0.20f * sinf(FL_PLS_TAU * 3.0f * u);
    float centered = (u - 0.5f) * 12.0f;
    float sinc = (fabsf(centered) < 1e-4f) ? 1.0f : (sinf(centered) / centered);
    if (morph < 0.5f) {
        float t = morph * 2.0f;
        return s1 * (1.0f - t) + s2 * t;
    }
    {
        float t = (morph - 0.5f) * 2.0f;
        return s2 * (1.0f - t) + sinc * t;
    }
}

static void pls_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_pulsar_voice_t *v = (fl_pulsar_voice_t *)state;
    (void)shared;
    memset(v, 0, sizeof(*v));
    v->rng = 0x504C5331u;
    v->jitter_mul = 1.0f;
    fl_zdf_init(&v->svf_l, sample_rate, FL_ZDF_SVF_LP);
    fl_zdf_init(&v->svf_r, sample_rate, FL_ZDF_SVF_LP);
}

static void pls_note_on(void *state, const void *shared,
                        const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_pulsar_voice_t *v = (fl_pulsar_voice_t *)state;
    (void)shared;
    (void)ctx;
    v->phase = 0.0f;
    v->pulse_cnt = 0u;
    v->rng = seed ? seed : 0x504C5331u;
    v->jitter_mul = 1.0f;
    fl_zdf_reset(&v->svf_l);
    fl_zdf_reset(&v->svf_r);
}

static void pls_render(void *state, const void *shared,
                       const fl_engine_render_ctx_t *ctx,
                       float *out_l, float *out_r, uint32_t frames)
{
    static const uint8_t k_masks[8] = {
        0xFFu, 0xFEu, 0xEEu, 0xDAu, 0xB6u, 0xAAu, 0x92u, 0x88u
    };
    fl_pulsar_voice_t *v = (fl_pulsar_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float fc = (ctx->freq_hz > 20.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 220.0f;
    float m0 = pls_clamp01(ctx->macro[0], 0.35f);
    float m1 = pls_clamp01(ctx->macro[1], 0.45f);
    float m2 = pls_clamp01(ctx->macro[2], 0.35f);
    float m3 = pls_clamp01(ctx->macro[3], 0.15f);
    float m4 = pls_clamp01(ctx->macro[4], 0.72f);
    float m5 = pls_clamp01(ctx->macro[5], 0.25f);
    float m6 = pls_clamp01(ctx->macro[6], 0.15f);
    float m7 = pls_clamp01(ctx->macro[7], 0.45f);
    float formant_ratio = 1.0f + m0 * 9.0f;
    float duty = 1.0f / formant_ratio;
    float makeup = 0.55f + 0.16f * sqrtf(formant_ratio);
    uint8_t mask = k_masks[((uint32_t)(m3 * 7.0f + 0.5f)) & 7u];
    float cutoff = 260.0f + m4 * 12000.0f;
    uint32_t i;
    (void)shared;

    fl_zdf_set_params(&v->svf_l, cutoff, m5 * 0.85f, 1.2f, 0.0f);
    fl_zdf_set_params(&v->svf_r, cutoff * (1.0f + 0.12f * m7), m5 * 0.85f, 1.2f, 0.0f);

    for (i = 0u; i < frames; ++i) {
        float dt = (fc * v->jitter_mul) / (float)sr;
        float sample = 0.0f;
        float sl, sr_out;
        float pan;

        if (((mask >> (v->pulse_cnt & 7u)) & 1u) != 0u && v->phase < duty) {
            float u = v->phase / duty;
            sample = pls_waveform(u, m1) * pls_window(u, m2) * makeup;
        }

        pan = ((v->pulse_cnt & 1u) == 0u) ? (0.5f - 0.35f * m7) : (0.5f + 0.35f * m7);
        sl = fl_zdf_process_sample(&v->svf_l, sample * (1.0f - pan) * 1.4f);
        sr_out = fl_zdf_process_sample(&v->svf_r, sample * pan * 1.4f);

        out_l[i] = tanhf(sl * 0.9f) * 0.72f;
        out_r[i] = tanhf(sr_out * 0.9f) * 0.72f;

        v->phase += dt;
        if (v->phase >= 1.0f) {
            float rnd = (float)(pls_xorshift(&v->rng) >> 8u) * (1.0f / 8388608.0f) - 1.0f;
            v->phase -= floorf(v->phase);
            v->pulse_cnt++;
            v->jitter_mul = 1.0f + rnd * m6 * 0.08f;
        }
    }
}

const fl_engine_vtable_t fl_vtable_pulsar = {
    FL_ENGINE_ABI_VERSION,
    "pulsar",
    "PULSAR",
    0u,
    sizeof(fl_pulsar_voice_t),
    NULL,
    pls_voice_init,
    pls_note_on,
    pls_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_pulsar_vtable(void)
{
    return &fl_vtable_pulsar;
}
