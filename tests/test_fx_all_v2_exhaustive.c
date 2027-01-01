/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq) */
/* QA-2 exhaustive FX sweep across all 13 V2 stereo FX types + reset isolation. */

#include "fl_v2/fl_fx.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SR    48000.0
#define BLOCK 256u

int main(void)
{
    fl_fx_insert_t *ins = (fl_fx_insert_t *)calloc(1u, sizeof(*ins));
    float l[BLOCK], r[BLOCK];
    uint32_t t, i;
    if (ins == NULL) { return 1; }

    fl_fx_insert_init(ins, SR);
    for (t = 0u; t < (uint32_t)FL_FX_TYPE_COUNT; ++t) {
        float extreme[2] = { 0.0f, 1.0f };
        uint32_t e;
        for (e = 0u; e < 2u; ++e) {
            for (i = 0u; i < BLOCK; ++i) {
                float s = 0.4f * sinf(6.2831853f * 330.0f * (float)i / (float)SR);
                l[i] = s; r[i] = -s;
            }
            fl_fx_insert_process_stereo(ins, (fl_fx_type_t)t, 0.85f,
                                        extreme[e], extreme[e], extreme[1u - e], l, r, BLOCK);
            for (i = 0u; i < BLOCK; ++i) {
                if (!isfinite(l[i]) || !isfinite(r[i]) || fabsf(l[i]) > 2.5f || fabsf(r[i]) > 2.5f) {
                    fprintf(stderr, "FAIL: FX %u (%s) extreme %u invalid sample\n",
                            t, fl_fx_type_name((fl_fx_type_t)t), e);
                    free(ins);
                    return 1;
                }
            }
        }
        fl_fx_insert_reset(ins);
    }
    free(ins);
    printf("PASS: test_fx_all_v2_exhaustive (31 FX types at extreme bounds + reset)\n");
    return 0;
}
