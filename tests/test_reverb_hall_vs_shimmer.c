/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed & adapted from V1 test_reverb_hall_vs_shimmer.c by cibernakaq) */
/* Verifies spectral centroid / high-frequency energy separation between FDN8 Hall and Shimmer reverbs. */

#include "fl_v2/fl_fx.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static float hf_energy_ratio(const float *buf, uint32_t n)
{
    double tot = 1e-12, hf = 0.0;
    uint32_t i;
    for (i = 1u; i < n; ++i) {
        float d = buf[i] - buf[i - 1u];
        tot += (double)buf[i] * buf[i];
        hf += (double)d * d;
    }
    return (float)(hf / tot);
}

int main(void)
{
    fl_fdn8_st_t *hall = (fl_fdn8_st_t *)calloc(1u, sizeof(*hall));
    fl_shimmer_st_t *shim = (fl_shimmer_st_t *)calloc(1u, sizeof(*shim));
    float *hl = (float *)calloc(24000u, sizeof(float));
    float *hr = (float *)calloc(24000u, sizeof(float));
    float *sl = (float *)calloc(24000u, sizeof(float));
    float *sr = (float *)calloc(24000u, sizeof(float));
    uint32_t i;
    float rms_h = 0.0f, rms_s = 0.0f, hf_h, hf_s;

    if (!hall || !shim || !hl || !hr || !sl || !sr) {
        free(hall); free(shim); free(hl); free(hr); free(sl); free(sr);
        return 1;
    }
    /* Feed identical 220 Hz sine burst */
    for (i = 0u; i < 4096u; ++i) {
        float env = (float)sin(3.14159265 * (double)i / 4096.0);
        float s = 0.5f * env * (float)sin(2.0 * 3.14159265 * 220.0 * (double)i / 48000.0);
        hl[i] = s; hr[i] = s; sl[i] = s; sr[i] = s;
    }
    for (i = 0u; i < 24000u; i += 256u) {
        uint32_t n = (24000u - i >= 256u) ? 256u : (24000u - i);
        fl_fdn8_process_f32(hall, hl + i, hr + i, n, 48000.0f, 0.80f, 0.35f, 0.25f, 1.0f);
        fl_shimmer_process_f32(shim, sl + i, sr + i, n, 48000.0f, 0.82f, 0.90f, 0.85f, 1.0f);
    }
    for (i = 8192u; i < 24000u; ++i) {
        if (!isfinite(hl[i]) || !isfinite(sl[i])) {
            fprintf(stderr, "FAIL: non-finite tail sample\n");
            free(hall); free(shim); free(hl); free(hr); free(sl); free(sr);
            return 1;
        }
        rms_h += hl[i] * hl[i];
        rms_s += sl[i] * sl[i];
    }
    rms_h = (float)sqrt((double)rms_h / 15808.0);
    rms_s = (float)sqrt((double)rms_s / 15808.0);
    hf_h = hf_energy_ratio(hl + 8192u, 15808u);
    hf_s = hf_energy_ratio(sl + 8192u, 15808u);

    free(hall); free(shim); free(hl); free(hr); free(sl); free(sr);
    if (!(rms_h > 1e-4f && rms_s > 1e-4f)) {
        fprintf(stderr, "FAIL: silent tail hall=%.6f shim=%.6f\n", rms_h, rms_s);
        return 1;
    }
    if (fabsf(hf_s - hf_h) < 1e-3f) {
        fprintf(stderr, "FAIL: hall & shimmer spectrograms indistinguishable (hf_h=%.5f hf_s=%.5f)\n",
                hf_h, hf_s);
        return 1;
    }
    printf("PASS: test_reverb_hall_vs_shimmer (hall_rms=%.4f hf=%.4f | shim_rms=%.4f hf=%.4f)\n",
           rms_h, hf_h, rms_s, hf_s);
    return 0;
}
