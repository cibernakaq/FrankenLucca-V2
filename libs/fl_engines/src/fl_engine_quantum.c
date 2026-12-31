/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 23: QUANTUM — 12-eigenstate 1D wavepacket spectral synthesis. */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_zdf_filter.h"

#include <math.h>
#include <string.h>

#define FL_QUANTUM_MODES 12u
#define FL_QUANTUM_TAU   6.28318530717958647692f

typedef struct fl_quantum_voice {
    float           phase[FL_QUANTUM_MODES];
    float           drift_phase;
    fl_zdf_filter_t filt_l;
    fl_zdf_filter_t filt_r;
} fl_quantum_voice_t;

static float qm_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static void qm_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_quantum_voice_t *v = (fl_quantum_voice_t *)state;
    (void)shared;
    memset(v, 0, sizeof(*v));
    fl_zdf_init(&v->filt_l, sample_rate, FL_ZDF_SVF_LP);
    fl_zdf_init(&v->filt_r, sample_rate, FL_ZDF_SVF_LP);
}

static void qm_note_on(void *state, const void *shared,
                       const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_quantum_voice_t *v = (fl_quantum_voice_t *)state;
    float m6 = qm_clamp01(ctx->macro[6], 0.25f);
    uint32_t n;
    (void)shared;
    (void)seed;
    for (n = 0u; n < FL_QUANTUM_MODES; ++n) {
        v->phase[n] = (float)n * 0.13f * m6;
    }
    fl_zdf_reset(&v->filt_l);
    fl_zdf_reset(&v->filt_r);
}

static void qm_render(void *state, const void *shared,
                      const fl_engine_render_ctx_t *ctx,
                      float *out_l, float *out_r, uint32_t frames)
{
    fl_quantum_voice_t *v = (fl_quantum_voice_t *)state;
    double sr = (ctx->sample_rate > 1000.0) ? ctx->sample_rate : 48000.0;
    float fc = (ctx->freq_hz > 20.0f && isfinite(ctx->freq_hz)) ? ctx->freq_hz : 220.0f;
    float m0 = qm_clamp01(ctx->macro[0], 0.0f);  /* potential well selector (0..3) */
    float m1 = qm_clamp01(ctx->macro[1], 0.35f); /* anharmonicity / tunneling split */
    float m2 = qm_clamp01(ctx->macro[2], 0.45f); /* wavepacket center n0 */
    float m3 = qm_clamp01(ctx->macro[3], 0.50f); /* packet width sigma */
    float m4 = qm_clamp01(ctx->macro[4], 0.40f); /* spatial probe position x0 */
    float m5 = qm_clamp01(ctx->macro[5], 0.70f); /* filter cutoff */
    float m6 = qm_clamp01(ctx->macro[6], 0.25f); /* decoherence phase drift */
    float m7 = qm_clamp01(ctx->macro[7], 0.55f); /* stereo Re/Im conjugate spread */

    uint32_t well = (uint32_t)(m0 * 3.0f + 0.5f) & 3u;
    float dt[FL_QUANTUM_MODES];
    float amp[FL_QUANTUM_MODES];
    float norm_sq = 0.0f;
    float inv_norm;
    float n0 = m2 * 5.5f;
    float inv_sig2 = 1.0f / (0.6f + 7.5f * m3 * m3);
    float nyq_max = 0.45f * (float)sr;
    float cutoff = 260.0f + m5 * 11500.0f;
    float dt_drift = (0.18f + 2.6f * m6) / (float)sr;
    uint32_t n, i;
    (void)shared;

    for (n = 0u; n < FL_QUANTUM_MODES; ++n) {
        float nf = (float)n;
        float ratio;
        float fn;
        float gauss;
        float psi;
        float nyq = 1.0f;

        if (well == 0u) {
            /* Harmonic oscillator */
            ratio = nf + 1.0f;
        } else if (well == 1u) {
            /* Morse anharmonic potential */
            float chi = 0.015f + 0.065f * m1;
            ratio = (nf + 1.0f) - chi * nf * (nf + 1.0f);
            if (ratio < 0.5f) { ratio = 0.5f; }
        } else if (well == 2u) {
            /* Infinite square well (scaled to audible musical partials) */
            ratio = 1.0f + nf + 0.14f * (0.2f + 0.8f * m1) * nf * nf;
        } else {
            /* Double-well tunneling doublet */
            float base = (float)(n / 2u) + 1.0f;
            float split = (0.004f + 0.032f * m1) * (((n & 1u) != 0u) ? 1.0f : -1.0f);
            ratio = base + split;
        }

        fn = fc * ratio;
        if (fn >= nyq_max) {
            nyq = 0.0f;
        } else if (fn > 0.36f * (float)sr) {
            nyq = (nyq_max - fn) / (0.09f * (float)sr);
        }
        dt[n] = fn / (float)sr;
        gauss = expf(-(nf - n0) * (nf - n0) * inv_sig2);
        psi = cosf(FL_QUANTUM_TAU * (0.12f + 0.42f * m4) * (nf + 1.0f));
        amp[n] = gauss * (0.45f + 0.55f * fabsf(psi)) * nyq;
        if (n == 0u) { amp[n] += 0.35f; }
        norm_sq += amp[n] * amp[n];
    }

    inv_norm = (norm_sq > 1e-6f) ? (1.0f / sqrtf(norm_sq)) : 1.0f;
    for (n = 0u; n < FL_QUANTUM_MODES; ++n) {
        amp[n] *= inv_norm;
    }

    fl_zdf_set_params(&v->filt_l, cutoff, 0.18f + 0.45f * m1, 1.0f, 0.0f);
    fl_zdf_set_params(&v->filt_r, cutoff * (1.0f + 0.10f * m7), 0.18f + 0.45f * m1, 1.0f, 0.0f);

    for (i = 0u; i < frames; ++i) {
        float re = 0.0f;
        float im = 0.0f;
        float drift = 0.0005f * m6 * sinf(FL_QUANTUM_TAU * v->drift_phase);
        float sl, sr_sig;

        for (n = 0u; n < FL_QUANTUM_MODES; ++n) {
            if (amp[n] > 1e-5f) {
                float ang = FL_QUANTUM_TAU * v->phase[n];
                re += amp[n] * cosf(ang);
                im += amp[n] * sinf(ang);
            }
            v->phase[n] += dt[n] * (1.0f + drift * (float)(n & 3u));
            if (v->phase[n] >= 1.0f) { v->phase[n] -= 1.0f; }
        }
        v->drift_phase += dt_drift;
        if (v->drift_phase >= 1.0f) { v->drift_phase -= 1.0f; }

        /* Stereo conjugate readout: m7=0 -> mono Re, m7=1 -> orthogonal Re/Im */
        sl = re;
        sr_sig = re * (1.0f - m7) + im * m7;

        sl = tanhf(fl_zdf_process_sample(&v->filt_l, sl) * 0.95f) * 0.68f;
        sr_sig = tanhf(fl_zdf_process_sample(&v->filt_r, sr_sig) * 0.95f) * 0.68f;
        out_l[i] = isfinite(sl) ? sl : 0.0f;
        out_r[i] = isfinite(sr_sig) ? sr_sig : 0.0f;
    }
}

const fl_engine_vtable_t fl_vtable_quantum = {
    FL_ENGINE_ABI_VERSION,
    "quantum",
    "QUANTUM",
    0u,
    sizeof(fl_quantum_voice_t),
    NULL,
    qm_voice_init,
    qm_note_on,
    qm_render
};

const fl_engine_vtable_t *fl_engine_quantum_vtable(void)
{
    return &fl_vtable_quantum;
}
