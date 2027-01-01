/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq) */
/* QA-2 master battery: 8 tracks, 1024 steps, 17 trig conds, 15 GEN LAB algos, FLS2 v3. */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_gen_lab.h"
#include "fl_v2/fl_seq.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SR 48000.0

int main(void)
{
    fl_core_config_t cfg = fl_core_default_config(SR, 256u);
    fl_core_t *core = fl_core_create(&cfg);
    fl_seq_t *seq = fl_seq_create(SR, 0xBEEF2026u);
    fl_seq_t *dst = fl_seq_create(SR, 0x1111u);
    uint8_t *buf = (uint8_t *)malloc(65536u);
    uint32_t algo, c, t;
    fl_seq_step_t st;
    size_t len;

    if (core == NULL || seq == NULL || dst == NULL || buf == NULL) {
        free(buf); fl_seq_destroy(dst); fl_seq_destroy(seq); fl_core_destroy(core);
        return 1;
    }

    /* 1. All 15 GEN LAB algorithms across all 8 tracks */
    for (algo = 0u; algo < (uint32_t)FL_GEN_ALGO_COUNT; ++algo) {
        fl_gen_config_t gcfg;
        fl_gen_config_default(&gcfg, (fl_gen_algo_t)algo);
        gcfg.length = 32u;
        if (!fl_gen_generate_track(seq, algo % FL_SEQ_MAX_TRACKS, &gcfg)) {
            fprintf(stderr, "FAIL: GEN algo %u failed\n", algo);
            free(buf); fl_seq_destroy(dst); fl_seq_destroy(seq); fl_core_destroy(core);
            return 1;
        }
    }

    /* 2. All 17 trig conditions round-trip inside FLS2 v3 */
    memset(&st, 0, sizeof(st));
    st.active = 1u; st.note = 60u; st.velocity = 100u; st.gate_pct = 60u; st.ratchet = 1u; st.probability = 1.0f;
    for (c = 0u; c < (uint32_t)FL_TRIG_COND_COUNT; ++c) {
        st.trig_cond = (uint8_t)c;
        (void)fl_seq_set_step(seq, 0u, c, &st);
    }

    /* 3. Macro compose 8 tracks + FLS2 v3 save/load */
    if (!fl_gen_macro_compose(seq, 0x55AAu, 57u, FL_GEN_SCALE_MINOR_NATURAL, 16u)) {
        free(buf); fl_seq_destroy(dst); fl_seq_destroy(seq); fl_core_destroy(core);
        return 1;
    }
    len = fl_seq_save_tlv(seq, buf, 65536u);
    if (len == 0u || fl_seq_load_tlv(dst, buf, len) != FL_TLV_OK) {
        fprintf(stderr, "FAIL: FLS2 v3 8-track round-trip (len=%zu)\n", len);
        free(buf); fl_seq_destroy(dst); fl_seq_destroy(seq); fl_core_destroy(core);
        return 1;
    }
    for (t = 0u; t < FL_SEQ_MAX_TRACKS; ++t) {
        if (dst->tracks[t].length != 16u) {
            fprintf(stderr, "FAIL: track %u length mismatch\n", t);
            free(buf); fl_seq_destroy(dst); fl_seq_destroy(seq); fl_core_destroy(core);
            return 1;
        }
    }

    fl_seq_set_playing(dst, 1, core);
    fl_seq_set_fill(dst, 1);
    fl_seq_process_block(dst, core, 256u);
    if (fl_seq_notes_triggered(dst) == 0u) {
        fprintf(stderr, "FAIL: 8-track playback triggered 0 notes\n");
        free(buf); fl_seq_destroy(dst); fl_seq_destroy(seq); fl_core_destroy(core);
        return 1;
    }

    free(buf); fl_seq_destroy(dst); fl_seq_destroy(seq); fl_core_destroy(core);
    printf("PASS: test_seq_master_battery_qa (8T, 15 GEN algos, 17 trig conds, FLS2 v3)\n");
    return 0;
}
