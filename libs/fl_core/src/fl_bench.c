/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Portable deterministic 32-voice stress benchmark (isolated instance, zero globals). */

#include "fl_v2/fl_bench.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>

static double now_us(void)
{
    return ((double)clock() * 1000000.0) / (double)CLOCKS_PER_SEC;
}

void fl_core_run_stress_bench(uint32_t tier, double sample_rate, fl_bench_result_t *out)
{
    uint32_t blocks = (tier == 0u) ? 32u : ((tier == 1u) ? 64u : 128u);
    uint32_t voices = (tier == 0u) ? 16u : 32u;
    uint32_t nframes = 256u;
    double budget_us = ((double)nframes * 1000000.0) / ((sample_rate > 8000.0) ? sample_rate : 48000.0);
    fl_core_config_t cfg;
    fl_core_t *c;
    float l[256], r[256];
    float *times;
    uint32_t i, j, xruns = 0u;

    if (out == NULL) { return; }
    memset(out, 0, sizeof(*out));
    times = (float *)calloc(blocks, sizeof(float));
    if (times == NULL) { return; }

    cfg = fl_core_default_config((sample_rate > 8000.0) ? sample_rate : 48000.0, nframes);
    c = fl_core_create(&cfg);
    if (c == NULL) { free(times); return; }

    for (i = 0u; i < voices; ++i) {
        fl_core_note_on(c, (uint8_t)(36u + (i % 36u)), 100u);
    }
    for (i = 0u; i < blocks; ++i) {
        double t0 = now_us();
        fl_core_process(c, l, r, nframes);
        times[i] = (float)(now_us() - t0);
        if ((double)times[i] > budget_us) { xruns++; }
    }
    /* Simple insertion sort for p50 / p99 */
    for (i = 1u; i < blocks; ++i) {
        float key = times[i];
        j = i;
        while (j > 0u && times[j - 1u] > key) { times[j] = times[j - 1u]; j--; }
        times[j] = key;
    }
    out->voices_tested = voices;
    out->blocks_rendered = blocks;
    out->xruns = xruns;
    out->p50_us = times[blocks / 2u];
    out->p99_us = times[(blocks * 99u) / 100u];
    out->rt_margin_pct = (float)(100.0 * (1.0 - ((double)out->p99_us / (budget_us > 1.0 ? budget_us : 1.0))));
    if (out->rt_margin_pct < 0.0f) { out->rt_margin_pct = 0.0f; }
    fl_core_destroy(c);
    free(times);
}
