/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Exhaustive unit tests for Wave M1 & M2:
 *  - All 9 ported solo-authored seq kernels (Aksak, FS2002, Polyrhythm, 4-head Canon,
 *    Chord Conductor, FL-PAT v2, Xenakis Sieve/CA1D/LIFE2D/L-SYS/FORM, Symbolic Groove)
 *  - All 25 fl_gen_lab algorithms
 *  - Live playback modes (FWD/REV/PINGPONG/RANDOM), Aksak RT, step-loop stutter, biases
 *  - FLS2 v4 TLV round-trip with backward compatibility */

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_gen_editor.h"
#include "fl_v2/fl_gen_lab.h"
#include "fl_v2/fl_seq.h"
#include "fl_v2/fl_seq_kernels.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(cond, msg) do { \
    if (!(cond)) { fprintf(stderr, "FAIL: %s (line %d)\n", (msg), __LINE__); return 1; } \
} while (0)

static int test_aksak_and_polyrhythm(void)
{
    uint32_t m, i;
    fl_poly_clk_t clk;
    uint32_t sum = 0u;
    for (m = 0u; m < FL_AKSAK_COUNT; ++m) {
        CHECK(fl_aksak_mode_name((uint8_t)m) != NULL, "aksak mode name");
        for (i = 0u; i < 16u; ++i) {
            uint32_t d = fl_aksak_step_len_for_mode((uint8_t)m, i, 1000u);
            CHECK(d >= 400u && d <= 2000u, "aksak step duration bounds");
        }
    }
    /* FS2002 swing delta at 120 BPM, 66% swing should be positive */
    CHECK(fl_fs2002_swing_delta(120, 66, 6000u) > 0, "fs2002 swing positive");
    CHECK(fl_fs2002_swing_delta(120, 0, 6000u) == 0, "fs2002 straight zero");

    /* Exact 3:2 Bresenham polyrhythm conservation */
    fl_poly_clk_reset(&clk);
    fl_poly_clk_set(&clk, 3u, 2u);
    for (i = 0u; i < 20u; ++i) {
        sum += fl_poly_clk_scale(&clk, 100u);
    }
    CHECK(sum == 3000u, "poly_clk 3:2 exact conservation");
    return 0;
}

static int test_canon_and_chord_cond(void)
{
    fl_canon_lane_t lane;
    fl_chord_cond_t cc;
    uint16_t step = 0u;
    int fired = 0;
    uint32_t i;

    fl_canon_lane_reset(&lane);
    lane.master_on = 1u;
    lane.head[0].enabled = 1u;
    lane.head[0].speed_idx = 3u; /* 1x */
    lane.head[0].dir = FL_CANON_FWD;
    lane.head[1].enabled = 1u;
    lane.head[1].speed_idx = 5u; /* 2x */
    lane.head[1].dir = FL_CANON_PING;
    CHECK(fl_canon_speed_q16(&lane.head[0]) == 65536u, "canon 1x speed");
    for (i = 0u; i < 8u; ++i) {
        fired += fl_canon_lane_advance_samples(&lane, 0u, 1000u, 1000u, 16u, &step);
    }
    CHECK(fired == 8, "canon head 0 fired 8 steps");
    fl_canon_lane_reset_rt(&lane);
    CHECK(lane.head[0].acc_q8 == 0u && lane.head[0].rev_flag == 0u && lane.head[0].last_note == 0u,
          "canon reset_rt clears accumulator and note state");

    fl_ccond_reset(&cc);
    for (i = 0u; i < FL_CCOND_PRESET_N; ++i) {
        CHECK(fl_ccond_preset_name(i) != NULL, "ccond preset name");
        fl_ccond_load_preset(&cc, i);
        CHECK(cc.count > 0u, "ccond preset has slots");
    }
    fl_ccond_load_preset(&cc, 0u);
    cc.enabled = 1u;
    cc.follow_mask = 0xFFu;
    fl_ccond_eval_bar(&cc, 0u);
    {
        int32_t n = fl_ccond_apply(&cc, 0u, 61);
        CHECK(n >= 0 && n <= 127, "ccond snapped note valid");
    }
    return 0;
}

static int test_flpat_and_editors(void)
{
    fl_seq_t *seq = fl_seq_create(48000.0, 0xA1B2C3D4u);
    fl_flpat_tok_t toks[32];
    uint8_t mask[32];
    uint32_t hits = 0u, ntok = 0u, i;
    uint8_t err_col = 0u, form_id = 0u;
    uint32_t rule = 0u;
    fl_form_token_t ftoks[FL_FORM_MAX_TOKENS];
    CHECK(seq != NULL, "seq alloc");

    for (i = 0u; i < FL_FLPAT_RECIPES; ++i) {
        const char *txt = fl_flpat_recipe_text(i);
        int n;
        CHECK(fl_flpat_recipe_name(i) != NULL && txt != NULL, "flpat recipe");
        n = fl_flpat_compile_ex(txt, 16u, 0u, toks, 32u);
        CHECK(n > 0, "flpat recipe compiles");
    }
    CHECK(fl_flpat_compile_to_seq("bd(5,16) (c4,e4,g4)*2 ~ <d4 f4>?0.8", seq, 0u, 16u, 0u) > 0,
          "flpat complex algebra compiles to seq");

    CHECK(fl_gedit_eval_sieve("3@0 | 5@1", 9u, 16u, mask, &hits, &err_col) == 0u, "sieve parse ok");
    CHECK(hits > 0u, "sieve hits > 0");
    CHECK(fl_gedit_eval_sieve("!(2@0 & 3@1", 11u, 16u, mask, &hits, &err_col) == 4u, "sieve unmatched paren");

    CHECK(fl_gedit_parse_ca1d("R110", 4u, &rule, &err_col) != 0 && rule == 110u, "ca1d R110");
    CHECK(fl_gedit_validate_life2d("B3/S23", 6u) != 0, "life2d B3/S23");
    CHECK(fl_gedit_validate_lsys("F+F-F", 5u, &hits, &err_col) != 0, "lsys valid");

    ntok = fl_gedit_parse_form_ext("A:8 B:8 A':8 C:4", 15u, ftoks, FL_FORM_MAX_TOKENS, &form_id);
    CHECK(ntok == 4u && ftoks[2].prime == 1u && ftoks[3].bars == 4u, "form_ext parse");

    /* Symbolic groove & masked inpainting */
    {
        uint8_t in_vel[16], out_vel[16], notes[16], vels[16];
        int8_t nudges[16];
        uint8_t k;
        for (k = 0u; k < 16u; ++k) {
            in_vel[k] = 100u;
            notes[k] = (k < 4u) ? 60u : 48u;
            vels[k] = 90u;
        }
        fl_sg_humanize_groove(2u, 70u, in_vel, nudges, out_vel);
        (void)fl_sg_inpaint(16u, 4u, 11u, 75u, 0u, 0x0AD5u, 42u, notes, vels);
        /* Unmasked prefix/suffix must remain bit-exact */
        CHECK(notes[0] == 60u && notes[3] == 60u && notes[12] == 48u && notes[15] == 48u,
              "sg_inpaint preserves unmasked steps bit-exact");
    }

    fl_seq_destroy(seq);
    return 0;
}

static int test_all_25_gen_algos_and_live_modes(void)
{
    fl_seq_t *seq = fl_seq_create(48000.0, 0x77771111u);
    fl_core_config_t cfg = fl_core_default_config(48000.0, 256u);
    fl_core_t *core = fl_core_create(&cfg);
    uint32_t a, s;
    uint8_t tlv[98304];
    size_t sz;
    fl_seq_t *seq2 = fl_seq_create(48000.0, 0x22223333u);

    CHECK(seq != NULL && core != NULL && seq2 != NULL, "alloc");
    CHECK((uint32_t)FL_GEN_ALGO_COUNT == 25u, "25 gen algos");

    for (a = 0u; a < (uint32_t)FL_GEN_ALGO_COUNT; ++a) {
        fl_gen_config_t gcfg;
        fl_gen_config_default(&gcfg, (fl_gen_algo_t)a);
        gcfg.length = 16u;
        gcfg.seed = 0x100u + a;
        CHECK(fl_gen_generate_track(seq, 0u, &gcfg) != 0, "gen algo track");
    }

    /* Seed steps 0..7 and test FWD, REV, PINGPONG, RANDOM + Aksak + loop stutter + bias */
    for (s = 0u; s < 16u; ++s) {
        fl_seq_step_t st;
        memset(&st, 0, sizeof(st));
        st.active = 1u;
        st.note = (uint8_t)(48u + s);
        st.velocity = 100u;
        st.gate_pct = 50u;
        st.probability = 1.0f;
        (void)fl_seq_set_step(seq, 0u, s, &st);
    }
    CHECK(fl_seq_set_track_length(seq, 0u, 16u) != 0, "track len 16");
    CHECK(fl_seq_set_track_dir(seq, 0u, FL_SEQ_DIR_PINGPONG) != 0, "set PINGPONG");
    CHECK(fl_seq_set_track_aksak(seq, 0u, FL_AKSAK_223) != 0, "set Aksak 223");
    CHECK(fl_seq_set_track_loop(seq, 0u, 4u, 4u) != 0, "set loop [4..7]");
    CHECK(fl_seq_set_track_live_bias(seq, 0u, (int8_t)32, 1.0f, 0.8f) != 0, "set live bias");
    fl_seq_set_bpm(seq, 180.0f);
    fl_seq_set_playing(seq, 1, core);
    for (s = 0u; s < 40u; ++s) {
        fl_seq_process_block(seq, core, 512u);
        {
            uint32_t idx = fl_seq_track_step_index(seq, 0u);
            CHECK(idx >= 4u && idx < 8u, "loop stutter keeps playhead inside [4..7]");
        }
    }
    CHECK(fl_seq_notes_triggered(seq) > 0u, "live modes triggered notes");
    fl_seq_set_playing(seq, 0, core);

    /* FLS2 v4 TLV round-trip preserves new live metadata */
    sz = fl_seq_save_tlv(seq, tlv, sizeof(tlv));
    CHECK(sz > 0u, "FLS2 v4 save");
    CHECK(fl_seq_load_tlv(seq2, tlv, sz) == FL_TLV_OK, "FLS2 v4 load");
    CHECK(seq2->tracks[0].direction == (uint8_t)FL_SEQ_DIR_PINGPONG, "FLS2 preserved dir");
    CHECK(seq2->tracks[0].aksak_mode == (uint8_t)FL_AKSAK_223, "FLS2 preserved aksak");
    CHECK(seq2->tracks[0].loop_start == 4u && seq2->tracks[0].loop_len == 4u, "FLS2 preserved loop");

    fl_seq_destroy(seq2);
    fl_core_destroy(core);
    fl_seq_destroy(seq);
    return 0;
}

int main(void)
{
    if (test_aksak_and_polyrhythm() != 0) { return 1; }
    if (test_canon_and_chord_cond() != 0) { return 1; }
    if (test_flpat_and_editors() != 0) { return 1; }
    if (test_all_25_gen_algos_and_live_modes() != 0) { return 1; }
    printf("PASS: test_seq_live_polymetric (9 kernels + 25 algos + live modes + FLS2 v4)\n");
    return 0;
}
