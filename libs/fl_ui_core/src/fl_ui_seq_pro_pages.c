/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* v2.6.0 Wave 4: Dedicated Core LCD pages for SEQ Pro views (subpages 3..15):
 * PAT/LEN, AKSAK/SW, MOD/SPICE, CANON 4H, CHORD COND, GEN LAB 1+2 (31 algos),
 * GEN EDIT, SCENE 4x4, and UTIL/CAPTURE. */

#include "fl_ui_internal.h"
#include "fl_v2/fl_gen_editor.h"
#include "fl_v2/fl_gen_lab.h"
#include "fl_v2/fl_seq_kernels.h"

#include <stdio.h>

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
        uint32_t cur_step = seq ? fl_seq_track_step_index(seq, at) : 0u;
        (void)snprintf(buf, sizeof(buf), "T%u · STEP #%u", at + 1u, cur_step + 1u);
        fl_ui_draw_card(c, l, "PATTERN LENGTH, CLOCK RATIO & TRACK UTIL", buf);
        draw_grid_chips(ui, l, c, k_lens, 8u, 4u, 232.0f, 2u, 10u);
    } else if (sub == 4u) { /* AKSAK/SW */
        static const char *const k_ak[8] = {
            "4/4 OFF", "5/8 (2+3)", "7/8 (223)", "7/8 (322)", "9/8 (2223)", "11/8", "13/8", "15/8"
        };
        float sw = seq ? fl_seq_get_swing(seq) : 0.0f;
        (void)snprintf(buf, sizeof(buf), "FS2002 SWING %.0f%%", (double)(sw * 100.0f));
        fl_ui_draw_card(c, l, "AKSAK ASYMMETRIC METERS & FS2002 SWING", buf);
        draw_grid_chips(ui, l, c, k_ak, 8u, 4u, 232.0f, 0u, 20u);
        fl_ui_emit_text(l, 32.0f, 380.0f, 11.0f, FL_UI_ALIGN_LEFT, c->accent2,
                        "Micro-timing powered by fl_seq_kernels.h (Bresenham M:N polyrhythm + Aksak odd meters).");
    } else if (sub == 5u) { /* MOD/SPICE */
        static const char *const k_sp[4] = { "SPICE 25%", "SPICE 50%", "DICE RHYTHM", "RESET LANE" };
        fl_ui_draw_card(c, l, "MOTION MOD LANES & SPICE / DICE", "LIVE PROBABILISTIC");
        draw_grid_chips(ui, l, c, k_sp, 4u, 4u, 250.0f, 99u, 30u);
        fl_ui_emit_text(l, 32.0f, 340.0f, 11.5f, FL_UI_ALIGN_LEFT, c->text_dim,
                        "SPICE bends step velocity/probability live; DICE reshuffles rhythmic accents non-destructively.");
    } else if (sub == 6u) { /* CANON 4H */
        static const char *const k_cn[4] = { "UNISON +0", "FIFTH +7", "OCTAVE +12", "MIRROR INV" };
        fl_ui_draw_card(c, l, "4-HEAD CANON & POLYRHYTHMIC DELAYS", "fl_seq_kernels.h");
        draw_grid_chips(ui, l, c, k_cn, 4u, 4u, 250.0f, 0u, 40u);
    } else if (sub == 7u) { /* CHORD COND */
        static const char *const k_cc[8] = {
            "I-IV-V-I", "ii-V-I", "I-vi-IV-V", "i-bVII-bVI", "DORIAN", "PHRYG", "NEOR-PRL", "SUSPEND"
        };
        fl_ui_draw_card(c, l, "CHORD CONDUCTOR (18 QUALITIES / 8 PROGS)", "AUTO-HARMONIZE");
        draw_grid_chips(ui, l, c, k_cc, 8u, 4u, 240.0f, 0u, 50u);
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
    } else if (sub == 10u) { /* GEN EDIT */
        static const char *const k_ge[8] = {
            "SHIFT -1", "SHIFT +1", "INVERT", "MIRROR", "THIN 25%", "DENSIFY", "HUMANIZE", "TRANS +2"
        };
        fl_ui_draw_card(c, l, "UNIVERSAL GEN EDITOR (NON-DESTRUCTIVE)", "fl_gen_editor.h");
        draw_grid_chips(ui, l, c, k_ge, 8u, 4u, 240.0f, 99u, 140u);
    } else if (sub == 13u) { /* SCENE 4x4 */
        uint32_t sc;
        fl_ui_draw_card(c, l, "SCENE MATRIX 4x4 — LIVE LAUNCHER", "TAP SCENE TO LAUNCH");
        for (sc = 0u; sc < 16u; ++sc) {
            uint32_t col = sc & 3u, row = sc >> 2u;
            float x = 32.0f + (float)col * 226.0f;
            float y = 216.0f + (float)row * 74.0f;
            int act = (ui->scene_sel == sc);
            (void)snprintf(buf, sizeof(buf), "SCENE %02u", sc + 1u);
            fl_ui_emit_rect(l, x, y, 212.0f, 62.0f, 7.0f, act ? c->accent : c->card_alt);
            fl_ui_emit_outline(l, x, y, 212.0f, 62.0f, 7.0f, 1.2f, act ? c->accent : c->border);
            fl_ui_emit_text(l, x + 106.0f, y + 23.0f, 12.5f, FL_UI_ALIGN_CENTER, act ? c->bg : c->text, buf);
            fl_ui_add_hit(ui, x, y, 212.0f, 62.0f, FL_HIT_SCENE_CELL, (uint16_t)sc, 0u);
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
    if (h->kind == FL_HIT_SCENE_CELL) {
        ui->scene_sel = (uint8_t)(h->arg0 & 15u);
        return 1;
    }
    if (h->kind != FL_HIT_SEQPRO_ACT) { return 0; }

    if (h->arg0 >= 10u && h->arg0 < 18u && seq != NULL) {
        static const uint32_t k_len_vals[8] = { 8u, 12u, 16u, 24u, 32u, 64u, 128u, 1024u };
        fl_seq_set_track_length(seq, at, k_len_vals[h->arg0 - 10u]);
        return 1;
    }
    if (h->arg0 >= 100u && h->arg0 < 131u) {
        ui->gen_algo = (uint8_t)((h->arg0 - 100u) % (uint32_t)FL_GEN_ALGO_COUNT);
        return 1;
    }
    if (h->arg0 >= 140u && h->arg0 < 148u && seq != NULL) {
        fl_gen_config_t gcfg;
        fl_gen_config_default(&gcfg, (fl_gen_algo_t)ui->gen_algo);
        (void)fl_gen_generate_track(seq, at, &gcfg);
        return 1;
    }
    if (h->arg0 == 160u && seq != NULL) {
        fl_seq_clear_track(seq, at);
        return 1;
    }
    return 1;
}
