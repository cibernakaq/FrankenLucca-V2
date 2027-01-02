/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* v2.6.0 Wave 4: Dedicated Core LCD pages for SEQ Pro views (subpages 3..15):
 * PAT/LEN, AKSAK/SW, MOD/SPICE, CANON 4H, CHORD COND, GEN LAB 1+2 (31 algos),
 * GEN EDIT, SCENE 4x4, and UTIL/CAPTURE. */

#include "fl_ui_internal.h"
#include "fl_v2/fl_gen_editor.h"
#include "fl_v2/fl_gen_lab.h"
#include "fl_v2/fl_gen_pro.h"
#include "fl_v2/fl_scene_matrix.h"
#include "fl_v2/fl_seq_kernels.h"

#include <stdio.h>

static uint32_t sp_rng_next(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x5EED2610u;
    x ^= x << 13u; x ^= x >> 17u; x ^= x << 5u;
    *s = x; return x;
}

static void apply_gen_edit_op(fl_seq_t *seq, uint32_t track, uint32_t op)
{
    uint32_t len = (seq->tracks[track].length >= 1u && seq->tracks[track].length <= 64u)
                   ? seq->tracks[track].length : 16u;
    uint32_t i, rng = 0x2610C0DEu ^ (track * 7919u) ^ (op * 31u);
    fl_seq_step_t tmp[64];
    for (i = 0u; i < len; ++i) {
        if (!fl_seq_get_step(seq, track, i, &tmp[i])) {
            tmp[i].active = 0u;
        }
    }
    switch (op) {
    case 0u: /* SHIFT -1 */
        for (i = 0u; i < len; ++i) { (void)fl_seq_set_step(seq, track, i, &tmp[(i + 1u) % len]); }
        break;
    case 1u: /* SHIFT +1 */
        for (i = 0u; i < len; ++i) { (void)fl_seq_set_step(seq, track, i, &tmp[(i + len - 1u) % len]); }
        break;
    case 2u: /* INVERT (pitch around MIDI 60) */
        for (i = 0u; i < len; ++i) {
            if (tmp[i].active) {
                int n = 120 - (int)tmp[i].note;
                if (n < 24) { n = 24; }
                if (n > 96) { n = 96; }
                tmp[i].note = (uint8_t)n;
                (void)fl_seq_set_step(seq, track, i, &tmp[i]);
            }
        }
        break;
    case 3u: /* MIRROR (reverse time) */
        for (i = 0u; i < len; ++i) { (void)fl_seq_set_step(seq, track, i, &tmp[len - 1u - i]); }
        break;
    case 4u: /* THIN 25% */
        for (i = 0u; i < len; ++i) {
            if (tmp[i].active && (sp_rng_next(&rng) & 3u) == 0u) {
                tmp[i].active = 0u;
                (void)fl_seq_set_step(seq, track, i, &tmp[i]);
            }
        }
        break;
    case 5u: /* DENSIFY */
        for (i = 0u; i < len; ++i) {
            if (!tmp[i].active && (i & 1u) == 0u) {
                tmp[i].active = 1u;
                tmp[i].note = (uint8_t)(48u + (sp_rng_next(&rng) % 12u));
                tmp[i].velocity = 88u;
                tmp[i].gate_pct = 65u;
                tmp[i].probability = 0.85f;
                (void)fl_seq_set_step(seq, track, i, &tmp[i]);
            }
        }
        break;
    case 6u: /* HUMANIZE (vel + micro_ticks) */
        for (i = 0u; i < len; ++i) {
            if (tmp[i].active) {
                int dv = (int)(sp_rng_next(&rng) % 25u) - 12;
                int v = (int)tmp[i].velocity + dv;
                if (v < 24) { v = 24; }
                if (v > 127) { v = 127; }
                tmp[i].velocity = (uint8_t)v;
                tmp[i].micro_ticks = (int8_t)((int)(sp_rng_next(&rng) % 17u) - 8);
                (void)fl_seq_set_step(seq, track, i, &tmp[i]);
            }
        }
        break;
    case 7u: /* TRANS +2 */
    default:
        for (i = 0u; i < len; ++i) {
            if (tmp[i].active) {
                int n = (int)tmp[i].note + 2;
                if (n > 108) { n = 108; }
                tmp[i].note = (uint8_t)n;
                (void)fl_seq_set_step(seq, track, i, &tmp[i]);
            }
        }
        break;
    }
}

static void draw_grid_chips(fl_ui_t *ui, fl_ui_cmd_list_t *l, const fl_ui_colors_t *c,
                            const char *const *labels, uint32_t count, uint32_t cols,
                            float y0, uint32_t active_idx, uint16_t act_base)
{
    uint32_t i;
    float gap = 8.0f;
    float cw = (896.0f - (float)(cols - 1u) * gap) / (float)cols;
    for (i = 0u; i < count; ++i) {
        uint32_t col = i % cols, row = i / cols;
        float x = 32.0f + (float)col * (cw + gap);
        float y = y0 + (float)row * 56.0f;
        int act = (i == active_idx);
        fl_ui_emit_rect(l, x, y, cw, 46.0f, 6.0f, act ? c->accent : c->card_alt);
        fl_ui_emit_outline(l, x, y, cw, 46.0f, 6.0f, act ? 1.8f : 1.0f, act ? c->accent : c->border);
        fl_ui_emit_text(l, x + cw * 0.5f, y + 16.0f, 10.5f, FL_UI_ALIGN_CENTER,
                        act ? c->bg : c->text, labels[i]);
        fl_ui_add_hit(ui, x, y, cw, 46.0f, FL_HIT_SEQPRO_ACT, (uint16_t)(act_base + i), 0u);
    }
}

void fl_ui_seq_pro_render(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                          uint32_t sub, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t at = fl_core_get_active_track(core) % FL_SEQ_MAX_TRACKS;
    char buf[80];

    if (sub == 3u) { /* PAT/LEN */
        static const char *const k_lens[8] = { "8 ST", "12 ST", "16 ST", "24 ST", "32 ST", "64 ST", "128 ST", "1024 ST" };
        static const uint32_t k_lv[8] = { 8u, 12u, 16u, 24u, 32u, 64u, 128u, 1024u };
        uint32_t cur_step = seq ? fl_seq_track_step_index(seq, at) : 0u;
        uint32_t cur_len = seq ? seq->tracks[at].length : 16u;
        uint32_t sel_len = 2u, li;
        for (li = 0u; li < 8u; ++li) { if (k_lv[li] == cur_len) { sel_len = li; } }
        (void)snprintf(buf, sizeof(buf), "T%u · LEN %u · STEP #%u", at + 1u, cur_len, cur_step + 1u);
        fl_ui_draw_card(c, l, "PATTERN LENGTH, CLOCK RATIO & TRACK UTIL", buf);
        draw_grid_chips(ui, l, c, k_lens, 8u, 4u, 232.0f, sel_len, 10u);
    } else if (sub == 4u) { /* AKSAK/SW */
        static const char *const k_ak[8] = {
            "4/4 OFF", "7/8 (223)", "7/8 (322)", "7/8 (232)", "9/8 (2223)", "9/8 (3222)", "8/8 (332)", "11/8 (22322)"
        };
        float sw = seq ? fl_seq_get_swing(seq) : 0.0f;
        uint32_t am = seq ? (uint32_t)seq->tracks[at].aksak_mode : 0u;
        (void)snprintf(buf, sizeof(buf), "AKSAK: %s · FS2002 SWING %.0f%%",
                       fl_aksak_mode_name((uint8_t)am), (double)(sw * 100.0f));
        fl_ui_draw_card(c, l, "AKSAK ASYMMETRIC METERS & FS2002 SWING", buf);
        draw_grid_chips(ui, l, c, k_ak, 8u, 4u, 232.0f, am, 20u);
        fl_ui_emit_text(l, 32.0f, 380.0f, 11.0f, FL_UI_ALIGN_LEFT, c->accent2,
                        "Live odd meters wired directly to fl_seq_set_track_aksak() + FS2002 swing.");
    } else if (sub == 5u) { /* MOD/SPICE */
        static const char *const k_sp[4] = { "SPICE 25%", "SPICE 50%", "DICE 85%", "RESET BIAS" };
        float ps = seq ? seq->tracks[at].prob_scale : 1.0f;
        (void)snprintf(buf, sizeof(buf), "T%u · PROB x%.2f", at + 1u, (double)ps);
        fl_ui_draw_card(c, l, "MOTION MOD LANES & SPICE / DICE", buf);
        draw_grid_chips(ui, l, c, k_sp, 4u, 4u, 250.0f, 99u, 30u);
        fl_ui_emit_text(l, 32.0f, 340.0f, 11.5f, FL_UI_ALIGN_LEFT, c->text_dim,
                        "SPICE bends step velocity/probability live; DICE reshuffles accents non-destructively.");
    } else if (sub == 6u) { /* CANON 4H */
        static const char *const k_cn[4] = { "UNISON +0", "FIFTH +7", "OCTAVE +12", "REV MIRROR" };
        uint32_t act_cn = 0u;
        if (seq && seq->canon.master_on) {
            if (seq->canon.head[1].dir == FL_CANON_REV) { act_cn = 3u; }
            else if (seq->canon.head[1].transpose == 12) { act_cn = 2u; }
            else if (seq->canon.head[1].transpose == 7) { act_cn = 1u; }
        }
        fl_ui_draw_card(c, l, "4-HEAD CANON & POLYRHYTHMIC DELAYS",
                        (seq && seq->canon.master_on) ? "CANON: ACTIVE" : "CANON: BYPASS");
        draw_grid_chips(ui, l, c, k_cn, 4u, 4u, 250.0f, act_cn, 40u);
    } else if (sub == 7u) { /* CHORD COND */
        static const char *const k_cc[8] = {
            "I-IV-V-I", "ii-V-I", "I-vi-IV-V", "i-bVII-bVI", "DORIAN", "PHRYG", "NEOR-PRL", "SUSPEND"
        };
        uint32_t p_idx = seq ? (uint32_t)(seq->chord_cond.preset_idx & 7u) : 0u;
        (void)snprintf(buf, sizeof(buf), "PROG #%u · %s", p_idx + 1u,
                       (seq && seq->chord_cond.enabled) ? "FOLLOW ON" : "OFF");
        fl_ui_draw_card(c, l, "CHORD CONDUCTOR (18 QUALITIES / 8 PROGS)", buf);
        draw_grid_chips(ui, l, c, k_cc, 8u, 4u, 240.0f, p_idx, 50u);
    } else if (sub == 8u) { /* GENLAB 1 (0..15) */
        static const char *const k_g1[16] = {
            "EUCLID", "AKSAK", "POLY MN", "CANON", "FL-PAT", "MARKOV", "L-SYS", "CA-1D",
            "BASSLIN", "ACID303", "ARPEG", "DRUM 4", "BREAKBT", "IDM GL", "MINIMAL", "TRANCE"
        };
        fl_ui_draw_card(c, l, "GEN LAB 1 (ALGORITHMS 0..15)", "TAP TO SELECT & GENERATE");
        draw_grid_chips(ui, l, c, k_g1, 16u, 4u, 212.0f, ui->gen_algo, 100u);
        fl_ui_emit_rect(l, 32.0f, 452.0f, 896.0f, 52.0f, 7.0f, c->accent2);
        fl_ui_emit_text(l, 480.0f, 471.0f, 14.0f, FL_UI_ALIGN_CENTER, c->bg, "GENERATE -> ACTIVE TRACK");
        fl_ui_add_hit(ui, 32.0f, 452.0f, 896.0f, 52.0f, FL_HIT_GEN_RUN, 0u, 0u);
    } else if (sub == 9u) { /* GENLAB 2 (16..30) */
        static const char *const k_g2[15] = {
            "BOSSA", "AFRO 12", "SON CLV", "GNAWA", "BOLLYWD", "GAMELAN", "JAZZ SW", "FUNK 16",
            "CHIP 8B", "AMBIENT", "DRONE", "KINETIC", "FRACTAL", "BOID FL", "QUANTUM"
        };
        uint32_t sel2 = (ui->gen_algo >= 16u) ? (ui->gen_algo - 16u) : 99u;
        fl_ui_draw_card(c, l, "GEN LAB 2 (ALGORITHMS 16..30)", "WORLD + FRONTIER");
        draw_grid_chips(ui, l, c, k_g2, 15u, 5u, 218.0f, sel2, 116u);
        fl_ui_emit_rect(l, 32.0f, 452.0f, 896.0f, 52.0f, 7.0f, c->accent2);
        fl_ui_emit_text(l, 480.0f, 471.0f, 14.0f, FL_UI_ALIGN_CENTER, c->bg, "GENERATE -> ACTIVE TRACK");
        fl_ui_add_hit(ui, 32.0f, 452.0f, 896.0f, 52.0f, FL_HIT_GEN_RUN, 0u, 0u);
    } else if (sub == 10u) { /* GEN EDIT + Live Generative Visualizer */
        static const char *const k_ge[8] = {
            "SHIFT -1", "SHIFT +1", "INVERT", "MIRROR", "THIN 25%", "DENSIFY", "HUMANIZE", "TRANS +2"
        };
        fl_gen_live_state_t ls;
        fl_gen_vis_snapshot_t snap;
        uint8_t dummy_n[4] = { 0 }, dummy_v = 0u;
        uint32_t vis_algo = (uint32_t)FL_GEN_PRO_TURNG + (ui->gen_algo % 10u);
        fl_ui_draw_card(c, l, "UNIVERSAL GEN EDITOR & LIVE VISUALIZER", fl_gen_pro_algo_name(vis_algo));
        draw_grid_chips(ui, l, c, k_ge, 8u, 4u, 212.0f, 99u, 140u);
        fl_gen_live_init(&ls, 0x2700u + (uint32_t)ui->gen_algo);
        (void)fl_gen_live_step(&ls, vis_algo, 60u, FL_GEN_SCALE_MINOR_NATURAL, 0.35f, dummy_n, &dummy_v);
        fl_gen_live_snapshot(&ls, &snap);
        fl_ui_vis_draw_gen_canvas(&snap, vis_algo, c, l, 32.0f, 340.0f, 896.0f, 168.0f);
    } else if (sub == 13u) { /* SCENE 8x8 ENGINE — persistent fl_seq_scene_matrix_* */
        fl_scene_matrix_t sm;
        uint32_t row, col;
        int has_sm = (seq != NULL && fl_seq_scene_matrix_get(seq, &sm) == 0);
        fl_ui_draw_card(c, l, "SCENE MATRIX 8x8 (PERSISTENT CLIP LAUNCHER)",
                        "TAP CELL TO LAUNCH/POPULATE · R1-R8 LAUNCH ROW");
        for (col = 0u; col < FL_SCENE_MAT_COLS; ++col) {
            float cx = 104.0f + (float)col * 103.0f;
            (void)snprintf(buf, sizeof(buf), "C%u", col + 1u);
            fl_ui_emit_text(l, cx + 47.0f, 194.0f, 9.0f, FL_UI_ALIGN_CENTER, c->text_dim, buf);
        }
        for (row = 0u; row < FL_SCENE_MAT_ROWS; ++row) {
            uint32_t rcol = fl_ui_track_color(ui->palette, row);
            float ry = 210.0f + (float)row * 40.0f;
            /* Row launch button (R1..R8) */
            fl_ui_emit_rect(l, 26.0f, ry, 68.0f, 34.0f, 5.0f, rcol);
            (void)snprintf(buf, sizeof(buf), "R%u GO", row + 1u);
            fl_ui_emit_text(l, 60.0f, ry + 11.5f, 9.2f, FL_UI_ALIGN_CENTER, c->bg, buf);
            fl_ui_add_hit(ui, 26.0f, ry, 68.0f, 34.0f, FL_HIT_SCENE_ROW, (uint16_t)row, 0u);
            for (col = 0u; col < FL_SCENE_MAT_COLS; ++col) {
                float cx = 104.0f + (float)col * 103.0f;
                int pop = has_sm ? (int)sm.clips[row][col].populated : 0;
                int act = has_sm ? (sm.active_col[row] == (int8_t)col)
                                 : (ui->v28_scene_sel_row == row && ui->v28_scene_sel_col == col);
                int qd  = has_sm ? (sm.queued_col[row] == (int8_t)col) : 0;
                uint32_t fill = act ? rcol : (qd ? c->warn : (pop ? c->card_alt : c->bg));
                uint32_t bord = act ? c->text : (qd ? c->warn : (pop ? rcol : c->border));
                if (act) { (void)snprintf(buf, sizeof(buf), "PLAY"); }
                else if (qd) { (void)snprintf(buf, sizeof(buf), "NEXT"); }
                else if (pop) {
                    (void)snprintf(buf, sizeof(buf), "%uB", (unsigned)sm.clips[row][col].bars);
                } else {
                    (void)snprintf(buf, sizeof(buf), "--");
                }
                fl_ui_emit_rect(l, cx, ry, 95.0f, 34.0f, 5.0f, fill);
                fl_ui_emit_outline(l, cx, ry, 95.0f, 34.0f, 5.0f, act ? 2.0f : 1.0f, bord);
                fl_ui_emit_text(l, cx + 47.5f, ry + 11.5f, 8.8f, FL_UI_ALIGN_CENTER,
                                (act || qd) ? c->bg : (pop ? rcol : c->text_dim), buf);
                fl_ui_add_hit(ui, cx, ry, 95.0f, 34.0f, FL_HIT_SCENE_CELL,
                              (uint16_t)row, (uint16_t)col);
            }
        }
    } else { /* UTIL/CAP (sub == 14) */
        static const char *const k_ut[4] = { "CLEAR TRK", "DOUBLE 2x", "ROTATE +1", "RND VEL" };
        fl_ui_draw_card(c, l, "PATTERN UTILITIES & CAPTURE", "ACTIVE TRACK");
        draw_grid_chips(ui, l, c, k_ut, 4u, 4u, 250.0f, 99u, 160u);
    }
}

int fl_ui_seq_pro_hit(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq, const fl_ui_hit_t *h)
{
    uint32_t at = fl_core_get_active_track(core) % FL_SEQ_MAX_TRACKS;
    if (h->kind == FL_HIT_SCENE_ROW) {
        uint32_t row = (uint32_t)(h->arg0 & 7u);
        ui->v28_scene_sel_row = (uint8_t)row;
        ui->scene_sel = (uint8_t)(row * 8u + (ui->v28_scene_sel_col & 7u));
        if (seq != NULL) {
            (void)fl_seq_scene_matrix_launch_row(seq, row);
        }
        return 1;
    }
    if (h->kind == FL_HIT_SCENE_CELL) {
        uint32_t row = (uint32_t)(h->arg0 & 7u);
        uint32_t col = (uint32_t)(h->arg1 & 7u);
        ui->v28_scene_sel_row = (uint8_t)row;
        ui->v28_scene_sel_col = (uint8_t)col;
        ui->scene_sel = (uint8_t)(row * 8u + col);
        if (seq != NULL) {
            fl_scene_matrix_t sm;
            int has_sm = (fl_seq_scene_matrix_get(seq, &sm) == 0);
            uint8_t mute_mask = (uint8_t)((col == 0u && row == 0u) ? 0x00u : (((row * 8u + col) * 19u) & 0xFEu));
            if (!has_sm || !sm.clips[row][col].populated) {
                (void)fl_seq_scene_matrix_set_clip(seq, row, col, 1u, mute_mask, 4u,
                                                   (uint8_t)FL_CLIP_FOLLOW_LOOP,
                                                   0x2800u + row * 16u + col);
            }
            (void)fl_seq_scene_matrix_launch_cell(seq, row, col);
        }
        return 1;
    }
    if (h->kind != FL_HIT_SEQPRO_ACT || seq == NULL) { return 0; }

    if (h->arg0 >= 10u && h->arg0 < 18u) {
        static const uint32_t k_len_vals[8] = { 8u, 12u, 16u, 24u, 32u, 64u, 128u, 1024u };
        (void)fl_seq_set_track_length(seq, at, k_len_vals[h->arg0 - 10u]);
        return 1;
    }
    if (h->arg0 >= 20u && h->arg0 < 28u) {
        (void)fl_seq_set_track_aksak(seq, at, (uint8_t)(h->arg0 - 20u));
        return 1;
    }
    if (h->arg0 >= 30u && h->arg0 < 34u) {
        if (h->arg0 == 30u) { (void)fl_seq_apply_spice_dice(seq, at, 0.25f, 0x26100025u + at); }
        else if (h->arg0 == 31u) { (void)fl_seq_apply_spice_dice(seq, at, 0.50f, 0x26100050u + at); }
        else if (h->arg0 == 32u) { (void)fl_seq_apply_spice_dice(seq, at, 0.85f, 0x26100085u + at); }
        else { (void)fl_seq_set_track_live_bias(seq, at, 0, 1.0f, 1.0f); }
        return 1;
    }
    if (h->arg0 >= 40u && h->arg0 < 44u) {
        fl_canon_lane_t cn;
        fl_canon_lane_reset(&cn);
        cn.master_on = 1u;
        cn.head[0].enabled = 1u;
        cn.head[0].speed_idx = 3u; /* 1x */
        cn.head[0].dir = FL_CANON_FWD;
        cn.head[0].vel_scale = 100u;
        cn.head[1].enabled = 1u;
        cn.head[1].speed_idx = 3u;
        cn.head[1].vel_scale = 80u;
        cn.head[1].offset = 2u;
        cn.head[1].transpose = (int8_t)((h->arg0 == 41u) ? 7 : ((h->arg0 == 42u) ? 12 : 0));
        cn.head[1].dir = (uint8_t)((h->arg0 == 43u) ? FL_CANON_REV : FL_CANON_FWD);
        (void)fl_seq_set_canon_lane(seq, &cn);
        return 1;
    }
    if (h->arg0 >= 50u && h->arg0 < 58u) {
        fl_chord_cond_t cc;
        fl_ccond_load_preset(&cc, (uint32_t)(h->arg0 - 50u));
        cc.enabled = 1u;
        cc.follow_mask = 0xFFu;
        (void)fl_seq_set_chord_cond(seq, &cc);
        return 1;
    }
    if (h->arg0 >= 100u && h->arg0 < 131u) {
        ui->gen_algo = (uint8_t)((h->arg0 - 100u) % (uint32_t)FL_GEN_ALGO_COUNT);
        return 1;
    }
    if (h->arg0 >= 140u && h->arg0 < 148u) {
        apply_gen_edit_op(seq, at, (uint32_t)(h->arg0 - 140u));
        return 1;
    }
    if (h->arg0 == 160u) { fl_seq_clear_track(seq, at); return 1; }
    if (h->arg0 == 161u) { /* DOUBLE 2x */
        uint32_t old_len = seq->tracks[at].length;
        uint32_t new_len = old_len * 2u;
        uint32_t s;
        if (new_len > FL_SEQ_MAX_STEPS) { new_len = FL_SEQ_MAX_STEPS; }
        (void)fl_seq_set_track_length(seq, at, new_len);
        for (s = 0u; s < old_len && (old_len + s) < new_len; ++s) {
            fl_seq_step_t st;
            if (fl_seq_get_step(seq, at, s, &st)) {
                (void)fl_seq_set_step(seq, at, old_len + s, &st);
            }
        }
        return 1;
    }
    if (h->arg0 == 162u) { apply_gen_edit_op(seq, at, 1u); return 1; } /* ROTATE +1 */
    if (h->arg0 == 163u) { /* RND VEL */
        uint32_t len = seq->tracks[at].length, s, rng = 0x2610BEEFu ^ at;
        for (s = 0u; s < len && s < 128u; ++s) {
            fl_seq_step_t st;
            if (fl_seq_get_step(seq, at, s, &st) && st.active) {
                st.velocity = (uint8_t)(48u + (sp_rng_next(&rng) % 79u));
                (void)fl_seq_set_step(seq, at, s, &st);
            }
        }
        return 1;
    }
    return 1;
}
