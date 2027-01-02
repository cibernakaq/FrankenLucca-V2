/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Clean-room 256-pt Radix-2 Cooley-Tukey Hann FFT, log-band analyzer,
 * rising zero-crossing scope trigger & stereo phase correlation (zero globals). */

#include "fl_ui_internal.h"

#include <math.h>
#include <string.h>

#define FL_UI_FFT_N    256u
#define FL_UI_FFT_LOG2 8u
#define FL_UI_PI       3.14159265358979323846f
#define FL_UI_TAU      6.28318530717958647692f

static uint32_t fl_bit_rev8(uint32_t x)
{
    uint32_t r = 0u;
    uint32_t b;
    for (b = 0u; b < FL_UI_FFT_LOG2; ++b) {
        r = (r << 1u) | (x & 1u);
        x >>= 1u;
    }
    return r;
}

static void fl_fft256_inplace(float re[FL_UI_FFT_N], float im[FL_UI_FFT_N])
{
    uint32_t i, s, k, j;
    for (i = 0u; i < FL_UI_FFT_N; ++i) {
        uint32_t ri = fl_bit_rev8(i);
        if (ri > i) {
            float tr = re[i];
            float ti = im[i];
            re[i] = re[ri];
            im[i] = im[ri];
            re[ri] = tr;
            im[ri] = ti;
        }
    }
    for (s = 1u; s <= FL_UI_FFT_LOG2; ++s) {
        uint32_t m = 1u << s;
        uint32_t half = m >> 1u;
        float theta = -FL_UI_TAU / (float)m;
        float wm_r = cosf(theta);
        float wm_i = sinf(theta);
        for (k = 0u; k < FL_UI_FFT_N; k += m) {
            float wr = 1.0f;
            float wi = 0.0f;
            for (j = 0u; j < half; ++j) {
                uint32_t idx1 = k + j;
                uint32_t idx2 = idx1 + half;
                float tr = wr * re[idx2] - wi * im[idx2];
                float ti = wr * im[idx2] + wi * re[idx2];
                float ur = re[idx1];
                float ui = im[idx1];
                float next_wr;
                re[idx1] = ur + tr;
                im[idx1] = ui + ti;
                re[idx2] = ur - tr;
                im[idx2] = ui - ti;
                next_wr = wr * wm_r - wi * wm_i;
                wi = wr * wm_i + wi * wm_r;
                wr = next_wr;
            }
        }
    }
}

void fl_ui_fft256_log_bands(const float *sl, const float *sr, uint32_t n,
                            float *out_bands, uint32_t n_bands)
{
    float re[FL_UI_FFT_N];
    float im[FL_UI_FFT_N];
    float mag_db[FL_UI_FFT_N / 2u];
    float energy = 0.0f;
    uint32_t i, b;
    float norm_inv = 2.0f / (float)FL_UI_FFT_N;

    if (out_bands == NULL || n_bands == 0u) {
        return;
    }
    memset(out_bands, 0, (size_t)n_bands * sizeof(float));
    if (sl == NULL || n == 0u) {
        return;
    }

    for (i = 0u; i < FL_UI_FFT_N; ++i) {
        float sample = 0.0f;
        float win = 0.5f - 0.5f * cosf(FL_UI_TAU * (float)i / (float)(FL_UI_FFT_N - 1u));
        if (i < n) {
            float l = isfinite(sl[i]) ? sl[i] : 0.0f;
            float r = (sr != NULL && isfinite(sr[i])) ? sr[i] : l;
            sample = 0.5f * (l + r);
            energy += sample * sample;
        }
        re[i] = sample * win;
        im[i] = 0.0f;
    }

    /* Strict silence floor: return exact 0.0f across every band when silent. */
    if (energy < 1.0e-9f) {
        return;
    }

    fl_fft256_inplace(re, im);

    for (i = 0u; i < FL_UI_FFT_N / 2u; ++i) {
        float mr = re[i] * norm_inv;
        float mi = im[i] * norm_inv;
        float m = sqrtf(mr * mr + mi * mi) * 2.0f; /* Hann coherent gain ~2x */
        float db = (m > 1.0e-6f) ? (20.0f * log10f(m)) : -90.0f;
        mag_db[i] = fl_ui_clampf((db + 54.0f) / 54.0f, 0.0f, 1.0f);
    }

    /* Log-frequency mapping (~187 Hz..20 kHz bin span with low-bin interp). */
    for (b = 0u; b < n_bands; ++b) {
        float t0 = (float)b / (float)n_bands;
        float t1 = (float)(b + 1u) / (float)n_bands;
        float f0 = 1.0f * powf(110.0f, t0);
        float f1 = 1.0f * powf(110.0f, t1);
        float pk = 0.0f;
        if (f1 < f0 + 0.5f) {
            uint32_t i0 = (uint32_t)floorf(f0);
            uint32_t i1 = i0 + 1u;
            float frac = f0 - (float)i0;
            if (i0 >= (FL_UI_FFT_N / 2u)) { i0 = (FL_UI_FFT_N / 2u) - 1u; }
            if (i1 >= (FL_UI_FFT_N / 2u)) { i1 = (FL_UI_FFT_N / 2u) - 1u; }
            pk = mag_db[i0] * (1.0f - frac) + mag_db[i1] * frac;
        } else {
            uint32_t k0 = (uint32_t)floorf(f0);
            uint32_t k1 = (uint32_t)ceilf(f1);
            uint32_t k;
            if (k0 < 1u) { k0 = 1u; }
            if (k1 >= (FL_UI_FFT_N / 2u)) { k1 = (FL_UI_FFT_N / 2u) - 1u; }
            if (k1 < k0) { k1 = k0; }
            for (k = k0; k <= k1; ++k) {
                if (mag_db[k] > pk) {
                    pk = mag_db[k];
                }
            }
        }
        out_bands[b] = (pk < 0.008f) ? 0.0f : fl_ui_clampf(pk, 0.0f, 1.0f);
    }
}

void fl_ui_fft256_log_bands_mono(const float *sig, uint32_t n,
                                 float *out_bands, uint32_t n_bands)
{
    fl_ui_fft256_log_bands(sig, sig, n, out_bands, n_bands);
}

#define FL_UI_FFT1024_N    1024u
#define FL_UI_FFT1024_LOG2 10u

static uint32_t fl_bit_rev10(uint32_t x)
{
    uint32_t r = 0u, b;
    for (b = 0u; b < FL_UI_FFT1024_LOG2; ++b) {
        r = (r << 1u) | (x & 1u);
        x >>= 1u;
    }
    return r;
}

static void fl_fft1024_inplace(float re[FL_UI_FFT1024_N], float im[FL_UI_FFT1024_N])
{
    uint32_t i, s, k, j;
    for (i = 0u; i < FL_UI_FFT1024_N; ++i) {
        uint32_t ri = fl_bit_rev10(i);
        if (ri > i) {
            float tr = re[i], ti = im[i];
            re[i] = re[ri]; im[i] = im[ri];
            re[ri] = tr;    im[ri] = ti;
        }
    }
    for (s = 1u; s <= FL_UI_FFT1024_LOG2; ++s) {
        uint32_t m = 1u << s;
        uint32_t half = m >> 1u;
        float theta = -FL_UI_TAU / (float)m;
        float wm_r = cosf(theta);
        float wm_i = sinf(theta);
        for (k = 0u; k < FL_UI_FFT1024_N; k += m) {
            float wr = 1.0f, wi = 0.0f;
            for (j = 0u; j < half; ++j) {
                uint32_t i1 = k + j;
                uint32_t i2 = i1 + half;
                float tr = wr * re[i2] - wi * im[i2];
                float ti = wr * im[i2] + wi * re[i2];
                float ur = re[i1], ui = im[i1], nwr;
                re[i1] = ur + tr; im[i1] = ui + ti;
                re[i2] = ur - tr; im[i2] = ui - ti;
                nwr = wr * wm_r - wi * wm_i;
                wi = wr * wm_i + wi * wm_r;
                wr = nwr;
            }
        }
    }
}

void fl_ui_fft1024_log_bands(const float *sl, const float *sr, uint32_t n,
                             float *out_bands, uint32_t n_bands)
{
    /* 46.875 Hz/bin @ 48 kHz -> covers 32 Hz .. 16 kHz accurately. */
    float re[FL_UI_FFT1024_N];
    float im[FL_UI_FFT1024_N];
    float mag_db[FL_UI_FFT1024_N / 2u];
    float energy = 0.0f;
    float norm_inv = 2.0f / (float)FL_UI_FFT1024_N;
    const float fs = 48000.0f;
    const float f_min = 32.0f;
    const float f_ratio = 500.0f; /* 32 Hz * 500 = 16000 Hz */
    uint32_t i, b;

    if (out_bands == NULL || n_bands == 0u) { return; }
    memset(out_bands, 0, (size_t)n_bands * sizeof(float));
    if (sl == NULL || n == 0u) { return; }

    for (i = 0u; i < FL_UI_FFT1024_N; ++i) {
        float sample = 0.0f;
        float win = 0.5f - 0.5f * cosf(FL_UI_TAU * (float)i / (float)(FL_UI_FFT1024_N - 1u));
        if (i < n) {
            float l = isfinite(sl[i]) ? sl[i] : 0.0f;
            float r = (sr != NULL && isfinite(sr[i])) ? sr[i] : l;
            sample = 0.5f * (l + r);
            energy += sample * sample;
        }
        re[i] = sample * win;
        im[i] = 0.0f;
    }
    if (energy < 1.0e-9f) { return; }

    fl_fft1024_inplace(re, im);

    for (i = 0u; i < FL_UI_FFT1024_N / 2u; ++i) {
        float mr = re[i] * norm_inv;
        float mi = im[i] * norm_inv;
        float m = sqrtf(mr * mr + mi * mi) * 2.0f; /* Hann coherent gain */
        float db = (m > 1.0e-6f) ? (20.0f * log10f(m)) : -96.0f;
        mag_db[i] = fl_ui_clampf((db + 60.0f) / 60.0f, 0.0f, 1.0f);
    }

    for (b = 0u; b < n_bands; ++b) {
        float t0 = (float)b / (float)n_bands;
        float t1 = (float)(b + 1u) / (float)n_bands;
        float hz0 = f_min * powf(f_ratio, t0);
        float hz1 = f_min * powf(f_ratio, t1);
        float bin0 = hz0 * ((float)FL_UI_FFT1024_N / fs);
        float bin1 = hz1 * ((float)FL_UI_FFT1024_N / fs);
        float pk = 0.0f;
        if (bin1 - bin0 < 1.0f) {
            float bc = 0.5f * (bin0 + bin1);
            uint32_t i0 = (uint32_t)fl_ui_clampf(floorf(bc), 1.0f, (float)(FL_UI_FFT1024_N / 2u - 2u));
            float frac = fl_ui_clampf(bc - (float)i0, 0.0f, 1.0f);
            float y_m = mag_db[i0 > 1u ? i0 - 1u : 1u];
            float y_0 = mag_db[i0];
            float y_p = mag_db[i0 + 1u];
            float lin = y_0 * (1.0f - frac) + y_p * frac;
            float quad = y_0 + 0.5f * (y_p - y_m) * (frac - 0.5f);
            pk = (quad > lin) ? quad : lin;
        } else {
            uint32_t k0 = (uint32_t)fl_ui_clampf(floorf(bin0), 1.0f, (float)(FL_UI_FFT1024_N / 2u - 1u));
            uint32_t k1 = (uint32_t)fl_ui_clampf(ceilf(bin1), (float)k0, (float)(FL_UI_FFT1024_N / 2u - 1u));
            uint32_t k;
            for (k = k0; k <= k1; ++k) {
                if (mag_db[k] > pk) { pk = mag_db[k]; }
            }
        }
        out_bands[b] = (pk < 0.008f) ? 0.0f : fl_ui_clampf(pk, 0.0f, 1.0f);
    }
}

void fl_ui_fft1024_log_bands_mono(const float *sig, uint32_t n,
                                  float *out_bands, uint32_t n_bands)
{
    fl_ui_fft1024_log_bands(sig, sig, n, out_bands, n_bands);
}

uint32_t fl_ui_find_zero_crossing(const float *buf, uint32_t n)
{
    uint32_t limit, i;
    if (buf == NULL || n < 4u) {
        return 0u;
    }
    limit = n / 2u;
    for (i = 1u; i < limit; ++i) {
        float prev = isfinite(buf[i - 1u]) ? buf[i - 1u] : 0.0f;
        float cur = isfinite(buf[i]) ? buf[i] : 0.0f;
        if (prev <= 0.0f && cur > 0.0005f) {
            return i;
        }
    }
    return 0u;
}

float fl_ui_stereo_correlation(const float *sl, const float *sr, uint32_t n)
{
    double sum_lr = 0.0, sum_ll = 0.0, sum_rr = 0.0;
    double denom;
    uint32_t i;
    if (sl == NULL || sr == NULL || n == 0u) {
        return 1.0f;
    }
    for (i = 0u; i < n; ++i) {
        double l = isfinite(sl[i]) ? (double)sl[i] : 0.0;
        double r = isfinite(sr[i]) ? (double)sr[i] : 0.0;
        sum_lr += l * r;
        sum_ll += l * l;
        sum_rr += r * r;
    }
    denom = sqrt(sum_ll * sum_rr);
    if (denom < 1.0e-9) {
        return 1.0f;
    }
    return fl_ui_clampf((float)(sum_lr / denom), -1.0f, 1.0f);
}
