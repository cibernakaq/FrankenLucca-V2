/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq) */
/* 56-engine audio clarity, DC offset, NaN/Inf, peak, and C6 SFDR QA test. */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_engines.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SR          48000u
#define BLOCK       256u
#define RENDER_C4   16384u
#define SFDR_FFT_N  4096u
#define PI_D        3.14159265358979323846
#define TAU_D       (2.0 * PI_D)

static FILE *open_json_out(const char *path)
{
    FILE *fp = NULL;
#ifdef _MSC_VER
    if (fopen_s(&fp, path, "wb") != 0) {
        return NULL;
    }
#else
    fp = fopen(path, "wb");
#endif
    return fp;
}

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

static double compute_sfdr_db(const float *mono, uint32_t total_len)
{
    static double re[SFDR_FFT_N];
    static double im[SFDR_FFT_N];
    uint32_t start = (total_len > SFDR_FFT_N) ? ((total_len - SFDR_FFT_N) / 2u) : 0u;
    uint32_t half = SFDR_FFT_N / 2u;
    uint32_t i, peak_bin = 1u;
    double peak_mag = 1e-18, spur_mag = 1e-18;

    for (i = 0u; i < SFDR_FFT_N; ++i) {
        double t = (double)i / (double)(SFDR_FFT_N - 1u);
        double w = 0.35875 - 0.48829 * cos(TAU_D * t)
                   + 0.14128 * cos(2.0 * TAU_D * t)
                   - 0.01168 * cos(3.0 * TAU_D * t);
        double s = (start + i < total_len) ? (double)mono[start + i] : 0.0;
        re[i] = isfinite(s) ? (s * w) : 0.0;
        im[i] = 0.0;
    }
    radix2_fft(re, im, SFDR_FFT_N);

    for (i = 2u; i < half; ++i) {
        double m = re[i] * re[i] + im[i] * im[i];
        if (m > peak_mag) {
            peak_mag = m;
            peak_bin = i;
        }
    }
    for (i = 2u; i < half; ++i) {
        uint32_t dist = (i > peak_bin) ? (i - peak_bin) : (peak_bin - i);
        if (dist <= 6u) {
            continue;
        }
        {
            double m = re[i] * re[i] + im[i] * im[i];
            if (m > spur_mag) {
                spur_mag = m;
            }
        }
    }
    if (peak_mag <= 1e-15) {
        return 0.0;
    }
    return 10.0 * log10(peak_mag / spur_mag);
}

static void render_note(fl_core_t *core, uint8_t note, float *mono, uint32_t total_frames, uint32_t *out_nans)
{
    float buf_l[BLOCK], buf_r[BLOCK];
    uint32_t pos = 0u, i;
    fl_core_all_notes_off(core);
    fl_core_note_on(core, note, 112u);
    while (pos < total_frames) {
        uint32_t n = total_frames - pos;
        if (n > BLOCK) {
            n = BLOCK;
        }
        fl_core_process(core, buf_l, buf_r, n);
        for (i = 0u; i < n; ++i) {
            float s = 0.5f * (buf_l[i] + buf_r[i]);
            if (!isfinite(buf_l[i]) || !isfinite(buf_r[i])) {
                (*out_nans)++;
                mono[pos + i] = 0.0f;
            } else {
                mono[pos + i] = s;
            }
        }
        pos += n;
    }
    fl_core_note_off(core, note);
}

int main(int argc, char **argv)
{
    const char *json_path = NULL;
    fl_core_config_t cfg;
    fl_core_t *core;
    float *mono;
    uint32_t e, count, failures = 0u;
    FILE *jfp = NULL;
    int i;

    for (i = 1; i + 1 < argc; ++i) {
        if (strcmp(argv[i], "--json") == 0) {
            json_path = argv[i + 1];
            i++;
        }
    }

    cfg = fl_core_default_config((double)SR, BLOCK);
    fl_engines_attach_config(&cfg);
    core = fl_core_create(&cfg);
    if (core == NULL) {
        fprintf(stderr, "FAIL: fl_core_create returned NULL\n");
        return 1;
    }

    mono = (float *)calloc(RENDER_C4, sizeof(float));
    if (mono == NULL) {
        fl_core_destroy(core);
        return 1;
    }

    if (json_path != NULL) {
        jfp = open_json_out(json_path);
        if (jfp == NULL) {
            fprintf(stderr, "FAIL: cannot open JSON output %s\n", json_path);
            free(mono);
            fl_core_destroy(core);
            return 1;
        }
        fprintf(jfp, "{\n  \"sample_rate\": %u,\n  \"engines\": [\n", SR);
    }

    count = fl_core_engine_count(core);
    fl_core_set_param(core, FL_PARAM_MASTER_GAIN, 0.72f);
    fl_core_set_param(core, FL_PARAM_FILTER_ENABLED, 0.0f);
    fl_core_set_param(core, FL_PARAM_FX_TYPE, 0.0f);
    fl_core_set_param(core, FL_PARAM_FX_MIX, 0.0f);

    for (e = 0u; e < count; ++e) {
        const char *name = fl_core_engine_name(core, e);
        uint32_t nans = 0u, k;
        double sum_sq = 0.0, sum = 0.0, peak = 0.0, rms, dc, sfdr_db;

        fl_core_set_param(core, FL_PARAM_ENGINE_ID, (float)e);
        render_note(core, 60u, mono, RENDER_C4, &nans);
        for (k = 0u; k < RENDER_C4; ++k) {
            double v = (double)mono[k];
            double av = fabs(v);
            sum += v;
            sum_sq += v * v;
            if (av > peak) {
                peak = av;
            }
        }
        rms = sqrt(sum_sq / (double)RENDER_C4);
        dc = sum / (double)RENDER_C4;

        render_note(core, 84u, mono, RENDER_C4, &nans);
        sfdr_db = compute_sfdr_db(mono, RENDER_C4);

        if (nans > 0u || rms < 0.002 || fabs(dc) > 0.08 || peak > 1.8) {
            fprintf(stderr, "FAIL: #%u %s nans=%u rms=%.5f dc=%.4f peak=%.3f sfdr=%.1f\n",
                    e, name ? name : "?", nans, rms, dc, peak, sfdr_db);
            failures++;
        }

        if (jfp != NULL) {
            fprintf(jfp,
                    "    {\"id\": %u, \"name\": \"%s\", \"rms_c4\": %.6f, "
                    "\"peak_c4\": %.5f, \"dc_c4\": %.6f, \"sfdr_c6_db\": %.2f, \"nans\": %u}%s\n",
                    e, name ? name : "?", rms, peak, dc, sfdr_db, nans,
                    (e + 1u < count) ? "," : "");
        }
    }

    if (jfp != NULL) {
        fprintf(jfp, "  ]\n}\n");
        fclose(jfp);
    }

    free(mono);
    fl_core_destroy(core);

    if (failures > 0u) {
        fprintf(stderr, "test_engine_clarity_distortion_qa: %u/%u FAILED\n", failures, count);
        return 1;
    }
    printf("test_engine_clarity_distortion_qa: PASS (%u engines verified)\n", count);
    return 0;
}
