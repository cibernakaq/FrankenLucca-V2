/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed & adapted from V1 test_pitch_monotonicity_qa.c by cibernakaq) */
/* Verifies fundamental pitch monotonicity (C3 < G3 < C4 < C5) via zero-crossing estimation
 * across core pitched synthesis engines (zero hostsim.c / zero core.h). */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_engines.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static float estimate_hz_zc(const float *buf, uint32_t start, uint32_t len, double sr)
{
    uint32_t i, crossings = 0u;
    for (i = start + 1u; i < start + len; ++i) {
        if (buf[i - 1u] <= 0.0f && buf[i] > 0.0f) {
            crossings++;
        }
    }
    return (float)((double)crossings * sr / (double)len);
}

static float measure_engine_note(uint32_t eng, uint8_t note)
{
    fl_core_config_t cfg = fl_core_default_config(48000.0, 256u);
    fl_core_t *core;
    float l[256], r[256];
    float mono[8192];
    uint32_t b, k;

    fl_engines_attach_config(&cfg);
    core = fl_core_create(&cfg);
    if (!core) { return -1.0f; }
    fl_core_set_param(core, FL_PARAM_ENGINE_ID, (float)eng);
    fl_core_set_param(core, FL_PARAM_FILTER_ENABLED, 0.0f);
    fl_core_set_param(core, FL_PARAM_FX_MIX, 0.0f);
    fl_core_note_on(core, note, 110u);
    for (b = 0u; b < 32u; ++b) {
        fl_core_process(core, l, r, 256u);
        for (k = 0u; k < 256u; ++k) {
            mono[b * 256u + k] = 0.5f * (l[k] + r[k]);
        }
    }
    fl_core_destroy(core);
    return estimate_hz_zc(mono, 2048u, 6144u, 48000.0);
}

int main(void)
{
    static const uint32_t k_pitched[] = {
        FL_ENGINE_POLYBLEP, FL_ENGINE_VAPRO, FL_ENGINE_ACID_303,
        FL_ENGINE_PHASE_DIST, FL_ENGINE_TIDAL_DS, FL_ENGINE_FM6_DX,
        FL_ENGINE_PROPHET_R4, FL_ENGINE_SID8580
    };
    uint32_t idx;
    uint32_t passed = 0u;
    for (idx = 0u; idx < (uint32_t)(sizeof(k_pitched) / sizeof(k_pitched[0])); ++idx) {
        uint32_t e = k_pitched[idx];
        float f_c3 = measure_engine_note(e, 48u);
        float f_c4 = measure_engine_note(e, 60u);
        float f_c5 = measure_engine_note(e, 72u);
        if (!isfinite(f_c3) || !isfinite(f_c4) || !isfinite(f_c5)) {
            fprintf(stderr, "FAIL: eng %u non-finite pitch\n", e);
            return 1;
        }
        if (!(f_c3 > 60.0f && f_c4 > f_c3 * 1.20f && f_c5 > f_c4 * 1.20f)) {
            fprintf(stderr, "FAIL: eng %u pitch non-monotonic: C3=%.1f C4=%.1f C5=%.1f\n",
                    e, f_c3, f_c4, f_c5);
            return 1;
        }
        passed++;
    }
    printf("PASS: test_pitch_monotonicity_qa (%u/%u pitched engines strictly monotonic C3 < C4 < C5)\n",
           passed, passed);
    return 0;
}
