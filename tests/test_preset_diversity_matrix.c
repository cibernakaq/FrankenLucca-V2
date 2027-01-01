/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq) */
/* 56-engine preset diversity matrix using 20-dim MFCC Euclidean separation. */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_presets.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define SR          48000u
#define BLOCK       256u
#define RENDER_LEN  8192u
#define MFCC_FFT_N  2048u
#define MFCC_BINS   (MFCC_FFT_N / 2u + 1u)
#define MEL_BANDS   26u
#define MFCC_DIM    20u
#define PI_D        3.14159265358979323846
#define TAU_D       (2.0 * PI_D)
#define MAX_ENG     64u

static void radix2_fft(double *re, double *im, uint32_t n)
{
    uint32_t i, j = 0u, len;
    for (i = 1u; i < n; ++i) {
        uint32_t bit = n >> 1u;
        for (; (j & bit) != 0u; bit >>= 1u) {
            j ^= bit;
        }
        j ^= bit;
        if (i < j) {
            double tr = re[i], ti = im[i];
            re[i] = re[j]; im[i] = im[j];
            re[j] = tr;    im[j] = ti;
        }
    }
    for (len = 2u; len <= n; len <<= 1u) {
        double ang = -TAU_D / (double)len;
        double wlen_r = cos(ang);
        double wlen_i = sin(ang);
        uint32_t half = len >> 1u;
        for (i = 0u; i < n; i += len) {
            double wr = 1.0, wi = 0.0;
            uint32_t k;
            for (k = 0u; k < half; ++k) {
                double ur = re[i + k], ui = im[i + k];
                double vr = re[i + k + half] * wr - im[i + k + half] * wi;
                double vi = re[i + k + half] * wi + im[i + k + half] * wr;
                double nwr;
                re[i + k]        = ur + vr;
                im[i + k]        = ui + vi;
                re[i + k + half] = ur - vr;
                im[i + k + half] = ui - vi;
                nwr = wr * wlen_r - wi * wlen_i;
                wi = wr * wlen_i + wi * wlen_r;
                wr = nwr;
            }
        }
    }
}

static double hz_to_mel(double hz) { return 2595.0 * log10(1.0 + hz / 700.0); }
static double mel_to_hz(double mel) { return 700.0 * (pow(10.0, mel / 2595.0) - 1.0); }

static void compute_mfcc20(const float *mono, uint32_t total_len, double out_c[MFCC_DIM])
{
    double re[MFCC_FFT_N], im[MFCC_FFT_N], pwr[MFCC_BINS];
    double mel_pts[MEL_BANDS + 2u], bin_pts[MEL_BANDS + 2u], mel_e[MEL_BANDS];
    double mel_min = hz_to_mel(50.0), mel_max = hz_to_mel(16000.0);
    uint32_t start = (total_len > MFCC_FFT_N) ? ((total_len - MFCC_FFT_N) / 2u) : 0u;
    uint32_t i, m, k;

    for (i = 0u; i < MFCC_FFT_N; ++i) {
        double w = 0.5 * (1.0 - cos(TAU_D * (double)i / (double)(MFCC_FFT_N - 1u)));
        double s = (start + i < total_len) ? (double)mono[start + i] : 0.0;
        re[i] = isfinite(s) ? (s * w) : 0.0;
        im[i] = 0.0;
    }
    radix2_fft(re, im, MFCC_FFT_N);
    for (i = 0u; i < MFCC_BINS; ++i) {
        pwr[i] = re[i] * re[i] + im[i] * im[i];
    }
    for (m = 0u; m < MEL_BANDS + 2u; ++m) {
        mel_pts[m] = mel_min + (mel_max - mel_min) * ((double)m / (double)(MEL_BANDS + 1u));
        bin_pts[m] = mel_to_hz(mel_pts[m]) * (double)MFCC_FFT_N / (double)SR;
    }
    for (m = 0u; m < MEL_BANDS; ++m) {
        double sum = 0.0;
        double f0 = bin_pts[m], f1 = bin_pts[m + 1u], f2 = bin_pts[m + 2u];
        for (i = 0u; i < MFCC_BINS; ++i) {
            double x = (double)i, wt = 0.0;
            if (x >= f0 && x <= f1 && f1 > f0) { wt = (x - f0) / (f1 - f0); }
            else if (x > f1 && x <= f2 && f2 > f1) { wt = (f2 - x) / (f2 - f1); }
            sum += pwr[i] * wt;
        }
        mel_e[m] = log(sum + 1e-12);
    }
    for (k = 0u; k < MFCC_DIM; ++k) {
        double acc = 0.0;
        for (m = 0u; m < MEL_BANDS; ++m) {
            acc += mel_e[m] * cos(PI_D * (double)k * ((double)m + 0.5) / (double)MEL_BANDS);
        }
        out_c[k] = acc;
    }
}

static double mfcc_dist(const double a[MFCC_DIM], const double b[MFCC_DIM])
{
    double sum = 0.0;
    uint32_t k;
    for (k = 0u; k < MFCC_DIM; ++k) {
        double d = a[k] - b[k];
        sum += d * d;
    }
    return sqrt(sum);
}

static uint32_t render_preset(fl_core_t *core, uint32_t preset_idx, float *mono, double *out_rms)
{
    float buf_l[BLOCK], buf_r[BLOCK];
    uint32_t pos = 0u, nans = 0u, i;
    double sum_sq = 0.0;

    (void)fl_preset_apply(core, preset_idx);
    fl_core_all_notes_off(core);
    fl_core_note_on(core, 57u, 110u);
    while (pos < RENDER_LEN) {
        uint32_t n = RENDER_LEN - pos;
        if (n > BLOCK) { n = BLOCK; }
        fl_core_process(core, buf_l, buf_r, n);
        for (i = 0u; i < n; ++i) {
            if (!isfinite(buf_l[i]) || !isfinite(buf_r[i])) {
                nans++;
                mono[pos + i] = 0.0f;
            } else {
                float s = 0.5f * (buf_l[i] + buf_r[i]);
                mono[pos + i] = s;
                sum_sq += (double)s * (double)s;
            }
        }
        pos += n;
    }
    fl_core_note_off(core, 57u);
    *out_rms = sqrt(sum_sq / (double)RENDER_LEN);
    return nans;
}

int main(void)
{
    fl_core_config_t cfg = fl_core_default_config((double)SR, BLOCK);
    fl_core_t *core;
    float *mono;
    static double vecs[MAX_ENG * 2u][MFCC_DIM];
    uint32_t eng_count, p_count, e, i, j, pairs = 0u, distinct_pairs = 0u, nans = 0u, silent = 0u;
    double total_dist = 0.0, min_mean_dist;

    fl_engines_attach_config(&cfg);
    core = fl_core_create(&cfg);
    if (core == NULL) {
        return 1;
    }
    mono = (float *)calloc(RENDER_LEN, sizeof(float));
    if (mono == NULL) {
        fl_core_destroy(core);
        return 1;
    }

    eng_count = fl_core_engine_count(core);
    if (eng_count > MAX_ENG) { eng_count = MAX_ENG; }
    p_count = fl_preset_count();
    if (p_count < eng_count * FL_PRESETS_PER_ENGINE) {
        fprintf(stderr, "FAIL: preset count %u below expected %u\n", p_count, eng_count * FL_PRESETS_PER_ENGINE);
        free(mono);
        fl_core_destroy(core);
        return 1;
    }

    for (e = 0u; e < eng_count; ++e) {
        uint32_t idx_a = e * FL_PRESETS_PER_ENGINE;
        uint32_t idx_b = e * FL_PRESETS_PER_ENGINE + 10u;
        double rms_a = 0.0, rms_b = 0.0;
        nans += render_preset(core, idx_a, mono, &rms_a);
        compute_mfcc20(mono, RENDER_LEN, vecs[e * 2u]);
        if (rms_a < 0.001) { silent++; }

        nans += render_preset(core, idx_b, mono, &rms_b);
        compute_mfcc20(mono, RENDER_LEN, vecs[e * 2u + 1u]);
        if (rms_b < 0.001) { silent++; }
    }

    for (i = 0u; i < eng_count * 2u; ++i) {
        for (j = i + 1u; j < eng_count * 2u; ++j) {
            double d = mfcc_dist(vecs[i], vecs[j]);
            total_dist += d;
            if (d > 2.0) { distinct_pairs++; }
            pairs++;
        }
    }
    min_mean_dist = (pairs > 0u) ? (total_dist / (double)pairs) : 0.0;

    free(mono);
    fl_core_destroy(core);

    printf("test_preset_diversity_matrix: engines=%u renders=%u mean_dist=%.2f distinct=%u/%u nans=%u silent=%u\n",
           eng_count, eng_count * 2u, min_mean_dist, distinct_pairs, pairs, nans, silent);
    if (nans > 0u || silent > 0u || min_mean_dist < 4.0) {
        fprintf(stderr, "FAIL: preset diversity gate failed\n");
        return 1;
    }
    printf("test_preset_diversity_matrix: PASS\n");
    return 0;
}
