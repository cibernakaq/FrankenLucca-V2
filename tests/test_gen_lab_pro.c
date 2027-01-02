/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Verification suite for Ola 2 Deep Parity + Ola 3 GEN LAB PRO 54,
 * FL-ARCHITECT, TIDE RK4, SWARM phi, LABYRINTH Shift-Register & 8x8 Scene Matrix. */

#include "fl_v2/fl_deep_parity.h"
#include "fl_v2/fl_gen_pro.h"
#include "fl_v2/fl_organic_mod.h"
#include "fl_v2/fl_scene_matrix.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define CHECK(cond, msg) do { \
    if (!(cond)) { fprintf(stderr, "FAIL: %s (line %d)\n", (msg), __LINE__); return 1; } \
} while (0)

int main(void)
{
    fl_seq_t *seq = fl_seq_create(48000.0, 8u);
    fl_gen_config_t cfg;
    fl_gen_live_state_t ls1, ls2;
    fl_gen_vis_snapshot_t snap;
    fl_architect_t ar;
    fl_organic_mod_t om;
    fl_scene_matrix_t sm;
    fl_deep_parity_state_t dp, dp2;
    uint8_t buf[1024];
    size_t n_bytes;
    uint32_t a, i;

    CHECK(seq != NULL, "fl_seq_create");
    CHECK(fl_gen_pro_total_count() == 54u, "54 total GEN LAB PRO algos");

    /* 1. All 23 new GEN LAB PRO algorithms (31..53) produce valid sequences */
    fl_gen_config_default(&cfg, FL_GEN_ALGO_AKSAK);
    cfg.length = 32u;
    cfg.root_note = 48u;
    cfg.scale = FL_GEN_SCALE_MINOR_NATURAL;
    cfg.seed = 0x12345678u;
    cfg.chaos_r = 0.85f;
    for (a = 31u; a < 54u; ++a) {
        int ok = fl_gen_pro_generate_track(seq, 0u, a, &cfg);
        CHECK(ok == 1, fl_gen_pro_algo_name(a));
    }

    /* 2. Determinism & LIVE snapshot for animations */
    fl_gen_live_init(&ls1, 0xCAFEBABEu);
    fl_gen_live_init(&ls2, 0xCAFEBABEu);
    for (i = 0u; i < 64u; ++i) {
        uint8_t n1[4] = { 0 }, n2[4] = { 0 }, v1 = 0, v2 = 0;
        int c1 = fl_gen_live_step(&ls1, FL_GEN_PRO_BOUNC, 60u, FL_GEN_SCALE_MAJOR, 0.3f, n1, &v1);
        int c2 = fl_gen_live_step(&ls2, FL_GEN_PRO_BOUNC, 60u, FL_GEN_SCALE_MAJOR, 0.3f, n2, &v2);
        CHECK(c1 == c2 && n1[0] == n2[0] && v1 == v2, "BOUNC deterministic");
    }
    fl_gen_live_snapshot(&ls1, &snap);
    CHECK(snap.bounce_x >= 0.0f && snap.bounce_x <= 1.0f, "BOUNC x bounded");

    /* 3. LABYRINTH Dual Shift-Register FREEZE vs CORRUPT */
    ls1.labyrinth.freeze = 1u;
    {
        uint16_t ra = ls1.labyrinth.reg_a, rb = ls1.labyrinth.reg_b;
        uint8_t na, mb, gt;
        fl_labyrinth_seq_step(&ls1.labyrinth, &na, &mb, &gt);
        CHECK(ls1.labyrinth.reg_a == ra && ls1.labyrinth.reg_b == rb, "LABYRINTH freeze holds state");
    }
    ls1.labyrinth.freeze = 0u;
    ls1.labyrinth.corrupt = 1.0f;
    {
        uint16_t ra = ls1.labyrinth.reg_a;
        uint8_t na, mb, gt;
        fl_labyrinth_seq_step(&ls1.labyrinth, &na, &mb, &gt);
        CHECK(ls1.labyrinth.reg_a != ra, "LABYRINTH corrupt mutates state");
    }

    /* 4. FL-ARCHITECT (15 styles, SWAP, SPEAC+ITPRA auto_fill, CMT & UNDO) */
    fl_architect_init(&ar, 777u);
    fl_architect_generate(&ar, 0u, FL_ARCH_METER_AKSAK, 8u, 777u, seq);
    fl_architect_generate(&ar, 4u, FL_ARCH_METER_AMB_ENO, 8u, 888u, seq);
    CHECK(ar.has_swap == 1u && ar.style_id == 4u, "ARCHITECT style 4 set");
    CHECK(fl_architect_swap(&ar, seq) == 1 && ar.style_id == 0u, "ARCHITECT swap restored style 0");
    for (i = 0u; i < 7u; ++i) { fl_architect_on_bar(&ar); }
    CHECK(ar.auto_fill == 1u, "ARCHITECT ITPRA auto_fill triggers on bar N-1");
    CHECK(fl_architect_commit_track(&ar, seq, 0u, 2u, &ls1) == 1, "ARCHITECT commit 2B");
    CHECK(fl_architect_undo_track(&ar, seq, 0u) == 1, "ARCHITECT per-track undo");

    /* 5. TIDE 1..3 (Sprott RK4) & SWARM 1..8 (Hurwitz phi) stability */
    fl_organic_mod_init(&om, 42u);
    for (i = 0u; i < 5000u; ++i) {
        fl_organic_mod_step(&om, 0.02f);
        CHECK(isfinite(om.tide_out[0]) && fabsf(om.tide_out[0]) <= 1.0f, "TIDE0 bounded");
        CHECK(isfinite(om.swarm_out[7]) && fabsf(om.swarm_out[7]) <= 1.0f, "SWARM7 bounded");
    }

    /* 6. 8x8 Scene Matrix */
    fl_scene_matrix_init(&sm, 99u);
    CHECK(FL_SCENE_MAT_ROWS == 8u && FL_SCENE_MAT_COLS == 8u, "8x8 Scene Matrix dimensions");
    fl_scene_matrix_set_clip(&sm, 7u, 7u, 0xFFu, 2u, FL_CLIP_FOLLOW_NEXT, 0x1234u);
    fl_scene_matrix_queue_launch(&sm, 7u, 7u);
    fl_scene_matrix_on_bar(&sm);
    CHECK(sm.active_col[7] == 7, "8x8 clip launched");
    fl_scene_matrix_on_bar(&sm);
    fl_scene_matrix_on_bar(&sm);
    CHECK(sm.active_col[7] == 0, "8x8 follow next wraps 7->0");

    /* 7. Deep Engine Parity TLV round-trip (WSEQ 2.0, SLICE PRO, B3 BARS, SUBH DIV, SEEDS, VEC) */
    fl_deep_parity_init(&dp);
    fl_deep_parity_wseq_dice(&dp.wseq[1], 0x55AA1122u);
    fl_deep_parity_slice_auto_chop(&dp.slice, 12u);
    dp.b3.custom_en = 1u; dp.b3.bars[8] = 7u;
    dp.subh.custom_en = 1u; dp.subh.div[3] = 11u;
    n_bytes = fl_deep_parity_save_tlv(&dp, buf, sizeof(buf));
    CHECK(n_bytes >= 540u, "deep parity TLV saved");
    CHECK(fl_deep_parity_load_tlv(&dp2, buf, n_bytes) == 0, "deep parity TLV loaded");
    CHECK(dp2.slice.active_slices == 12u && dp2.b3.bars[8] == 7u && dp2.subh.div[3] == 11u, "deep parity fields match");

    fl_seq_destroy(seq);
    printf("PASS: test_gen_lab_pro (54 algos, ARCHITECT, TIDE/SWARM, 8x8 Matrix, Deep Parity TLV)\n");
    return 0;
}
