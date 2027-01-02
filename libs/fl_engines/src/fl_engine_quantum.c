/* SPDX-License-Identifier: Apache-2.0 */
/* Engine 23: QUANTUM — 12-eigenstate 1D wavepacket spectral synthesis. */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_zdf_filter.h"

#include <math.h>
#include <string.h>

#define FL_QUANTUM_MODES 12u
#define FL_QUANTUM_FFT_N 64u
#define FL_QUANTUM_TAU   6.28318530717958647692f

typedef struct fl_quantum_voice {
    float           phase[FL_QUANTUM_MODES];
    float           psi_re[FL_QUANTUM_FFT_N];
    float           psi_im[FL_QUANTUM_FFT_N];
    float           scan_ph;
    float           drift_phase;
    uint32_t        ssf_step;
    fl_zdf_filter_t filt_l;
    fl_zdf_filter_t filt_r;
} fl_quantum_voice_t;

/* Compact in-place radix-2 DIT FFT/IFFT (N = 64) for Split-Step Fourier wavepacket mode. */
static void qm_fft64(float re[FL_QUANTUM_FFT_N], float im[FL_QUANTUM_FFT_N], int inv)
{
    uint32_t i, j = 0u, len, half;
    for (i = 1u; i < FL_QUANTUM_FFT_N; ++i) {
        uint32_t bit = FL_QUANTUM_FFT_N >> 1u;
        for (; j & bit; bit >>= 1u) { j ^= bit; }
        j ^= bit;
        if (i < j) {
            float tr = re[i], ti = im[i];
            re[i] = re[j]; im[i] = im[j];
            re[j] = tr;    im[j] = ti;
        }
    }
    for (len = 2u; len <= FL_QUANTUM_FFT_N; len <<= 1u) {
        float ang = (inv ? 1.0f : -1.0f) * FL_QUANTUM_TAU / (float)len;
        float wlen_r = cosf(ang), wlen_i = sinf(ang);
        half = len >> 1u;
        for (i = 0u; i < FL_QUANTUM_FFT_N; i += len) {
            float wr = 1.0f, wi = 0.0f;
            for (j = 0u; j < half; ++j) {
                uint32_t u = i + j, v = u + half;
                float tr = re[v] * wr - im[v] * wi;
                float ti = re[v] * wi + im[v] * wr;
                re[v] = re[u] - tr; im[v] = im[u] - ti;
                re[u] += tr;        im[u] += ti;
                {
                    float nwr = wr * wlen_r - wi * wlen_i;
                    wi = wr * wlen_i + wi * wlen_r;
                    wr = nwr;
                }
            }
        }
    }
    if (inv) {
        const float inv_n = 1.0f / (float)FL_QUANTUM_FFT_N;
        for (i = 0u; i < FL_QUANTUM_FFT_N; ++i) { re[i] *= inv_n; im[i] *= inv_n; }
    }
}

static void qm_ssf_init(fl_quantum_voice_t *v, float center01, float width01)
{
    float x0 = 16.0f + 32.0f * center01;
    float inv_s2 = 1.0f / (10.0f + 60.0f * width01 * width01);
    float norm = 0.0f;
    uint32_t x;
    for (x = 0u; x < FL_QUANTUM_FFT_N; ++x) {
        float dx = (float)x - x0;
        float env = expf(-dx * dx * inv_s2);
        v->psi_re[x] = env * cosf(0.45f * dx);
        v->psi_im[x] = env * sinf(0.45f * dx);
        norm += env * env;
    }
    if (norm > 1e-6f) {
        float inv = 2.5f / sqrtf(norm);
        for (x = 0u; x < FL_QUANTUM_FFT_N; ++x) {
            v->psi_re[x] *= inv;
            v->psi_im[x] *= inv;
        }
    }
}

static void qm_ssf_step(fl_quantum_voice_t *v, float anharm01)
{
    float dt_p = 0.08f + 0.22f * anharm01;
    uint32_t x;
    /* Half potential step in position space */
    for (x = 0u; x < FL_QUANTUM_FFT_N; ++x) {
        float xn = ((float)x - 31.5f) * (1.0f / 32.0f);
        float ph = -0.5f * dt_p * (4.0f * xn * xn + 2.0f * anharm01 * xn * xn * xn * xn);
        float c = cosf(ph), s = sinf(ph);
        float rr = v->psi_re[x], ii = v->psi_im[x];
        v->psi_re[x] = rr * c - ii * s;
        v->psi_im[x] = rr * s + ii * c;
    }
    qm_fft64(v->psi_re, v->psi_im, 0);
    /* Full kinetic step in momentum space */
    for (x = 0u; x < FL_QUANTUM_FFT_N; ++x) {
        int32_t k = (x < FL_QUANTUM_FFT_N / 2u) ? (int32_t)x : ((int32_t)x - (int32_t)FL_QUANTUM_FFT_N);
        float ph = -dt_p * 0.015f * (float)(k * k);
        float c = cosf(ph), s = sinf(ph);
        float rr = v->psi_re[x], ii = v->psi_im[x];
        v->psi_re[x] = rr * c - ii * s;
        v->psi_im[x] = rr * s + ii * c;
    }
    qm_fft64(v->psi_re, v->psi_im, 1);
    for (x = 0u; x < FL_QUANTUM_FFT_N; ++x) {
        if (!isfinite(v->psi_re[x])) { v->psi_re[x] = 0.0f; }
        if (!isfinite(v->psi_im[x])) { v->psi_im[x] = 0.0f; }
    }
}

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
    qm_ssf_init(v, qm_clamp01(ctx->macro[2], 0.45f), qm_clamp01(ctx->macro[3], 0.50f));
    v->scan_ph = 0.0f;
    v->ssf_step = 0u;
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

    uint32_t well = (m0 > 0.88f) ? 4u : ((uint32_t)(m0 * 3.0f / 0.88f + 0.5f) & 3u);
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

    if (well == 4u) {
        float dt_scan = fc / (float)sr;
        fl_zdf_set_params(&v->filt_l, cutoff, 0.18f + 0.45f * m1, 1.0f, 0.0f);
        fl_zdf_set_params(&v->filt_r, cutoff * (1.0f + 0.10f * m7), 0.18f + 0.45f * m1, 1.0f, 0.0f);
        for (i = 0u; i < frames; ++i) {
            float pos, frac, re, im, sl, sr_sig;
            uint32_t i0, i1;
            if ((v->ssf_step & 63u) == 0u) {
                qm_ssf_step(v, m1);
            }
            v->ssf_step++;
            pos = v->scan_ph * (float)FL_QUANTUM_FFT_N;
            i0 = ((uint32_t)pos) & (FL_QUANTUM_FFT_N - 1u);
            i1 = (i0 + 1u) & (FL_QUANTUM_FFT_N - 1u);
            frac = pos - floorf(pos);
            re = v->psi_re[i0] * (1.0f - frac) + v->psi_re[i1] * frac;
            im = v->psi_im[i0] * (1.0f - frac) + v->psi_im[i1] * frac;
            sl = tanhf(fl_zdf_process_sample(&v->filt_l, re) * 1.15f) * 0.68f;
            sr_sig = tanhf(fl_zdf_process_sample(&v->filt_r, re * (1.0f - m7) + im * m7) * 1.15f) * 0.68f;
            out_l[i] = isfinite(sl) ? sl : 0.0f;
            out_r[i] = isfinite(sr_sig) ? sr_sig : 0.0f;
            v->scan_ph += dt_scan;
            if (v->scan_ph >= 1.0f) { v->scan_ph -= 1.0f; }
        }
        return;
    }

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
    qm_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_quantum_vtable(void)
{
    return &fl_vtable_quantum;
}
