/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* v2.3.0 Group 2 (FLT: 4p) — ZDF 1 Bode, Twin Flt 2 & Route, Flt FM/Env, Real 16B Draw-EQ. */

#include "fl_ui_internal.h"
#include "fl_v2/fl_engines.h"

#include <math.h>
#include <stdio.h>

static const char *const k_zdf_modes[8] = {
    "LP12", "BP12", "HP12", "NOTCH", "LP24", "DIODE", "K35", "HP24"
};
static const char *const k_rt_names[4] = { "SERIES", "PARALLEL", "FLT1 ONLY", "SPLIT L/R" };

static void render_flt_twin(fl_ui_t *ui, const fl_core_t *core,
                            const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    int f1 = fl_core_get_param(core, FL_PARAM_FILTER_ENABLED) >= 0.5f;
    int f2 = fl_core_get_param(core, FL_PARAM_FILTER2_ENABLED) >= 0.5f;
    int rt = (int)fl_core_get_param(core, FL_PARAM_FILTER_ROUTING);
    int m1 = (int)fl_core_get_param(core, FL_PARAM_FILTER_MODE);
    int m2 = (int)fl_core_get_param(core, FL_PARAM_FILTER2_MODE);
    uint32_t i;
    char buf[64];
    fl_ui_draw_card(c, l, "TWIN FILTER 1 + 2 & TOPOLOGY ROUTING", "CLICK TO SELECT MODE / ROUTE");

    fl_ui_emit_rect(l, 32.0f, 220.0f, 200.0f, 38.0f, 6.0f, f1 ? c->accent : c->card_alt);
    fl_ui_emit_text(l, 132.0f, 234.0f, 11.0f, FL_UI_ALIGN_CENTER, f1 ? c->bg : c->text,
                    f1 ? "FLT 1: ON" : "FLT 1: OFF");
    fl_ui_add_hit(ui, 32.0f, 220.0f, 200.0f, 38.0f, FL_HIT_FLT_TOGGLE, 0u, 0u);

    fl_ui_emit_rect(l, 252.0f, 220.0f, 200.0f, 38.0f, 6.0f, f2 ? c->accent2 : c->card_alt);
    fl_ui_emit_text(l, 352.0f, 234.0f, 11.0f, FL_UI_ALIGN_CENTER, f2 ? c->bg : c->text,
                    f2 ? "FLT 2: ON" : "FLT 2: OFF");
    fl_ui_add_hit(ui, 252.0f, 220.0f, 200.0f, 38.0f, FL_HIT_FLT_TOGGLE, 1u, 0u);

    fl_ui_emit_text(l, 32.0f, 276.0f, 10.0f, FL_UI_ALIGN_LEFT, c->accent, "FILTER 1 MODEL");
    for (i = 0u; i < 8u; ++i) {
        float x = 32.0f + (float)i * 112.0f;
        int act = (m1 == (int)i);
        fl_ui_emit_rect(l, x, 296.0f, 104.0f, 38.0f, 5.0f, act ? c->accent : c->bg);
        fl_ui_emit_outline(l, x, 296.0f, 104.0f, 38.0f, 5.0f, 1.0f, act ? c->accent : c->border);
        fl_ui_emit_text(l, x + 52.0f, 310.0f, 10.0f, FL_UI_ALIGN_CENTER, act ? c->bg : c->text, k_zdf_modes[i]);
        fl_ui_add_hit(ui, x, 296.0f, 104.0f, 38.0f, FL_HIT_FLT_MODEL, 0u, (uint16_t)i);
    }

    fl_ui_emit_text(l, 32.0f, 354.0f, 10.0f, FL_UI_ALIGN_LEFT, c->accent2, "FILTER 2 MODEL");
    for (i = 0u; i < 8u; ++i) {
        float x = 32.0f + (float)i * 112.0f;
        int act = (m2 == (int)i);
        fl_ui_emit_rect(l, x, 374.0f, 104.0f, 38.0f, 5.0f, act ? c->accent2 : c->bg);
        fl_ui_emit_outline(l, x, 374.0f, 104.0f, 38.0f, 5.0f, 1.0f, act ? c->accent2 : c->border);
        fl_ui_emit_text(l, x + 52.0f, 388.0f, 10.0f, FL_UI_ALIGN_CENTER, act ? c->bg : c->text, k_zdf_modes[i]);
        fl_ui_add_hit(ui, x, 374.0f, 104.0f, 38.0f, FL_HIT_FLT_MODEL, 1u, (uint16_t)i);
    }

    fl_ui_emit_text(l, 32.0f, 434.0f, 10.0f, FL_UI_ALIGN_LEFT, c->warn, "ROUTING TOPOLOGY");
    for (i = 0u; i < 4u; ++i) {
        float x = 32.0f + (float)i * 224.0f;
        int act = (rt == (int)i);
        fl_ui_emit_rect(l, x, 456.0f, 210.0f, 48.0f, 6.0f, act ? c->warn : c->bg);
        fl_ui_emit_outline(l, x, 456.0f, 210.0f, 48.0f, 6.0f, 1.2f, act ? c->warn : c->border);
        fl_ui_emit_text(l, x + 105.0f, 474.0f, 12.0f, FL_UI_ALIGN_CENTER, act ? c->bg : c->text, k_rt_names[i]);
        fl_ui_add_hit(ui, x, 456.0f, 210.0f, 48.0f, FL_HIT_FLT_ROUTE, (uint16_t)i, 0u);
    }
    (void)snprintf(buf, sizeof(buf), "F1 %.0fHz  ·  F2 %.0fHz",
                   (double)fl_core_get_param(core, FL_PARAM_FILTER_CUTOFF),
                   (double)fl_core_get_param(core, FL_PARAM_FILTER2_CUTOFF));
    fl_ui_emit_text(l, 924.0f, 234.0f, 11.5f, FL_UI_ALIGN_RIGHT, c->accent2, buf);
}

static void render_flt_fm_env(const fl_core_t *core, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    static const char *const k_nm[6] = {
        "CUTOFF 1", "CUTOFF 2", "CROSS-MOD", "ADAA2 DRIVE 2", "ADAA2 DRIVE 1", "FILTER MORPH"
    };
    float vals[6];
    uint32_t i;
    char buf[32];
    vals[0] = fl_param_to_normalized(FL_PARAM_FILTER_CUTOFF, fl_core_get_param(core, FL_PARAM_FILTER_CUTOFF));
    vals[1] = fl_param_to_normalized(FL_PARAM_FILTER2_CUTOFF, fl_core_get_param(core, FL_PARAM_FILTER2_CUTOFF));
    vals[2] = fl_param_to_normalized(FL_PARAM_DS_CROSS_MOD, fl_core_get_param(core, FL_PARAM_DS_CROSS_MOD));
    vals[3] = fl_param_to_normalized(FL_PARAM_FILTER2_DRIVE, fl_core_get_param(core, FL_PARAM_FILTER2_DRIVE));
    vals[4] = fl_param_to_normalized(FL_PARAM_FILTER_DRIVE, fl_core_get_param(core, FL_PARAM_FILTER_DRIVE));
    vals[5] = fl_param_to_normalized(FL_PARAM_FILTER_MORPH, fl_core_get_param(core, FL_PARAM_FILTER_MORPH));
    fl_ui_draw_card(c, l, "FILTER FM, ENVELOPE & DRIVE", "E1-E8 FOR FINE ADJUST");
    for (i = 0u; i < 6u; ++i) {
        float y = 224.0f + (float)i * 49.0f;
        fl_ui_emit_text(l, 36.0f, y + 6.0f, 11.0f, FL_UI_ALIGN_LEFT, c->text, k_nm[i]);
        fl_ui_emit_rect(l, 220.0f, y + 4.0f, 610.0f, 22.0f, 5.0f, c->bg);
        fl_ui_emit_outline(l, 220.0f, y + 4.0f, 610.0f, 22.0f, 5.0f, 1.0f, c->border);
        fl_ui_emit_rect(l, 220.0f, y + 4.0f, 610.0f * fl_ui_clampf(vals[i], 0.0f, 1.0f), 22.0f, 5.0f,
                        (i < 3u) ? c->accent : c->accent2);
        (void)snprintf(buf, sizeof(buf), "%d%%", (int)(vals[i] * 100.0f + 0.5f));
        fl_ui_emit_text(l, 922.0f, y + 7.0f, 12.0f, FL_UI_ALIGN_RIGHT, c->text, buf);
    }
}

static void render_flt_draweq(fl_ui_t *ui, const fl_core_t *core,
                              const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    static const char *const k_pre[4] = { "FLAT", "TILT+", "SCOOP", "VOCAL" };
    uint32_t at = fl_core_get_active_track(core), b, p;
    float q = fl_core_get_draweq_q(core, at);
    int en = fl_core_get_draweq_enabled(core, at);
    char buf[64];
    (void)snprintf(buf, sizeof(buf), "T%u  ·  %s  ·  Q %.1f  ·  TAP/DRAG BANDS",
                   at + 1u, en ? "ACTIVE" : "BYPASS", (double)q);
    fl_ui_draw_card(c, l, "16-BAND PARAMETRIC DRAW-EQ (REAL DSP)", buf);

    /* 4 preset buttons */
    for (p = 0u; p < 4u; ++p) {
        float px = 32.0f + (float)p * 116.0f;
        fl_ui_emit_rect(l, px, 218.0f, 108.0f, 28.0f, 5.0f, c->card_alt);
        fl_ui_emit_outline(l, px, 218.0f, 108.0f, 28.0f, 5.0f, 1.0f, c->accent2);
        fl_ui_emit_text(l, px + 54.0f, 227.0f, 9.5f, FL_UI_ALIGN_CENTER, c->text, k_pre[p]);
        fl_ui_add_hit(ui, px, 218.0f, 108.0f, 28.0f, FL_HIT_DRAWEQ_PRE, (uint16_t)p, 0u);
    }

    /* 16 real touch-editable vertical EQ bands (-12..+12 dB) */
    fl_ui_emit_rect(l, 32.0f, 258.0f, 896.0f, 240.0f, 6.0f, c->bg);
    fl_ui_emit_outline(l, 32.0f, 258.0f, 896.0f, 240.0f, 6.0f, 1.0f, c->border);
    fl_ui_emit_line(l, 32.0f, 378.0f, 928.0f, 378.0f, 1.2f, c->grid);
    for (b = 0u; b < FL_DRAWEQ_BANDS; ++b) {
        float gdb = fl_core_get_draweq_band(core, at, b);
        float norm = fl_ui_clampf((gdb + 12.0f) / 24.0f, 0.0f, 1.0f);
        float bx = 42.0f + (float)b * 55.0f;
        float bh = (norm - 0.5f) * 200.0f;
        float by = (bh >= 0.0f) ? (378.0f - bh) : 378.0f;
        fl_ui_emit_rect(l, bx, by, 42.0f, fabsf(bh) + 3.0f, 3.0f,
                        (fabsf(gdb) < 0.2f) ? c->grid : ((gdb > 0.0f) ? c->accent : c->accent2));
        (void)snprintf(buf, sizeof(buf), "%+.0f", (double)gdb);
        fl_ui_emit_text(l, bx + 21.0f, 504.0f, 8.5f, FL_UI_ALIGN_CENTER, c->text_dim, buf);
        fl_ui_add_hit(ui, bx - 4.0f, 258.0f, 50.0f, 240.0f, FL_HIT_DRAWEQ_BAND, (uint16_t)b, 0u);
    }
}

void fl_ui_grp_flt_render(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                          const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t sub = ui->subpage[FL_UI_GRP_FLT];
    if (sub == 0u) { fl_ui_render_flt(ui, core, seq, c, l); }
    else if (sub == 1u) { render_flt_twin(ui, core, c, l); }
    else if (sub == 2u) { render_flt_fm_env(core, c, l); }
    else if (sub == 3u) { render_flt_draweq(ui, core, c, l); }
    else { fl_ui_parity_ext_render(ui, core, seq, FL_UI_GRP_FLT, sub, c, l); }
}

int fl_ui_grp_flt_hit(fl_ui_t *ui, fl_core_t *core, const fl_ui_hit_t *h, float x, float y)
{
    uint32_t at = fl_core_get_active_track(core);
    (void)x;
    switch ((fl_ui_hit_kind_t)h->kind) {
    case FL_HIT_FLT_MODEL:
        fl_core_set_param(core, (h->arg0 == 0u) ? FL_PARAM_FILTER_MODE : FL_PARAM_FILTER2_MODE,
                          (float)(h->arg1 & 7u));
        return 1;
    case FL_HIT_DRAWEQ_PRE:
        fl_core_set_draweq_preset(core, at, h->arg0 & 3u);
        return 1;
    case FL_HIT_DRAWEQ_BAND: {
        float norm = fl_ui_clampf(1.0f - (y - h->y) / h->h, 0.0f, 1.0f);
        fl_core_set_draweq_band(core, at, h->arg0 & 15u, norm * 24.0f - 12.0f);
        ui->active_drag_kind = FL_HIT_DRAWEQ_BAND;
        ui->active_drag_arg0 = h->arg0 & 15u;
        return 1;
    }
    default:
        break;
    }
    return 0;
}
