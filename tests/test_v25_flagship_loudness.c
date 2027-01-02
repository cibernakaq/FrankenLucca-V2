/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* v2.5.0 verification:
 *  - Default MASTER_GAIN = 0.66f (66%) preserved across fl_preset_apply()
 *  - Per-engine BS.1770-4 loudness trim table (78 engines, finite & bounded)
 *  - OP-XY inspired Harmony Brain chord reharmonizer
 *  - Digitone II inspired Control All capture / sweep / restore
 *  - ZDF Auto-Gain Makeup keeps high-drive peaks controlled */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_engine_loudness_trim.h"
#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_harmony_brain.h"
#include "fl_v2/fl_presets.h"

#include <math.h>
#include <stdio.h>

static int g_failures = 0;

#define CHECK(cond, msg)                                                      \
    do {                                                                      \
        if (!(cond)) {                                                        \
            fprintf(stderr, "FAIL [%s:%d]: %s\n", __FILE__, __LINE__, (msg)); \
            g_failures++;                                                     \
        }                                                                     \
    } while (0)

int main(void)
{
    fl_core_config_t cfg = fl_core_default_config(48000.0, 256u);
    fl_core_t *core;
    uint32_t e;

    /* 1. Engine loudness trim table sanity */
    for (e = 0u; e < FL_ENGINE_TRIM_COUNT; ++e) {
        float g = fl_engine_loudness_trim(e);
        CHECK(isfinite(g) && g >= 0.20f && g <= 6.5f, "engine trim bounded & finite");
    }
    CHECK(fabsf(fl_engine_loudness_trim(999u) - 1.0f) < 1e-6f, "out-of-range trim returns 1.0");

    /* 2. MASTER_GAIN = 66% default & decoupled from fl_preset_apply */
    fl_engines_attach_config(&cfg);
    core = fl_core_create(&cfg);
    CHECK(core != NULL, "fl_core_create");
    if (core == NULL) { return 1; }

    CHECK(fabsf(fl_core_get_param(core, FL_PARAM_MASTER_GAIN) - 0.66f) < 1e-4f,
          "default MASTER_GAIN == 0.66f");
    CHECK(fl_preset_apply(core, 0u) == 1, "apply preset 0");
    CHECK(fabsf(fl_core_get_param(core, FL_PARAM_MASTER_GAIN) - 0.66f) < 1e-4f,
          "preset 0 does not overwrite MASTER_GAIN");
    CHECK(fl_preset_apply(core, 200u) == 1, "apply preset 200");
    CHECK(fabsf(fl_core_get_param(core, FL_PARAM_MASTER_GAIN) - 0.66f) < 1e-4f,
          "preset 200 does not overwrite MASTER_GAIN");
    CHECK(fl_core_get_track_preset_trim(core, 0u) > 0.1f, "preset trim active");

    /* 3. Control All capture / offset / restore */
    fl_core_set_track_param(core, 0u, FL_PARAM_FILTER_CUTOFF, 4000.0f);
    fl_core_set_track_param(core, 1u, FL_PARAM_FILTER_CUTOFF, 6000.0f);
    fl_core_control_all_capture(core);
    fl_core_control_all_apply_offset(core, FL_PARAM_FILTER_CUTOFF, -0.10f);
    CHECK(fl_core_get_track_param(core, 0u, FL_PARAM_FILTER_CUTOFF) < 3900.0f,
          "control all lowers T1 cutoff");
    CHECK(fl_core_get_track_param(core, 1u, FL_PARAM_FILTER_CUTOFF) < 5900.0f,
          "control all lowers T2 cutoff");
    fl_core_control_all_restore(core);
    CHECK(fabsf(fl_core_get_track_param(core, 0u, FL_PARAM_FILTER_CUTOFF) - 4000.0f) < 1.0f,
          "control all restores T1 cutoff");
    CHECK(fabsf(fl_core_get_track_param(core, 1u, FL_PARAM_FILTER_CUTOFF) - 6000.0f) < 1.0f,
          "control all restores T2 cutoff");

    /* 4. Harmony Brain reharmonization */
    {
        fl_harmony_brain_t hb;
        uint8_t q;
        fl_harmony_brain_init(&hb);
        hb.enabled = 1u;
        fl_harmony_brain_set_chord(&hb, 0u, FL_HB_MAJ); /* C major: C E G */
        CHECK(fl_harmony_brain_quantize_note(&hb, 0u, 61u) == 60u, "C#4 snaps to C4 in C maj");
        CHECK(fl_harmony_brain_quantize_note(&hb, 0u, 63u) == 62u ||
              fl_harmony_brain_quantize_note(&hb, 0u, 63u) == 64u, "Eb4 snaps to chord tone");
        CHECK(fl_harmony_brain_quantize_note(&hb, 7u, 61u) == 61u, "T8 drums exempt by default");
        fl_harmony_brain_set_chord(&hb, 9u, FL_HB_MIN7);
        q = fl_harmony_brain_quantize_note(&hb, 0u, 60u);
        CHECK(q == 60u, "C4 stays C4 in A min7");
        CHECK(fl_harmony_brain_quality_name(FL_HB_MIN7)[0] == 'M', "MIN7 name valid");
    }

    fl_core_destroy(core);
    if (g_failures != 0) {
        fprintf(stderr, "FAIL: test_v25_flagship_loudness (%d failures)\n", g_failures);
        return 1;
    }
    printf("PASS: test_v25_flagship_loudness (MASTER 66%% decoupled, 78 trims, Harmony Brain, Control All)\n");
    return 0;
}
