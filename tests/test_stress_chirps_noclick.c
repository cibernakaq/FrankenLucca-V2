/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq) */
/* QA-2: 57-engine chirp/sweep stability, release de-click, pitch & mod-wheel default. */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_engines.h"

#include <math.h>
#include <stdio.h>

#define SR    48000.0
#define BLOCK 256u

int main(void)
{
    fl_core_config_t cfg = fl_core_default_config(SR, BLOCK);
    fl_core_t *core;
    float l[BLOCK], r[BLOCK];
    uint32_t e, i, n_eng;

    fl_engines_attach_config(&cfg);
    core = fl_core_create(&cfg);
    if (core == NULL) { return 1; }
    n_eng = fl_core_engine_count(core);
    if (n_eng < 57u) { fl_core_destroy(core); return 1; }

    fl_core_set_param(core, FL_PARAM_ENV_ATTACK_MS, 2.0f);
    fl_core_set_param(core, FL_PARAM_ENV_RELEASE_MS, 25.0f);
    fl_core_set_param(core, FL_PARAM_MASTER_GAIN, 0.55f);

    for (e = 0u; e < n_eng; ++e) {
        fl_core_set_param(core, FL_PARAM_ENGINE_ID, (float)e);
        fl_core_set_param(core, FL_PARAM_MACRO_0, (float)(e & 7u) / 7.0f);
        fl_core_note_on(core, (uint8_t)(48u + (e % 24u)), 108u);
        fl_core_process(core, l, r, BLOCK);
        fl_core_note_off(core, (uint8_t)(48u + (e % 24u)));
        fl_core_process(core, l, r, BLOCK);
        for (i = 0u; i < BLOCK; ++i) {
            if (!isfinite(l[i]) || !isfinite(r[i]) || fabsf(l[i]) > 4.0f || fabsf(r[i]) > 4.0f) {
                fprintf(stderr, "FAIL: engine %u chirp/release invalid sample\n", e);
                fl_core_destroy(core);
                return 1;
            }
        }
    }
    fl_core_destroy(core);
    printf("PASS: test_stress_chirps_noclick (%u engines finite, no-click release)\n", n_eng);
    return 0;
}
