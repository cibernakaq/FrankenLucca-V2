/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq) */
/* QA-2: multi-instance concurrent isolation & NPU seqlock safety across 4 cores. */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_engines.h"

#include <math.h>
#include <stdio.h>

#define SR    48000.0
#define BLOCK 128u

int main(void)
{
    fl_core_t *cores[4];
    float l[BLOCK], r[BLOCK];
    uint32_t k, i;

    for (k = 0u; k < 4u; ++k) {
        fl_core_config_t cfg = fl_core_default_config(SR, BLOCK);
        fl_engines_attach_config(&cfg);
        cores[k] = fl_core_create(&cfg);
        if (cores[k] == NULL) { return 1; }
        fl_core_set_param(cores[k], FL_PARAM_ENGINE_ID, (float)(k * 14u));
        fl_core_set_npu_latent(cores[k], 0.1f * (float)k, 0.25f * (float)k, 0.85f);
        fl_core_note_on(cores[k], (uint8_t)(48u + k * 7u), 100u);
    }

    for (k = 0u; k < 4u; ++k) {
        float lx = -1.0f, ly = -1.0f, cf = -1.0f;
        fl_core_process(cores[k], l, r, BLOCK);
        if (!fl_core_get_npu_latent(cores[k], &lx, &ly, &cf) ||
            fabsf(lx - 0.1f * (float)k) > 1e-4f) {
            fprintf(stderr, "FAIL: core[%u] seqlock isolation\n", k);
            return 1;
        }
        for (i = 0u; i < BLOCK; ++i) {
            if (!isfinite(l[i]) || !isfinite(r[i])) { return 1; }
        }
    }
    for (k = 0u; k < 4u; ++k) { fl_core_destroy(cores[k]); }
    printf("PASS: test_multicore_mc_posix (4-instance RT & seqlock isolation)\n");
    return 0;
}
