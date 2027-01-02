/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* v2.8.0 Core UI Deep Pages (11 groups / 106 fixed + 6 ctx = 112 pages):
 * EDIT: WSEQ 4L (10), SLICE 32 (11), LABYRNTH (12), B3/SUBH (13); ENV: VEC ENV (6);
 * LFO: TIDE 1-3 (8), SWARM 8 (9); FX: RTNEURAL (10);
 * SEQ: GENLAB 3 (16), GENLAB 4 (17), ARCHITCT (18), LABY SEQ (19), GEN LIVE (20);
 * SYS: SYNTHDSL (7), AUDIO/WT (8), BENCH QC (9); plus full 112-page [NAV] map.
 * Zero globals, zero heap allocation, 100% theme tokens, 960x600 crisp layout. */

#include "fl_ui_internal.h"
#include "fl_v2/fl_bench.h"
#include "fl_v2/fl_deep_parity.h"
#include "fl_v2/fl_fx.h"
#include "fl_v2/fl_gen_pro.h"
#include "fl_v2/fl_organic_mod.h"
#include "fl_v2/fl_presets.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define FL_V28_TAU 6.28318530717958647692f

static const char *const k_ws_dir[4]   = { "FWD", "REV", "PING", "RND" };
static const char *const k_ws_sync[8]  = { "FREE", "1/32", "1/16", "1/8", "1/4", "1/2", "1B", "2B" };
static const char *const k_ws_ln[5]    = { "WAVE", "TIME", "PTCH", "SHAP", "PROB" };
static const char *const k_b3_lbl[9]   = { "16'", "5+'", "8'", "4'", "2+'", "2'", "1+'", "1-'", "1'" };
static const char *const k_b3_cv[8]    = { "AUTO", "OFF", "V1", "V2", "V3", "C1", "C2", "C3" };
static const char *const k_b3_mic[4]   = { "AUTO", "CLOSE", "MID", "FAR" };
static const char *const k_vec_lp[3]   = { "ONCE", "LOOP", "PING" };
static const char *const k_gen_md[3]   = { "PRINT", "LIVE", "AUTO-S" };
static const char *const k_arch_mt[4]  = { "4/4", "POLY3457", "AKSAK", "AMB/ENO" };
static const uint8_t     k_arch_b[4]   = { 4u, 8u, 16u, 32u };
static const char *const k_speac[5]    = { "STMT", "EXT", "ANT", "CLMX", "CONS" };
static const char *const k_dsl_nm[6]   = { "FM BELL", "WEST FOLD", "ACID SAW", "SUB DRONE", "NOISE PERC", "TRI PAD" };
static const char *const k_dsl_src[6]  = {
    "SIN 0 0 2.0 0\nSIN 0 0 1.0 180\nTANH 1 0 1.4 0\nOUT 2 0 1 0",
    "TRI 0 0 1.0 0\nFOLD 0 0 3.2 0\nLPF 1 0 0.25 0\nOUT 2 0 1 0",
    "SAW 0 0 1.0 0\nLPF 0 0 0.14 0\nTANH 1 0 2.4 0\nOUT 2 0 1 0",
    "SIN 0 0 0.5 0\nSAW 0 0 1.0 0\nADD 0 1 0 0\nLPF 2 0 0.12 0\nOUT 3 0 1 0",
    "NOISE 0 0 1 0\nLPF 0 0 0.28 0\nFOLD 1 0 2.2 0\nOUT 2 0 1 0",
    "TRI 0 0 1.0 0\nSIN 0 0 1.005 0\nADD 0 1 0 0\nLPF 2 0 0.20 0\nOUT 3 0 1 0"
};

static fl_wseq_lane_cfg_t *ws_lane(fl_wseq_user_cfg_t *u, uint32_t lane) {
    switch (lane % 5u) {
    case 0u: return &u->wave; case 1u: return &u->timing; case 2u: return &u->pitch;
    case 3u: return &u->shape; default: return &u->prob;
    }
}
static float ws_max_val(uint32_t lane) { static const float k[5] = { 31.0f, 6.0f, 48.0f, 3.0f, 100.0f }; return k[lane % 5u]; }
static uint8_t ws_map_val(uint32_t lane, float n) {
    uint32_t l = lane % 5u; float c = fl_ui_clampf(n, 0.0f, 1.0f);
    if (l == 1u) { return (uint8_t)(1.0f + c * 5.0f + 0.5f); }
    return (uint8_t)(c * ws_max_val(l) + 0.5f);
}
static const fl_wseq_lane_cfg_t *ws_lanec(const fl_wseq_user_cfg_t *u, uint32_t lane)
{
    switch (lane % 5u) {
    case 0u: return &u->wave;   case 1u: return &u->timing;
    case 2u: return &u->pitch;  case 3u: return &u->shape;
    default: return &u->prob;
    }
}
static void load_dp(const fl_core_t *core, uint32_t at, fl_deep_parity_state_t *dp)
{
    fl_deep_parity_init(dp);
    (void)fl_core_get_deep_parity(core, at, dp);
}
static void push_laby(fl_ui_t *ui, fl_core_t *core, uint32_t at)
{
    (void)fl_core_set_labyrinth_cfg(core, at, ui->v28_lab_reg_a, ui->v28_lab_reg_b,
                                    ui->v28_lab_bits, ui->v28_lab_bits,
                                    ui->v28_lab_chain, ui->v28_lab_freeze, ui->v28_lab_corrupt);
}
static void btn(fl_ui_t *ui, fl_ui_cmd_list_t *l, const fl_ui_colors_t *c,
                float x, float y, float w, float h, const char *lbl,
                int act, uint32_t col, uint16_t a0)
{
    fl_ui_emit_rect(l, x, y, w, h, 5.0f, act ? col : c->card_alt);
    fl_ui_emit_outline(l, x, y, w, h, 5.0f, act ? 1.5f : 0.9f, act ? col : c->border);
    fl_ui_emit_text(l, x + w * 0.5f, y + (h - 10.0f) * 0.5f, 9.2f,
                    FL_UI_ALIGN_CENTER, act ? c->bg : c->text, lbl);
    fl_ui_add_hit(ui, x, y, w, h, FL_HIT_V28_ACT, a0, 0u);
}
static void hbar(fl_ui_t *ui, fl_ui_cmd_list_t *l, const fl_ui_colors_t *c,
                 float x, float y, float w, float h, float norm01,
                 uint32_t col, const char *txt, uint16_t a0)
{
    fl_ui_emit_rect(l, x, y, w, h, 6.0f, c->bg);
    fl_ui_emit_rect(l, x, y, w * fl_ui_clampf(norm01, 0.0f, 1.0f), h, 6.0f, col);
    fl_ui_emit_outline(l, x, y, w, h, 6.0f, 1.0f, c->border);
    if (txt != NULL) {
        fl_ui_emit_text(l, x + w * 0.5f, y + (h - 10.0f) * 0.5f, 9.6f, FL_UI_ALIGN_CENTER, c->text, txt);
    }
    fl_ui_add_hit(ui, x, y, w, h, FL_HIT_V28_ACT, a0, 0u);
}
static void draw_laby_sr(fl_ui_cmd_list_t *l, const fl_ui_colors_t *c,
                         float x, float y, float w, float h,
                         uint16_t ra, uint16_t rb, uint8_t bits, uint8_t frz)
{
    uint32_t nb = (bits >= 12u) ? 16u : 8u, i;
    float cw = (w - 24.0f) / (float)nb;
    fl_ui_emit_rect(l, x, y, w, h, 6.0f, c->bg);
    fl_ui_emit_outline(l, x, y, w, h, 6.0f, 1.0f, frz ? c->warn : c->border);
    for (i = 0u; i < nb; ++i) {
        float bx = x + 12.0f + (float)i * cw + 2.0f;
        fl_ui_emit_rect(l, bx, y + 22.0f, cw - 4.0f, 28.0f, 3.0f, ((ra >> i) & 1u) ? c->accent : c->grid);
        fl_ui_emit_rect(l, bx, y + 60.0f, cw - 4.0f, 28.0f, 3.0f, ((rb >> i) & 1u) ? c->warn : c->grid);
    }
    fl_ui_emit_text(l, x + 14.0f, y + 7.0f, 8.2f, FL_UI_ALIGN_LEFT, c->accent, "REG A (PITCH / TRIG)");
    fl_ui_emit_text(l, x + w - 14.0f, y + 7.0f, 8.2f, FL_UI_ALIGN_RIGHT,
                    frz ? c->warn : c->text_dim, frz ? "FROZEN" : "BIT-FLIP RUN");
    fl_ui_emit_text(l, x + 14.0f, y + 95.0f, 8.2f, FL_UI_ALIGN_LEFT, c->warn, "REG B (TIMBRE / GATE)");
}
static void draw_gen_footer(fl_ui_t *ui, fl_ui_cmd_list_t *l, const fl_ui_colors_t *c,
                            float y, uint8_t mode, float chaos)
{
    uint32_t i;
    char buf[32];
    for (i = 0u; i < 3u; ++i) {
        btn(ui, l, c, 32.0f + (float)i * 124.0f, y, 114.0f, 44.0f,
            k_gen_md[i], (mode % 3u) == i, c->accent2, (uint16_t)(220u + i));
    }
    (void)snprintf(buf, sizeof(buf), "CHAOS %.0f%%", (double)(chaos * 100.0f));
    hbar(ui, l, c, 424.0f, y + 3.0f, 504.0f, 38.0f, chaos, c->warn, buf, 223u);
}

/* --------------------- 112-Page [NAV] Signal-Flow Map --------------------- */
void fl_ui_v28_render_nav_map(fl_ui_t *ui, const fl_core_t *core,
                              const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t g, p;
    (void)core;
    fl_ui_emit_rect(l, 8.0f, 134.0f, 944.0f, 416.0f, 10.0f, c->panel);
    fl_ui_emit_outline(l, 8.0f, 134.0f, 944.0f, 416.0f, 10.0f, 1.8f, c->accent);
    fl_ui_emit_text(l, 26.0f, 146.0f, 11.2f, FL_UI_ALIGN_LEFT, c->accent,
                    "SIGNAL-FLOW MAP  [NAV]  ·  11 GROUPS / 106 FIXED + 6 CTX = 112 PAGES");
    fl_ui_emit_rect(l, 848.0f, 142.0f, 88.0f, 26.0f, 5.0f, c->card_alt);
    fl_ui_emit_outline(l, 848.0f, 142.0f, 88.0f, 26.0f, 5.0f, 1.0f, c->accent2);
    fl_ui_emit_text(l, 892.0f, 149.5f, 9.5f, FL_UI_ALIGN_CENTER, c->text, "CLOSE");
    fl_ui_add_hit(ui, 844.0f, 139.0f, 96.0f, 32.0f, FL_HIT_NAV_TOGGLE, 0u, 0u);
    {
        float row_y = 176.0f;
        for (g = 0u; g < (uint32_t)FL_UI_GRP_COUNT; ++g) {
            uint32_t cnt = fl_ui_group_page_count((fl_ui_group_t)g);
            int cur_g = ((uint32_t)ui->active_group == g);
            uint32_t split_rows = (g == (uint32_t)FL_UI_GRP_SEQ && cnt > 12u) ? 2u : 1u;
            uint32_t r_idx;
            float rh = 24.5f;
            fl_ui_emit_rect(l, 20.0f, row_y, 92.0f, (split_rows == 2u) ? (rh * 2.0f + 4.5f) : rh,
                            4.0f, cur_g ? c->accent : c->card_alt);
            fl_ui_emit_outline(l, 20.0f, row_y, 92.0f, (split_rows == 2u) ? (rh * 2.0f + 4.5f) : rh,
                               4.0f, 1.0f, cur_g ? c->accent : c->border);
            fl_ui_emit_text(l, 66.0f, row_y + ((split_rows == 2u) ? 21.0f : 7.5f), 9.0f,
                            FL_UI_ALIGN_CENTER, cur_g ? c->bg : c->text, fl_ui_group_name((fl_ui_group_t)g));
            fl_ui_add_hit(ui, 20.0f, row_y, 92.0f, (split_rows == 2u) ? (rh * 2.0f + 4.5f) : rh,
                          FL_HIT_NAV_JUMP, (uint16_t)g, (uint16_t)ui->subpage[g]);
            for (r_idx = 0u; r_idx < split_rows; ++r_idx) {
                uint32_t p0 = (split_rows == 2u && r_idx == 1u) ? ((cnt + 1u) / 2u) : 0u;
                uint32_t p1 = (split_rows == 2u && r_idx == 0u) ? ((cnt + 1u) / 2u) : cnt;
                uint32_t rc = (p1 > p0) ? (p1 - p0) : 1u;
                float cw = 816.0f / (float)rc;
                float ry = row_y + (float)r_idx * (rh + 4.5f);
                if (cw > 128.0f) { cw = 128.0f; }
                for (p = p0; p < p1; ++p) {
                    float px = 120.0f + (float)(p - p0) * cw;
                    int cur = (cur_g && ui->subpage[g] == p);
                    float fpx = (rc > 12u) ? 5.6f : ((rc > 9u) ? 6.4f : 7.2f);
                    fl_ui_emit_rect(l, px, ry, cw - 3.0f, rh, 3.5f, cur ? c->accent2 : c->card);
                    fl_ui_emit_outline(l, px, ry, cw - 3.0f, rh, 3.5f, cur ? 1.4f : 0.7f,
                                       cur ? c->accent2 : c->border);
                    fl_ui_emit_text(l, px + (cw - 3.0f) * 0.5f, ry + 8.0f, fpx, FL_UI_ALIGN_CENTER,
                                    cur ? c->bg : c->text, fl_ui_page_title((fl_ui_group_t)g, p));
                    fl_ui_add_hit(ui, px, ry, cw - 3.0f, rh, FL_HIT_NAV_JUMP, (uint16_t)g, (uint16_t)p);
                }
            }
            row_y += (float)split_rows * (rh + 4.5f);
        }
    }
}

/* --------------------- EDIT 10..13, ENV 6, LFO 8..9, FX 10 ---------------- */
static void r_wseq(fl_ui_t *ui, const fl_core_t *core, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t at = fl_core_get_active_track(core), i;
    fl_deep_parity_state_t dp;
    const fl_wseq_user_cfg_t *ws;
    const fl_wseq_lane_cfg_t *ln;
    char buf[72];
    load_dp(core, at, &dp);
    ws = &dp.wseq[ui->v28_wseq_slot & 3u];
    ln = ws_lanec(ws, ui->v28_wseq_lane);
    (void)snprintf(buf, sizeof(buf), "SLOT %u · %s · %s · %s", (unsigned)(ui->v28_wseq_slot & 3u) + 1u,
                   k_ws_ln[ui->v28_wseq_lane % 5u], k_ws_dir[ln->dir & 3u], k_ws_sync[ws->sync_div & 7u]);
    fl_ui_draw_card(c, l, "WSEQ 2.0 — 4-SLOT x 5-LANE WAVE SEQUENCER", buf);
    for (i = 0u; i < 4u; ++i) {
        (void)snprintf(buf, sizeof(buf), "S%u", i + 1u);
        btn(ui, l, c, 32.0f + (float)i * 76.0f, 200.0f, 70.0f, 28.0f, buf,
            (ui->v28_wseq_slot & 3u) == i, c->accent, (uint16_t)(10u + i));
    }
    for (i = 0u; i < 5u; ++i) {
        btn(ui, l, c, 348.0f + (float)i * 68.0f, 200.0f, 62.0f, 28.0f, k_ws_ln[i],
            (ui->v28_wseq_lane % 5u) == i, c->accent2, (uint16_t)(20u + i));
    }
    btn(ui, l, c, 698.0f, 200.0f, 74.0f, 28.0f, k_ws_dir[ln->dir & 3u], 0, c->warn, 30u);
    btn(ui, l, c, 778.0f, 200.0f, 74.0f, 28.0f, k_ws_sync[ws->sync_div & 7u], 0, c->warn, 31u);
    btn(ui, l, c, 858.0f, 200.0f, 70.0f, 28.0f, "DICE", 1, c->warn, 32u);
    fl_ui_emit_rect(l, 32.0f, 240.0f, 896.0f, 250.0f, 6.0f, c->bg);
    fl_ui_emit_outline(l, 32.0f, 240.0f, 896.0f, 250.0f, 6.0f, 1.0f, c->border);
    for (i = 0u; i < FL_DEEP_WSEQ_STEPS; ++i) {
        float bx = 42.0f + (float)i * 55.0f;
        float bh = fl_ui_clampf((float)ln->val[i] / ws_max_val(ui->v28_wseq_lane), 0.04f, 1.0f) * 212.0f;
        fl_ui_emit_rect(l, bx, 468.0f - bh, 42.0f, bh, 3.0f,
                        (i < ln->length) ? ((i & 1u) ? c->accent2 : c->accent) : c->grid);
        (void)snprintf(buf, sizeof(buf), "%02u", i + 1u);
        fl_ui_emit_text(l, bx + 21.0f, 474.0f, 8.0f, FL_UI_ALIGN_CENTER, c->text_dim, buf);
        fl_ui_add_hit(ui, bx - 4.0f, 240.0f, 50.0f, 248.0f, FL_HIT_V28_ACT, (uint16_t)(40u + i), 0u);
    }
    fl_ui_emit_text(l, 32.0f, 504.0f, 9.5f, FL_UI_ALIGN_LEFT, c->text_dim,
                    "Tap any step bar to edit; E1..E8 sculpt steps 1-8 of active lane.");
}

static void r_slice(fl_ui_t *ui, const fl_core_t *core, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t at = fl_core_get_active_track(core), i;
    fl_deep_parity_state_t dp;
    const fl_slice_item_t *it;
    char buf[80];
    load_dp(core, at, &dp);
    it = &dp.slice.slices[ui->v28_slice_sel & 15u];
    (void)snprintf(buf, sizeof(buf), "ACTIVE %u · TIME-LOCK %s · LAZY %s",
                   (unsigned)dp.slice.active_slices, dp.slice.time_lock ? "ON" : "OFF",
                   dp.slice.lazy_chop ? "ON" : "OFF");
    fl_ui_draw_card(c, l, "SLICE PRO 16/32 — CHOP, PITCH, REVERSE & CHOKE", buf);
    btn(ui, l, c, 32.0f,  200.0f, 128.0f, 30.0f, "COUNT",     0, c->accent,  80u);
    btn(ui, l, c, 168.0f, 200.0f, 118.0f, 30.0f, "TIME-LOCK", dp.slice.time_lock, c->accent, 81u);
    btn(ui, l, c, 294.0f, 200.0f, 118.0f, 30.0f, "LAZY CHOP", dp.slice.lazy_chop, c->accent2, 82u);
    btn(ui, l, c, 420.0f, 200.0f, 120.0f, 30.0f, "AUTO-CHOP", 1, c->warn,    83u);
    btn(ui, l, c, 558.0f, 200.0f, 82.0f,  30.0f, "REV",       it->reverse, c->danger, 84u);
    btn(ui, l, c, 648.0f, 200.0f, 94.0f,  30.0f, "CHOKE",     it->choke_grp > 0u, c->accent2, 85u);
    btn(ui, l, c, 750.0f, 200.0f, 84.0f,  30.0f, "PTCH -",    0, c->text,    86u);
    btn(ui, l, c, 842.0f, 200.0f, 86.0f,  30.0f, "PTCH +",    0, c->text,    87u);
    for (i = 0u; i < FL_DEEP_SLICE_COUNT; ++i) {
        const fl_slice_item_t *s = &dp.slice.slices[i];
        float x = 32.0f + (float)(i & 7u) * 113.0f, y = 246.0f + (float)(i >> 3u) * 102.0f;
        int sel = ((ui->v28_slice_sel & 15u) == i), on = (i < dp.slice.active_slices);
        uint32_t tcol = fl_ui_track_color(ui->palette, i & 7u);
        fl_ui_emit_rect(l, x, y, 105.0f, 90.0f, 6.0f, sel ? c->card_alt : c->bg);
        fl_ui_emit_outline(l, x, y, 105.0f, 90.0f, 6.0f, sel ? 2.0f : 1.0f, sel ? tcol : (on ? c->border : c->grid));
        (void)snprintf(buf, sizeof(buf), "S%02u %s", i + 1u, s->reverse ? "R" : "F");
        fl_ui_emit_text(l, x + 52.5f, y + 14.0f, 10.0f, FL_UI_ALIGN_CENTER, on ? tcol : c->text_dim, buf);
        (void)snprintf(buf, sizeof(buf), "%+dst G%u", (int)s->pitch_st, (unsigned)s->gain_q7);
        fl_ui_emit_text(l, x + 52.5f, y + 42.0f, 8.6f, FL_UI_ALIGN_CENTER, c->text, buf);
        fl_ui_emit_rect(l, x + 12.0f, y + 66.0f, 81.0f * fl_ui_clampf((float)s->gain_q7 / 127.0f, 0.05f, 1.0f), 8.0f, 3.0f, on ? tcol : c->grid);
        fl_ui_add_hit(ui, x, y, 105.0f, 90.0f, FL_HIT_V28_ACT, (uint16_t)(60u + i), 0u);
    }
    (void)snprintf(buf, sizeof(buf), "SEL S%02u · Start %u%% · Pitch %+dst · Gain %u · Choke %u",
                   (unsigned)(ui->v28_slice_sel & 15u) + 1u, (unsigned)it->start_pct,
                   (int)it->pitch_st, (unsigned)it->gain_q7, (unsigned)it->choke_grp);
    fl_ui_emit_text(l, 32.0f, 470.0f, 11.0f, FL_UI_ALIGN_LEFT, c->accent2, buf);
}

static void r_laby_edit(fl_ui_t *ui, const fl_core_t *core, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t at = fl_core_get_active_track(core), i;
    float px[48], py[48];
    char buf[72];
    (void)snprintf(buf, sizeof(buf), "T%u · %u-BIT · %s · CORRUPT %.0f%%", at + 1u,
                   (unsigned)ui->v28_lab_bits, ui->v28_lab_chain ? "CHAIN 16" : "PARALLEL",
                   (double)(ui->v28_lab_corrupt * 100.0f));
    fl_ui_draw_card(c, l, "LABYRINTH — PARALLEL WAVEFOLD <-> SVF + DUAL SR", buf);
    draw_laby_sr(l, c, 32.0f, 206.0f, 520.0f, 118.0f,
                 ui->v28_lab_reg_a, ui->v28_lab_reg_b, ui->v28_lab_bits, ui->v28_lab_freeze);
    fl_ui_emit_rect(l, 568.0f, 206.0f, 360.0f, 118.0f, 6.0f, c->bg);
    fl_ui_emit_outline(l, 568.0f, 206.0f, 360.0f, 118.0f, 6.0f, 1.0f, c->border);
    for (i = 0u; i < 48u; ++i) {
        float t = (float)i / 47.0f;
        px[i] = 582.0f + t * 332.0f;
        py[i] = 265.0f - sinf(sinf(t * FL_V28_TAU * 2.0f) * (1.5f + ui->v28_lab_corrupt * 4.0f)) * 42.0f;
    }
    fl_ui_emit_poly(l, px, py, 48u, 2.2f, c->accent2);
    fl_ui_emit_text(l, 582.0f, 214.0f, 8.5f, FL_UI_ALIGN_LEFT, c->accent2, "WEST WAVEFOLDER");
    btn(ui, l, c, 32.0f,  344.0f, 170.0f, 44.0f, ui->v28_lab_bits >= 12u ? "BITS: 16" : "BITS: 8", 1, c->accent, 90u);
    btn(ui, l, c, 214.0f, 344.0f, 170.0f, 44.0f, ui->v28_lab_chain ? "CHAINED 16" : "PARALLEL", ui->v28_lab_chain, c->accent2, 91u);
    btn(ui, l, c, 396.0f, 344.0f, 170.0f, 44.0f, ui->v28_lab_freeze ? "FREEZE: ON" : "FREEZE: OFF", ui->v28_lab_freeze, c->warn, 92u);
    btn(ui, l, c, 578.0f, 344.0f, 170.0f, 44.0f, "CLOCK STEP", 1, c->accent2, 93u);
    hbar(ui, l, c, 32.0f, 434.0f, 896.0f, 36.0f, ui->v28_lab_corrupt, c->warn, "BIT-FLIP CORRUPT PROBABILITY", 94u);
}

static void r_b3_subh(fl_ui_t *ui, const fl_core_t *core, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t at = fl_core_get_active_track(core), i;
    fl_deep_parity_state_t dp;
    char buf[72];
    load_dp(core, at, &dp);
    (void)snprintf(buf, sizeof(buf), "B3 C/V %s · LESLIE %s · SUBH 4-DIV",
                   k_b3_cv[dp.b3.cv_mode & 7u], k_b3_mic[dp.b3.leslie_mic & 3u]);
    fl_ui_draw_card(c, l, "TONEWHEEL B3 DRAWBARS & SUBHARMONICON DIVIDERS", buf);
    for (i = 0u; i < FL_DEEP_B3_BARS; ++i) {
        float x = 32.0f + (float)i * 58.0f, bh = fl_ui_clampf((float)dp.b3.bars[i] / 8.0f, 0.03f, 1.0f) * 188.0f;
        uint32_t col = (i < 3u) ? c->warn : ((i < 6u) ? c->accent : c->accent2);
        fl_ui_emit_rect(l, x, 224.0f, 46.0f, 196.0f, 5.0f, c->bg);
        fl_ui_emit_rect(l, x + 6.0f, 416.0f - bh, 34.0f, bh, 3.0f, col);
        fl_ui_emit_text(l, x + 23.0f, 426.0f, 8.8f, FL_UI_ALIGN_CENTER, c->text, k_b3_lbl[i]);
        (void)snprintf(buf, sizeof(buf), "%u", (unsigned)dp.b3.bars[i]);
        fl_ui_emit_text(l, x + 23.0f, 208.0f, 8.8f, FL_UI_ALIGN_CENTER, col, buf);
        fl_ui_add_hit(ui, x, 224.0f, 46.0f, 196.0f, FL_HIT_V28_ACT, (uint16_t)(100u + i), 0u);
    }
    btn(ui, l, c, 32.0f, 456.0f, 240.0f, 38.0f, k_b3_cv[dp.b3.cv_mode & 7u], 1, c->accent, 110u);
    btn(ui, l, c, 286.0f, 456.0f, 260.0f, 38.0f, k_b3_mic[dp.b3.leslie_mic & 3u], 1, c->accent2, 111u);
    fl_ui_emit_text(l, 576.0f, 208.0f, 9.5f, FL_UI_ALIGN_LEFT, c->accent2, "SUBHARMONICON 4-DIV (1..16) & LEVEL");
    for (i = 0u; i < FL_DEEP_SUBH_DIVS; ++i) {
        float y = 232.0f + (float)i * 64.0f;
        (void)snprintf(buf, sizeof(buf), "/%u", (unsigned)dp.subh.div[i]);
        btn(ui, l, c, 576.0f, y, 74.0f, 44.0f, buf, 1, c->warn, (uint16_t)(112u + i));
        hbar(ui, l, c, 660.0f, y + 6.0f, 264.0f, 32.0f, (float)dp.subh.lvl[i] / 127.0f, c->accent, NULL, (uint16_t)(116u + i));
    }
}

static void r_vec_env(fl_ui_t *ui, const fl_core_t *core, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t at = fl_core_get_active_track(core), i, sel = ui->v28_vec_stage & 3u;
    fl_deep_parity_state_t dp;
    float px[5], py[5];
    char buf[72];
    load_dp(core, at, &dp);
    (void)snprintf(buf, sizeof(buf), "STAGE %u · %u ms · MODE %s", sel + 1u,
                   (unsigned)dp.vec.stage_ms[sel], k_vec_lp[dp.vec.loop_mode % 3u]);
    fl_ui_draw_card(c, l, "VEC ENV — 4-STAGE XY VECTOR ENVELOPE", buf);
    fl_ui_emit_rect(l, 32.0f, 210.0f, 440.0f, 286.0f, 8.0f, c->bg);
    fl_ui_emit_outline(l, 32.0f, 210.0f, 440.0f, 286.0f, 8.0f, 1.2f, c->border);
    fl_ui_emit_line(l, 252.0f, 214.0f, 252.0f, 492.0f, 0.9f, c->grid);
    fl_ui_emit_line(l, 36.0f, 353.0f, 468.0f, 353.0f, 0.9f, c->grid);
    for (i = 0u; i < 4u; ++i) {
        px[i] = 252.0f + fl_ui_clampf(dp.vec.stage_x[i], -1.0f, 1.0f) * 195.0f;
        py[i] = 353.0f - fl_ui_clampf(dp.vec.stage_y[i], -1.0f, 1.0f) * 124.0f;
    }
    px[4] = px[0]; py[4] = py[0];
    fl_ui_emit_poly(l, px, py, (dp.vec.loop_mode == 1u) ? 5u : 4u, 2.5f, c->accent);
    for (i = 0u; i < 4u; ++i) {
        fl_ui_emit_circle(l, px[i], py[i], (i == sel) ? 9.0f : 5.5f, (i == sel) ? c->warn : c->accent2);
    }
    fl_ui_add_hit(ui, 32.0f, 210.0f, 440.0f, 286.0f, FL_HIT_V28_ACT, 124u, 0u);
    for (i = 0u; i < 4u; ++i) {
        (void)snprintf(buf, sizeof(buf), "STG %u (%ums)", i + 1u, (unsigned)dp.vec.stage_ms[i]);
        btn(ui, l, c, 500.0f, 214.0f + (float)i * 50.0f, 428.0f, 42.0f, buf, i == sel, c->accent, (uint16_t)(120u + i));
    }
    btn(ui, l, c, 500.0f, 428.0f, 188.0f, 52.0f, k_vec_lp[dp.vec.loop_mode % 3u], 1, c->accent2, 125u);
    btn(ui, l, c, 700.0f, 428.0f, 108.0f, 52.0f, "MS -", 0, c->text, 126u);
    btn(ui, l, c, 820.0f, 428.0f, 108.0f, 52.0f, "MS +", 0, c->text, 127u);
}

static void r_tide(fl_ui_t *ui, const fl_core_t *core, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    fl_organic_mod_t om;
    uint32_t at = fl_core_get_active_track(core), t, i;
    char buf[48];
    fl_organic_mod_init(&om, 0x2800u + at);
    (void)fl_core_get_organic_mod(core, at, &om);
    fl_ui_draw_card(c, l, "TIDE 1-3 — SPROTT CHAOTIC JERK ATTRACTOR BANK", "RK4 x'''+0.6x''+x'=|x|-1");
    for (t = 0u; t < FL_TIDE_COUNT; ++t) {
        float x = 32.0f + (float)t * 304.0f, px[32], py[32];
        float rate = fl_ui_clampf(ui->v28_tide_rates[t], 0.05f, 4.0f);
        uint32_t col = (t == 0u) ? c->accent : ((t == 1u) ? c->accent2 : c->warn);
        fl_ui_emit_rect(l, x, 214.0f, 288.0f, 186.0f, 7.0f, c->bg);
        fl_ui_emit_outline(l, x, 214.0f, 288.0f, 186.0f, 7.0f, 1.0f, c->border);
        (void)snprintf(buf, sizeof(buf), "TIDE %u · %.2f Hz", t + 1u, (double)rate);
        fl_ui_emit_text(l, x + 14.0f, 224.0f, 10.0f, FL_UI_ALIGN_LEFT, col, buf);
        for (i = 0u; i < 32u; ++i) {
            float u = (float)i / 31.0f * FL_V28_TAU * (1.0f + rate * 0.5f) + om.tide[t].x;
            px[i] = x + 144.0f + sinf(u) * 108.0f * (0.45f + 0.55f * cosf(u * 0.5f + (float)t));
            py[i] = 312.0f + cosf(u * 1.5f + om.tide[t].y) * 68.0f;
        }
        fl_ui_emit_poly(l, px, py, 32u, 2.1f, col);
        hbar(ui, l, c, x, 420.0f, 288.0f, 26.0f, (rate - 0.05f) / 3.95f, col, "RATE", (uint16_t)(130u + t));
        (void)snprintf(buf, sizeof(buf), "OUT %+.2f", (double)om.tide_out[t]);
        fl_ui_emit_text(l, x + 144.0f, 456.0f, 10.0f, FL_UI_ALIGN_CENTER, c->text_dim, buf);
    }
}

static void r_swarm(const fl_core_t *core, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    fl_organic_mod_t om;
    uint32_t at = fl_core_get_active_track(core), i;
    char buf[24];
    fl_organic_mod_init(&om, 0x2800u + at);
    (void)fl_core_get_organic_mod(core, at, &om);
    fl_ui_draw_card(c, l, "SWARM 8 — ANTI-SYNCHRONOUS GOLDEN-RATIO LFO BANK", "HURWITZ PHI = 1.61803399");
    for (i = 0u; i < FL_SWARM_COUNT; ++i) {
        float x = 32.0f + (float)i * 113.0f, v = fl_ui_clampf(om.swarm_out[i], -1.0f, 1.0f);
        uint32_t col = (i & 1u) ? c->accent2 : c->accent;
        fl_ui_emit_rect(l, x, 222.0f, 102.0f, 260.0f, 7.0f, c->bg);
        fl_ui_emit_outline(l, x, 222.0f, 102.0f, 260.0f, 7.0f, 1.0f, c->border);
        fl_ui_emit_arc(l, x + 51.0f, 276.0f, 28.0f, -90.0f, 360.0f, 2.0f, c->grid);
        fl_ui_emit_arc(l, x + 51.0f, 276.0f, 28.0f, -90.0f, fl_ui_clampf(om.swarm_ph[i], 0.02f, 1.0f) * 360.0f, 4.0f, col);
        fl_ui_emit_line(l, x + 16.0f, 390.0f, x + 86.0f, 390.0f, 1.0f, c->grid);
        fl_ui_emit_rect(l, x + 36.0f, (v >= 0.0f) ? (390.0f - v * 58.0f) : 390.0f, 30.0f, fabsf(v) * 58.0f + 2.0f, 3.0f, col);
        (void)snprintf(buf, sizeof(buf), "SWM %u", i + 1u);
        fl_ui_emit_text(l, x + 51.0f, 460.0f, 9.5f, FL_UI_ALIGN_CENTER, c->text, buf);
    }
}

static void r_rtneural(fl_ui_t *ui, const fl_core_t *core, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    static const char *const k_m[3] = { "NN PREAMP", "WDF DIODE", "TUBE RACK" };
    static const uint32_t k_id[3]   = { FL_FX_NN_PREAMP, FL_FX_WDF_DIODE, FL_FX_TUBE_RACK };
    int cur = (int)fl_core_get_param(core, FL_PARAM_FX_TYPE), par = (fl_core_get_param(core, FL_PARAM_FX_ROUTING) >= 0.5f);
    uint32_t i;
    char buf[64];
    fl_ui_draw_card(c, l, "RTNEURAL / ANALOG SATURATION STAGE (INS 1)", fl_fx_type_name((fl_fx_type_t)cur));
    for (i = 0u; i < 3u; ++i) {
        btn(ui, l, c, 32.0f + (float)i * 224.0f, 224.0f, 210.0f, 52.0f, k_m[i], cur == (int)k_id[i], c->accent, (uint16_t)(140u + i));
    }
    btn(ui, l, c, 704.0f, 224.0f, 224.0f, 52.0f, par ? "ROUTE: PARALLEL" : "ROUTE: SERIES", par, c->warn, 145u);
    (void)snprintf(buf, sizeof(buf), "DRIVE / BIAS: %d%%", (int)(fl_core_get_param(core, FL_PARAM_FX_P0) * 100.0f + 0.5f));
    hbar(ui, l, c, 32.0f, 322.0f, 896.0f, 38.0f, fl_core_get_param(core, FL_PARAM_FX_P0), c->accent, buf, 143u);
    (void)snprintf(buf, sizeof(buf), "WET / DRY MIX: %d%%", (int)(fl_core_get_param(core, FL_PARAM_FX_MIX) * 100.0f + 0.5f));
    hbar(ui, l, c, 32.0f, 404.0f, 896.0f, 38.0f, fl_core_get_param(core, FL_PARAM_FX_MIX), c->accent2, buf, 144u);
    fl_ui_emit_text(l, 32.0f, 474.0f, 9.8f, FL_UI_ALIGN_LEFT, c->text_dim,
                    "Zero-malloc neural preamp, WDF diode clipper & 12AX7/EL34 tube rack.");
}

/* --------------------- SEQ 16..20 & SYS 7..9 ------------------------------ */
static void r_genlab_pro(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                         uint32_t s_algo, uint32_t count, const char *title,
                         uint16_t a_base, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t at = fl_core_get_active_track(core) % FL_SEQ_MAX_TRACKS, i, cur = s_algo;
    uint8_t mode = ui->v28_gen_mode;
    float chaos = ui->v28_gen_chaos;
    char buf[72];
    if (seq != NULL) { (void)fl_seq_gen_pro_get(seq, at, &cur, &mode, &chaos); }
    (void)snprintf(buf, sizeof(buf), "T%u · %s · %s", at + 1u, fl_gen_pro_algo_name(cur), k_gen_md[mode % 3u]);
    fl_ui_draw_card(c, l, title, buf);
    for (i = 0u; i < count; ++i) {
        btn(ui, l, c, 32.0f + (float)(i & 3u) * 226.0f, 216.0f + (float)(i >> 2u) * 62.0f,
            214.0f, 50.0f, fl_gen_pro_algo_name(s_algo + i), cur == (s_algo + i), c->accent, (uint16_t)(a_base + i));
    }
    draw_gen_footer(ui, l, c, 434.0f, mode, chaos);
}

static void r_architect(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                        const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    fl_architect_t ar;
    uint32_t i, at = fl_core_get_active_track(core) % FL_SEQ_MAX_TRACKS;
    char buf[80];
    memset(&ar, 0, sizeof(ar));
    if (seq != NULL) { (void)fl_seq_architect_get_state(seq, &ar); }
    (void)snprintf(buf, sizeof(buf), "STYLE %s · %s · %uB · SPEAC %s",
                   fl_architect_style_name(ui->v28_arch_style), k_arch_mt[ui->v28_arch_meter & 3u],
                   (unsigned)ui->v28_arch_bars, k_speac[ar.speac_state % 5u]);
    fl_ui_draw_card(c, l, "FL-ARCHITECT — 8-TRACK SONG GENERATOR (15 STYLES)", buf);
    for (i = 0u; i < 15u; ++i) {
        btn(ui, l, c, 32.0f + (float)(i % 5u) * 181.0f, 208.0f + (float)(i / 5u) * 52.0f,
            171.0f, 42.0f, fl_architect_style_name(i), ui->v28_arch_style == i, c->accent, (uint16_t)(150u + i));
    }
    btn(ui, l, c, 32.0f, 378.0f, 200.0f, 40.0f, k_arch_mt[ui->v28_arch_meter & 3u], 1, c->accent2, 165u);
    (void)snprintf(buf, sizeof(buf), "LEN: %u BARS", (unsigned)ui->v28_arch_bars);
    btn(ui, l, c, 244.0f, 378.0f, 168.0f, 40.0f, buf, 1, c->accent2, 166u);
    btn(ui, l, c, 424.0f, 378.0f, 168.0f, 40.0f, ui->v28_arch_speac ? "SPEAC: ON" : "SPEAC: OFF", ui->v28_arch_speac, c->warn, 167u);
    btn(ui, l, c, 604.0f, 378.0f, 324.0f, 40.0f, "GENERATE 8-TRACK SONG", 1, c->accent, 168u);
    btn(ui, l, c, 32.0f,  434.0f, 286.0f, 52.0f, ar.has_swap ? "SWAP A/B (READY)" : "SWAP A/B", ar.has_swap, c->warn, 169u);
    (void)snprintf(buf, sizeof(buf), "COMMIT T%u (%uB)", at + 1u, (unsigned)ui->v28_arch_bars);
    btn(ui, l, c, 332.0f, 434.0f, 286.0f, 52.0f, buf, 1, c->accent2, 170u);
    (void)snprintf(buf, sizeof(buf), "UNDO T%u", at + 1u);
    btn(ui, l, c, 632.0f, 434.0f, 296.0f, 52.0f, buf, ar.tracks[at].has_undo, c->danger, 171u);
}

static void r_laby_seq(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                       const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t at = fl_core_get_active_track(core) % FL_SEQ_MAX_TRACKS;
    fl_gen_vis_snapshot_t snap;
    uint16_t ra = ui->v28_lab_reg_a, rb = ui->v28_lab_reg_b;
    uint8_t nb = ui->v28_lab_bits, frz = ui->v28_lab_freeze;
    char buf[64];
    memset(&snap, 0, sizeof(snap));
    if (seq != NULL && fl_seq_gen_pro_get_vis(seq, at, &snap) == 0 && snap.lab_bits >= 2u) {
        ra = snap.lab_reg_a; rb = snap.lab_reg_b; nb = snap.lab_bits; frz = snap.lab_freeze;
    }
    (void)snprintf(buf, sizeof(buf), "T%u · %u-BIT · A=0x%04X B=0x%04X", at + 1u, (unsigned)nb, ra, rb);
    fl_ui_draw_card(c, l, "LABY SEQ — DUAL LFSR BIT-FLIPPING SEQUENCER", buf);
    draw_laby_sr(l, c, 32.0f, 210.0f, 896.0f, 120.0f, ra, rb, nb, frz);
    btn(ui, l, c, 32.0f,  352.0f, 210.0f, 46.0f, nb >= 12u ? "BITS: 16" : "BITS: 8", 1, c->accent, 90u);
    btn(ui, l, c, 256.0f, 352.0f, 210.0f, 46.0f, ui->v28_lab_chain ? "CHAINED" : "PARALLEL", ui->v28_lab_chain, c->accent2, 91u);
    btn(ui, l, c, 480.0f, 352.0f, 210.0f, 46.0f, frz ? "FREEZE: ON" : "FREEZE: OFF", frz, c->warn, 92u);
    btn(ui, l, c, 704.0f, 352.0f, 224.0f, 46.0f, "CLOCK / FLIP", 1, c->accent2, 93u);
    hbar(ui, l, c, 32.0f, 434.0f, 896.0f, 36.0f, ui->v28_lab_corrupt, c->warn, "BIT-FLIP CORRUPT", 94u);
}

static void r_gen_live(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                       const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t at = fl_core_get_active_track(core) % FL_SEQ_MAX_TRACKS, algo = (uint32_t)FL_GEN_PRO_TURNG;
    uint8_t mode = ui->v28_gen_mode;
    float chaos = ui->v28_gen_chaos;
    fl_gen_vis_snapshot_t snap;
    char buf[72];
    memset(&snap, 0, sizeof(snap));
    if (seq != NULL) { (void)fl_seq_gen_pro_get(seq, at, &algo, &mode, &chaos); (void)fl_seq_gen_pro_get_vis(seq, at, &snap); }
    (void)snprintf(buf, sizeof(buf), "T%u · ALGO %u %s · %s", at + 1u, algo, fl_gen_pro_algo_name(algo), k_gen_md[mode % 3u]);
    fl_ui_draw_card(c, l, "GEN LIVE — REAL-TIME GENERATIVE VISUALIZER", buf);
    fl_ui_vis_draw_gen_canvas(&snap, algo, c, l, 32.0f, 206.0f, 896.0f, 224.0f);
    draw_gen_footer(ui, l, c, 444.0f, mode, chaos);
}

static void r_synthdsl(fl_ui_t *ui, const fl_core_t *core, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t at = fl_core_get_active_track(core), nodes = 0u, i;
    char last[160], buf[64];
    last[0] = '\0';
    (void)fl_core_get_synth_dsl_status(core, at, &nodes, last, sizeof(last));
    (void)snprintf(buf, sizeof(buf), "T%u · %u / 32 NODES ACTIVE", at + 1u, nodes);
    fl_ui_draw_card(c, l, "SYNTH-DSL — BOUNDED 32-NODE LIVE-CODING VM", buf);
    for (i = 0u; i < 6u; ++i) {
        btn(ui, l, c, 32.0f + (float)(i % 3u) * 304.0f, 212.0f + (float)(i / 3u) * 52.0f,
            288.0f, 42.0f, k_dsl_nm[i], (ui->v28_dsl_preset % 6u) == i, c->accent, (uint16_t)(230u + i));
    }
    fl_ui_emit_rect(l, 32.0f, 324.0f, 896.0f, 114.0f, 6.0f, c->bg);
    fl_ui_emit_outline(l, 32.0f, 324.0f, 896.0f, 114.0f, 6.0f, 1.0f, c->border);
    {
        char line_buf[160];
        const char *src = last[0] ? last : k_dsl_src[ui->v28_dsl_preset % 6u];
        size_t k = 0u;
        while (src[k] != '\0' && k + 1u < sizeof(line_buf)) {
            line_buf[k] = (src[k] == '\n' || src[k] == '\r') ? ' ' : src[k];
            ++k;
        }
        line_buf[k] = '\0';
        fl_ui_emit_text(l, 48.0f, 370.0f, 9.6f, FL_UI_ALIGN_LEFT, c->accent2, line_buf);
    }
    btn(ui, l, c, 32.0f, 452.0f, 240.0f, 44.0f, "EVAL / COMPILE DSL", 1, c->accent, 236u);
    fl_ui_emit_text(l, 294.0f, 468.0f, 10.2f, FL_UI_ALIGN_LEFT, ui->v28_dsl_err[0] ? c->danger : c->accent2,
                    ui->v28_dsl_err[0] ? ui->v28_dsl_err : "STATUS: OK (ZERO HEAP, FUEL-SAFE)");
}

static void r_audio_wt(const fl_core_t *core, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t at = fl_core_get_active_track(core);
    char buf[96];
    fl_ui_draw_card(c, l, "AUDIO ENGINE, WAVETABLE, SF2 & IR SUBSYSTEM", "PORTABLE CORE TELEMETRY");
    (void)snprintf(buf, sizeof(buf), "ENGINES: %u · PRESETS: %u · SF2 ZONES: %u · WASM T%u: %s",
                   fl_core_engine_count(core), fl_preset_count(), fl_core_get_rompler_zone_count(core),
                   at + 1u, fl_core_is_user_wasm_loaded(core, at) ? "ON" : "EMPTY");
    fl_ui_emit_text(l, 36.0f, 232.0f, 12.0f, FL_UI_ALIGN_LEFT, c->accent, buf);
    (void)snprintf(buf, sizeof(buf), "VOICES: %u / 32 · SPSC DROPS: %llu · CORE: %s",
                   fl_core_active_voices(core), (unsigned long long)fl_core_get_dropped_events(core),
                   fl_core_version_string());
    fl_ui_emit_text(l, 36.0f, 276.0f, 11.5f, FL_UI_ALIGN_LEFT, c->accent2, buf);
    fl_ui_emit_text(l, 36.0f, 330.0f, 11.0f, FL_UI_ALIGN_LEFT, c->text, "Wavetable: 2048-pt MIP maps + UPOLS IR + DX7 .SYX / .FXP / .SCL / .KBM (off-RT).");
    fl_ui_emit_text(l, 36.0f, 384.0f, 10.5f, FL_UI_ALIGN_LEFT, c->warn, "DISPLAY: 960x600 16:10 · 11 GROUPS · 106 FIXED + 6 CTX = 112 PAGES · 33 THEMES");
}

static void r_bench_qc(fl_ui_t *ui, const fl_core_t *core, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    fl_loudness_telemetry_t ld;
    char buf[96];
    fl_core_get_loudness_telemetry(core, &ld);
    fl_ui_draw_card(c, l, "BENCH QC — RT MARGIN, BS.1770-4 & PARITY GATE", "TARGET p99 < RT BUDGET");
    (void)snprintf(buf, sizeof(buf), "M: %.1f LUFS · S: %.1f LUFS · I: %.1f LUFS · TP: %.1f dBTP",
                   (double)ld.momentary_lufs, (double)ld.short_term_lufs,
                   (double)ld.integrated_lufs, (double)ld.true_peak_db);
    fl_ui_emit_text(l, 36.0f, 228.0f, 12.5f, FL_UI_ALIGN_LEFT, c->accent2, buf);
    btn(ui, l, c, 36.0f, 276.0f, 280.0f, 52.0f, "RUN 32-VOICE BENCH", 1, c->accent, 240u);
    if (ui->bench_valid) {
        (void)snprintf(buf, sizeof(buf), "p50: %.1f us · p99: %.1f us · MARGIN: %.0f%%",
                       (double)ui->bench_p50_us, (double)ui->bench_p99_us, (double)ui->bench_margin_pct);
        fl_ui_emit_text(l, 344.0f, 294.0f, 13.0f, FL_UI_ALIGN_LEFT, c->warn, buf);
    } else {
        fl_ui_emit_text(l, 344.0f, 294.0f, 11.5f, FL_UI_ALIGN_LEFT, c->text_dim, "Tap RUN 32-VOICE BENCH to measure live render latency.");
    }
    fl_ui_emit_text(l, 36.0f, 368.0f, 11.0f, FL_UI_ALIGN_LEFT, c->text, "ZERO-GPL Apache-2.0 Core · ZERO OS HEADERS in libs/fl_ui_core · ZERO RT MALLOC");
    fl_ui_emit_text(l, 36.0f, 408.0f, 11.0f, FL_UI_ALIGN_LEFT, c->accent, "V2.8: 106+6=112 PAGES · SCENE 8x8 · GENLAB PRO 54 · FL-ARCHITECT 15");
}

/* --------------------- Render, Hit & Encoder Dispatchers ------------------ */
int fl_ui_v28_try_render(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                         const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t s = ui->subpage[ui->active_group];
    switch (ui->active_group) {
    case FL_UI_GRP_EDIT:
        if (s == 10u) { r_wseq(ui, core, c, l); return 1; }
        if (s == 11u) { r_slice(ui, core, c, l); return 1; }
        if (s == 12u) { r_laby_edit(ui, core, c, l); return 1; }
        if (s == 13u) { r_b3_subh(ui, core, c, l); return 1; }
        break;
    case FL_UI_GRP_ENV: if (s == 6u) { r_vec_env(ui, core, c, l); return 1; } break;
    case FL_UI_GRP_LFO: if (s == 8u) { r_tide(ui, core, c, l); return 1; } if (s == 9u) { r_swarm(core, c, l); return 1; } break;
    case FL_UI_GRP_FX:  if (s == 10u) { r_rtneural(ui, core, c, l); return 1; } break;
    case FL_UI_GRP_SEQ:
        if (s == 16u) { r_genlab_pro(ui, core, seq, 31u, 12u, "GEN LAB 3 (LIVE STREAM 31..42)", 180u, c, l); return 1; }
        if (s == 17u) { r_genlab_pro(ui, core, seq, 43u, 11u, "GEN LAB 4 (CLASSIC & SPATIAL 43..53)", 200u, c, l); return 1; }
        if (s == 18u) { r_architect(ui, core, seq, c, l); return 1; }
        if (s == 19u) { r_laby_seq(ui, core, seq, c, l); return 1; }
        if (s == 20u) { r_gen_live(ui, core, seq, c, l); return 1; }
        break;
    case FL_UI_GRP_SYS:
        if (s == 7u) { r_synthdsl(ui, core, c, l); return 1; }
        if (s == 8u) { r_audio_wt(core, c, l); return 1; }
        if (s == 9u) { r_bench_qc(ui, core, c, l); return 1; }
        break;
    default: break;
    }
    return 0;
}

int fl_ui_v28_hit(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq,
                  const fl_ui_hit_t *h, float x, float y)
{
    uint32_t at = fl_core_get_active_track(core), a0 = h->arg0;
    float tx = (h->w > 1.0f) ? fl_ui_clampf((x - h->x) / h->w, 0.0f, 1.0f) : 0.5f;
    float ty = (h->h > 1.0f) ? fl_ui_clampf(1.0f - (y - h->y) / h->h, 0.0f, 1.0f) : 0.5f;
    fl_deep_parity_state_t dp;
    if (h->kind != FL_HIT_V28_ACT) { return 0; }

    if (a0 >= 10u && a0 <= 13u) {
        ui->v28_wseq_slot = (uint8_t)(a0 - 10u);
        (void)fl_core_set_wseq_meta(core, at, ui->v28_wseq_slot, 0u, 2u); return 1;
    }
    if (a0 >= 20u && a0 <= 24u) { ui->v28_wseq_lane = (uint8_t)(a0 - 20u); return 1; }
    if (a0 >= 30u && a0 <= 32u) {
        fl_wseq_user_cfg_t *ws; fl_wseq_lane_cfg_t *ln;
        load_dp(core, at, &dp); ws = &dp.wseq[ui->v28_wseq_slot & 3u]; ln = ws_lane(ws, ui->v28_wseq_lane);
        if (a0 == 30u) { ln->dir = (uint8_t)((ln->dir + 1u) & 3u); }
        else if (a0 == 31u) { ws->sync_div = (uint8_t)((ws->sync_div + 1u) & 7u); }
        else { fl_deep_parity_wseq_dice(ws, ws->dice_seed + 0x9E37u); }
        (void)fl_core_set_wseq_meta(core, at, ui->v28_wseq_slot & 3u, ln->dir, ws->sync_div);
        (void)fl_core_set_deep_parity(core, at, &dp); return 1;
    }
    if (a0 >= 40u && a0 < 56u) { (void)fl_core_set_wseq_lane_step(core, at, ui->v28_wseq_slot & 3u, ui->v28_wseq_lane % 5u, a0 - 40u, ws_map_val(ui->v28_wseq_lane, ty)); return 1; }
    if (a0 >= 60u && a0 < 76u) { ui->v28_slice_sel = (uint8_t)(a0 - 60u); return 1; }
    if (a0 >= 80u && a0 <= 87u) {
        fl_slice_item_t *it;
        load_dp(core, at, &dp); it = &dp.slice.slices[ui->v28_slice_sel & 15u];
        if (a0 == 80u) { dp.slice.active_slices = (dp.slice.active_slices >= 16u) ? 4u : (uint8_t)(dp.slice.active_slices * 2u); }
        else if (a0 == 81u) { dp.slice.time_lock = dp.slice.time_lock ? 0u : 1u; }
        else if (a0 == 82u) { dp.slice.lazy_chop = dp.slice.lazy_chop ? 0u : 1u; }
        else if (a0 == 83u) { fl_deep_parity_slice_auto_chop(&dp.slice, dp.slice.active_slices); }
        else if (a0 == 84u) { it->reverse = it->reverse ? 0u : 1u; }
        else if (a0 == 85u) { it->choke_grp = (uint8_t)((it->choke_grp + 1u) % 5u); }
        else if (a0 == 86u && it->pitch_st > -24) { it->pitch_st = (int8_t)(it->pitch_st - 1); }
        else if (a0 == 87u && it->pitch_st < 24) { it->pitch_st = (int8_t)(it->pitch_st + 1); }
        (void)fl_core_set_slice_pro(core, at, dp.slice.active_slices, dp.slice.time_lock, dp.slice.lazy_chop);
        (void)fl_core_set_deep_parity(core, at, &dp); return 1;
    }
    if (a0 >= 90u && a0 <= 94u) {
        if (a0 == 90u) { ui->v28_lab_bits = (ui->v28_lab_bits >= 12u) ? 8u : 16u; }
        else if (a0 == 91u) { ui->v28_lab_chain = ui->v28_lab_chain ? 0u : 1u; }
        else if (a0 == 92u) { ui->v28_lab_freeze = ui->v28_lab_freeze ? 0u : 1u; }
        else if (a0 == 93u && !ui->v28_lab_freeze) {
            uint16_t ab = (uint16_t)(((ui->v28_lab_reg_a >> 7) ^ (ui->v28_lab_reg_a >> 5) ^ 1u) & 1u);
            uint16_t bb = (uint16_t)(((ui->v28_lab_reg_b >> 6) ^ (ui->v28_lab_reg_b >> 3)) & 1u);
            ui->v28_lab_reg_a = (uint16_t)((ui->v28_lab_reg_a << 1) | ab); ui->v28_lab_reg_b = (uint16_t)((ui->v28_lab_reg_b << 1) | bb);
        } else if (a0 == 94u) { ui->v28_lab_corrupt = tx; }
        push_laby(ui, core, at); return 1;
    }
    if (a0 >= 100u && a0 <= 119u) {
        load_dp(core, at, &dp);
        if (a0 <= 108u) { dp.b3.custom_en = 1u; dp.b3.bars[a0 - 100u] = (uint8_t)(ty * 8.0f + 0.5f); }
        else if (a0 == 110u) { dp.b3.cv_mode = (uint8_t)((dp.b3.cv_mode + 1u) & 7u); }
        else if (a0 == 111u) { dp.b3.leslie_mic = (uint8_t)((dp.b3.leslie_mic + 1u) & 3u); }
        else if (a0 <= 115u) { uint32_t d = a0 - 112u; dp.subh.custom_en = 1u; dp.subh.div[d] = (uint8_t)((dp.subh.div[d] % 16u) + 1u); }
        else { dp.subh.custom_en = 1u; dp.subh.lvl[a0 - 116u] = (uint8_t)(tx * 127.0f + 0.5f); }
        (void)fl_core_set_deep_parity(core, at, &dp); return 1;
    }
    if (a0 >= 120u && a0 <= 127u) {
        uint32_t s = ui->v28_vec_stage & 3u;
        if (a0 <= 123u) { ui->v28_vec_stage = (uint8_t)(a0 - 120u); return 1; }
        load_dp(core, at, &dp);
        if (a0 == 124u) { dp.vec.stage_x[s] = tx * 2.0f - 1.0f; dp.vec.stage_y[s] = ty * 2.0f - 1.0f; }
        else if (a0 == 125u) { dp.vec.loop_mode = (uint8_t)((dp.vec.loop_mode + 1u) % 3u); }
        else if (a0 == 126u && dp.vec.stage_ms[s] > 40u) { dp.vec.stage_ms[s] = (uint16_t)(dp.vec.stage_ms[s] - 40u); }
        else if (a0 == 127u && dp.vec.stage_ms[s] < 3960u) { dp.vec.stage_ms[s] = (uint16_t)(dp.vec.stage_ms[s] + 40u); }
        (void)fl_core_set_deep_parity(core, at, &dp); return 1;
    }
    if (a0 >= 130u && a0 <= 132u) {
        ui->v28_tide_rates[a0 - 130u] = 0.05f + tx * 3.95f;
        (void)fl_core_set_organic_mod_rates(core, at, ui->v28_tide_rates[0], ui->v28_tide_rates[1], ui->v28_tide_rates[2]); return 1;
    }
    if (a0 >= 140u && a0 <= 145u) {
        static const uint32_t k_id[3] = { FL_FX_NN_PREAMP, FL_FX_WDF_DIODE, FL_FX_TUBE_RACK };
        if (a0 <= 142u) { fl_core_set_param(core, FL_PARAM_FX_TYPE, (float)k_id[a0 - 140u]); }
        else if (a0 == 143u) { fl_core_set_param(core, FL_PARAM_FX_P0, tx); }
        else if (a0 == 144u) { fl_core_set_param(core, FL_PARAM_FX_MIX, tx); }
        else { fl_core_set_param(core, FL_PARAM_FX_ROUTING, fl_core_get_param(core, FL_PARAM_FX_ROUTING) >= 0.5f ? 0.0f : 1.0f); }
        return 1;
    }
    if (a0 >= 150u && a0 <= 171u) {
        if (a0 <= 164u) { ui->v28_arch_style = (uint8_t)(a0 - 150u); return 1; }
        if (a0 == 165u) { ui->v28_arch_meter = (uint8_t)((ui->v28_arch_meter + 1u) & 3u); return 1; }
        if (a0 == 166u) { uint32_t k; for (k = 0u; k < 4u; ++k) { if (k_arch_b[k] == ui->v28_arch_bars) { break; } } ui->v28_arch_bars = k_arch_b[(k + 1u) & 3u]; return 1; }
        if (a0 == 167u) { ui->v28_arch_speac = ui->v28_arch_speac ? 0u : 1u; return 1; }
        if (seq == NULL) { return 1; }
        if (a0 == 168u) { ui->v28_arch_seed += 0x1027u; (void)fl_seq_architect_generate(seq, ui->v28_arch_style, ui->v28_arch_meter, ui->v28_arch_bars, ui->v28_arch_seed); }
        else if (a0 == 169u) { (void)fl_seq_architect_swap(seq); }
        else if (a0 == 170u) { (void)fl_seq_architect_commit(seq, at % FL_SEQ_MAX_TRACKS, ui->v28_arch_bars); }
        else { (void)fl_seq_architect_undo(seq, at % FL_SEQ_MAX_TRACKS); }
        return 1;
    }
    if ((a0 >= 180u && a0 < 192u) || (a0 >= 200u && a0 < 211u)) {
        if (seq != NULL) { (void)fl_seq_gen_pro_set(seq, at % FL_SEQ_MAX_TRACKS, (a0 < 192u) ? (31u + (a0 - 180u)) : (43u + (a0 - 200u)), ui->v28_gen_mode, ui->v28_gen_chaos); }
        return 1;
    }
    if (a0 >= 220u && a0 <= 223u) {
        if (a0 <= 222u) { ui->v28_gen_mode = (uint8_t)(a0 - 220u); } else { ui->v28_gen_chaos = tx; }
        if (seq != NULL) { uint32_t aid = (uint32_t)FL_GEN_PRO_TURNG; uint8_t m = 0u; float ch = 0.0f; (void)fl_seq_gen_pro_get(seq, at % FL_SEQ_MAX_TRACKS, &aid, &m, &ch); (void)fl_seq_gen_pro_set(seq, at % FL_SEQ_MAX_TRACKS, aid, ui->v28_gen_mode, ui->v28_gen_chaos); }
        return 1;
    }
    if (a0 >= 230u && a0 <= 236u) {
        int rc;
        if (a0 <= 235u) { ui->v28_dsl_preset = (uint8_t)(a0 - 230u); }
        ui->v28_dsl_err[0] = '\0';
        rc = fl_core_eval_synth_dsl(core, at, k_dsl_src[ui->v28_dsl_preset % 6u], ui->v28_dsl_err, sizeof(ui->v28_dsl_err));
        if (rc != 0 && ui->v28_dsl_err[0] == '\0') { (void)snprintf(ui->v28_dsl_err, sizeof(ui->v28_dsl_err), "ERR %d", rc); }
        return 1;
    }
    if (a0 == 240u) {
        fl_bench_result_t br; uint32_t eid = (uint32_t)fl_ui_clampf(fl_core_get_param(core, FL_PARAM_ENGINE_ID), 0.0f, 127.0f);
        double sr = fl_core_get_sample_rate(core);
        fl_core_run_stress_bench(eid, sr, &br); ui->bench_valid = 1u; ui->bench_p50_us = br.p50_us; ui->bench_p99_us = br.p99_us; ui->bench_margin_pct = br.rt_margin_pct; return 1;
    }
    return 0;
}

int fl_ui_v28_knob_info(const fl_ui_t *ui, const fl_core_t *core, uint32_t idx,
                        char *out_lbl, size_t lbl_cap, char *out_val, size_t val_cap,
                        float *out_norm01, float *out_mod_off)
{
    uint32_t sub = ui->subpage[ui->active_group], at = fl_core_get_active_track(core), i = idx & 7u;
    fl_deep_parity_state_t dp;
    *out_mod_off = 0.0f;
    if (ui->active_group == FL_UI_GRP_EDIT && sub == 10u) {
        const fl_wseq_lane_cfg_t *ln;
        load_dp(core, at, &dp);
        ln = ws_lanec(&dp.wseq[ui->v28_wseq_slot & 3u], ui->v28_wseq_lane);
        (void)snprintf(out_lbl, lbl_cap, "WS S%u", i + 1u); (void)snprintf(out_val, val_cap, "%u", (unsigned)ln->val[i]);
        *out_norm01 = fl_ui_clampf((float)ln->val[i] / ws_max_val(ui->v28_wseq_lane), 0.0f, 1.0f); return 1;
    }
    if (ui->active_group == FL_UI_GRP_EDIT && sub == 13u) {
        load_dp(core, at, &dp);
        (void)snprintf(out_lbl, lbl_cap, "B3 %s", k_b3_lbl[i]); (void)snprintf(out_val, val_cap, "%u/8", (unsigned)dp.b3.bars[i]);
        *out_norm01 = fl_ui_clampf((float)dp.b3.bars[i] / 8.0f, 0.0f, 1.0f); return 1;
    }
    if (ui->active_group == FL_UI_GRP_LFO && sub == 8u && i < 3u) {
        float r = fl_ui_clampf(ui->v28_tide_rates[i], 0.05f, 4.0f);
        (void)snprintf(out_lbl, lbl_cap, "TIDE %u", i + 1u); (void)snprintf(out_val, val_cap, "%.2fHz", (double)r);
        *out_norm01 = (r - 0.05f) / 3.95f; return 1;
    }
    if (((ui->active_group == FL_UI_GRP_EDIT && sub == 12u) || (ui->active_group == FL_UI_GRP_SEQ && sub == 19u)) && i == 0u) {
        (void)snprintf(out_lbl, lbl_cap, "CORRUPT"); (void)snprintf(out_val, val_cap, "%d%%", (int)(ui->v28_lab_corrupt * 100.0f + 0.5f));
        *out_norm01 = fl_ui_clampf(ui->v28_lab_corrupt, 0.0f, 1.0f); return 1;
    }
    if (ui->active_group == FL_UI_GRP_SEQ && (sub == 16u || sub == 17u || sub == 20u) && i == 0u) {
        (void)snprintf(out_lbl, lbl_cap, "CHAOS"); (void)snprintf(out_val, val_cap, "%d%%", (int)(ui->v28_gen_chaos * 100.0f + 0.5f));
        *out_norm01 = fl_ui_clampf(ui->v28_gen_chaos, 0.0f, 1.0f); return 1;
    }
    return 0;
}

int fl_ui_v28_knob_set(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq, uint32_t idx, float norm01)
{
    uint32_t sub = ui->subpage[ui->active_group], at = fl_core_get_active_track(core), i = idx & 7u;
    float n = fl_ui_clampf(norm01, 0.0f, 1.0f);
    if (ui->active_group == FL_UI_GRP_EDIT && sub == 10u) { (void)fl_core_set_wseq_lane_step(core, at, ui->v28_wseq_slot & 3u, ui->v28_wseq_lane % 5u, i, ws_map_val(ui->v28_wseq_lane, n)); return 1; }
    if (ui->active_group == FL_UI_GRP_EDIT && sub == 13u) {
        fl_deep_parity_state_t dp;
        load_dp(core, at, &dp);
        dp.b3.custom_en = 1u; dp.b3.bars[i] = (uint8_t)(n * 8.0f + 0.5f);
        (void)fl_core_set_deep_parity(core, at, &dp); return 1;
    }
    if (ui->active_group == FL_UI_GRP_LFO && sub == 8u && i < 3u) {
        ui->v28_tide_rates[i] = 0.05f + n * 3.95f;
        (void)fl_core_set_organic_mod_rates(core, at, ui->v28_tide_rates[0], ui->v28_tide_rates[1], ui->v28_tide_rates[2]);
        return 1;
    }
    if (((ui->active_group == FL_UI_GRP_EDIT && sub == 12u) || (ui->active_group == FL_UI_GRP_SEQ && sub == 19u)) && i == 0u) {
        ui->v28_lab_corrupt = n; push_laby(ui, core, at); return 1;
    }
    if (ui->active_group == FL_UI_GRP_SEQ && (sub == 16u || sub == 17u || sub == 20u) && i == 0u) {
        ui->v28_gen_chaos = n;
        if (seq != NULL) {
            uint32_t aid = (uint32_t)FL_GEN_PRO_TURNG; uint8_t m = ui->v28_gen_mode; float ch = n;
            (void)fl_seq_gen_pro_get(seq, at % FL_SEQ_MAX_TRACKS, &aid, &m, &ch);
            (void)fl_seq_gen_pro_set(seq, at % FL_SEQ_MAX_TRACKS, aid, m, n);
        }
        return 1;
    }
    return 0;
}
