/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Regression gate for #9 VOX PRO clarity (incl. #183 VX Soprano Soloist) & vocal banks. */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_presets.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define BLOCK_FRAMES 256u
#define RENDER_BLOCKS 64u
#define SAMPLE_RATE 48000.0

static int audit_preset(fl_core_t *core, uint32_t idx, uint8_t note, int strict_clean)
{
    const fl_preset_t *p = fl_preset_get(idx);
    float buf_l[BLOCK_FRAMES], buf_r[BLOCK_FRAMES];
    double sum_sq = 0.0, sum_l = 0.0;
    float peak = 0.0f;
    uint32_t clipped = 0u, total = 0u, b, i;
    int bad_num = 0;

    if (p == NULL) {
        return 1;
    }
    if (fl_preset_apply(core, idx) <= 0) {
        fprintf(stderr, "FAIL: preset %u (%s) apply failed\n", idx, p->name);
        return 1;
    }
    fl_core_all_notes_off(core);
    fl_core_note_on(core, note, 102u);

    for (b = 0u; b < RENDER_BLOCKS; ++b) {
        if (b == 18u) {
            fl_core_note_off(core, note);
        }
        fl_core_process(core, buf_l, buf_r, BLOCK_FRAMES);
        for (i = 0u; i < BLOCK_FRAMES; ++i) {
            float l = buf_l[i], r = buf_r[i];
            if (!isfinite(l) || !isfinite(r)) {
                bad_num = 1;
                l = 0.0f;
                r = 0.0f;
            }
            {
                float al = fabsf(l), ar = fabsf(r);
                float am = (al > ar) ? al : ar;
                if (am > peak) { peak = am; }
                if (am > 0.88f) { clipped++; }
            }
            sum_sq += 0.5 * ((double)l * (double)l + (double)r * (double)r);
            sum_l += (double)l;
            total++;
        }
    }
    fl_core_all_notes_off(core);
    {
        double rms = sqrt(sum_sq / (double)(total ? total : 1u));
        double dc = fabs(sum_l / (double)(total ? total : 1u));
        double clip_pct = 100.0 * (double)clipped / (double)(total ? total : 1u);
        int fail = 0;
        if (bad_num) { fail = 1; }
        if (rms < 0.008) { fail = 1; }
        if (dc >= (strict_clean ? 0.02 : 0.03)) { fail = 1; }
        if (strict_clean && (peak >= 0.92f || clip_pct >= 0.5)) { fail = 1; }
        if (fail) {
            fprintf(stderr, "FAIL: [%u] %s (eng=%u) rms=%.4f peak=%.4f dc=%.4f clip=%.2f%% bad=%d\n",
                    idx, p->name, (unsigned)p->engine_id, rms, (double)peak, dc, clip_pct, bad_num);
            return 1;
        }
        if (idx == 183u || (strict_clean && p->engine_id == 9u)) {
            printf("  OK [%u] %-22s rms=%.4f peak=%.4f dc=%.4f clip=%.2f%%\n",
                   idx, p->name, rms, (double)peak, dc, clip_pct);
        }
    }
    return 0;
}

int main(void)
{
    fl_core_config_t cfg = fl_core_default_config(SAMPLE_RATE, BLOCK_FRAMES);
    fl_core_t *core;
    uint32_t i, n_presets = fl_preset_count();
    int failures = 0;
    uint32_t checked = 0u;

    fl_engines_attach_config(&cfg);
    core = fl_core_create(&cfg);
    if (core == NULL) {
        fprintf(stderr, "FAIL: fl_core_create\n");
        return 1;
    }
    fl_core_set_param(core, FL_PARAM_MASTER_GAIN, 0.66f);

    printf("Testing VOX PRO (#180..#199) clarity & vocal banks...\n");
    for (i = 0u; i < n_presets; ++i) {
        const fl_preset_t *p = fl_preset_get(i);
        if (p == NULL) { continue; }
        if (p->engine_id == 9u) {
            uint8_t note = (i == 183u || i == 194u) ? 72u : ((i == 180u || i == 181u) ? 45u : 60u);
            int strict = (i != 191u && i != 192u && i != 195u && i != 197u);
            failures += audit_preset(core, i, note, strict);
            checked++;
        } else if (p->engine_id == 32u || p->engine_id == 73u) {
            failures += audit_preset(core, i, 60u, 0);
            checked++;
        }
    }

    fl_core_destroy(core);
    if (failures > 0 || checked < 20u) {
        fprintf(stderr, "FAIL: test_voxpro_clarity (%d failures, %u checked)\n", failures, checked);
        return 1;
    }
    printf("PASS: test_voxpro_clarity (%u vocal presets verified, 0 failures)\n", checked);
    return 0;
}
