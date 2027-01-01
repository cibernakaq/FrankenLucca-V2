/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq) */
/* QA-2 vocal/formant battery: VOX PRO (#9), LYRIC-VOX (#32), LPC-BEND (#33), VOSIM-FOF (#46). */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_engines.h"

#include <math.h>
#include <stdio.h>

#define SR    48000.0
#define BLOCK 256u

int main(void)
{
    static const uint32_t k_vox_ids[4] = { 9u, 32u, 33u, 46u };
    fl_core_config_t cfg = fl_core_default_config(SR, BLOCK);
    fl_core_t *core;
    float l[BLOCK], r[BLOCK];
    uint32_t v, b, i;

    fl_engines_attach_config(&cfg);
    core = fl_core_create(&cfg);
    if (core == NULL) { return 1; }
    fl_core_set_param(core, FL_PARAM_MASTER_GAIN, 0.75f);
    fl_core_set_param(core, FL_PARAM_ENV_ATTACK_MS, 2.0f);

    for (v = 0u; v < 4u; ++v) {
        double sq = 0.0;
        fl_core_set_param(core, FL_PARAM_ENGINE_ID, (float)k_vox_ids[v]);
        fl_core_set_param(core, FL_PARAM_MACRO_0, 0.25f);
        fl_core_set_param(core, FL_PARAM_MACRO_4, 0.55f);
        fl_core_note_on(core, 57u, 112u);
        for (b = 0u; b < 8u; ++b) {
            fl_core_process(core, l, r, BLOCK);
            for (i = 0u; i < BLOCK; ++i) {
                if (!isfinite(l[i]) || !isfinite(r[i])) {
                    fl_core_destroy(core);
                    return 1;
                }
                sq += (double)l[i] * l[i] + (double)r[i] * r[i];
            }
        }
        fl_core_note_off(core, 57u);
        if (sqrt(sq / (double)(8u * BLOCK * 2u)) < 1e-4) {
            fprintf(stderr, "FAIL: speech engine %u silent\n", k_vox_ids[v]);
            fl_core_destroy(core);
            return 1;
        }
    }
    fl_core_destroy(core);
    printf("PASS: test_speech_engine_qa (VOX PRO, LYRIC-VOX 6-formant, LPC-BEND, VOSIM-FOF)\n");
    return 0;
}
