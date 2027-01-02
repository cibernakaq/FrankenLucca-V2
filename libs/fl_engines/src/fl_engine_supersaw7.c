/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 49: SUPERSAW-7 — 7-voice JP-style PolyBLEP detuned supersaw. */

#include "fl_v2/fl_engines.h"

#include <math.h>
#include <string.h>

#define FL_SS7_VOICES 7u
#define FL_SS7_TAU    6.28318530717958647692f

typedef struct fl_supersaw7_voice {
    float ph[FL_SS7_VOICES];
    float ph_sub;
    float drift_ph;
    float hp_x, hp_y;
    float lp_l, lp_r;
} fl_supersaw7_voice_t;

static float ss7_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static float ss7_polyblep(float t, float dt)
{
    if (dt <= 0.0f) { return 0.0f; }
    if (t < dt) {
        float x = t / dt;
        return x + x - x * x - 1.0f;
    }
    if (t > 1.0f - dt) {
        float x = (t - 1.0f) / dt;
        return x * x + x + x + 1.0f;
    }
    return 0.0f;
}

static void ss7_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_supersaw7_voice_t *v = (fl_supersaw7_voice_t *)state;
    (void)shared;
    (void)sample_rate;
    memset(v, 0, sizeof(*v));
}

static void ss7_note_on(void *state, const void *shared,
                        const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_supersaw7_voice_t *v = (fl_supersaw7_voice_t *)state;
    uint32_t k;
    uint32_t s = (seed != 0u) ? seed : 0xA53C9E17u;
    (void)shared;
    (void)ctx;
    memset(v, 0, sizeof(*v));
    for (k = 0u; k < FL_SS7_VOICES; ++k) {
        s = s * 1664525u + 1013904223u;
        v->ph[k] = (float)(s >> 8u) * (1.0f / 16777216.0f);
    }
}

static void ss7_render(void *state, const void *shared,
                       const fl_engine_render_ctx_t *ctx,
                       float *out_l, float *out_r, uint32_t frames)
{
    static const float k_detune_offsets[FL_SS7_VOICES] = {
        -0.11002f, -0.06288f, -0.01952f, 0.0f, 0.01991f, 0.06217f, 0.10745f
    };
    static const float k_pan_l[FL_SS7_VOICES] = {
        0.92f, 0.78f, 0.62f, 0.71f, 0.42f, 0.28f, 0.16f
    };
    static const float k_pan_r[FL_SS7_VOICES] = {
        0.16f, 0.28f, 0.42f, 0.71f, 0.62f, 0.78f, 0.92f
    };
    fl_supersaw7_voice_t *v = (fl_supersaw7_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float fc = (ctx->freq_hz > 25.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 220.0f;
    float vel = 0.35f + 0.65f * ss7_clamp01(ctx->velocity, 0.85f);
    float m0 = ss7_clamp01(ctx->macro[0], 0.58f); /* Detune */
    float m1 = ss7_clamp01(ctx->macro[1], 0.72f); /* Mix */
    float m2 = ss7_clamp01(ctx->macro[2], 0.74f); /* LP Cutoff */
    float m3 = ss7_clamp01(ctx->macro[3], 0.18f); /* Reso */
    float m4 = ss7_clamp01(ctx->macro[4], 0.25f); /* Sub */
    float m5 = ss7_clamp01(ctx->macro[5], 0.35f); /* HPF track */
    float m6 = ss7_clamp01(ctx->macro[6], 0.25f); /* Drift */
    float m7 = ss7_clamp01(ctx->macro[7], 0.78f); /* Width */

    float det_amt = 0.08f + m0 * m0 * 0.85f;
    float g_center = 1.0f - 0.55f * m1;
    float g_side = (0.55f * m1 + 0.18f) * 0.408248f; /* 1/sqrt(6) */
    float base_dt = (float)(fc / sr);
    float lp_hz = 120.0f * powf(130.0f, m2);
    float lp_c;
    float hp_r;
    float drift_inc = (float)(0.85 / sr);
    uint32_t i;
    (void)shared;

    if (lp_hz > (float)(sr * 0.44)) { lp_hz = (float)(sr * 0.44); }
    lp_c = 1.0f - expf(-FL_SS7_TAU * lp_hz / (float)sr);
    hp_r = expf(-FL_SS7_TAU * (fc * (0.35f + 0.60f * m5)) / (float)sr);
    if (hp_r < 0.70f) { hp_r = 0.70f; }
    if (hp_r > 0.998f) { hp_r = 0.998f; }

    for (i = 0u; i < frames; ++i) {
        float drift = sinf(FL_SS7_TAU * v->drift_ph) * (0.0045f * m6);
        float sum_l = 0.0f;
        float sum_r = 0.0f;
        float mono;
        uint32_t k;

        for (k = 0u; k < FL_SS7_VOICES; ++k) {
            float dt = base_dt * (1.0f + k_detune_offsets[k] * det_amt + (k & 1u ? drift : -drift));
            float saw;
            float g;
            if (dt < 0.0f) { dt = 0.0f; }
            if (dt > 0.48f) { dt = 0.48f; }
            saw = (2.0f * v->ph[k] - 1.0f) - ss7_polyblep(v->ph[k], dt);
            g = (k == 3u) ? g_center : g_side;
            sum_l += saw * g * ((1.0f - m7) * 0.71f + m7 * k_pan_l[k]);
            sum_r += saw * g * ((1.0f - m7) * 0.71f + m7 * k_pan_r[k]);
            v->ph[k] += dt;
            if (v->ph[k] >= 1.0f) { v->ph[k] -= floorf(v->ph[k]); }
        }
        mono = 0.5f * (sum_l + sum_r);
        {
            float hp = mono - v->hp_x + hp_r * v->hp_y;
            float sub = (v->ph_sub < 0.5f ? 0.5f : -0.5f) * m4;
            float dl = hp + (sum_l - mono) + sub;
            float dr = hp + (sum_r - mono) + sub;
            v->hp_x = mono;
            v->hp_y = hp;
            v->lp_l += (dl - v->lp_l) * lp_c;
            v->lp_r += (dr - v->lp_r) * lp_c;
            {
                float gain = vel * (0.95f + 0.55f * m3);
                float sl = tanhf(v->lp_l * gain) * 0.62f;
                float sr_out = tanhf(v->lp_r * gain) * 0.62f;
                out_l[i] = isfinite(sl) ? sl : 0.0f;
                out_r[i] = isfinite(sr_out) ? sr_out : 0.0f;
            }
        }
        v->ph_sub += base_dt * 0.5f;
        if (v->ph_sub >= 1.0f) { v->ph_sub -= floorf(v->ph_sub); }
        v->drift_ph += drift_inc;
        if (v->drift_ph >= 1.0f) { v->drift_ph -= floorf(v->drift_ph); }
    }
}

const fl_engine_vtable_t fl_vtable_supersaw7 = {
    FL_ENGINE_ABI_VERSION,
    "supersaw7",
    "SUPERSAW-7",
    0u,
    sizeof(fl_supersaw7_voice_t),
    NULL,
    ss7_voice_init,
    ss7_note_on,
    ss7_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_supersaw7_vtable(void)
{
    return &fl_vtable_supersaw7;
}
