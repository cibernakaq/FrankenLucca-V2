/* SPDX-License-Identifier: Apache-2.0 */
#include "fl_v2/fl_core.h"

#include <math.h>
#include <stdio.h>

#define BLOCK_FRAMES 256u

typedef struct test_log_ctx {
    uint32_t msg_count;
    int      last_level;
} test_log_ctx_t;

static void test_log_cb(void *ctx, int level, const char *msg)
{
    test_log_ctx_t *lc = (test_log_ctx_t *)ctx;
    if (lc != NULL && msg != NULL) {
        lc->msg_count++;
        lc->last_level = level;
    }
}

static float compute_rms(const float *buf, uint32_t frames)
{
    double sum_sq = 0.0;
    uint32_t i;
    for (i = 0u; i < frames; ++i) {
        if (!isfinite(buf[i])) {
            return -1.0f;
        }
        sum_sq += (double)buf[i] * (double)buf[i];
    }
    return (float)sqrt(sum_sq / (double)frames);
}

static float compute_mean(const float *buf, uint32_t frames)
{
    double sum = 0.0;
    uint32_t i;
    for (i = 0u; i < frames; ++i) {
        sum += (double)buf[i];
    }
    return (float)(sum / (double)frames);
}

static int verify_param_descriptors(void)
{
    uint32_t count = fl_param_count();
    uint32_t i;

    if (count != (uint32_t)FL_PARAM_COUNT) {
        fprintf(stderr, "FAIL: fl_param_count mismatch (%u != %u)\n", count, (uint32_t)FL_PARAM_COUNT);
        return 0;
    }
    if (fl_param_get_desc(FL_PARAM_COUNT) != NULL) {
        fprintf(stderr, "FAIL: out-of-range descriptor should be NULL\n");
        return 0;
    }

    for (i = 0u; i < count; ++i) {
        const fl_param_desc_t *d = fl_param_get_desc((fl_param_id_t)i);
        float norm_def;
        float roundtrip;
        if (d == NULL || d->name == NULL || d->unit == NULL || d->min_val >= d->max_val) {
            fprintf(stderr, "FAIL: invalid descriptor at index %u\n", i);
            return 0;
        }
        if (fl_param_sanitize(d->id, NAN) != d->safe_nan_val) {
            fprintf(stderr, "FAIL: NaN sanitize mismatch for %s\n", d->name);
            return 0;
        }
        if (fl_param_sanitize(d->id, INFINITY) != d->safe_nan_val) {
            fprintf(stderr, "FAIL: +Inf sanitize mismatch for %s\n", d->name);
            return 0;
        }
        if (fl_param_sanitize(d->id, -INFINITY) != d->safe_nan_val) {
            fprintf(stderr, "FAIL: -Inf sanitize mismatch for %s\n", d->name);
            return 0;
        }
        norm_def = fl_param_to_normalized(d->id, d->default_val);
        roundtrip = fl_param_from_normalized(d->id, norm_def);
        if (norm_def < 0.0f || norm_def > 1.0f || fabsf(roundtrip - d->default_val) > 1.0e-4f) {
            fprintf(stderr, "FAIL: normalize roundtrip failed for %s (norm=%f rt=%f def=%f)\n",
                    d->name, norm_def, roundtrip, d->default_val);
            return 0;
        }
    }

    /* Stepped parameter rounding check. */
    if (fl_param_sanitize(FL_PARAM_OSC_WAVEFORM, 1.4f) != 1.0f ||
        fl_param_sanitize(FL_PARAM_OSC_WAVEFORM, 1.6f) != 2.0f ||
        fl_param_sanitize(FL_PARAM_OSC_WAVEFORM, 9.0f) != 2.0f) {
        fprintf(stderr, "FAIL: stepped waveform sanitize failed\n");
        return 0;
    }

    return 1;
}

int main(void)
{
    test_log_ctx_t log_a = {0u, -1};
    test_log_ctx_t log_b = {0u, -1};
    fl_core_config_t cfg_a = fl_core_default_config(48000.0, BLOCK_FRAMES);
    fl_core_config_t cfg_b = fl_core_default_config(48000.0, BLOCK_FRAMES);
    fl_core_t *inst_a = NULL;
    fl_core_t *inst_b = NULL;
    float a_l[BLOCK_FRAMES], a_r[BLOCK_FRAMES];
    float b_l[BLOCK_FRAMES], b_r[BLOCK_FRAMES];
    float rms_a, rms_b;
    uint32_t k;

    if (!verify_param_descriptors()) {
        return 1;
    }

    cfg_a.hal.log.ctx = &log_a;
    cfg_a.hal.log.log_msg = test_log_cb;
    cfg_b.hal.log.ctx = &log_b;
    cfg_b.hal.log.log_msg = test_log_cb;

    inst_a = fl_core_create(&cfg_a);
    inst_b = fl_core_create(&cfg_b);

    if (inst_a == NULL || inst_b == NULL) {
        fprintf(stderr, "FAIL: fl_core_create returned NULL\n");
        fl_core_destroy(inst_a);
        fl_core_destroy(inst_b);
        return 1;
    }

    if (log_a.msg_count != 1u || log_b.msg_count != 1u ||
        log_a.last_level != (int)FL_LOG_INFO || log_b.last_level != (int)FL_LOG_INFO) {
        fprintf(stderr, "FAIL: per-instance HAL log callback mismatch (a=%u b=%u)\n",
                log_a.msg_count, log_b.msg_count);
        fl_core_destroy(inst_a);
        fl_core_destroy(inst_b);
        return 1;
    }

    /* Invalid sample rate guard. */
    {
        fl_core_config_t bad = fl_core_default_config(100.0, BLOCK_FRAMES);
        if (fl_core_create(&bad) != NULL) {
            fprintf(stderr, "FAIL: invalid sample rate should return NULL\n");
            fl_core_destroy(inst_a);
            fl_core_destroy(inst_b);
            return 1;
        }
    }

    /* Parameter clamping and isolation. */
    fl_core_set_param(inst_a, FL_PARAM_MASTER_GAIN, 0.5f);
    fl_core_set_param(inst_b, FL_PARAM_MASTER_GAIN, 0.25f);
    if (fabsf(fl_core_get_param(inst_a, FL_PARAM_MASTER_GAIN) - 0.5f) > 1.0e-6f ||
        fabsf(fl_core_get_param(inst_b, FL_PARAM_MASTER_GAIN) - 0.25f) > 1.0e-6f) {
        fprintf(stderr, "FAIL: parameter isolation mismatch\n");
        fl_core_destroy(inst_a);
        fl_core_destroy(inst_b);
        return 1;
    }

    fl_core_set_param(inst_a, FL_PARAM_MASTER_GAIN, 9.0f);
    if (fabsf(fl_core_get_param(inst_a, FL_PARAM_MASTER_GAIN) - 1.0f) > 1.0e-6f) {
        fprintf(stderr, "FAIL: master gain upper clamp failed\n");
        fl_core_destroy(inst_a);
        fl_core_destroy(inst_b);
        return 1;
    }
    fl_core_set_param(inst_a, FL_PARAM_MASTER_GAIN, NAN);
    if (fl_core_get_param(inst_a, FL_PARAM_MASTER_GAIN) != 0.0f) {
        fprintf(stderr, "FAIL: NaN parameter clamp failed\n");
        fl_core_destroy(inst_a);
        fl_core_destroy(inst_b);
        return 1;
    }

    /* Configure distinct waveforms: A = PolyBLEP Saw, B = Sine. */
    fl_core_set_param(inst_a, FL_PARAM_MASTER_GAIN, 0.5f);
    fl_core_set_param(inst_a, FL_PARAM_OSC_WAVEFORM, 1.0f);
    fl_core_set_param(inst_b, FL_PARAM_OSC_WAVEFORM, 0.0f);
    fl_core_set_param(inst_b, FL_PARAM_OSC_DETUNE_CENTS, 12.0f);

    /* Trigger distinct notes on independent instances (C4 vs A4). */
    fl_core_note_on(inst_a, 60u, 127u);
    fl_core_note_on(inst_b, 69u, 127u);

    /* Warm up past 2 ms smoothing ramp. */
    for (k = 0u; k < 4u; ++k) {
        fl_core_process(inst_a, a_l, a_r, BLOCK_FRAMES);
        fl_core_process(inst_b, b_l, b_r, BLOCK_FRAMES);
    }

    rms_a = compute_rms(a_l, BLOCK_FRAMES);
    rms_b = compute_rms(b_l, BLOCK_FRAMES);
    if (rms_a <= 0.10f || rms_b <= 0.05f || fabsf(rms_a - rms_b) < 0.05f) {
        fprintf(stderr, "FAIL: unexpected RMS values (a=%f, b=%f)\n", rms_a, rms_b);
        fl_core_destroy(inst_a);
        fl_core_destroy(inst_b);
        return 1;
    }

    /* Release instance A; instance B must remain unaffected (zero cross-talk). */
    fl_core_note_off(inst_a, 60u);
    for (k = 0u; k < 20u; ++k) {
        fl_core_process(inst_a, a_l, a_r, BLOCK_FRAMES);
        fl_core_process(inst_b, b_l, b_r, BLOCK_FRAMES);
    }

    rms_a = compute_rms(a_l, BLOCK_FRAMES);
    rms_b = compute_rms(b_l, BLOCK_FRAMES);
    if (rms_a > 0.005f || rms_b < 0.10f) {
        fprintf(stderr, "FAIL: cross-talk detected after note_off(A) (a=%f, b=%f)\n", rms_a, rms_b);
        fl_core_destroy(inst_a);
        fl_core_destroy(inst_b);
        return 1;
    }

    /* Verify asymmetric PolyBLEP Pulse (PW = 0.25) keeps near-zero DC offset. */
    {
        enum { PULSE_FRAMES = 4800u };
        float p_l[PULSE_FRAMES];
        float p_r[PULSE_FRAMES];
        float mean_dc;

        fl_core_set_param(inst_a, FL_PARAM_OSC_WAVEFORM, 2.0f);
        fl_core_set_param(inst_a, FL_PARAM_OSC_PULSE_WIDTH, 0.25f);
        fl_core_set_param(inst_a, FL_PARAM_ENV_SMOOTH_MS, 0.5f);
        fl_core_note_on(inst_a, 69u, 127u); /* 440 Hz -> ~44 full cycles in 4800 samples */

        for (k = 0u; k < 4u; ++k) {
            fl_core_process(inst_a, a_l, a_r, BLOCK_FRAMES);
        }
        fl_core_process(inst_a, p_l, p_r, PULSE_FRAMES);
        mean_dc = compute_mean(p_l, PULSE_FRAMES);
        if (!isfinite(mean_dc) || fabsf(mean_dc) > 0.05f) {
            fprintf(stderr, "FAIL: PolyBLEP Pulse DC offset too high (mean=%f)\n", mean_dc);
            fl_core_destroy(inst_a);
            fl_core_destroy(inst_b);
            return 1;
        }
    }

    if (fl_core_get_dropped_events(inst_a) != 0u || fl_core_get_dropped_events(inst_b) != 0u) {
        fprintf(stderr, "FAIL: unexpected dropped events\n");
        fl_core_destroy(inst_a);
        fl_core_destroy(inst_b);
        return 1;
    }

    printf("PASS: test_v2_multi_instance (%s) rms_a=%.5f rms_b=%.5f\n",
           fl_core_version_string(), rms_a, rms_b);
    fl_core_destroy(inst_a);
    fl_core_destroy(inst_b);
    return 0;
}
