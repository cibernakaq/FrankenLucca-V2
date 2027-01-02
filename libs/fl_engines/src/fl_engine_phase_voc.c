/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 34: PHASE-VOC — Phase-coherent 12-bin spectral vocoder oscillator. */

#include "fl_v2/fl_engines.h"

#include <math.h>
#include <string.h>

#define FL_PVOC_BINS 12u
#define FL_PVOC_TAU  6.28318530717958647692f

typedef struct fl_phase_voc_voice {
    float phase[FL_PVOC_BINS];
    float smear_phase;
} fl_phase_voc_voice_t;

static float pvoc_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static void pvoc_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_phase_voc_voice_t *v = (fl_phase_voc_voice_t *)state;
    (void)shared;
    (void)sample_rate;
    memset(v, 0, sizeof(*v));
}

static void pvoc_note_on(void *state, const void *shared,
                         const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_phase_voc_voice_t *v = (fl_phase_voc_voice_t *)state;
    uint32_t k;
    (void)shared;
    (void)ctx;
    (void)seed;
    for (k = 0u; k < FL_PVOC_BINS; ++k) {
        v->phase[k] = 0.07f * (float)k;
    }
    v->smear_phase = 0.0f;
}

static void pvoc_render(void *state, const void *shared,
                        const fl_engine_render_ctx_t *ctx,
                        float *out_l, float *out_r, uint32_t frames)
{
    fl_phase_voc_voice_t *v = (fl_phase_voc_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float fc = (ctx->freq_hz > 20.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 220.0f;
    float m0 = pvoc_clamp01(ctx->macro[0], 0.35f); /* harmonic stretch beta */
    float m1 = pvoc_clamp01(ctx->macro[1], 0.45f); /* formant center shift */
    float m2 = pvoc_clamp01(ctx->macro[2], 0.45f); /* formant bandwidth */
    float m3 = pvoc_clamp01(ctx->macro[3], 0.30f); /* spectral smear PM */
    float m4 = pvoc_clamp01(ctx->macro[4], 0.40f); /* odd/even comb */
    float m5 = pvoc_clamp01(ctx->macro[5], 0.50f); /* spectral tilt */
    float m6 = pvoc_clamp01(ctx->macro[6], 0.25f); /* smear rate */
    float m7 = pvoc_clamp01(ctx->macro[7], 0.50f); /* stereo bin alternation */

    float dt[FL_PVOC_BINS];
    float amp[FL_PVOC_BINS];
    float norm_sq = 0.0f;
    float inv_norm;
    float stretch = 0.85f + 0.55f * m0;
    float center = 1.0f + m1 * 8.5f;
    float inv_bw2 = 1.0f / (0.8f + 12.0f * m2 * m2);
    float nyq_max = 0.45f * (float)sr;
    float dt_sm = (0.4f + 6.0f * m6) / (float)sr;
    uint32_t k, i;
    (void)shared;

    for (k = 0u; k < FL_PVOC_BINS; ++k) {
        float kf = (float)(k + 1u);
        float fk = fc * powf(kf, stretch);
        float nyq = (fk >= nyq_max) ? 0.0f : (fk > 0.36f * (float)sr ? (nyq_max - fk) / (0.09f * (float)sr) : 1.0f);
        float env = expf(-(kf - center) * (kf - center) * inv_bw2);
        float comb = ((k & 1u) == 0u) ? (1.0f - 0.55f * m4) : (0.45f + 0.55f * m4);
        float tilt = powf(kf, -(1.2f - 0.9f * m5));
        dt[k] = fk / (float)sr;
        amp[k] = env * comb * tilt * nyq;
        if (k == 0u) { amp[k] += 0.35f; }
        norm_sq += amp[k] * amp[k];
    }
    inv_norm = (norm_sq > 1e-6f) ? (1.0f / sqrtf(norm_sq)) : 1.0f;
    for (k = 0u; k < FL_PVOC_BINS; ++k) { amp[k] *= inv_norm; }

    for (i = 0u; i < frames; ++i) {
        float smear = m3 * 1.15f * sinf(FL_PVOC_TAU * v->smear_phase);
        float sl = 0.0f;
        float sr_sig = 0.0f;
        for (k = 0u; k < FL_PVOC_BINS; ++k) {
            if (amp[k] > 1e-5f) {
                float s = amp[k] * sinf(FL_PVOC_TAU * v->phase[k] + smear * (float)(k & 3u));
                if ((k & 1u) == 0u) {
                    sl += s;
                    sr_sig += s * (1.0f - 0.72f * m7);
                } else {
                    sl += s * (1.0f - 0.72f * m7);
                    sr_sig += s;
                }
            }
            v->phase[k] += dt[k];
            if (v->phase[k] >= 1.0f) { v->phase[k] -= 1.0f; }
        }
        v->smear_phase += dt_sm;
        if (v->smear_phase >= 1.0f) { v->smear_phase -= 1.0f; }

        sl = tanhf(sl * 1.05f) * 0.70f;
        sr_sig = tanhf(sr_sig * 1.05f) * 0.70f;
        out_l[i] = isfinite(sl) ? sl : 0.0f;
        out_r[i] = isfinite(sr_sig) ? sr_sig : 0.0f;
    }
}

const fl_engine_vtable_t fl_vtable_phase_voc = {
    FL_ENGINE_ABI_VERSION,
    "phase_voc",
    "PHASE-VOC",
    0u,
    sizeof(fl_phase_voc_voice_t),
    NULL,
    pvoc_voice_init,
    pvoc_note_on,
    pvoc_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_phase_voc_vtable(void)
{
    return &fl_vtable_phase_voc;
}
