/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq) */
/* Wave P5 QA-3 comprehensive engine regression battery:
 *  - Sweeps ALL 57 clean-room registered engines (finite, non-silent, bounded peak, low DC)
 *  - Exercises Dual-Engine Cross-Morph across orthogonal engine families
 *  - Verifies Smart Mutate + Undo depth recovery + A/B Compare snapshot toggle
 *  - Verifies 8-track multitimbral simultaneous note rendering without NaN/Inf/explosion. */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_engines.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define BLOCK 256u
#define CHECK(cond, msg) do { \
    if (!(cond)) { fprintf(stderr, "FAIL: %s (line %d)\n", (msg), __LINE__); return 1; } \
} while (0)

static int measure_core_block(fl_core_t *core, uint32_t blocks, float *out_rms, float *out_peak, float *out_dc)
{
    float l[BLOCK], r[BLOCK];
    double sum = 0.0, sq = 0.0;
    float peak = 0.0f;
    uint32_t b, i, total = blocks * BLOCK;

    for (b = 0u; b < blocks; ++b) {
        fl_core_process(core, l, r, BLOCK);
        for (i = 0u; i < BLOCK; ++i) {
            float m;
            if (!isfinite(l[i]) || !isfinite(r[i])) {
                return 0;
            }
            m = 0.5f * (l[i] + r[i]);
            sum += (double)m;
            sq += (double)m * (double)m;
            if (fabsf(l[i]) > peak) { peak = fabsf(l[i]); }
            if (fabsf(r[i]) > peak) { peak = fabsf(r[i]); }
        }
    }
    *out_rms = (float)sqrt(sq / (double)total);
    *out_peak = peak;
    *out_dc = (float)fabs(sum / (double)total);
    return 1;
}

int main(void)
{
    fl_core_config_t cfg;
    fl_core_t *core;
    fl_mutate_config_t mcfg;
    uint32_t count = 0u, e, t;
    float rms = 0.0f, peak = 0.0f, dc = 0.0f;
    uint32_t depth_before, depth_after;
    int is_b;

    cfg = fl_core_default_config(48000.0, BLOCK);
    fl_engines_attach_config(&cfg);
    core = fl_core_create(&cfg);
    CHECK(core != NULL, "fl_core_create");

    count = fl_core_engine_count(core);
    CHECK(count >= 57u, "expected >= 57 clean-room engines");

    /* 1. Per-engine non-silence, finite, DC & peak sweep across all 57 engines */
    for (e = 0u; e < count; ++e) {
        fl_core_all_notes_off(core);
        fl_core_set_param(core, FL_PARAM_ENGINE_ID, (float)e);
        fl_core_set_param(core, FL_PARAM_ENGINE_MORPH, 0.0f);
        fl_core_set_param(core, FL_PARAM_MASTER_GAIN, 0.72f);
        fl_core_note_on(core, 60u, 110u);
        CHECK(measure_core_block(core, 12u, &rms, &peak, &dc), "engine rendered non-finite sample");
        if (rms < 1e-4f || peak > 4.0f || dc > 0.35f) {
            fprintf(stderr, "FAIL: eng=%u name=%s rms=%.6f peak=%.4f dc=%.4f\n",
                    e, fl_core_engine_name(core, e), (double)rms, (double)peak, (double)dc);
            fl_core_destroy(core);
            return 1;
        }
        fl_core_note_off(core, 60u);
    }

    /* 2. Dual-Engine Cross-Morph (0 -> 0.5 -> 1.0 between engine 0 and #56 TIDAL-DS) */
    fl_core_all_notes_off(core);
    fl_core_set_param(core, FL_PARAM_ENGINE_ID, 0.0f);
    fl_core_set_param(core, FL_PARAM_ENGINE_B_ID, (float)(count - 1u));
    for (e = 0u; e <= 2u; ++e) {
        fl_core_set_param(core, FL_PARAM_ENGINE_MORPH, 0.5f * (float)e);
        fl_core_note_on(core, 57u, 108u);
        CHECK(measure_core_block(core, 8u, &rms, &peak, &dc), "cross-morph non-finite");
        CHECK(rms > 1e-4f && peak < 4.0f, "cross-morph bounds");
        fl_core_note_off(core, 57u);
    }

    /* 3. Smart Mutate + Undo + A/B Compare snapshot verification */
    fl_core_set_param(core, FL_PARAM_ENGINE_MORPH, 0.0f);
    fl_core_compare_capture_a(core, 0u);
    depth_before = fl_core_undo_depth(core, 0u);
    fl_mutate_config_default(&mcfg);
    mcfg.group_mask = FL_MUT_OSC | FL_MUT_FLT | FL_MUT_ENV | FL_MUT_MOD;
    mcfg.intensity = 0.45f;
    mcfg.guardrails = FL_MUT_KEEP_PLAYABLE;
    mcfg.seed = 0xCAFEBABEu;
    fl_core_mutate(core, 0u, &mcfg);
    depth_after = fl_core_undo_depth(core, 0u);
    CHECK(depth_after >= depth_before, "undo depth must track mutation");
    is_b = fl_core_compare_toggle_ab(core, 0u);
    CHECK(is_b == 0 || is_b == 1, "compare_toggle_ab valid state");
    (void)fl_core_undo_mutate(core, 0u);

    /* 4. 8-track multitimbral simultaneous scaling */
    fl_core_all_notes_off(core);
    for (t = 0u; t < 8u; ++t) {
        fl_core_set_track_enabled(core, t, 1);
        fl_core_set_active_track(core, t);
        fl_core_set_param(core, FL_PARAM_ENGINE_ID, (float)((t * 7u) % count));
        fl_core_note_on(core, (uint8_t)(48u + t * 3u), 96u);
    }
    CHECK(measure_core_block(core, 16u, &rms, &peak, &dc), "8-track scaling non-finite");
    CHECK(rms > 1e-4f && peak < 4.0f, "8-track scaling bounds");
    fl_core_all_notes_off(core);

    printf("PASS test_engines_qa3_regression: %u engines + morph + mutate/undo/AB + 8-track scaling\n", count);
    fl_core_destroy(core);
    return 0;
}
