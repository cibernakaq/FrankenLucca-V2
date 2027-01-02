/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed & adapted from V1 test_all_engines_melody_poly_audit.c by cibernakaq) */
/* Polyphonic chord + release cleanliness audit across ALL 79 registered engines (finite, bounded, non-clipping). */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_engines.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    const fl_engine_vtable_t *const *reg = NULL;
    uint32_t count = fl_engines_get_registry(&reg);
    uint32_t e, b, k;
    fl_core_config_t cfg = fl_core_default_config(48000.0, 256u);

    fl_engines_attach_config(&cfg);
    if (count < 79u) {
        fprintf(stderr, "FAIL: expected >= 79 registered engines, got %u\n", count);
        return 1;
    }
    for (e = 0u; e < count; ++e) {
        fl_core_t *core = fl_core_create(&cfg);
        float l[256], r[256], peak = 0.0f;
        uint32_t bad = 0u;
        if (!core) { return 1; }
        fl_core_set_param(core, FL_PARAM_ENGINE_ID, (float)e);
        fl_core_note_on(core, 48u, 100u);
        fl_core_note_on(core, 55u, 96u);
        fl_core_note_on(core, 64u, 92u);
        fl_core_note_on(core, 71u, 88u);
        for (b = 0u; b < 12u; ++b) {
            fl_core_process(core, l, r, 256u);
            for (k = 0u; k < 256u; ++k) {
                float al = fabsf(l[k]), ar = fabsf(r[k]);
                if (!isfinite(l[k]) || !isfinite(r[k])) { bad++; }
                if (al > peak) { peak = al; }
                if (ar > peak) { peak = ar; }
            }
        }
        fl_core_note_off(core, 48u);
        fl_core_note_off(core, 55u);
        fl_core_note_off(core, 64u);
        fl_core_note_off(core, 71u);
        for (b = 0u; b < 4u; ++b) {
            fl_core_process(core, l, r, 256u);
            for (k = 0u; k < 256u; ++k) {
                if (!isfinite(l[k]) || !isfinite(r[k])) { bad++; }
            }
        }
        fl_core_destroy(core);
        if (bad > 0u || peak > 2.5f) {
            fprintf(stderr, "FAIL: engine #%u (%s) bad=%u peak=%.3f\n",
                    e, (reg && reg[e] && reg[e]->name) ? reg[e]->name : "?", bad, peak);
            return 1;
        }
    }
    printf("PASS: test_all_engines_melody_poly_audit (%u/%u engines clean 4-voice poly + release)\n",
           count, count);
    return 0;
}
