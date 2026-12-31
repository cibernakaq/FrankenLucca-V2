/* SPDX-License-Identifier: Apache-2.0 */
#include "fl_v2/fl_core.h"

#include <math.h>
#include <stdio.h>

#define BLOCK_FRAMES 256u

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

int main(void)
{
    fl_core_config_t cfg = fl_core_default_config(48000.0, BLOCK_FRAMES);
    fl_core_t *inst_a = fl_core_create(&cfg);
    fl_core_t *inst_b = fl_core_create(&cfg);
    float a_l[BLOCK_FRAMES], a_r[BLOCK_FRAMES];
    float b_l[BLOCK_FRAMES], b_r[BLOCK_FRAMES];
    float rms_a, rms_b;
    uint32_t k;

    if (inst_a == NULL || inst_b == NULL) {
        fprintf(stderr, "FAIL: fl_core_create returned NULL\n");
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
    fl_core_set_param(inst_a, FL_PARAM_MASTER_GAIN, 0.5f);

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
    if (rms_a <= 0.1f || rms_b <= 0.05f || fabsf(rms_a - rms_b) < 0.05f) {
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

    printf("PASS: test_v2_multi_instance (%s) rms_a=%.5f rms_b=%.5f\n",
           fl_core_version_string(), rms_a, rms_b);
    fl_core_destroy(inst_a);
    fl_core_destroy(inst_b);
    return 0;
}
