/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 21: CHEBYSHEV — First-kind Chebyshev polynomial waveshaper (Le Brun). */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_zdf_filter.h"

#include <math.h>
#include <string.h>

#define FL_CHEB_TAU    6.28318530717958647692f
#define FL_CHEB_ORDERS 8u

typedef struct fl_cheb_voice {
    float           phase_l;
    float           phase_r;
    float           mod_phase;
    float           env_idx;
    fl_zdf_filter_t filt_l;
    fl_zdf_filter_t filt_r;
} fl_cheb_voice_t;

static float cheb_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static float cheb_eval_stack(float x, const float *w, float norm)
{
    float t0 = 1.0f;
    float t1 = x;
    float sum = w[0] * t1;
    uint32_t k;

    for (k = 2u; k <= FL_CHEB_ORDERS; ++k) {
        float tk = 2.0f * x * t1 - t0;
        sum += w[k - 1u] * tk;
        t0 = t1;
        t1 = tk;
    }
    return sum * norm;
}

static void cheb_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_cheb_voice_t *v = (fl_cheb_voice_t *)state;
    (void)shared;
    memset(v, 0, sizeof(*v));
    fl_zdf_init(&v->filt_l, sample_rate, FL_ZDF_SALLEN_KEY_LP);
    fl_zdf_init(&v->filt_r, sample_rate, FL_ZDF_SALLEN_KEY_LP);
}

static void cheb_note_on(void *state, const void *shared,
                         const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_cheb_voice_t *v = (fl_cheb_voice_t *)state;
    (void)shared;
    (void)seed;
    v->env_idx = 0.25f + 0.75f * cheb_clamp01(ctx->velocity, 0.8f);
    fl_zdf_reset(&v->filt_l);
    fl_zdf_reset(&v->filt_r);
}

static void cheb_render(void *state, const void *shared,
                        const fl_engine_render_ctx_t *ctx,
                        float *out_l, float *out_r, uint32_t frames)
{
    static const float k_mod_ratios[4] = { 0.5f, 1.0f, 1.5f, 2.0f };
    fl_cheb_voice_t *v = (fl_cheb_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float fc = (ctx->freq_hz > 20.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 220.0f;
    float m0 = cheb_clamp01(ctx->macro[0], 0.45f); /* spectral brightness / tilt */
    float m1 = cheb_clamp01(ctx->macro[1], 0.50f); /* odd/even balance */
    float m2 = cheb_clamp01(ctx->macro[2], 0.20f); /* waveshaper phase-mod depth */
    float m3 = cheb_clamp01(ctx->macro[3], 0.35f); /* carrier drive / morph */
    float m4 = cheb_clamp01(ctx->macro[4], 0.65f); /* filter cutoff */
    float m5 = cheb_clamp01(ctx->macro[5], 0.22f); /* filter resonance */
    float m6 = cheb_clamp01(ctx->macro[6], 0.20f); /* mod ratio selector */
    float m7 = cheb_clamp01(ctx->macro[7], 0.35f); /* stereo detune spread */

    float w[FL_CHEB_ORDERS];
    float w_sum = 0.0f;
    float norm;
    float nyq_guard = 0.45f * (float)sr;
    float mod_ratio = k_mod_ratios[(uint32_t)(m6 * 3.0f + 0.5f) & 3u];
    float detune_r = 1.0f + 0.0045f * m7;
    float dt_l = fc / (float)sr;
    float dt_r = (fc * detune_r) / (float)sr;
    float dt_m = (fc * mod_ratio) / (float)sr;
    float pm_amt = m2 * 1.4f * (0.4f + 0.6f * cheb_clamp01(ctx->mod_timbre + 0.5f, 0.5f));
    float env_coef = expf(-1.0f / (0.14f * (float)sr));
    float env_tgt = ctx->gate ? 0.55f : 0.0f;
    float cutoff = 220.0f + m4 * 11000.0f;
    uint32_t k, i;
    (void)shared;

    for (k = 1u; k <= FL_CHEB_ORDERS; ++k) {
        float fk = fc * (float)k;
        float nyq = 1.0f;
        float parity;
        float slope;
        float wk;

        if (fk >= nyq_guard) {
            nyq = 0.0f;
        } else if (fk > 0.36f * (float)sr) {
            nyq = (nyq_guard - fk) / (0.09f * (float)sr);
        }
        /* m1=0 -> odd-heavy (hollow/clarinet), m1=1 -> even-heavy (brass/warm) */
        parity = ((k & 1u) != 0u) ? (1.0f - 0.72f * m1) : (0.18f + 0.82f * m1);
        slope = powf((float)k, -(1.6f - 1.35f * m0));
        wk = parity * slope * nyq * (0.35f + 0.65f * v->env_idx);
        if (k == 1u) { wk = 0.65f + 0.35f * wk; }
        w[k - 1u] = wk;
        w_sum += fabsf(wk);
    }
    norm = (w_sum > 1e-4f) ? (1.0f / w_sum) : 1.0f;

    fl_zdf_set_params(&v->filt_l, cutoff, m5 * 0.82f, 1.0f + 1.2f * m3, 0.0f);
    fl_zdf_set_params(&v->filt_r, cutoff * (1.0f + 0.08f * m7), m5 * 0.82f, 1.0f + 1.2f * m3, 0.0f);

    for (i = 0u; i < frames; ++i) {
        float pm = pm_amt * sinf(FL_CHEB_TAU * v->mod_phase);
        float xl = cosf(FL_CHEB_TAU * v->phase_l + pm * (0.5f + 0.5f * m3));
        float xr = cosf(FL_CHEB_TAU * v->phase_r - pm * (0.5f + 0.5f * m3));
        float yl, yr;

        /* Strict |x| <= 1 keeps Chebyshev polynomial evaluation exact and bounded */
        if (xl > 1.0f) { xl = 1.0f; }
        if (xl < -1.0f) { xl = -1.0f; }
        if (xr > 1.0f) { xr = 1.0f; }
        if (xr < -1.0f) { xr = -1.0f; }

        yl = cheb_eval_stack(xl, w, norm);
        yr = cheb_eval_stack(xr, w, norm);

        yl = tanhf(fl_zdf_process_sample(&v->filt_l, yl) * (1.05f + 0.6f * m3)) * 0.72f;
        yr = tanhf(fl_zdf_process_sample(&v->filt_r, yr) * (1.05f + 0.6f * m3)) * 0.72f;

        out_l[i] = isfinite(yl) ? yl : 0.0f;
        out_r[i] = isfinite(yr) ? yr : 0.0f;

        v->phase_l += dt_l;
        if (v->phase_l >= 1.0f) { v->phase_l -= 1.0f; }
        v->phase_r += dt_r;
        if (v->phase_r >= 1.0f) { v->phase_r -= 1.0f; }
        v->mod_phase += dt_m;
        if (v->mod_phase >= 1.0f) { v->mod_phase -= 1.0f; }
        v->env_idx = env_tgt * (1.0f - env_coef) + v->env_idx * env_coef;
    }
}

const fl_engine_vtable_t fl_vtable_chebyshev = {
    FL_ENGINE_ABI_VERSION,
    "chebyshev",
    "CHEBYSHEV",
    0u,
    sizeof(fl_cheb_voice_t),
    NULL,
    cheb_voice_init,
    cheb_note_on,
    cheb_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_chebyshev_vtable(void)
{
    return &fl_vtable_chebyshev;
}
