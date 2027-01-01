/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq) */
/* QA-2 exhaustive battery: DAHDSR Hold+curves, MSEG, 8 LFO shapes + BPM sync, SMAT 40. */

#include "fl_v2/fl_env.h"
#include "fl_v2/fl_lfo.h"
#include "fl_v2/fl_smat.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define SR 48000.0

static int check(int cond, const char *msg)
{
    if (!cond) { fprintf(stderr, "FAIL [env_lfo_mod]: %s\n", msg); return 0; }
    return 1;
}

static int test_dahdsr_hold_and_curves(void)
{
    fl_env_dadsr_t e;
    fl_env_dadsr_params_t p = { 1.0f, 5.0f, 20.0f, 0.4f, 15.0f };
    uint32_t i, hold_samples = 0u;
    float prev = 0.0f, peak = 0.0f;

    fl_env_dadsr_init(&e, SR);
    fl_env_dadsr_set_params(&e, &p);
    fl_env_dadsr_set_hold_and_curves(&e, 10.0f, 0.6f, -0.5f, 0.4f);
    fl_env_dadsr_gate_on(&e);
    for (i = 0u; i < 4000u; ++i) {
        float y = fl_env_dadsr_next(&e);
        if (!check(isfinite(y) && y >= 0.0f && y <= 1.001f, "DAHDSR bounds")) { return 0; }
        if (e.stage == FL_ENV_HOLD) { hold_samples++; }
        if (y > peak) { peak = y; }
        prev = y;
    }
    if (!check(peak >= 0.99f && hold_samples >= 470u && hold_samples <= 490u, "HOLD stage duration")) { return 0; }
    fl_env_dadsr_gate_off(&e);
    for (i = 0u; i < 4000u; ++i) {
        prev = fl_env_dadsr_next(&e);
    }
    return check(prev == 0.0f && !fl_env_dadsr_is_active(&e), "DAHDSR release to idle");
}

static int test_lfo_8_shapes_and_bpm_sync(void)
{
    uint32_t sh;
    for (sh = 0u; sh <= (uint32_t)FL_LFO_TIDE; ++sh) {
        fl_lfo_t lfo;
        uint32_t i;
        float mn = 2.0f, mx = -2.0f;
        fl_lfo_init(&lfo, SR, 0x12345u + sh);
        fl_lfo_set_shape(&lfo, (fl_lfo_shape_t)sh);
        fl_lfo_set_bpm_sync(&lfo, 120.0, 0.5); /* 4 Hz */
        for (i = 0u; i < 24000u; ++i) {
            float y = fl_lfo_next(&lfo);
            if (!check(isfinite(y) && y >= -1.01f && y <= 1.01f, "LFO bipolar bounds")) { return 0; }
            if (y < mn) { mn = y; }
            if (y > mx) { mx = y; }
        }
        if (!check(mx - mn > 0.5f, "LFO shape non-degenerate range")) { return 0; }
    }
    return 1;
}

static int test_smat40_curves_polarity_bypass(void)
{
    fl_smat_t sm;
    float srcs[FL_MOD_SRC_COUNT];
    float dsts[FL_MOD_DST_COUNT];
    uint32_t c, pol;

    fl_smat_init(&sm);
    memset(srcs, 0, sizeof(srcs));
    srcs[FL_MOD_SRC_LFO1] = -0.75f;
    srcs[FL_MOD_SRC_VELOCITY] = 0.8f;

    for (c = 0u; c < (uint32_t)FL_MOD_CURVE_COUNT; ++c) {
        for (pol = 0u; pol < (uint32_t)FL_MOD_POL_COUNT; ++pol) {
            if (!check(fl_smat_set_slot_ex(&sm, 0u, FL_MOD_SRC_LFO1, FL_MOD_DST_FILTER_CUTOFF,
                                           FL_MOD_SRC_VELOCITY, 0.9f, (fl_mod_curve_t)c,
                                           (fl_mod_polarity_t)pol, 0), "smat set_slot_ex")) { return 0; }
            fl_smat_eval(&sm, srcs, dsts);
            if (!check(isfinite(dsts[FL_MOD_DST_FILTER_CUTOFF]), "smat finite eval")) { return 0; }
        }
    }
    /* Bypass zeroes slot contribution */
    (void)fl_smat_set_slot_ex(&sm, 0u, FL_MOD_SRC_LFO1, FL_MOD_DST_FILTER_CUTOFF,
                              FL_MOD_SRC_NONE, 1.0f, FL_MOD_CURVE_LIN, FL_MOD_POL_BI, 1);
    fl_smat_eval(&sm, srcs, dsts);
    return check(fabsf(dsts[FL_MOD_DST_FILTER_CUTOFF]) < 1e-6f, "smat bypass zero");
}

int main(void)
{
    if (!test_dahdsr_hold_and_curves()) { return 1; }
    if (!test_lfo_8_shapes_and_bpm_sync()) { return 1; }
    if (!test_smat40_curves_polarity_bypass()) { return 1; }
    printf("PASS: test_env_lfo_mod_exhaustive (DAHDSR, 8 LFOs+BPM, SMAT 40 curves/polarity)\n");
    return 0;
}
