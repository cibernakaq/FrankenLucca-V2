/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 41: ITER-MOD — Iterated nonlinear circle/logistic map synthesizer. */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_zdf_filter.h"

#include <math.h>
#include <string.h>

#define FL_IM_TAU 6.28318530717958647692f

typedef struct fl_iter_mod_voice {
    double          acc;
    float           xl, xr;
    float           yl, yr;
    float           dc_xl, dc_yl;
    float           dc_xr, dc_yr;
    fl_zdf_filter_t filt_l;
    fl_zdf_filter_t filt_r;
} fl_iter_mod_voice_t;

static float im_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static void im_step(uint32_t mode, float k, float omega, float *x, float *y)
{
    float nx, ny;
    switch (mode & 3u) {
    case 0u: /* Arnold Circle Map */
        nx = *x + omega - (k / FL_IM_TAU) * sinf(FL_IM_TAU * (*x));
        nx -= floorf(nx);
        *x = isfinite(nx) ? nx : 0.25f;
        break;
    case 1u: /* Coupled Sine Map */
        nx = (0.45f + 0.50f * (k / 2.3f)) * sinf(3.14159265f * (*x)) + 0.14f * (*y);
        ny = *x;
        if (!isfinite(nx) || nx < -1.0f || nx > 1.0f) { nx = fmodf(nx + 3.0f, 2.0f) - 1.0f; }
        *x = nx;
        *y = isfinite(ny) ? ny : 0.0f;
        break;
    case 2u: /* Tent-Logistic hybrid */
        nx = (3.1f + 0.85f * (k / 2.3f)) * (*x) * (1.0f - *x);
        if (nx < 0.01f) { nx = 0.01f + 0.15f * omega; }
        if (nx > 0.99f) { nx = 0.99f - 0.12f * omega; }
        *x = isfinite(nx) ? nx : 0.4f;
        break;
    default: /* Bounded 2D Henon-like map */
        nx = 1.0f - (0.65f + 0.65f * (k / 2.3f)) * (*x) * (*x) + 0.28f * (*y);
        ny = *x;
        if (!isfinite(nx)) { nx = 0.1f; }
        if (nx > 1.0f) { nx = 1.0f; }
        if (nx < -1.0f) { nx = -1.0f; }
        *x = nx;
        *y = isfinite(ny) ? ny : 0.0f;
        break;
    }
}

static void im_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_iter_mod_voice_t *v = (fl_iter_mod_voice_t *)state;
    (void)shared;
    memset(v, 0, sizeof(*v));
    v->xl = 0.31f;
    v->xr = 0.37f;
    v->yl = 0.17f;
    v->yr = 0.23f;
    fl_zdf_init(&v->filt_l, sample_rate, FL_ZDF_SVF_LP);
    fl_zdf_init(&v->filt_r, sample_rate, FL_ZDF_SVF_LP);
}

static void im_note_on(void *state, const void *shared,
                       const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_iter_mod_voice_t *v = (fl_iter_mod_voice_t *)state;
    float s = (float)(seed & 1023u) / 1024.0f;
    (void)shared;
    (void)ctx;
    v->acc = 0.0;
    v->xl = 0.22f + 0.55f * s;
    v->xr = 0.27f + 0.55f * s;
    v->yl = 0.13f;
    v->yr = 0.19f;
    v->dc_xl = v->dc_yl = v->dc_xr = v->dc_yr = 0.0f;
    fl_zdf_reset(&v->filt_l);
    fl_zdf_reset(&v->filt_r);
}

static void im_render(void *state, const void *shared,
                      const fl_engine_render_ctx_t *ctx,
                      float *out_l, float *out_r, uint32_t frames)
{
    fl_iter_mod_voice_t *v = (fl_iter_mod_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float fc = (ctx->freq_hz > 20.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 110.0f;
    float vel = 0.35f + 0.65f * im_clamp01(ctx->velocity, 0.85f);
    float m0 = im_clamp01(ctx->macro[0], 0.0f);  /* map selector */
    float m1 = im_clamp01(ctx->macro[1], 0.40f); /* nonlinearity K */
    float m2 = im_clamp01(ctx->macro[2], 0.25f); /* clock ratio */
    float m3 = im_clamp01(ctx->macro[3], 0.35f); /* LP cutoff */
    float m4 = im_clamp01(ctx->macro[4], 0.30f); /* LP resonance */
    float m5 = im_clamp01(ctx->macro[5], 0.45f); /* omega shift */
    float m6 = im_clamp01(ctx->macro[6], 0.30f); /* tonal carrier blend */
    float m7 = im_clamp01(ctx->macro[7], 0.55f); /* stereo divergence */

    uint32_t mode = (uint32_t)(m0 * 3.0f + 0.5f) & 3u;
    float k = 0.45f + 1.85f * m1;
    float omega = 0.17f + 0.62f * m5;
    float ratio = 4.0f + 12.0f * m2;
    double dt_os = ((double)fc * (double)ratio) / (sr * 4.0);
    float cut = 1400.0f + 8500.0f * m3;
    float max_cut = (float)sr * 0.38f;
    uint32_t i, s;
    (void)shared;

    if (cut > max_cut) { cut = max_cut; }
    fl_zdf_set_params(&v->filt_l, cut, m4 * 0.72f, 1.0f, 0.0f);
    fl_zdf_set_params(&v->filt_r, cut * (1.0f + 0.15f * m7), m4 * 0.72f, 1.0f, 0.0f);

    for (i = 0u; i < frames; ++i) {
        float al = 0.0f, ar = 0.0f;
        float sl, sr_sig, dcl, dcr, tone;

        for (s = 0u; s < 4u; ++s) {
            double prev = v->acc;
            v->acc += dt_os;
            if ((uint32_t)v->acc != (uint32_t)prev) {
                im_step(mode, k, omega, &v->xl, &v->yl);
                im_step(mode, k * (1.0f + 0.08f * m7), omega + 0.02f * m7, &v->xr, &v->yr);
            }
            if (mode == 0u || mode == 2u) {
                al += v->xl * 2.0f - 1.0f;
                ar += v->xr * 2.0f - 1.0f;
            } else {
                al += v->xl;
                ar += v->xr;
            }
        }
        al *= 0.25f;
        ar *= 0.25f;

        tone = sinf(FL_IM_TAU * (float)fmod(v->acc / (double)ratio, 1.0)) * (0.20f + 0.40f * m6);
        sl = al * 0.78f + tone;
        sr_sig = ar * 0.78f + tone;

        dcl = sl - v->dc_xl + 0.995f * v->dc_yl;
        v->dc_xl = sl; v->dc_yl = dcl;
        dcr = sr_sig - v->dc_xr + 0.995f * v->dc_yr;
        v->dc_xr = sr_sig; v->dc_yr = dcr;

        sl = tanhf(fl_zdf_process_sample(&v->filt_l, dcl) * vel * 1.15f) * 0.72f;
        sr_sig = tanhf(fl_zdf_process_sample(&v->filt_r, dcr) * vel * 1.15f) * 0.72f;
        out_l[i] = isfinite(sl) ? sl : 0.0f;
        out_r[i] = isfinite(sr_sig) ? sr_sig : 0.0f;
    }
}

const fl_engine_vtable_t fl_vtable_iter_mod = {
    FL_ENGINE_ABI_VERSION,
    "iter_mod",
    "ITER-MOD",
    0u,
    sizeof(fl_iter_mod_voice_t),
    NULL,
    im_voice_init,
    im_note_on,
    im_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_iter_mod_vtable(void)
{
    return &fl_vtable_iter_mod;
}
