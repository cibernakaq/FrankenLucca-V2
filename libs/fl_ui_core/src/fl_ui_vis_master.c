/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* v2.10.0 MASTER BUS scrolling BS.1770-4 Loudness + Limiter GR history visualizer. */

#include "fl_ui_internal.h"

#include <stdio.h>

void fl_ui_vis_draw_master_bus(fl_ui_t *ui, const fl_core_t *core,
                               const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    fl_loudness_telemetry_t ld;
    fl_fx_telemetry_t ft;
    int lim_on = fl_core_get_param(core, FL_PARAM_MASTER_LIMITER) >= 0.5f;
    static const char *const k_lbl[4] = { "MOM", "SHORT", "INTG", "TP" };
    float vals[4], px[48], py_lufs[48], py_gr[48];
    float gx = 36.0f, gy = 228.0f, gw = 540.0f, gh = 204.0f;
    uint32_t i, head;
    char buf[64];

    fl_core_get_loudness_telemetry(core, &ld);
    fl_core_get_fx_telemetry(core, &ft);
    vals[0] = ld.momentary_lufs; vals[1] = ld.short_term_lufs;
    vals[2] = ld.integrated_lufs; vals[3] = ld.true_peak_db;

    head = ((uint32_t)ui->hist_head + 1u) % 48u;
    ui->hist_head = (uint8_t)head;
    ui->lufs_hist[head] = fl_ui_clampf(ld.momentary_lufs, -60.0f, 0.0f);
    ui->gr_hist[head] = fl_ui_clampf(ft.limiter_gr_db, -12.0f, 0.0f);

    fl_ui_draw_card(c, l, "MASTER BUS (BS.1770-4 LOUDNESS + GR HISTORY)", "CEILING -1.0 dBTP");

    /* Left: Dual-trace scrolling LUFS + Limiter GR graph */
    fl_ui_emit_rect(l, gx, gy, gw, gh, 7.0f, c->bg);
    fl_ui_emit_outline(l, gx, gy, gw, gh, 7.0f, 1.0f, c->border);
    /* -14 LUFS target line */
    {
        float ty = gy + gh * (1.0f - (46.0f / 60.0f));
        fl_ui_emit_line(l, gx + 10.0f, ty, gx + gw - 10.0f, ty, 1.0f, c->accent2 & 0xFFFFFF66u);
        fl_ui_emit_text(l, gx + 14.0f, ty - 11.0f, 7.4f, FL_UI_ALIGN_LEFT, c->accent2, "-14 LUFS TARGET");
    }
    for (i = 0u; i < 48u; ++i) {
        uint32_t src = (head + 48u - (47u - i)) % 48u;
        float lu_n = fl_ui_clampf((ui->lufs_hist[src] + 60.0f) / 60.0f, 0.0f, 1.0f);
        float gr_n = fl_ui_clampf(-ui->gr_hist[src] / 12.0f, 0.0f, 1.0f);
        px[i] = gx + 12.0f + ((float)i / 47.0f) * (gw - 24.0f);
        py_lufs[i] = gy + gh - 12.0f - lu_n * (gh - 28.0f);
        py_gr[i] = gy + 12.0f + gr_n * (gh * 0.42f);
    }
    fl_ui_emit_poly(l, px, py_lufs, 48u, 2.3f, c->accent2);
    fl_ui_emit_poly(l, px, py_gr, 48u, 2.0f, c->warn);
    fl_ui_emit_text(l, gx + 12.0f, gy + 8.0f, 7.8f, FL_UI_ALIGN_LEFT, c->warn, "GR (0..-12 dB)");
    fl_ui_emit_text(l, gx + gw - 12.0f, gy + gh - 14.0f, 7.8f, FL_UI_ALIGN_RIGHT, c->accent2, "MOMENTARY LUFS");

    /* Right: 4 compact vertical BS.1770-4 & TP bars */
    for (i = 0u; i < 4u; ++i) {
        float bx = 592.0f + (float)i * 84.0f;
        float norm = fl_ui_clampf((vals[i] + 60.0f) / 60.0f, 0.0f, 1.0f);
        uint32_t col = (i == 3u && vals[i] > -1.0f) ? c->danger : ((i == 3u) ? c->warn : c->accent);
        fl_ui_emit_rect(l, bx, gy, 74.0f, gh, 6.0f, c->bg);
        fl_ui_emit_text(l, bx + 37.0f, gy + 12.0f, 8.8f, FL_UI_ALIGN_CENTER, c->text_dim, k_lbl[i]);
        fl_ui_emit_rect(l, bx + 22.0f, gy + 34.0f, 30.0f, 130.0f, 3.5f, c->grid);
        fl_ui_emit_rect(l, bx + 22.0f, gy + 164.0f - 130.0f * norm, 30.0f, 130.0f * norm, 3.5f, col);
        (void)snprintf(buf, sizeof(buf), (i == 3u) ? "%.1f" : "%.1f", (double)vals[i]);
        fl_ui_emit_text(l, bx + 37.0f, gy + 176.0f, 9.5f, FL_UI_ALIGN_CENTER, col, buf);
    }

    fl_ui_emit_rect(l, 36.0f, 456.0f, 220.0f, 44.0f, 6.0f, lim_on ? c->accent : c->card_alt);
    fl_ui_emit_text(l, 146.0f, 471.0f, 12.0f, FL_UI_ALIGN_CENTER, lim_on ? c->bg : c->text,
                    lim_on ? "TP LIMITER: ON" : "TP LIMITER: OFF");
    fl_ui_add_hit(ui, 36.0f, 456.0f, 220.0f, 44.0f, FL_HIT_LIM_TOGGLE, 0u, 0u);
    (void)snprintf(buf, sizeof(buf), "LIM GR: %.1f dB  |  TP HOLD: %.1f dBTP  |  DYNEQ: 0x%02X",
                   (double)ft.limiter_gr_db, (double)ld.true_peak_hold_db, (unsigned)ft.dyneq_act_mask);
    fl_ui_emit_text(l, 286.0f, 472.0f, 11.2f, FL_UI_ALIGN_LEFT, c->accent2, buf);
}
