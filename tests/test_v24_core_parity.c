/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Unit tests for v2.4.0 Wave 4: SMAT 32x64, MICRO 77 + .kbm, #59 914FB,
 * #60 MB-SPLT (61 FX), FLAV_LOCK, FL-SCRIPT, and SYNTH-DSL VM. */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_flav_lock.h"
#include "fl_v2/fl_fx.h"
#include "fl_v2/fl_script.h"
#include "fl_v2/fl_smat.h"
#include "fl_v2/fl_synth_dsl.h"
#include "fl_v2/fl_tuning_micro77.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr)                                                                  \
    do {                                                                             \
        if (!(expr)) {                                                               \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr);         \
            exit(1);                                                                 \
        }                                                                            \
    } while (0)

int main(void)
{
    /* 1. SMAT 33x64 bounds & routing check (incl. v2.6.0 FL_MOD_SRC_VOICE_ID) */
    CHECK(FL_MOD_SRC_COUNT == 35u);
    CHECK(FL_MOD_DST_COUNT == 64u);
    {
        fl_smat_t sm;
        float srcs[FL_MOD_SRC_COUNT], dsts[FL_MOD_DST_COUNT];
        fl_smat_init(&sm);
        memset(srcs, 0, sizeof(srcs));
        srcs[FL_MOD_SRC_CHAOS] = 0.8f;
        CHECK(fl_smat_set_slot(&sm, 39u, FL_MOD_SRC_CHAOS, FL_MOD_DST_MASTER_GAIN, FL_MOD_SRC_NONE, 0.5f) == 1);
        fl_smat_eval(&sm, srcs, dsts);
        CHECK(fabsf(dsts[FL_MOD_DST_MASTER_GAIN] - 0.4f) < 1e-4f);
    }

    /* 2. MICRO 77 catalog & Scala .kbm parser */
    CHECK(fl_micro77_count() == 77u);
    {
        uint32_t i;
        fl_tuning_table_t tbl;
        fl_kbm_map_t kbm;
        const char *kbm_txt = "12\n0\n127\n60\n69\n432.0\n12\n0\n1\n2\n3\n4\n5\n6\n7\n8\n9\n10\n11\n";
        for (i = 0u; i < fl_micro77_count(); ++i) {
            CHECK(fl_micro77_load(&tbl, i, 60u, 440.0f) == 1);
            CHECK(isfinite(tbl.freq_hz[60]) && tbl.freq_hz[60] > 100.0f && tbl.freq_hz[60] < 1000.0f);
        }
        CHECK(fl_kbm_parse(&kbm, kbm_txt, strlen(kbm_txt)) == 1);
        CHECK(fabsf(kbm.ref_freq_hz - 432.0f) < 0.01f);
        fl_tuning_apply_kbm(&tbl, &kbm);
        CHECK(isfinite(tbl.freq_hz[69]));
    }

    /* 3. FX count = 61 (#59 914FB + #60 MB-SPLT) finite & bounded */
    CHECK(FL_FX_TYPE_COUNT == 61);
    {
        fl_fx_rack_t *rack = (fl_fx_rack_t *)calloc(1u, sizeof(*rack));
        float l[256], r[256];
        uint32_t i;
        CHECK(rack != NULL);
        fl_fx_rack_init(rack, 48000.0);
        for (i = 0u; i < 256u; ++i) {
            l[i] = 0.4f * sinf(2.0f * 3.14159265f * 440.0f * (float)i / 48000.0f);
            r[i] = l[i];
        }
        fl_fx_rack_process_stereo(rack, FL_FX_914FB, 0.8f, 0.5f, 0.6f, 0.5f, l, r, 256u);
        for (i = 0u; i < 256u; ++i) { CHECK(isfinite(l[i]) && fabsf(l[i]) <= 2.0f); }
        fl_fx_rack_process_stereo(rack, FL_FX_MB_SPLT, 0.8f, 0.4f, 0.6f, 0.5f, l, r, 256u);
        for (i = 0u; i < 256u; ++i) { CHECK(isfinite(r[i]) && fabsf(r[i]) <= 2.0f); }
        free(rack);
    }

    /* 4. FLAV_LOCK sparse per-note locks */
    {
        fl_flav_lock_table_t tbl;
        fl_flav_lock_entry_t e, out;
        fl_flav_lock_init(&tbl);
        memset(&e, 0, sizeof(e));
        e.cutoff_off_oct = 1.25f;
        e.detune_cents = -15.0f;
        fl_flav_lock_set(&tbl, 60u, &e);
        CHECK(fl_flav_lock_get(&tbl, 60u, &out) == 1 && fabsf(out.cutoff_off_oct - 1.25f) < 1e-4f);
        CHECK(fl_flav_lock_get(&tbl, 61u, &out) == 0);
        fl_flav_lock_clear(&tbl, 60u);
        CHECK(fl_flav_lock_get(&tbl, 60u, &out) == 0);
    }

    /* 5. FL-SCRIPT declarative patch parser */
    {
        fl_core_config_t cfg = fl_core_default_config(48000.0, 256u);
        fl_core_t *core = fl_core_create(&cfg);
        fl_script_report_t rep;
        const char *sc = "# demo\nENGINE 2\nFILTER 1200 0.45\nMACRO 0 0.75\nPARTS 2 55\n";
        CHECK(core != NULL);
        CHECK(fl_script_apply(core, sc, strlen(sc), &rep) == 1);
        CHECK(rep.commands_ok == 4u && rep.commands_err == 0u);
        CHECK(fabsf(fl_core_get_param(core, FL_PARAM_FILTER_CUTOFF) - 1200.0f) < 1.0f);
        CHECK(fl_core_parts_get_mode(core) == FL_PARTS_SPLIT && fl_core_parts_get_split_note(core) == 55u);
        fl_core_destroy(core);
    }

    /* 6. SYNTH-DSL live-coding VM */
    {
        fl_dsl_vm_t vm;
        const char *prog = "SAW 0 0 1.0\nLPF 0 0 0.18\nTANH 1 0 1.8\nOUT 2 0 1.0\n";
        uint32_t i;
        float energy = 0.0f;
        fl_dsl_init(&vm, 48000.0f, 12345u);
        CHECK(fl_dsl_compile_text(&vm, prog) == 4);
        for (i = 0u; i < 256u; ++i) {
            float s = fl_dsl_tick(&vm, 220.0f);
            CHECK(isfinite(s) && fabsf(s) <= 1.5f);
            energy += s * s;
        }
        CHECK(energy > 0.1f);
    }

    printf("PASS test_v24_core_parity (SMAT 32x64, MICRO 77+.kbm, 61 FX, FLAV_LOCK, FL-SCRIPT, SYNTH-DSL)\n");
    return 0;
}
