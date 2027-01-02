/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq) */
/* Portable C11 real-time CPU% benchmark across all 56 synthesis engines (4 voices). */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_engines.h"

#include <stdio.h>
#include <time.h>

#define SR          48000u
#define BLOCK       256u
#define NUM_BLOCKS  128u
#define BUDGET_PCT  35.0

static double now_sec(void)
{
    struct timespec ts;
    (void)timespec_get(&ts, TIME_UTC);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

int main(void)
{
    fl_core_config_t cfg = fl_core_default_config((double)SR, BLOCK);
    fl_core_t *core;
    float buf_l[BLOCK], buf_r[BLOCK];
    uint32_t e, count, over_budget = 0u;
    double audio_dur = ((double)BLOCK * (double)NUM_BLOCKS) / (double)SR;
    double worst_pct = 0.0;
    const char *worst_name = "?";

    fl_engines_attach_config(&cfg);
    core = fl_core_create(&cfg);
    if (core == NULL) {
        fprintf(stderr, "FAIL: fl_core_create returned NULL\n");
        return 1;
    }

    count = fl_core_engine_count(core);
    fl_core_set_param(core, FL_PARAM_MASTER_GAIN, 0.65f);
    fl_core_set_param(core, FL_PARAM_FILTER_ENABLED, 0.0f);
    fl_core_set_param(core, FL_PARAM_FX_TYPE, 0.0f);

    for (e = 0u; e < count; ++e) {
        const char *name = fl_core_engine_name(core, e);
        uint32_t b;
        double t0, dt, cpu_pct;

        fl_core_all_notes_off(core);
        fl_core_set_param(core, FL_PARAM_ENGINE_ID, (float)e);
        fl_core_note_on(core, 48u, 110u);
        fl_core_note_on(core, 52u, 110u);
        fl_core_note_on(core, 55u, 110u);
        fl_core_note_on(core, 60u, 110u);
        /* Warm up 2 blocks before timing. */
        fl_core_process(core, buf_l, buf_r, BLOCK);
        fl_core_process(core, buf_l, buf_r, BLOCK);

        /* Run 2 timed passes and keep the minimum to avoid CI hypervisor jitter. */
        cpu_pct = 1e9;
        {
            uint32_t pass;
            for (pass = 0u; pass < 2u; ++pass) {
                double pct_p;
                t0 = now_sec();
                for (b = 0u; b < NUM_BLOCKS; ++b) {
                    fl_core_process(core, buf_l, buf_r, BLOCK);
                }
                dt = now_sec() - t0;
                pct_p = (dt / audio_dur) * 100.0;
                if (pct_p < cpu_pct) { cpu_pct = pct_p; }
            }
        }

        if (cpu_pct > worst_pct) {
            worst_pct = cpu_pct;
            worst_name = name ? name : "?";
        }
        if (cpu_pct > BUDGET_PCT) {
            fprintf(stderr, "OVER BUDGET: #%u %s = %.2f%% RT\n", e, name ? name : "?", cpu_pct);
            over_budget++;
        }
    }

    fl_core_destroy(core);
    printf("test_dsp_cpu_bench: engines=%u worst=%s (%.2f%% RT) budget=%.1f%%\n",
           count, worst_name, worst_pct, BUDGET_PCT);
    if (over_budget > 0u) {
        fprintf(stderr, "test_dsp_cpu_bench: %u engine(s) exceeded RT budget\n", over_budget);
        return 1;
    }
    printf("test_dsp_cpu_bench: PASS\n");
    return 0;
}
