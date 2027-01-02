/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 47: WAVEFOLD-W — ADAA1 anti-aliased West-Coast sine wavefolder. */

#include "fl_v2/fl_engines.h"

#include <math.h>
#include <string.h>

#define FL_WF_TAU 6.28318530717958647692f

typedef struct fl_wavefold_w_voice {
    float ph;
    float ph_mod;
    float ph_sub;
    float x1_a, x1_b;
    float x2_a, x2_b;
    float lp_l, lp_r;
} fl_wavefold_w_voice_t;

static float wf_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

/* First-order antiderivative antialiased sin(g * x): F1(u) = -cos(g * u) / g */
static float wf_adaa1_sin(float x, float *x1, float g)
{
    float dx = x - *x1;
    float y;
    if (fabsf(dx) < 1e-4f) {
        y = sinf(0.5f * g * (x + *x1));
    } else {
        float f1_now = -cosf(g * x) / g;
        float f1_prv = -cosf(g * (*x1)) / g;
        y = (f1_now - f1_prv) / dx;
    }
    *x1 = x;
    return isfinite(y) ? y : 0.0f;
}

static void wf_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_wavefold_w_voice_t *v = (fl_wavefold_w_voice_t *)state;
    (void)shared;
    (void)sample_rate;
    memset(v, 0, sizeof(*v));
}

static void wf_note_on(void *state, const void *shared,
                       const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_wavefold_w_voice_t *v = (fl_wavefold_w_voice_t *)state;
    (void)shared;
    (void)ctx;
    (void)seed;
    memset(v, 0, sizeof(*v));
}

static void wf_render(void *state, const void *shared,
                      const fl_engine_render_ctx_t *ctx,
                      float *out_l, float *out_r, uint32_t frames)
{
    fl_wavefold_w_voice_t *v = (fl_wavefold_w_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float inv_sr = (float)(1.0 / sr);
    float fc = (ctx->freq_hz > 25.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 220.0f;
    float vel = 0.35f + 0.65f * wf_clamp01(ctx->velocity, 0.85f);
    float m0 = wf_clamp01(ctx->macro[0], 0.35f); /* fold gain */
    float m1 = wf_clamp01(ctx->macro[1], 0.25f); /* DC symmetry bias */
    float m2 = wf_clamp01(ctx->macro[2], 0.20f); /* FM mod ratio */
    float m3 = wf_clamp01(ctx->macro[3], 0.15f); /* FM mod index */
    float m4 = wf_clamp01(ctx->macro[4], 0.35f); /* 2nd cascade fold */
    float m5 = wf_clamp01(ctx->macro[5], 0.25f); /* sub-octave divider */
    float m6 = wf_clamp01(ctx->macro[6], 0.30f); /* LP warmth tilt */
    float m7 = wf_clamp01(ctx->macro[7], 0.50f); /* stereo symmetry offset */

    float inc = FL_WF_TAU * fc * inv_sr;
    float inc_m = FL_WF_TAU * (fc * (1.0f + floorf(m2 * 4.0f))) * inv_sr;
    float inc_s = inc * 0.5f;
    float g1 = 2.4f + 6.5f * m0;
    float g2 = 1.6f + 3.8f * m4;
    float bias = 0.08f + 0.55f * m1;
    float lp_c = 0.82f - 0.58f * m6;
    uint32_t i;
    (void)shared;

    for (i = 0u; i < frames; ++i) {
        float fm = sinf(v->ph_mod) * (1.8f * m3);
        float car = sinf(v->ph + fm);
        float sub = sinf(v->ph_sub) * (0.35f * m5);
        float fl = wf_adaa1_sin(car + bias, &v->x1_a, g1);
        float fr = wf_adaa1_sin(car - bias * (0.2f + 0.8f * m7), &v->x1_b, g1);
        float fl2, fr2, sl, sr_sig;

        fl2 = wf_adaa1_sin(fl, &v->x2_a, g2);
        fr2 = wf_adaa1_sin(fr, &v->x2_b, g2);
        fl = fl * (1.0f - m4) + fl2 * m4 + sub;
        fr = fr * (1.0f - m4) + fr2 * m4 + sub;

        v->lp_l += (fl - v->lp_l) * lp_c;
        v->lp_r += (fr - v->lp_r) * lp_c;
        sl = tanhf(v->lp_l * vel * 1.15f) * 0.72f;
        sr_sig = tanhf(v->lp_r * vel * 1.15f) * 0.72f;
        out_l[i] = isfinite(sl) ? sl : 0.0f;
        out_r[i] = isfinite(sr_sig) ? sr_sig : 0.0f;

        v->ph += inc; if (v->ph > FL_WF_TAU) { v->ph -= FL_WF_TAU; }
        v->ph_mod += inc_m; if (v->ph_mod > FL_WF_TAU) { v->ph_mod -= FL_WF_TAU; }
        v->ph_sub += inc_s; if (v->ph_sub > FL_WF_TAU) { v->ph_sub -= FL_WF_TAU; }
    }
}

const fl_engine_vtable_t fl_vtable_wavefold_w = {
    FL_ENGINE_ABI_VERSION,
    "wavefold_w",
    "WAVEFOLD-W",
    0u,
    sizeof(fl_wavefold_w_voice_t),
    NULL,
    wf_voice_init,
    wf_note_on,
    wf_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_wavefold_w_vtable(void)
{
    return &fl_vtable_wavefold_w;
}
