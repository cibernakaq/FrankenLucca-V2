/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 45: PHASE-DIST — Piecewise-linear & resonant phase distortion synth. */

#include "fl_v2/fl_engines.h"

#include <math.h>
#include <string.h>

#define FL_PD_TAU 6.28318530717958647692f

typedef struct fl_phase_dist_voice {
    float ph_a;
    float ph_b;
    float dcw_env;
} fl_phase_dist_voice_t;

static float pd_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static float pd_eval(uint32_t shape, float p, float d)
{
    float k = 0.04f + 0.45f * (1.0f - d);
    float w;
    switch (shape % 7u) {
    case 0u: /* Saw PD */
        w = (p < k) ? (0.5f * p / k) : (0.5f + 0.5f * (p - k) / (1.0f - k));
        return cosf(FL_PD_TAU * w);
    case 1u: /* Square PD */
        if (p < k) { return cosf(FL_PD_TAU * 0.25f * p / k); }
        if (p < 0.5f) { return -1.0f; }
        if (p < 0.5f + k) { return cosf(FL_PD_TAU * (0.5f + 0.25f * (p - 0.5f) / k)); }
        return 1.0f;
    case 2u: /* Pulse PD */
        w = (p < k) ? (p / k) : 1.0f;
        return cosf(FL_PD_TAU * w);
    case 3u: /* Double-Sine PD */
        w = (p < k) ? (p / k) : (1.0f - (p - k) / (1.0f - k));
        return cosf(FL_PD_TAU * w * 1.5f);
    case 4u: /* Resonant Saw */
        return cosf(FL_PD_TAU * (1.5f + 5.5f * d) * p) * (1.0f - p);
    case 5u: /* Resonant Triangle */
        w = (p < 0.5f) ? (p * 2.0f) : ((1.0f - p) * 2.0f);
        return cosf(FL_PD_TAU * (1.5f + 5.5f * d) * p) * w;
    default: /* Resonant Trapezoid */
        w = (p < 0.2f) ? (p * 5.0f) : ((p < 0.7f) ? 1.0f : (1.0f - p) * 3.333f);
        return cosf(FL_PD_TAU * (1.2f + 4.8f * d) * p) * w;
    }
}

static void pd_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_phase_dist_voice_t *v = (fl_phase_dist_voice_t *)state;
    (void)shared;
    (void)sample_rate;
    memset(v, 0, sizeof(*v));
}

static void pd_note_on(void *state, const void *shared,
                       const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_phase_dist_voice_t *v = (fl_phase_dist_voice_t *)state;
    (void)shared;
    (void)ctx;
    (void)seed;
    v->ph_a = 0.0f;
    v->ph_b = 0.25f;
    v->dcw_env = 1.0f;
}

static void pd_render(void *state, const void *shared,
                      const fl_engine_render_ctx_t *ctx,
                      float *out_l, float *out_r, uint32_t frames)
{
    fl_phase_dist_voice_t *v = (fl_phase_dist_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float inv_sr = (float)(1.0 / sr);
    float fc = (ctx->freq_hz > 25.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 220.0f;
    float vel = 0.35f + 0.65f * pd_clamp01(ctx->velocity, 0.85f);
    float m0 = pd_clamp01(ctx->macro[0], 0.0f);  /* waveform selector (0..6) */
    float m1 = pd_clamp01(ctx->macro[1], 0.45f); /* base DCW amount */
    float m2 = pd_clamp01(ctx->macro[2], 0.40f); /* DCW env depth */
    float m3 = pd_clamp01(ctx->macro[3], 0.35f); /* DCW env decay */
    float m4 = pd_clamp01(ctx->macro[4], 0.25f); /* line B detune */
    float m5 = pd_clamp01(ctx->macro[5], 0.40f); /* line B mix */
    float m6 = pd_clamp01(ctx->macro[6], 0.15f); /* ring-mod depth */
    float m7 = pd_clamp01(ctx->macro[7], 0.55f); /* stereo spread */

    uint32_t shape = (uint32_t)(m0 * 6.0f + 0.5f);
    float inc_a = fc * inv_sr;
    float inc_b = fc * (1.0f + 0.012f * m4) * inv_sr;
    float dcw_k = expf(-inv_sr / (0.045f + 0.55f * m3));
    uint32_t i;
    (void)shared;

    for (i = 0u; i < frames; ++i) {
        float d = 0.35f + 0.52f * m1 + 0.13f * m2 * v->dcw_env;
        float sa, sb, rm, sl, sr_sig;
        if (d > 0.96f) { d = 0.96f; }
        sa = pd_eval(shape, v->ph_a, d);
        sb = pd_eval((shape + 1u) % 7u, v->ph_b, d * 0.88f);
        rm = sa * sb;

        sl = (sa * (1.0f - 0.35f * m5 * m7) + sb * (0.35f + 0.35f * m5) * (1.0f - 0.5f * m7)) * (1.0f - m6) + rm * m6;
        sr_sig = (sa * (1.0f - 0.35f * m5) + sb * (0.35f + 0.35f * m5) * (0.5f + 0.5f * m7)) * (1.0f - m6) + rm * m6;
        sl = tanhf(sl * vel * 0.85f) * 0.72f;
        sr_sig = tanhf(sr_sig * vel * 0.85f) * 0.72f;
        out_l[i] = isfinite(sl) ? sl : 0.0f;
        out_r[i] = isfinite(sr_sig) ? sr_sig : 0.0f;

        v->ph_a += inc_a; if (v->ph_a >= 1.0f) { v->ph_a -= floorf(v->ph_a); }
        v->ph_b += inc_b; if (v->ph_b >= 1.0f) { v->ph_b -= floorf(v->ph_b); }
        v->dcw_env *= dcw_k;
    }
}

const fl_engine_vtable_t fl_vtable_phase_dist = {
    FL_ENGINE_ABI_VERSION,
    "phase_dist",
    "PHASE-DIST",
    0u,
    sizeof(fl_phase_dist_voice_t),
    NULL,
    pd_voice_init,
    pd_note_on,
    pd_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_phase_dist_vtable(void)
{
    return &fl_vtable_phase_dist;
}
