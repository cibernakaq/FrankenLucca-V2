/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* v2.3.0 Group 8 (SEQ: 6p) — Step 1024, Detail/P-Lock, GenLab 40, LiveGen, Work/Form, FL-AUTO/SMF. */

#include "fl_ui_internal.h"
#include "fl_v2/fl_auto_lane.h"
#include "fl_v2/fl_gen_lab.h"

#include <stdio.h>

static const char *const k_trig_nm[17] = {
    "ALL", "FILL", "!FIL", "PRE", "!PRE", "NEI", "!NEI", "1ST", "!1ST",
    "1:2", "2:2", "1:3", "2:3", "3:3", "1:4", "2:4", "4:4"
};

static void render_seq_step(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                            const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t at = fl_core_get_active_track(core) % FL_SEQ_MAX_TRACKS;
    int playing = seq && fl_seq_is_playing(seq);
    int fill_on = seq && fl_seq_get_fill(seq);
    uint32_t s, base = (uint32_t)ui->seq_page * 16u;
    char buf[48];

    fl_ui_emit_rect(l, 12.0f, 140.0f, 92.0f, 36.0f, 6.0f, playing ? c->warn : c->accent);
    fl_ui_emit_text(l, 58.0f, 152.0f, 11.0f, FL_UI_ALIGN_CENTER, c->bg, playing ? "STOP" : "PLAY");
    fl_ui_add_hit(ui, 12.0f, 140.0f, 92.0f, 36.0f, FL_HIT_SEQ_PLAY, 0u, 0u);

    fl_ui_emit_rect(l, 116.0f, 140.0f, 70.0f, 36.0f, 6.0f, fill_on ? c->warn : c->card);
    fl_ui_emit_text(l, 151.0f, 152.0f, 10.0f, FL_UI_ALIGN_CENTER, fill_on ? c->bg : c->text, "FILL");

    fl_ui_emit_rect(l, 198.0f, 140.0f, 54.0f, 36.0f, 5.0f, c->card_alt);
    fl_ui_emit_text(l, 225.0f, 152.0f, 11.0f, FL_UI_ALIGN_CENTER, c->accent, "<");
    fl_ui_add_hit(ui, 198.0f, 140.0f, 54.0f, 36.0f, FL_HIT_SEQ_PAGE, 0u, 0u);
    (void)snprintf(buf, sizeof(buf), "PG %u/64  (%u-%u)", ui->seq_page + 1u, base + 1u, base + 16u);
    fl_ui_emit_text(l, 344.0f, 152.0f, 11.0f, FL_UI_ALIGN_CENTER, c->text, buf);
    fl_ui_emit_rect(l, 438.0f, 140.0f, 54.0f, 36.0f, 5.0f, c->card_alt);
    fl_ui_emit_text(l, 465.0f, 152.0f, 11.0f, FL_UI_ALIGN_CENTER, c->accent, ">");
    fl_ui_add_hit(ui, 438.0f, 140.0f, 54.0f, 36.0f, FL_HIT_SEQ_PAGE, 1u, 0u);

    for (s = 0u; s < 16u; ++s) {
        float sx = 12.0f + (float)(s % 8u) * 118.0f;
        float sy = 192.0f + (float)(s / 8u) * 182.0f;
        int on = 0, ph = 0, tc = 0;
        float vel = 0.0f;
        if (seq != NULL) {
            fl_seq_step_t st;
            if (fl_seq_get_step(seq, at, base + s, &st)) {
                on = st.active;
                vel = (float)st.velocity / 127.0f;
                tc = (int)(st.trig_cond % 17u);
            }
            ph = (playing && fl_seq_track_step_index(seq, at) == (base + s));
        }
        fl_ui_emit_rect(l, sx, sy, 108.0f, 166.0f, 8.0f, ph ? c->warn : (on ? c->card_alt : c->card));
        fl_ui_emit_outline(l, sx, sy, 108.0f, 166.0f, 8.0f, 1.5f, on ? c->accent : c->border);
        (void)snprintf(buf, sizeof(buf), "%02u", base + s + 1u);
        fl_ui_emit_text(l, sx + 12.0f, sy + 12.0f, 11.0f, FL_UI_ALIGN_LEFT, ph ? c->bg : c->text_dim, buf);
        if (tc > 0) {
            fl_ui_emit_text(l, sx + 96.0f, sy + 12.0f, 9.0f, FL_UI_ALIGN_RIGHT, c->accent2, k_trig_nm[tc]);
        }
        fl_ui_emit_rect(l, sx + 12.0f, sy + 144.0f, 84.0f, 10.0f, 3.0f, c->grid);
        if (on) { fl_ui_emit_rect(l, sx + 12.0f, sy + 144.0f, 84.0f * vel, 10.0f, 3.0f, ph ? c->bg : c->accent); }
        fl_ui_add_hit(ui, sx, sy, 108.0f, 166.0f, FL_HIT_SEQ_STEP, (uint16_t)s, 0u);
    }
}

static void render_seq_detail(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                              const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t at = fl_core_get_active_track(core) % FL_SEQ_MAX_TRACKS;
    uint32_t sidx = (uint32_t)ui->seq_page * 16u + (ui->seq_sel_step & 15u);
    fl_seq_step_t st;
    uint32_t i;
    char buf[72];
    if (seq == NULL || !fl_seq_get_step(seq, at, sidx, &st)) {
        st.active = 0u; st.note = 60u; st.velocity = 100u; st.gate_pct = 75u; st.probability = 1.0f; st.trig_cond = 0u;
    }
    (void)snprintf(buf, sizeof(buf), "TRACK T%u  ·  STEP #%u  ·  NOTE %u", at + 1u, sidx + 1u, (unsigned)st.note);
    fl_ui_draw_card(c, l, "STEP DETAIL & P-LOCK EDITOR", buf);

    for (i = 0u; i < 16u; ++i) {
        float x = 32.0f + (float)i * 56.0f;
        int sel = (ui->seq_sel_step == i);
        fl_ui_emit_rect(l, x, 218.0f, 48.0f, 30.0f, 4.0f, sel ? c->accent : c->card_alt);
        (void)snprintf(buf, sizeof(buf), "%02u", i + 1u);
        fl_ui_emit_text(l, x + 24.0f, 227.0f, 9.5f, FL_UI_ALIGN_CENTER, sel ? c->bg : c->text, buf);
        fl_ui_add_hit(ui, x, 218.0f, 48.0f, 30.0f, FL_HIT_SEQ_DETAIL, 0u, (uint16_t)i);
    }
    {
        static const char *const k_fld[4] = { "NOTE", "VEL", "GATE%", "TRIG COND" };
        char vals[4][24];
        (void)snprintf(vals[0], 24, "MIDI %u", (unsigned)st.note);
        (void)snprintf(vals[1], 24, "%u", (unsigned)st.velocity);
        (void)snprintf(vals[2], 24, "%u%%", (unsigned)st.gate_pct);
        (void)snprintf(vals[3], 24, "%s", k_trig_nm[st.trig_cond % 17u]);
        for (i = 0u; i < 4u; ++i) {
            float x = 32.0f + (float)i * 226.0f;
            fl_ui_emit_rect(l, x, 278.0f, 212.0f, 110.0f, 7.0f, c->bg);
            fl_ui_emit_text(l, x + 106.0f, 294.0f, 10.0f, FL_UI_ALIGN_CENTER, c->text_dim, k_fld[i]);
            fl_ui_emit_text(l, x + 106.0f, 326.0f, 18.0f, FL_UI_ALIGN_CENTER, c->accent, vals[i]);
            fl_ui_emit_rect(l, x + 16.0f, 356.0f, 80.0f, 24.0f, 4.0f, c->card_alt);
            fl_ui_emit_text(l, x + 56.0f, 362.0f, 12.0f, FL_UI_ALIGN_CENTER, c->text, "-");
            fl_ui_add_hit(ui, x + 16.0f, 356.0f, 80.0f, 24.0f, FL_HIT_SEQ_DETAIL, (uint16_t)(1u + i * 2u), 0u);
            fl_ui_emit_rect(l, x + 116.0f, 356.0f, 80.0f, 24.0f, 4.0f, c->card_alt);
            fl_ui_emit_text(l, x + 156.0f, 362.0f, 12.0f, FL_UI_ALIGN_CENTER, c->text, "+");
            fl_ui_add_hit(ui, x + 116.0f, 356.0f, 80.0f, 24.0f, FL_HIT_SEQ_DETAIL, (uint16_t)(2u + i * 2u), 0u);
        }
    }
}

static void render_seq_genlab(fl_ui_t *ui, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    static const char *const k_gl[8] = {
        "EUCLID", "AKSAK", "POLY", "CANON", "FL-PAT", "MARKOV", "L-SYS", "CA-1D"
    };
    uint32_t i;
    fl_ui_draw_card(c, l, "GEN LAB 40 ALGORITHMIC SEQUENCING", "TAP ALGORITHM & GENERATE");
    for (i = 0u; i < 8u; ++i) {
        uint32_t col = i & 3u, row = i >> 2u;
        float x = 32.0f + (float)col * 226.0f;
        float y = 230.0f + (float)row * 74.0f;
        int act = (ui->gen_algo == i);
        fl_ui_emit_rect(l, x, y, 212.0f, 60.0f, 6.0f, act ? c->accent : c->bg);
        fl_ui_emit_outline(l, x, y, 212.0f, 60.0f, 6.0f, 1.0f, act ? c->accent : c->border);
        fl_ui_emit_text(l, x + 106.0f, y + 22.0f, 13.0f, FL_UI_ALIGN_CENTER, act ? c->bg : c->text, k_gl[i]);
        fl_ui_add_hit(ui, x, y, 212.0f, 60.0f, FL_HIT_GEN_ALGO, (uint16_t)i, 0u);
    }
    fl_ui_emit_rect(l, 32.0f, 404.0f, 896.0f, 64.0f, 8.0f, c->accent2);
    fl_ui_emit_text(l, 480.0f, 428.0f, 17.0f, FL_UI_ALIGN_CENTER, c->bg, "GENERATE PATTERN -> ACTIVE TRACK");
    fl_ui_add_hit(ui, 32.0f, 404.0f, 896.0f, 64.0f, FL_HIT_GEN_RUN, 0u, 0u);
}

static void render_seq_auto(fl_ui_t *ui, const fl_core_t *core,
                            const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t at = fl_core_get_active_track(core), p;
    float px[64], py[64];
    fl_ui_draw_card(c, l, "FL-AUTO 64-POINT AUTOMATION & SMF PLAYER", "DRAW CURVE DIRECTLY");
    fl_ui_emit_rect(l, 32.0f, 224.0f, 896.0f, 220.0f, 6.0f, c->bg);
    fl_ui_emit_outline(l, 32.0f, 224.0f, 896.0f, 220.0f, 6.0f, 1.0f, c->border);
    for (p = 0u; p < FL_AUTO_LANE_POINTS; ++p) {
        float v = fl_ui_clampf(fl_core_get_auto_lane_point(core, at, p), 0.0f, 1.0f);
        px[p] = 44.0f + ((float)p / 63.0f) * 872.0f;
        py[p] = 432.0f - v * 196.0f;
    }
    fl_ui_emit_poly(l, px, py, FL_AUTO_LANE_POINTS, 2.5f, c->accent);
    fl_ui_add_hit(ui, 32.0f, 224.0f, 896.0f, 220.0f, FL_HIT_AUTO_PT, 0u, 0u);
    fl_ui_emit_rect(l, 32.0f, 464.0f, 180.0f, 38.0f, 6.0f, c->danger);
    fl_ui_emit_text(l, 122.0f, 477.0f, 11.0f, FL_UI_ALIGN_CENTER, c->bg, "CLEAR LANE");
    fl_ui_add_hit(ui, 32.0f, 464.0f, 180.0f, 38.0f, FL_HIT_AUTO_PT, 1u, 0u);
    fl_ui_emit_text(l, 240.0f, 477.0f, 10.5f, FL_UI_ALIGN_LEFT, c->text_dim,
                    "Linear SMF Type 0/1 streaming & Loop A-B available via fl_smf.c.");
}

void fl_ui_grp_seq_render(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                          const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t sub = ui->subpage[FL_UI_GRP_SEQ];
    if (sub == 1u) { render_seq_detail(ui, core, seq, c, l); }
    else if (sub == 2u) { render_seq_genlab(ui, c, l); }
    else if (sub == 3u) { fl_ui_render_livegen(ui, core, seq, c, l); }
    else if (sub == 4u) { fl_ui_render_arranger(ui, core, seq, c, l); }
    else if (sub == 5u) { render_seq_auto(ui, core, c, l); }
    else { render_seq_step(ui, core, seq, c, l); }
}

int fl_ui_grp_seq_hit(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq,
                      const fl_ui_hit_t *h, float x, float y)
{
    uint32_t at = fl_core_get_active_track(core) % FL_SEQ_MAX_TRACKS;
    switch ((fl_ui_hit_kind_t)h->kind) {
    case FL_HIT_SEQ_PAGE:
        ui->seq_page = (uint8_t)((h->arg0 != 0u) ? ((ui->seq_page + 1u) % 64u) : ((ui->seq_page + 63u) % 64u));
        return 1;
    case FL_HIT_SEQ_DETAIL:
        if (h->arg0 == 0u) { ui->seq_sel_step = (uint8_t)(h->arg1 & 15u); return 1; }
        if (seq != NULL) {
            fl_seq_step_t st;
            uint32_t sidx = (uint32_t)ui->seq_page * 16u + (ui->seq_sel_step & 15u);
            if (fl_seq_get_step(seq, at, sidx, &st)) {
                int dir = (h->arg0 & 1u) ? -1 : 1;
                uint32_t fld = (h->arg0 - 1u) / 2u;
                if (fld == 0u) { int n = (int)st.note + dir; st.note = (uint8_t)(n < 0 ? 0 : (n > 127 ? 127 : n)); }
                else if (fld == 1u) { int v = (int)st.velocity + dir * 8; st.velocity = (uint8_t)(v < 1 ? 1 : (v > 127 ? 127 : v)); }
                else if (fld == 2u) { int g = (int)st.gate_pct + dir * 5; st.gate_pct = (uint8_t)(g < 5 ? 5 : (g > 100 ? 100 : g)); }
                else { st.trig_cond = (uint8_t)((st.trig_cond + (uint8_t)(dir > 0 ? 1 : 16)) % 17u); }
                (void)fl_seq_set_step(seq, at, sidx, &st);
            }
        }
        return 1;
    case FL_HIT_AUTO_PT:
        if (h->arg0 == 1u) { fl_core_clear_auto_lane(core, at); return 1; }
        {
            uint32_t pt = (uint32_t)fl_ui_clampf(((x - h->x) / h->w) * 63.0f, 0.0f, 63.0f);
            float v = fl_ui_clampf(1.0f - (y - h->y) / h->h, 0.0f, 1.0f);
            fl_core_set_auto_lane_point(core, at, pt, v);
            fl_core_set_auto_lane_config(core, at, 1, (uint32_t)FL_PARAM_FILTER_CUTOFF, 1.0f);
            return 1;
        }
    default:
        break;
    }
    return 0;
}
