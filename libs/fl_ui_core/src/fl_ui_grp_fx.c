/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* v2.7.0 Group 5 (FX: 10p) — INS 1-3 (62 FX incl. MICRO-LOOP), Sends+Bus, Vocoder, HOLD=FX 16. */

#include "fl_ui_internal.h"
#include "fl_v2/fl_fx.h"

#include <math.h>
#include <stdio.h>

static void render_fx_rack(fl_ui_t *ui, const fl_core_t *core,
                           const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    static const fl_param_id_t k_fxb[3] = { FL_PARAM_FX_TYPE, FL_PARAM_FX2_TYPE, FL_PARAM_FX3_TYPE };
    static const char *const k_fxm[3] = { "AUTH", "FULL", "DRY" };
    int pfx = (int)fl_core_get_param(core, FL_PARAM_PRESET_FX_MODE);
    int fx_par = (fl_core_get_param(core, FL_PARAM_FX_ROUTING) >= 0.5f) ? 1 : 0;
    fl_param_id_t active_base = k_fxb[ui->fx_slot_sel % 3u];
    int cur_fx = (int)fl_core_get_param(core, active_base);
    uint32_t i, start = (uint32_t)ui->fx_browser_page * 16u;
    char buf[48];
    fl_ui_draw_card(c, l, fx_par ? "INSERT FX RACK (PARALLEL INS 1 || 2 || 3)" : "INSERT FX RACK (SERIES INS 1 -> 2 -> 3)",
                    "SELECT SLOT & TAP FX");

    for (i = 0u; i < 3u; ++i) {
        int ft = (int)fl_core_get_param(core, k_fxb[i]);
        float sx = 32.0f + (float)i * 194.0f;
        int sel = (ui->fx_slot_sel == i);
        fl_ui_emit_rect(l, sx, 214.0f, 184.0f, 44.0f, 6.0f, sel ? c->accent : c->bg);
        fl_ui_emit_outline(l, sx, 214.0f, 184.0f, 44.0f, 6.0f, 1.2f, sel ? c->accent : c->border);
        (void)snprintf(buf, sizeof(buf), "INS %u: %s", i + 1u, fl_fx_type_name((fl_fx_type_t)ft));
        fl_ui_emit_text(l, sx + 92.0f, 230.0f, 9.8f, FL_UI_ALIGN_CENTER, sel ? c->bg : c->text, buf);
        fl_ui_add_hit(ui, sx, 214.0f, 184.0f, 44.0f, FL_HIT_FX_SLOT, (uint16_t)i, 0u);
    }
    for (i = 0u; i < 3u; ++i) {
        float mx = 626.0f + (float)i * 68.0f;
        int act = (pfx == (int)i);
        fl_ui_emit_rect(l, mx, 218.0f, 62.0f, 36.0f, 5.0f, act ? c->accent2 : c->card_alt);
        fl_ui_emit_text(l, mx + 31.0f, 230.0f, 9.5f, FL_UI_ALIGN_CENTER, act ? c->bg : c->text, k_fxm[i]);
        fl_ui_add_hit(ui, mx, 218.0f, 62.0f, 36.0f, FL_HIT_FX_MODE, (uint16_t)i, 0u);
    }
    /* Paged 62-FX browser (16 per page x 4 pages) */
    for (i = 0u; i < 16u && (start + i) < (uint32_t)FL_FX_TYPE_COUNT; ++i) {
        uint32_t fx_id = start + i;
        uint32_t col = i & 3u, row = i >> 2u;
        float fx = 32.0f + (float)col * 226.0f;
        float fy = 272.0f + (float)row * 48.0f;
        int act = (cur_fx == (int)fx_id);
        fl_ui_emit_rect(l, fx, fy, 216.0f, 40.0f, 5.0f, act ? c->accent : c->bg);
        fl_ui_emit_outline(l, fx, fy, 216.0f, 40.0f, 5.0f, 1.0f, act ? c->accent : c->border);
        fl_ui_emit_text(l, fx + 108.0f, fy + 14.0f, 9.8f, FL_UI_ALIGN_CENTER,
                        act ? c->bg : c->text, fl_fx_type_name((fl_fx_type_t)fx_id));
        fl_ui_add_hit(ui, fx, fy, 216.0f, 40.0f, FL_HIT_FX_TYPE_SET, (uint16_t)fx_id, 0u);
    }
    for (i = 0u; i < 4u; ++i) {
        float px = 32.0f + (float)i * 116.0f;
        int act = (ui->fx_browser_page == i);
        fl_ui_emit_rect(l, px, 474.0f, 108.0f, 30.0f, 5.0f, act ? c->accent2 : c->card_alt);
        (void)snprintf(buf, sizeof(buf), "FX PG %u/4", i + 1u);
        fl_ui_emit_text(l, px + 54.0f, 483.0f, 9.5f, FL_UI_ALIGN_CENTER, act ? c->bg : c->text, buf);
        fl_ui_add_hit(ui, px, 474.0f, 108.0f, 30.0f, FL_HIT_FX_PG, (uint16_t)i, 0u);
    }
    if (cur_fx == (int)FL_FX_MICRO_LOOP) {
        fl_ui_vis_draw_microloop_ring(c, l, 888.0f, 488.0f, 22.0f,
                                      fl_core_get_param(core, FL_PARAM_FX_MIX),
                                      fl_core_get_param(core, FL_PARAM_FX_P0));
    } else if (ui->vis_style == FL_UI_VIS_STYLE_MODERN) {
        fl_ui_emit_text(l, 924.0f, 483.0f, 9.5f, FL_UI_ALIGN_RIGHT, fx_par ? c->warn : c->accent2,
                        fx_par ? "TOPOLOGY: PARALLEL (1/sqrt N)" : "TOPOLOGY: SERIES (1->2->3)");
    }
}

static void render_fx_sends(fl_ui_t *ui, const fl_core_t *core,
                            const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    static const char *const k_sname[3] = { "S1 · REVERB / SPACE", "S2 · DELAY / ECHO", "S3 · CHORUS / VOC" };
    uint32_t at = fl_core_get_active_track(core), sb;
    char buf[64];
    (void)snprintf(buf, sizeof(buf), "TRACK T%u ACTIVE", at + 1u);
    fl_ui_draw_card(c, l, "GLOBAL SEND BUSES (S1-S3)", buf);
    for (sb = 0u; sb < 3u; ++sb) {
        float sv = fl_ui_clampf(fl_core_get_track_send(core, at, sb), 0.0f, 1.0f);
        fl_send_bus_cfg_t cfg;
        float sy = 232.0f + (float)sb * 86.0f;
        fl_core_get_send_bus(core, sb, &cfg);
        fl_ui_emit_text(l, 36.0f, sy, 11.5f, FL_UI_ALIGN_LEFT, c->text, k_sname[sb]);
        fl_ui_emit_rect(l, 36.0f, sy + 24.0f, 640.0f, 26.0f, 5.0f, c->bg);
        fl_ui_emit_rect(l, 36.0f, sy + 24.0f, 640.0f * sv, 26.0f, 5.0f,
                        (sb == 0u) ? c->accent : ((sb == 1u) ? c->accent2 : c->warn));
        (void)snprintf(buf, sizeof(buf), "%d%%", (int)(sv * 100.0f + 0.5f));
        fl_ui_emit_text(l, 730.0f, sy + 29.0f, 12.5f, FL_UI_ALIGN_RIGHT, c->text, buf);
        fl_ui_add_hit(ui, 36.0f, sy + 20.0f, 640.0f, 34.0f, FL_HIT_SEND_STEP, (uint16_t)sb, 0u);
        fl_ui_emit_rect(l, 756.0f, sy + 20.0f, 168.0f, 34.0f, 5.0f, c->card_alt);
        fl_ui_emit_outline(l, 756.0f, sy + 20.0f, 168.0f, 34.0f, 5.0f, 1.0f, c->accent2);
        fl_ui_emit_text(l, 840.0f, sy + 30.0f, 9.5f, FL_UI_ALIGN_CENTER, c->accent2,
                        fl_fx_type_name((fl_fx_type_t)cfg.fx_type));
        fl_ui_add_hit(ui, 756.0f, sy + 20.0f, 168.0f, 34.0f, FL_HIT_SEND_BUS_FX, (uint16_t)sb, 0u);
    }
}

static void render_fx_vocoder(fl_ui_t *ui, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t b;
    fl_ui_draw_card(c, l, "24-BAND VOCODER & SIDECHAIN", "LIVE CARRIER / MODULATOR SPECTRUM");
    for (b = 0u; b < 24u; ++b) {
        float bx = 36.0f + (float)b * 37.0f;
        float env = fl_ui_clampf(ui->spec_env[b], 0.04f, 1.0f);
        float bh = env * 220.0f;
        fl_ui_emit_rect(l, bx, 464.0f - bh, 28.0f, bh, 3.0f, (b & 1u) ? c->accent2 : c->accent);
        fl_ui_emit_outline(l, bx, 234.0f, 28.0f, 230.0f, 3.0f, 0.8f, c->grid);
    }
    fl_ui_emit_text(l, 36.0f, 488.0f, 10.5f, FL_UI_ALIGN_LEFT, c->text_dim,
                    "Sidechain audio enters via fl_core_process_with_input() or host mic input.");
}

static void render_fx_punch16(fl_ui_t *ui, const fl_core_t *core,
                              const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t mask = fl_core_punch_fx_mask(core), i;
    fl_ui_draw_card(c, l, "HOLD = FX 16 LIVE PUNCH-IN PADS",
                    ui->punch_latch ? "MODE: LATCH" : "MODE: MOMENTARY");
    fl_ui_emit_rect(l, 690.0f, 214.0f, 114.0f, 28.0f, 5.0f, ui->punch_latch ? c->warn : c->card_alt);
    fl_ui_emit_text(l, 747.0f, 223.0f, 9.5f, FL_UI_ALIGN_CENTER, ui->punch_latch ? c->bg : c->text, "LATCH");
    fl_ui_add_hit(ui, 690.0f, 214.0f, 114.0f, 28.0f, FL_HIT_PUNCH_PAD, 100u, 0u);
    fl_ui_emit_rect(l, 814.0f, 214.0f, 114.0f, 28.0f, 5.0f, c->danger);
    fl_ui_emit_text(l, 871.0f, 223.0f, 9.5f, FL_UI_ALIGN_CENTER, c->bg, "CLR ALL");
    fl_ui_add_hit(ui, 814.0f, 214.0f, 114.0f, 28.0f, FL_HIT_PUNCH_PAD, 101u, 0u);

    for (i = 0u; i < FL_PUNCH_FX_COUNT; ++i) {
        uint32_t col = i & 3u, row = i >> 2u;
        float px = 32.0f + (float)col * 226.0f;
        float py = 252.0f + (float)row * 68.0f;
        int on = (mask & (1u << i)) != 0u;
        fl_ui_emit_rect(l, px, py, 214.0f, 56.0f, 7.0f, on ? c->accent : c->bg);
        fl_ui_emit_outline(l, px, py, 214.0f, 56.0f, 7.0f, on ? 2.0f : 1.0f, on ? c->warn : c->border);
        fl_ui_emit_text(l, px + 107.0f, py + 21.0f, 12.0f, FL_UI_ALIGN_CENTER,
                        on ? c->bg : c->text, fl_core_punch_fx_name(i));
        fl_ui_add_hit(ui, px, py, 214.0f, 56.0f, FL_HIT_PUNCH_PAD, (uint16_t)i, 0u);
    }
}

static void render_fx_master(fl_ui_t *ui, const fl_core_t *core,
                             const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    fl_loudness_telemetry_t ld;
    fl_fx_telemetry_t ft;
    int lim_on = fl_core_get_param(core, FL_PARAM_MASTER_LIMITER) >= 0.5f;
    static const char *const k_lbl[4] = { "MOMENTARY", "SHORT-TERM", "INTEGRATED", "TRUE PEAK" };
    float vals[4];
    uint32_t i;
    char buf[64];
    if (ui->vis_style == FL_UI_VIS_STYLE_MODERN) {
        fl_ui_vis_draw_master_bus(ui, core, c, l);
        return;
    }
    fl_core_get_loudness_telemetry(core, &ld);
    fl_core_get_fx_telemetry(core, &ft);
    vals[0] = ld.momentary_lufs; vals[1] = ld.short_term_lufs;
    vals[2] = ld.integrated_lufs; vals[3] = ld.true_peak_db;
    fl_ui_draw_card(c, l, "MASTER BUS (ITU-R BS.1770-4 & 4x FIR TP)", "CEILING -1.0 dBTP");
    for (i = 0u; i < 4u; ++i) {
        float bx = 36.0f + (float)i * 224.0f;
        float norm = fl_ui_clampf((vals[i] + 60.0f) / 60.0f, 0.0f, 1.0f);
        uint32_t col = (i == 3u && vals[i] > -1.0f) ? c->danger : ((i == 3u) ? c->warn : c->accent);
        fl_ui_emit_rect(l, bx, 228.0f, 204.0f, 204.0f, 7.0f, c->bg);
        fl_ui_emit_text(l, bx + 102.0f, 244.0f, 10.0f, FL_UI_ALIGN_CENTER, c->text_dim, k_lbl[i]);
        fl_ui_emit_rect(l, bx + 78.0f, 268.0f, 48.0f, 118.0f, 4.0f, c->grid);
        fl_ui_emit_rect(l, bx + 78.0f, 386.0f - 118.0f * norm, 48.0f, 118.0f * norm, 4.0f, col);
        (void)snprintf(buf, sizeof(buf), (i == 3u) ? "%.1f dBTP" : "%.1f LUFS", (double)vals[i]);
        fl_ui_emit_text(l, bx + 102.0f, 404.0f, 11.5f, FL_UI_ALIGN_CENTER, col, buf);
    }
    fl_ui_emit_rect(l, 36.0f, 456.0f, 220.0f, 44.0f, 6.0f, lim_on ? c->accent : c->card_alt);
    fl_ui_emit_text(l, 146.0f, 471.0f, 12.0f, FL_UI_ALIGN_CENTER, lim_on ? c->bg : c->text,
                    lim_on ? "TP LIMITER: ON" : "TP LIMITER: OFF");
    fl_ui_add_hit(ui, 36.0f, 456.0f, 220.0f, 44.0f, FL_HIT_LIM_TOGGLE, 0u, 0u);
    (void)snprintf(buf, sizeof(buf), "LIMITER GR: %.1f dB  |  DYNEQ MASK: 0x%02X",
                   (double)ft.limiter_gr_db, (unsigned)ft.dyneq_act_mask);
    fl_ui_emit_text(l, 290.0f, 472.0f, 12.0f, FL_UI_ALIGN_LEFT, c->accent2, buf);
}

void fl_ui_grp_fx_render(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                         const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t sub = ui->subpage[FL_UI_GRP_FX];
    if (sub == 0u) { render_fx_rack(ui, core, c, l); }
    else if (sub == 1u) { render_fx_sends(ui, core, c, l); }
    else if (sub == 2u) { render_fx_vocoder(ui, c, l); }
    else if (sub == 3u) { render_fx_punch16(ui, core, c, l); }
    else if (sub == 4u) { fl_ui_render_fx(ui, core, seq, c, l); }
    else if (sub == 5u) { render_fx_master(ui, core, c, l); }
    else { fl_ui_parity_ext_render(ui, core, seq, FL_UI_GRP_FX, sub, c, l); }
}

int fl_ui_grp_fx_hit(fl_ui_t *ui, fl_core_t *core, const fl_ui_hit_t *h, float x, float y)
{
    (void)x; (void)y;
    switch ((fl_ui_hit_kind_t)h->kind) {
    case FL_HIT_FX_TYPE_SET: {
        fl_param_id_t pid = (ui->fx_slot_sel == 1u) ? FL_PARAM_FX2_TYPE :
                            ((ui->fx_slot_sel == 2u) ? FL_PARAM_FX3_TYPE : FL_PARAM_FX_TYPE);
        fl_core_set_param(core, pid, (float)h->arg0);
        return 1;
    }
    case FL_HIT_FX_PG:
        ui->fx_browser_page = (uint8_t)(h->arg0 & 3u);
        return 1;
    case FL_HIT_SEND_BUS_FX: {
        fl_send_bus_cfg_t cfg;
        fl_core_get_send_bus(core, h->arg0 % 3u, &cfg);
        cfg.fx_type = (cfg.fx_type + 1u) % (uint32_t)FL_FX_TYPE_COUNT;
        fl_core_set_send_bus(core, h->arg0 % 3u, &cfg);
        return 1;
    }
    case FL_HIT_PUNCH_PAD: {
        uint32_t slot = h->arg0;
        if (slot == 100u) { ui->punch_latch = ui->punch_latch ? 0u : 1u; return 1; }
        if (slot == 101u) {
            uint32_t k;
            for (k = 0u; k < FL_PUNCH_FX_COUNT; ++k) { fl_core_punch_fx_release(core, k); }
            return 1;
        }
        if (slot < FL_PUNCH_FX_COUNT) {
            uint32_t m = fl_core_punch_fx_mask(core);
            if ((m & (1u << slot)) != 0u) { fl_core_punch_fx_release(core, slot); }
            else { fl_core_punch_fx_press(core, slot); }
            return 1;
        }
        break;
    }
    default:
        break;
    }
    return 0;
}
