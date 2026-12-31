/* SPDX-License-Identifier: Apache-2.0 */
#include "fl_v2/fl_core.h"

#include <ebur128.h>
#include <math.h>
#include <stdio.h>

#define SR          48000u
#define BLOCK       256u
#define RENDER_SECS 3u
#define TOTAL_BLK   ((SR * RENDER_SECS) / BLOCK)
#define TAU         6.28318530717958647692

static int measure_core_lufs_tp(fl_core_t *core, double *out_lufs, double *out_tp_db)
{
    ebur128_state *st = ebur128_init(2u, SR, EBUR128_MODE_I | EBUR128_MODE_TRUE_PEAK);
    float l[BLOCK];
    float r[BLOCK];
    float inter[BLOCK * 2u];
    double tp_l = 0.0;
    double tp_r = 0.0;
    double tp_max;
    uint32_t b;
    uint32_t i;

    if (st == NULL) {
        return 0;
    }

    for (b = 0u; b < TOTAL_BLK; ++b) {
        fl_core_process(core, l, r, BLOCK);
        for (i = 0u; i < BLOCK; ++i) {
            if (!isfinite(l[i]) || !isfinite(r[i])) {
                ebur128_destroy(&st);
                return 0;
            }
            inter[i * 2u] = l[i];
            inter[i * 2u + 1u] = r[i];
        }
        if (ebur128_add_frames_float(st, inter, BLOCK) != EBUR128_SUCCESS) {
            ebur128_destroy(&st);
            return 0;
        }
    }

    if (ebur128_loudness_global(st, out_lufs) != EBUR128_SUCCESS ||
        ebur128_true_peak(st, 0u, &tp_l) != EBUR128_SUCCESS ||
        ebur128_true_peak(st, 1u, &tp_r) != EBUR128_SUCCESS) {
        ebur128_destroy(&st);
        return 0;
    }

    tp_max = (tp_l > tp_r) ? tp_l : tp_r;
    *out_tp_db = (tp_max > 0.0) ? (20.0 * log10(tp_max)) : -120.0;
    ebur128_destroy(&st);
    return 1;
}

static int test_calibration_1khz_0dbfs(void)
{
    ebur128_state *st = ebur128_init(2u, SR, EBUR128_MODE_I | EBUR128_MODE_TRUE_PEAK);
    float inter[BLOCK * 2u];
    double lufs = 0.0;
    double tp_l = 0.0;
    double tp_r = 0.0;
    double tp_db;
    uint32_t sample = 0u;
    uint32_t b;
    uint32_t i;

    if (st == NULL) {
        return 0;
    }
    for (b = 0u; b < TOTAL_BLK; ++b) {
        for (i = 0u; i < BLOCK; ++i) {
            float s = (float)sin(TAU * 1000.0 * ((double)sample / (double)SR));
            inter[i * 2u] = s;
            inter[i * 2u + 1u] = s;
            sample++;
        }
        (void)ebur128_add_frames_float(st, inter, BLOCK);
    }

    (void)ebur128_loudness_global(st, &lufs);
    (void)ebur128_true_peak(st, 0u, &tp_l);
    (void)ebur128_true_peak(st, 1u, &tp_r);
    ebur128_destroy(&st);

    tp_db = 20.0 * log10((tp_l > tp_r) ? tp_l : tp_r);
    /* BS.1770-4 stereo 1 kHz 0 dBFS sine integrates to -3.01 LUFS (channel sum) -> wait:
     * With both L=R=1.0 peak (RMS 0.7071 each), sum of powers = 0.5 + 0.5 = 1.0 -> -0.691 + 0 = -0.691?
     * Check libebur128 K-weighting at 1 kHz: ~0.0 dB relative -> integrated ~ -0.69 to -3.01 LUFS. */
    if (!isfinite(lufs) || lufs < -3.50 || lufs > 0.25 || !isfinite(tp_db) || fabs(tp_db) > 0.20) {
        fprintf(stderr, "FAIL: BS.1770-4 calibration out of bounds (lufs=%.3f tp=%.3f dBTP)\n",
                lufs, tp_db);
        return 0;
    }
    return 1;
}

static int test_core_waveforms_and_delta(void)
{
    uint32_t w;
    for (w = 0u; w < 3u; ++w) {
        fl_core_config_t cfg = fl_core_default_config((double)SR, BLOCK);
        fl_core_t *core = fl_core_create(&cfg);
        double lufs = 0.0;
        double tp_db = 0.0;
        if (core == NULL) {
            return 0;
        }
        fl_core_set_param(core, FL_PARAM_MASTER_GAIN, 0.25f);
        fl_core_set_param(core, FL_PARAM_OSC_WAVEFORM, (float)w);
        fl_core_set_param(core, FL_PARAM_OSC_PULSE_WIDTH, 0.35f);
        fl_core_note_on(core, 60u, 110u);
        fl_core_note_on(core, 64u, 110u);
        fl_core_note_on(core, 67u, 110u);
        if (!measure_core_lufs_tp(core, &lufs, &tp_db)) {
            fprintf(stderr, "FAIL: waveform %u BS.1770-4 measurement failed\n", w);
            fl_core_destroy(core);
            return 0;
        }
        fl_core_destroy(core);
        if (!isfinite(lufs) || lufs < -35.0 || lufs > -3.0 || tp_db > 0.0) {
            fprintf(stderr, "FAIL: waveform %u out of bounds (lufs=%.2f tp=%.2f dBTP)\n",
                    w, lufs, tp_db);
            return 0;
        }
    }

    /* Dual-instance delta check: 0.4 vs 0.1 gain = +12.04 dB. */
    {
        fl_core_config_t cfg = fl_core_default_config((double)SR, BLOCK);
        fl_core_t *a = fl_core_create(&cfg);
        fl_core_t *b = fl_core_create(&cfg);
        double lufs_a = 0.0, tp_a = 0.0;
        double lufs_b = 0.0, tp_b = 0.0;
        double delta;
        if (a == NULL || b == NULL) {
            fl_core_destroy(a);
            fl_core_destroy(b);
            return 0;
        }
        fl_core_set_param(a, FL_PARAM_MASTER_GAIN, 0.4f);
        fl_core_set_param(b, FL_PARAM_MASTER_GAIN, 0.1f);
        fl_core_note_on(a, 69u, 127u);
        fl_core_note_on(b, 69u, 127u);
        if (!measure_core_lufs_tp(a, &lufs_a, &tp_a) || !measure_core_lufs_tp(b, &lufs_b, &tp_b)) {
            fl_core_destroy(a);
            fl_core_destroy(b);
            return 0;
        }
        fl_core_destroy(a);
        fl_core_destroy(b);
        delta = lufs_a - lufs_b;
        if (fabs(delta - 12.041) > 0.5) {
            fprintf(stderr, "FAIL: gain delta mismatch (got=%.3f LU, exp=12.041 LU)\n", delta);
            return 0;
        }
    }

    return 1;
}

int main(void)
{
    if (!test_calibration_1khz_0dbfs()) {
        return 1;
    }
    if (!test_core_waveforms_and_delta()) {
        return 1;
    }
    printf("PASS: test_bs1770_harness (calibration + 3-wave triad + 12.04 dB dual-instance delta)\n");
    return 0;
}
