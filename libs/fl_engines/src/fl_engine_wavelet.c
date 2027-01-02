/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 25: WAVELET — Multi-resolution Morlet/Gabor wavelet packet synth. */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_zdf_filter.h"

#include <math.h>
#include <string.h>

#define FL_WVL_SCALES 4u
#define FL_WVL_TAU    6.28318530717958647692f

typedef struct fl_wavelet_voice {
    float           phase;
    float           drift;
    fl_zdf_filter_t filt_l;
    fl_zdf_filter_t filt_r;
} fl_wavelet_voice_t;

static float wvl_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static float wvl_eval_gabor(float t01, float center, float width, float k_cycles, float chirp)
{
    float d = t01 - center;
    float env;
    float arg;
    if (d > 0.5f) { d -= 1.0f; }
    if (d < -0.5f) { d += 1.0f; }
    env = expf(-0.5f * (d * d) / (width * width));
    arg = FL_WVL_TAU * (k_cycles * d + chirp * d * d * 4.0f);
    return env * cosf(arg);
}

static void wvl_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_wavelet_voice_t *v = (fl_wavelet_voice_t *)state;
    (void)shared;
    memset(v, 0, sizeof(*v));
    fl_zdf_init(&v->filt_l, sample_rate, FL_ZDF_SVF_LP);
    fl_zdf_init(&v->filt_r, sample_rate, FL_ZDF_SVF_LP);
}

static void wvl_note_on(void *state, const void *shared,
                        const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_wavelet_voice_t *v = (fl_wavelet_voice_t *)state;
    (void)shared;
    (void)ctx;
    (void)seed;
    v->phase = 0.0f;
    fl_zdf_reset(&v->filt_l);
    fl_zdf_reset(&v->filt_r);
}

static void wvl_render(void *state, const void *shared,
                       const fl_engine_render_ctx_t *ctx,
                       float *out_l, float *out_r, uint32_t frames)
{
    fl_wavelet_voice_t *v = (fl_wavelet_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float fc = (ctx->freq_hz > 20.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 220.0f;
    float m0 = wvl_clamp01(ctx->macro[0], 0.40f); /* mother wavelet frequency scale */
    float m1 = wvl_clamp01(ctx->macro[1], 0.50f); /* envelope width (sigma) */
    float m2 = wvl_clamp01(ctx->macro[2], 0.35f); /* octave energy tilt */
    float m3 = wvl_clamp01(ctx->macro[3], 0.25f); /* chirp skew */
    float m4 = wvl_clamp01(ctx->macro[4], 0.30f); /* packet translation offset */
    float m5 = wvl_clamp01(ctx->macro[5], 0.70f); /* filter cutoff */
    float m6 = wvl_clamp01(ctx->macro[6], 0.25f); /* slow morph drift */
    float m7 = wvl_clamp01(ctx->macro[7], 0.50f); /* stereo translation spread */

    float k_cyc[FL_WVL_SCALES];
    float w_amp[FL_WVL_SCALES];
    float norm = 0.0f;
    float width = 0.06f + 0.28f * m1;
    float nyq_max = 0.45f * (float)sr;
    float dt = fc / (float)sr;
    float dt_d = (0.15f + 2.4f * m6) / (float)sr;
    float cutoff = 280.0f + m5 * 11000.0f;
    uint32_t s, i;
    (void)shared;

    for (s = 0u; s < FL_WVL_SCALES; ++s) {
        float oct = (float)(1u << s);
        float k = (1.0f + m0 * 3.0f) * oct;
        float fk = fc * k;
        float nyq = (fk >= nyq_max) ? 0.0f : (fk > 0.36f * (float)sr ? (nyq_max - fk) / (0.09f * (float)sr) : 1.0f);
        k_cyc[s] = k;
        w_amp[s] = powf(0.55f + 0.42f * m2, (float)s) * nyq;
        if (s == 0u) { w_amp[s] = 0.55f + 0.45f * w_amp[s]; }
        norm += w_amp[s];
    }
    norm = (norm > 1e-4f) ? (1.0f / norm) : 1.0f;

    fl_zdf_set_params(&v->filt_l, cutoff, 0.16f + 0.45f * m3, 1.0f, 0.0f);
    fl_zdf_set_params(&v->filt_r, cutoff * (1.0f + 0.10f * m7), 0.16f + 0.45f * m3, 1.0f, 0.0f);

    for (i = 0u; i < frames; ++i) {
        float drift_mod = 0.18f * m6 * sinf(FL_WVL_TAU * v->drift);
        float sl = 0.0f;
        float sr_sig = 0.0f;
        float chirp = (m3 - 0.5f) * 3.5f;

        for (s = 0u; s < FL_WVL_SCALES; ++s) {
            if (w_amp[s] > 1e-4f) {
                float c_base = 0.5f + (m4 - 0.5f) * 0.6f + 0.11f * (float)s + drift_mod;
                float c_l = c_base - 0.12f * m7 * (float)s;
                float c_r = c_base + 0.12f * m7 * (float)s;
                while (c_l < 0.0f) { c_l += 1.0f; }
                while (c_l >= 1.0f) { c_l -= 1.0f; }
                while (c_r < 0.0f) { c_r += 1.0f; }
                while (c_r >= 1.0f) { c_r -= 1.0f; }
                sl += w_amp[s] * wvl_eval_gabor(v->phase, c_l, width, k_cyc[s], chirp);
                sr_sig += w_amp[s] * wvl_eval_gabor(v->phase, c_r, width, k_cyc[s], chirp);
            }
        }
        sl = sl * norm * 1.15f + 0.25f * sinf(FL_WVL_TAU * v->phase);
        sr_sig = sr_sig * norm * 1.15f + 0.25f * sinf(FL_WVL_TAU * v->phase);
        sl = tanhf(fl_zdf_process_sample(&v->filt_l, sl) * 1.1f) * 0.70f;
        sr_sig = tanhf(fl_zdf_process_sample(&v->filt_r, sr_sig) * 1.1f) * 0.70f;

        out_l[i] = isfinite(sl) ? sl : 0.0f;
        out_r[i] = isfinite(sr_sig) ? sr_sig : 0.0f;

        v->phase += dt;
        if (v->phase >= 1.0f) { v->phase -= 1.0f; }
        v->drift += dt_d;
        if (v->drift >= 1.0f) { v->drift -= 1.0f; }
    }
}

const fl_engine_vtable_t fl_vtable_wavelet = {
    FL_ENGINE_ABI_VERSION,
    "wavelet",
    "WAVELET",
    0u,
    sizeof(fl_wavelet_voice_t),
    NULL,
    wvl_voice_init,
    wvl_note_on,
    wvl_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_wavelet_vtable(void)
{
    return &fl_vtable_wavelet;
}
