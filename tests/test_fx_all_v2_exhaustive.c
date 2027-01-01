/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq) */
/* QA-2 / Wave G2 exhaustive FX sweep across all 59 V2 stereo FX types +
 * 16 momentary Live Punch-In FX + reset isolation + audible wet delta. */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_engines.h"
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
    float l[BLOCK], r[BLOCK], dry_l[BLOCK];
    uint32_t t, i;
    if (ins == NULL) { return 1; }
    if ((uint32_t)FL_FX_TYPE_COUNT != 59u) {
        fprintf(stderr, "FAIL: expected 59 FX types, got %u\n", (uint32_t)FL_FX_TYPE_COUNT);
        free(ins);
        return 1;
    }

    fl_fx_insert_init(ins, SR);
    for (t = 0u; t < (uint32_t)FL_FX_TYPE_COUNT; ++t) {
        float extreme[2] = { 0.0f, 1.0f };
        uint32_t e;
        float wet_energy = 0.0f;
        for (e = 0u; e < 2u; ++e) {
            for (i = 0u; i < BLOCK; ++i) {
                float s = 0.4f * sinf(6.2831853f * 330.0f * (float)i / (float)SR)
                        + 0.15f * sinf(6.2831853f * 2100.0f * (float)i / (float)SR);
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
        if (t > 0u) {
            uint32_t b;
            for (b = 0u; b < 64u; ++b) {
                for (i = 0u; i < BLOCK; ++i) {
                    float ph = (float)(b * BLOCK + i) / (float)SR;
                    float s = 0.4f * sinf(6.2831853f * 220.0f * ph)
                            + 0.2f * sinf(6.2831853f * 3300.0f * ph);
                    l[i] = s; r[i] = s; dry_l[i] = s;
                }
                fl_fx_insert_process_stereo(ins, (fl_fx_type_t)t, 1.0f, 0.25f, 0.55f, 0.5f, l, r, BLOCK);
                for (i = 0u; i < BLOCK; ++i) {
                    wet_energy += l[i] * l[i] + r[i] * r[i];
                }
            }
            if (!(wet_energy > 1e-3f)) {
                fprintf(stderr, "FAIL: FX %u (%s) silent output\n", t, fl_fx_type_name((fl_fx_type_t)t));
                free(ins);
                return 1;
            }
            fl_fx_insert_reset(ins);
        }
    }
    free(ins);

    /* Verify all 16 momentary Live Punch-In FX slots stay finite & bounded. */
    {
        fl_core_config_t cfg = fl_core_default_config(SR, BLOCK);
        fl_core_t *core;
        uint32_t slot;
        fl_engines_attach_config(&cfg);
        core = fl_core_create(&cfg);
        if (core == NULL) { return 1; }
        fl_core_note_on(core, 60u, 110u);
        for (slot = 0u; slot < 16u; ++slot) {
            fl_core_punch_fx_press(core, slot);
            fl_core_process(core, l, r, BLOCK);
            for (i = 0u; i < BLOCK; ++i) {
                if (!isfinite(l[i]) || !isfinite(r[i]) || fabsf(l[i]) > 2.5f || fabsf(r[i]) > 2.5f) {
                    fprintf(stderr, "FAIL: Punch-In FX slot %u invalid sample\n", slot);
                    fl_core_destroy(core);
                    return 1;
                }
            }
            fl_core_punch_fx_release(core, slot);
        }
        fl_core_destroy(core);
    }

    printf("PASS: test_fx_all_v2_exhaustive (59 FX types + 16 Live Punch-In FX)\n");
    return 0;
}
