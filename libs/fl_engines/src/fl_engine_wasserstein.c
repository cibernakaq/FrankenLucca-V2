/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 36: WASSERSTEIN — 1D Optimal Transport (W2 barycenter) spectral morph. */

#include "fl_v2/fl_engines.h"

#include <math.h>
#include <string.h>

#define FL_WAS_PARTS 8u
#define FL_WAS_TAU   6.28318530717958647692f

typedef struct fl_wasserstein_voice {
    float phase_l[FL_WAS_PARTS];
    float phase_r[FL_WAS_PARTS];
    float drift_phase;
} fl_wasserstein_voice_t;

static float was_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static void was_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_wasserstein_voice_t *v = (fl_wasserstein_voice_t *)state;
    (void)shared;
    (void)sample_rate;
    memset(v, 0, sizeof(*v));
}

static void was_note_on(void *state, const void *shared,
                        const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_wasserstein_voice_t *v = (fl_wasserstein_voice_t *)state;
    (void)shared;
    (void)ctx;
    (void)seed;
    memset(v->phase_l, 0, sizeof(v->phase_l));
    memset(v->phase_r, 0, sizeof(v->phase_r));
}

static void was_render(void *state, const void *shared,
                       const fl_engine_render_ctx_t *ctx,
                       float *out_l, float *out_r, uint32_t frames)
{
    static const float k_spec[4][FL_WAS_PARTS] = {
        { 1.00f, 2.00f, 3.00f, 4.00f, 5.00f, 6.00f, 7.00f, 8.00f },  /* Harmonic */
        { 1.00f, 2.76f, 4.07f, 5.40f, 6.72f, 8.01f, 9.15f, 10.4f },  /* Bell/Plate */
        { 1.00f, 1.50f, 2.00f, 3.00f, 4.50f, 6.00f, 7.50f, 9.00f },  /* Fifth Organ */
        { 1.00f, 1.19f, 1.49f, 1.78f, 2.38f, 2.99f, 4.24f, 5.65f }   /* Gamelan */
    };
    static const float k_wt[4][FL_WAS_PARTS] = {
        { 0.36f, 0.22f, 0.14f, 0.10f, 0.07f, 0.05f, 0.04f, 0.02f },
        { 0.26f, 0.24f, 0.18f, 0.12f, 0.08f, 0.06f, 0.04f, 0.02f },
        { 0.28f, 0.20f, 0.18f, 0.12f, 0.08f, 0.06f, 0.05f, 0.03f },
        { 0.22f, 0.18f, 0.16f, 0.14f, 0.10f, 0.08f, 0.07f, 0.05f }
    };
    fl_wasserstein_voice_t *v = (fl_wasserstein_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float fc = (ctx->freq_hz > 20.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 220.0f;
    float m0 = was_clamp01(ctx->macro[0], 0.0f);  /* source distribution A */
    float m1 = was_clamp01(ctx->macro[1], 0.34f); /* target distribution B */
    float m2 = was_clamp01(ctx->macro[2], 0.50f); /* W2 transport geodesic t */
    float m3 = was_clamp01(ctx->macro[3], 0.25f); /* auto transport LFO depth */
    float m4 = was_clamp01(ctx->macro[4], 0.30f); /* LFO rate */
    float m5 = was_clamp01(ctx->macro[5], 0.50f); /* spectral brightness tilt */
    float m6 = was_clamp01(ctx->macro[6], 0.20f); /* slight detune shimmer */
    float m7 = was_clamp01(ctx->macro[7], 0.50f); /* stereo barycenter delta */

    uint32_t sa = (uint32_t)(m0 * 3.0f + 0.5f) & 3u;
    uint32_t sb = (uint32_t)(m1 * 3.0f + 0.5f) & 3u;
    float lfo_val = 0.5f * (1.0f + sinf(FL_WAS_TAU * v->drift_phase));
    float t_base = m2 * (1.0f - 0.5f * m3) + lfo_val * (0.5f * m3);
    float tl = was_clamp01(t_base - 0.14f * m7, 0.5f);
    float tr = was_clamp01(t_base + 0.14f * m7, 0.5f);
    float nyq_max = 0.45f * (float)sr;
    float dtl[FL_WAS_PARTS], dtr[FL_WAS_PARTS];
    float wl[FL_WAS_PARTS], wr[FL_WAS_PARTS];
    float norm_l = 0.0f, norm_r = 0.0f;
    float dt_d = (0.15f + 2.8f * m4) / (float)sr;
    uint32_t k, i;
    (void)shared;

    for (k = 0u; k < FL_WAS_PARTS; ++k) {
        float rl = (1.0f - tl) * k_spec[sa][k] + tl * k_spec[sb][k];
        float rr = (1.0f - tr) * k_spec[sa][k] + tr * k_spec[sb][k];
        float fl = fc * rl * (1.0f - 0.002f * m6 * (float)(k & 3u));
        float fr = fc * rr * (1.0f + 0.002f * m6 * (float)(k & 3u));
        float tilt = powf((float)(k + 1u), -(1.0f - 0.85f * m5));
        float al = ((1.0f - tl) * k_wt[sa][k] + tl * k_wt[sb][k]) * tilt * (fl < nyq_max ? 1.0f : 0.0f);
        float ar = ((1.0f - tr) * k_wt[sa][k] + tr * k_wt[sb][k]) * tilt * (fr < nyq_max ? 1.0f : 0.0f);
        dtl[k] = fl / (float)sr;
        dtr[k] = fr / (float)sr;
        wl[k] = al;
        wr[k] = ar;
        norm_l += al * al;
        norm_r += ar * ar;
    }
    norm_l = (norm_l > 1e-6f) ? (1.0f / sqrtf(norm_l)) : 1.0f;
    norm_r = (norm_r > 1e-6f) ? (1.0f / sqrtf(norm_r)) : 1.0f;

    for (i = 0u; i < frames; ++i) {
        float sl = 0.0f, sr_sig = 0.0f;
        for (k = 0u; k < FL_WAS_PARTS; ++k) {
            if (wl[k] > 1e-5f) { sl += wl[k] * sinf(FL_WAS_TAU * v->phase_l[k]); }
            if (wr[k] > 1e-5f) { sr_sig += wr[k] * sinf(FL_WAS_TAU * v->phase_r[k]); }
            v->phase_l[k] += dtl[k];
            if (v->phase_l[k] >= 1.0f) { v->phase_l[k] -= 1.0f; }
            v->phase_r[k] += dtr[k];
            if (v->phase_r[k] >= 1.0f) { v->phase_r[k] -= 1.0f; }
        }
        v->drift_phase += dt_d;
        if (v->drift_phase >= 1.0f) { v->drift_phase -= 1.0f; }

        sl = tanhf(sl * norm_l * 1.05f) * 0.68f;
        sr_sig = tanhf(sr_sig * norm_r * 1.05f) * 0.68f;
        out_l[i] = isfinite(sl) ? sl : 0.0f;
        out_r[i] = isfinite(sr_sig) ? sr_sig : 0.0f;
    }
}

const fl_engine_vtable_t fl_vtable_wasserstein = {
    FL_ENGINE_ABI_VERSION,
    "wasserstein",
    "WASSERSTEIN",
    0u,
    sizeof(fl_wasserstein_voice_t),
    NULL,
    was_voice_init,
    was_note_on,
    was_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_wasserstein_vtable(void)
{
    return &fl_vtable_wasserstein;
}
