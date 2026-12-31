/* SPDX-License-Identifier: Apache-2.0 */
/* Unit tests for standalone Zavalishin ZDF filter suite (Sprint 4.1). */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_zdf_filter.h"

#define FL_TEST_PI 3.14159265358979323846

static int g_failures = 0;

#define CHECK(cond, msg)                                                      \
    do {                                                                      \
        if (!(cond)) {                                                        \
            fprintf(stderr, "FAIL [%s:%d]: %s\n", __FILE__, __LINE__, (msg)); \
            g_failures++;                                                     \
        }                                                                     \
    } while (0)

static double measure_sine_gain_db(fl_zdf_mode_t mode, double sr, float fc,
                                   float reso, float morph, double freq_hz)
{
    fl_zdf_filter_t f;
    uint32_t total = (uint32_t)(sr * 0.15);
    uint32_t skip = total / 2u;
    double sq_in = 0.0;
    double sq_out = 0.0;
    uint32_t i;

    fl_zdf_init(&f, sr, mode);
    fl_zdf_set_params(&f, fc, reso, 1.0f, morph);
    for (i = 0u; i < total; ++i) {
        float x = (float)(0.25 * sin(2.0 * FL_TEST_PI * freq_hz * (double)i / sr));
        float y = fl_zdf_process_sample(&f, x);
        if (i >= skip) {
            sq_in += (double)x * (double)x;
            sq_out += (double)y * (double)y;
        }
    }
    return 10.0 * log10((sq_out + 1e-24) / (sq_in + 1e-24));
}

static double measure_dc_gain(fl_zdf_mode_t mode, double sr, float fc, float morph)
{
    fl_zdf_filter_t f;
    uint32_t i;
    float y = 0.0f;
    fl_zdf_init(&f, sr, mode);
    fl_zdf_set_params(&f, fc, 0.0f, 1.0f, morph);
    for (i = 0u; i < 4096u; ++i) {
        y = fl_zdf_process_sample(&f, 0.25f);
    }
    return (double)y / 0.25;
}

static void test_dc_and_frequency_response(void)
{
    static const fl_zdf_mode_t lp_modes[4] = {
        FL_ZDF_SVF_LP, FL_ZDF_LADDER_4P, FL_ZDF_SALLEN_KEY_LP, FL_ZDF_OBERHEIM_SEM
    };
    uint32_t i;
    for (i = 0u; i < 4u; ++i) {
        double dc = measure_dc_gain(lp_modes[i], 48000.0, 500.0f, 0.0f);
        double hf_db = measure_sine_gain_db(lp_modes[i], 48000.0, 500.0f, 0.0f, 0.0f, 8000.0);
        CHECK(fabs(dc - 1.0) < 0.08, "LP DC gain near unity");
        CHECK(hf_db < -18.0, "LP attenuates 8 kHz by > 18 dB at fc=500 Hz");
    }

    CHECK(fabs(measure_dc_gain(FL_ZDF_SVF_HP, 48000.0, 1000.0f, 0.0f)) < 0.06,
          "SVF_HP rejects DC (< -24 dB)");
    CHECK(fabs(measure_dc_gain(FL_ZDF_SALLEN_KEY_HP, 48000.0, 1000.0f, 0.0f)) < 0.06,
          "SALLEN_KEY_HP rejects DC (< -24 dB)");
}

static void test_extreme_sweep_stability(void)
{
    uint32_t m;
    for (m = 0u; m < (uint32_t)FL_ZDF_MODE_COUNT; ++m) {
        fl_zdf_filter_t f;
        uint32_t i;
        int ok = 1;
        fl_zdf_init(&f, 48000.0, (fl_zdf_mode_t)m);
        for (i = 0u; i < 8192u; ++i) {
            float t = (float)(i & 511u) / 511.0f;
            float fc = (i & 512u) ? (20.0f + t * 21000.0f) : (21020.0f - t * 21000.0f);
            float x = (i == 0u) ? 1.0f : (((i & 31u) < 16u) ? 0.8f : -0.8f);
            float y;
            if ((i & 31u) == 0u) {
                fl_zdf_set_params(&f, fc, 0.995f, 6.0f, t);
            }
            y = fl_zdf_process_sample(&f, x);
            if (!isfinite(y) || fabsf(y) >= 8.0f) {
                ok = 0;
            }
        }
        CHECK(ok, "extreme sweep finite and bounded < 8.0");
    }
}

static void test_fs_invariance(void)
{
    double g44 = measure_sine_gain_db(FL_ZDF_SVF_LP, 44100.0, 1000.0f, 0.0f, 0.0f, 1000.0);
    double g48 = measure_sine_gain_db(FL_ZDF_SVF_LP, 48000.0, 1000.0f, 0.0f, 0.0f, 1000.0);
    double g96 = measure_sine_gain_db(FL_ZDF_SVF_LP, 96000.0, 1000.0f, 0.0f, 0.0f, 1000.0);
    CHECK(fabs(g44 - g48) < 0.3, "SVF_LP -3dB invariance 44.1 vs 48 kHz");
    CHECK(fabs(g48 - g96) < 0.3, "SVF_LP -3dB invariance 48 vs 96 kHz");
}

static void test_ladder_self_oscillation(void)
{
    fl_zdf_filter_t f;
    uint32_t i;
    double late_rms = 0.0;
    int all_finite = 1;
    fl_zdf_init(&f, 48000.0, FL_ZDF_LADDER_4P);
    fl_zdf_set_params(&f, 880.0f, 0.995f, 1.0f, 0.0f);
    for (i = 0u; i < 24000u; ++i) {
        float x = (i == 0u) ? 0.5f : 0.0f;
        float y = fl_zdf_process_sample(&f, x);
        if (!isfinite(y) || fabsf(y) > 4.0f) {
            all_finite = 0;
        }
        if (i >= 16000u) {
            late_rms += (double)y * (double)y;
        }
    }
    late_rms = sqrt(late_rms / 8000.0);
    CHECK(all_finite, "ladder self-oscillation finite and bounded");
    CHECK(late_rms > 0.02, "ladder self-oscillation sustained after impulse");
}

static void test_master_zdf_bus_and_tlv(void)
{
    fl_core_config_t cfg = fl_core_default_config(48000.0, 256u);
    fl_core_t *a = fl_core_create(&cfg);
    fl_core_t *b = fl_core_create(&cfg);
    float la[256], ra[256], lb[256], rb[256];
    uint8_t tlv[4096];
    size_t tlv_len;
    double sq_byp = 0.0, sq_lp = 0.0;
    uint32_t blk, i;

    CHECK(a != NULL && b != NULL, "fl_core instances created");
    if (a == NULL || b == NULL) {
        fl_core_destroy(a);
        fl_core_destroy(b);
        return;
    }

    fl_core_set_param(a, FL_PARAM_MASTER_GAIN, 0.5f);
    fl_core_set_param(a, FL_PARAM_OSC_WAVEFORM, 0.0f); /* bright sawtooth */
    fl_core_set_param(a, FL_PARAM_ENV_ATTACK_MS, 1.0f);
    fl_core_set_param(a, FL_PARAM_ENV_SUSTAIN, 1.0f);
    fl_core_set_param(a, FL_PARAM_FILTER_ENABLED, 0.0f);
    fl_core_note_on(a, 72u, 110u);

    fl_core_set_param(b, FL_PARAM_MASTER_GAIN, 0.5f);
    fl_core_set_param(b, FL_PARAM_OSC_WAVEFORM, 0.0f);
    fl_core_set_param(b, FL_PARAM_ENV_ATTACK_MS, 1.0f);
    fl_core_set_param(b, FL_PARAM_ENV_SUSTAIN, 1.0f);
    fl_core_set_param(b, FL_PARAM_FILTER_ENABLED, 1.0f);
    fl_core_set_param(b, FL_PARAM_FILTER_MODE, (float)FL_ZDF_LADDER_4P);
    fl_core_set_param(b, FL_PARAM_FILTER_CUTOFF, 350.0f);
    fl_core_set_param(b, FL_PARAM_FILTER_RESO, 0.25f);
    fl_core_set_param(b, FL_PARAM_FILTER_DRIVE, 1.5f);
    fl_core_set_param(b, FL_PARAM_FILTER_MORPH, 0.4f);
    fl_core_note_on(b, 72u, 110u);

    for (blk = 0u; blk < 16u; ++blk) {
        fl_core_process(a, la, ra, 256u);
        fl_core_process(b, lb, rb, 256u);
        if (blk >= 6u) {
            for (i = 0u; i < 256u; ++i) {
                sq_byp += (double)la[i] * (double)la[i];
                sq_lp += (double)lb[i] * (double)lb[i];
            }
        }
    }
    CHECK(sq_byp > 0.5, "bypassed master bus carries energy");
    CHECK(sq_lp < sq_byp * 0.45, "active master ZDF LP attenuates bright sawtooth");

    tlv_len = fl_core_save_state(b, tlv, sizeof(tlv));
    CHECK(tlv_len > 0u, "TLV save succeeds with ZDF params");
    fl_core_set_param(a, FL_PARAM_FILTER_ENABLED, 0.0f);
    CHECK(fl_core_load_state(a, tlv, tlv_len) == FL_TLV_OK, "TLV load succeeds");
    CHECK(fl_core_get_param(a, FL_PARAM_FILTER_ENABLED) >= 0.5f, "TLV restores ZDF enabled");
    CHECK((int)fl_core_get_param(a, FL_PARAM_FILTER_MODE) == (int)FL_ZDF_LADDER_4P,
          "TLV restores ZDF mode");
    CHECK(fabsf(fl_core_get_param(a, FL_PARAM_FILTER_CUTOFF) - 350.0f) < 0.5f,
          "TLV restores ZDF cutoff");
    CHECK(fabsf(fl_core_get_param(a, FL_PARAM_FILTER_RESO) - 0.25f) < 0.01f,
          "TLV restores ZDF reso");
    CHECK(fabsf(fl_core_get_param(a, FL_PARAM_FILTER_DRIVE) - 1.5f) < 0.01f,
          "TLV restores ZDF drive");
    CHECK(fabsf(fl_core_get_param(a, FL_PARAM_FILTER_MORPH) - 0.4f) < 0.01f,
          "TLV restores ZDF morph");

    fl_core_destroy(a);
    fl_core_destroy(b);
}

int main(void)
{
    test_dc_and_frequency_response();
    test_extreme_sweep_stability();
    test_fs_invariance();
    test_ladder_self_oscillation();
    test_master_zdf_bus_and_tlv();

    if (g_failures != 0) {
        fprintf(stderr, "test_zdf_filters FAILED (%d failure(s))\n", g_failures);
        return 1;
    }
    printf("test_zdf_filters PASS\n");
    return 0;
}
