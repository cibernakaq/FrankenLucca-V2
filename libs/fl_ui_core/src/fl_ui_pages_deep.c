/* SPDX-License-Identifier: Apache-2.0 */
/* Core Display pages: MOD (SMAT 40), FX (DISPR/DYNEQ/TP), SEQ, PRESETS, SYS. */

#include "fl_ui_internal.h"
#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_fx.h"
#include "fl_v2/fl_gen_lab.h"
#include "fl_v2/fl_presets.h"

#include <math.h>
#include <stdio.h>

static const char *const k_src_names[FL_MOD_SRC_COUNT] = {
    "OFF", "ENV_A", "ENV_M", "MSEG", "LFO1", "LFO2", "VEL",
    "PRESS", "SLIDE", "PITCH", "KEY", "MW", "FLAV", "RND"
};

static const char *const k_dst_names[FL_MOD_DST_COUNT] = {
    "OFF", "PITCH", "DETUNE", "PW", "AMP", "PAN", "LFO1R",
    "CUTOFF", "RESO", "M1", "M2", "M3", "M4", "MORPH", "FXMIX"
};

void fl_ui_render_mod(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                      const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t at = fl_core_get_active_track(core);
    uint32_t p, r;
    char buf[40];
    (void)seq;

    for (p = 0u; p < 5u; ++p) {
        float px = 20.0f + (float)p * 96.0f;
        int act = (ui->smat_page == p);
        fl_ui_emit_rect(l, px, 58.0f, 88.0f, 30.0f, 5.0f, act ? c->accent : c->card);
        (void)snprintf(buf, sizeof(buf), "S%u-%u", p * 8u + 1u, p * 8u + 8u);
        fl_ui_emit_text(l, px + 44.0f, 67.0f, 11.0f, FL_UI_ALIGN_CENTER, act ? c->bg : c->text, buf);
        fl_ui_add_hit(ui, px, 58.0f, 88.0f, 30.0f, FL_HIT_MOD_PAGE, (uint16_t)p, 0u);
    }

    for (r = 0u; r < 8u; ++r) {
        uint32_t slot = (uint32_t)ui->smat_page * 8u + r;
        fl_smat_slot_t sl;
        float y = 100.0f + (float)r * 50.0f;
        float cx = 690.0f;
        int ok = fl_core_get_smat_slot(core, at, slot, &sl);
        fl_ui_emit_rect(l, 20.0f, y, 920.0f, 44.0f, 6.0f, c->card);
        fl_ui_emit_outline(l, 20.0f, y, 920.0f, 44.0f, 6.0f, 1.0f, c->border);

        (void)snprintf(buf, sizeof(buf), "#%02u", slot + 1u);
        fl_ui_emit_text(l, 34.0f, y + 16.0f, 11.0f, FL_UI_ALIGN_LEFT, c->text_dim, buf);
        if (ok) {
            const char *sn = (sl.src < FL_MOD_SRC_COUNT) ? k_src_names[sl.src] : "?";
            const char *dn = (sl.dst < FL_MOD_DST_COUNT) ? k_dst_names[sl.dst] : "?";
            (void)snprintf(buf, sizeof(buf), "%s -> %s", sn, dn);
            fl_ui_emit_text(l, 90.0f, y + 16.0f, 12.0f, FL_UI_ALIGN_LEFT,
                            sl.enabled ? c->text : c->text_dim, buf);
            fl_ui_emit_rect(l, 520.0f, y + 14.0f, 340.0f, 16.0f, 3.0f, c->grid);
            if (sl.amount >= 0.0f) {
                fl_ui_emit_rect(l, cx, y + 14.0f, 170.0f * sl.amount, 16.0f, 3.0f, c->accent2);
            } else {
                float w = 170.0f * (-sl.amount);
                fl_ui_emit_rect(l, cx - w, y + 14.0f, w, 16.0f, 3.0f, c->accent);
            }
            fl_ui_emit_rect(l, 872.0f, y + 8.0f, 56.0f, 28.0f, 4.0f, sl.bypass ? c->grid : c->accent);
            fl_ui_emit_text(l, 900.0f, y + 17.0f, 10.0f, FL_UI_ALIGN_CENTER,
                            sl.bypass ? c->text_dim : c->bg, sl.bypass ? "BYP" : "ON");
            fl_ui_add_hit(ui, 872.0f, y + 8.0f, 56.0f, 28.0f, FL_HIT_MOD_BYPASS, (uint16_t)slot, 0u);
        }
    }
}

void fl_ui_render_fx(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                     const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    static const fl_param_id_t k_fxb[3] = { FL_PARAM_FX_TYPE, FL_PARAM_FX2_TYPE, FL_PARAM_FX3_TYPE };
    static const char *const k_fxm[3] = { "AUTH", "FULL", "DRY" };
    fl_fx_telemetry_t fx;
    int pfx = (int)fl_core_get_param(core, FL_PARAM_PRESET_FX_MODE);
    int lim_on = fl_core_get_param(core, FL_PARAM_MASTER_LIMITER) >= 0.5f;
    float px[48], py[48];
    uint32_t i;
    char buf[48];
    (void)seq;

    fl_core_get_fx_telemetry(core, &fx);
    for (i = 0u; i < 3u; ++i) {
        int ft = (int)fl_core_get_param(core, k_fxb[i]);
        float sx = 20.0f + (float)i * 190.0f;
        int sel = (ui->fx_slot_sel == i);
        fl_ui_emit_rect(l, sx, 58.0f, 180.0f, 64.0f, 7.0f, sel ? c->card_alt : c->card);
        fl_ui_emit_outline(l, sx, 58.0f, 180.0f, 64.0f, 7.0f, sel ? 2.0f : 1.0f, sel ? c->accent : c->border);
        (void)snprintf(buf, sizeof(buf), "INS %u", i + 1u);
        fl_ui_emit_text(l, sx + 12.0f, 70.0f, 10.0f, FL_UI_ALIGN_LEFT, c->text_dim, buf);
        fl_ui_emit_text(l, sx + 12.0f, 92.0f, 14.0f, FL_UI_ALIGN_LEFT, c->text, fl_fx_type_name((fl_fx_type_t)ft));
        fl_ui_add_hit(ui, sx, 58.0f, 180.0f, 64.0f, FL_HIT_FX_SLOT, (uint16_t)i, 0u);
    }

    for (i = 0u; i < 3u; ++i) {
        float mx = 602.0f + (float)i * 68.0f;
        int act = (pfx == (int)i);
        fl_ui_emit_rect(l, mx, 70.0f, 62.0f, 38.0f, 5.0f, act ? c->accent2 : c->card);
        fl_ui_emit_text(l, mx + 31.0f, 84.0f, 10.0f, FL_UI_ALIGN_CENTER, act ? c->bg : c->text, k_fxm[i]);
        fl_ui_add_hit(ui, mx, 70.0f, 62.0f, 38.0f, FL_HIT_FX_MODE, (uint16_t)i, 0u);
    }
    fl_ui_emit_rect(l, 816.0f, 70.0f, 124.0f, 38.0f, 5.0f, lim_on ? c->accent : c->card);
    fl_ui_emit_text(l, 878.0f, 84.0f, 10.0f, FL_UI_ALIGN_CENTER, lim_on ? c->bg : c->text,
                    lim_on ? "TP LIM: ON" : "TP LIM: OFF");
    fl_ui_add_hit(ui, 816.0f, 70.0f, 124.0f, 38.0f, FL_HIT_LIM_TOGGLE, 0u, 0u);

    /* #60 DISPR Group-Delay Curve */
    fl_ui_emit_rect(l, 20.0f, 138.0f, 452.0f, 356.0f, 8.0f, c->card);
    fl_ui_emit_outline(l, 20.0f, 138.0f, 452.0f, 356.0f, 8.0f, 1.0f, c->border);
    (void)snprintf(buf, sizeof(buf), "#60 DISPR GROUP DELAY (%u stg)", fx.dispr_stages);
    fl_ui_emit_text(l, 34.0f, 152.0f, 11.0f, FL_UI_ALIGN_LEFT, c->accent, buf);
    for (i = 0u; i < 48u; ++i) {
        float t = (float)i / 47.0f;
        float hz = 40.0f * powf(400.0f, t);
        float ms = fl_dispr_group_delay_ms(fx.dispr_fc_hz, fx.dispr_r, fx.dispr_stages, hz, 48000.0f);
        px[i] = 36.0f + t * 420.0f;
        py[i] = 468.0f - fl_ui_clampf(ms / 40.0f, 0.0f, 1.0f) * 280.0f;
    }
    fl_ui_emit_poly(l, px, py, 48u, 2.5f, c->accent2);

    /* #61 DYNEQ 8-Band Hanging GR Meters */
    fl_ui_emit_rect(l, 488.0f, 138.0f, 452.0f, 356.0f, 8.0f, c->card);
    fl_ui_emit_outline(l, 488.0f, 138.0f, 452.0f, 356.0f, 8.0f, 1.0f, c->border);
    (void)snprintf(buf, sizeof(buf), "#61 DYNEQ 8-BAND GR  |  LIM %.1f dB", (double)fx.limiter_gr_db);
    fl_ui_emit_text(l, 504.0f, 152.0f, 11.0f, FL_UI_ALIGN_LEFT, c->accent, buf);
    for (i = 0u; i < FL_DYNEQ_BANDS; ++i) {
        float bx = 508.0f + (float)i * 52.0f;
        float gr_norm = fl_ui_clampf(fabsf(fx.dyneq_gr_db[i]) / 18.0f, 0.04f, 1.0f);
        fl_ui_emit_rect(l, bx, 190.0f, 38.0f, 260.0f, 4.0f, c->grid);
        fl_ui_emit_rect(l, bx, 190.0f, 38.0f, 260.0f * gr_norm, 4.0f,
                        (fx.dyneq_gr_db[i] < -1.0f) ? c->warn : c->accent2);
    }
}

void fl_ui_render_seq(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                      const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    static const char *const k_gen_labels[5] = {
        "AKSAK", "FL-PAT", "GROOVE", "POLY", "CANON"
    };
    int playing = (seq != NULL) && fl_seq_is_playing(seq);
    uint32_t s, a;
    (void)core;

    fl_ui_emit_rect(l, 20.0f, 60.0f, 140.0f, 40.0f, 6.0f, playing ? c->warn : c->accent);
    fl_ui_emit_text(l, 90.0f, 74.0f, 13.0f, FL_UI_ALIGN_CENTER, c->bg, playing ? "STOP" : "PLAY");
    fl_ui_add_hit(ui, 20.0f, 60.0f, 140.0f, 40.0f, FL_HIT_SEQ_PLAY, 0u, 0u);

    fl_ui_emit_rect(l, 780.0f, 60.0f, 160.0f, 40.0f, 6.0f, c->accent2);
    fl_ui_emit_text(l, 860.0f, 74.0f, 12.0f, FL_UI_ALIGN_CENTER, c->bg, "GEN LAB RUN");
    fl_ui_add_hit(ui, 780.0f, 60.0f, 160.0f, 40.0f, FL_HIT_GEN_RUN, 0u, 0u);

    for (a = 0u; a < 5u; ++a) {
        float ax = 180.0f + (float)a * 116.0f;
        int act = (ui->gen_algo == a);
        fl_ui_emit_rect(l, ax, 64.0f, 108.0f, 32.0f, 5.0f, act ? c->accent : c->card);
        fl_ui_emit_text(l, ax + 54.0f, 75.0f, 10.0f, FL_UI_ALIGN_CENTER, act ? c->bg : c->text,
                        k_gen_labels[a]);
        fl_ui_add_hit(ui, ax, 64.0f, 108.0f, 32.0f, FL_HIT_GEN_ALGO, (uint16_t)a, 0u);
    }

    for (s = 0u; s < 16u; ++s) {
        float col = (float)(s % 8u);
        float row = (float)(s / 8u);
        float sx = 20.0f + col * 116.0f;
        float sy = 128.0f + row * 176.0f;
        int on = 0, ph = 0;
        if (seq != NULL) {
            fl_seq_step_t st;
            if (fl_seq_get_step(seq, 0u, s, &st)) { on = st.active; }
            ph = (playing && (fl_seq_track_step_index(seq, 0u) % 16u) == s);
        }
        fl_ui_emit_rect(l, sx, sy, 104.0f, 152.0f, 8.0f, ph ? c->warn : (on ? c->accent : c->card));
        fl_ui_emit_outline(l, sx, sy, 104.0f, 152.0f, 8.0f, 1.5f, on ? c->accent2 : c->border);
        {
            char buf[8];
            (void)snprintf(buf, sizeof(buf), "%02u", s + 1u);
            fl_ui_emit_text(l, sx + 52.0f, sy + 68.0f, 18.0f, FL_UI_ALIGN_CENTER,
                            (on || ph) ? c->bg : c->text_dim, buf);
        }
        fl_ui_add_hit(ui, sx, sy, 104.0f, 152.0f, FL_HIT_SEQ_STEP, (uint16_t)s, 0u);
    }
}

void fl_ui_render_presets(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                          const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    static const char *const k_fams[7] = {
        "VA/Analog", "FM/Phase", "Wavetable", "Physical", "Vocal", "Granular", "Spectral"
    };
    uint32_t i, row = 0u, shown = 0u;
    uint32_t at = fl_core_get_active_track(core);
    (void)seq;

    /* Col 1: Families */
    for (i = 0u; i < 7u; ++i) {
        float y = 60.0f + (float)i * 58.0f;
        int act = (ui->prst_family == i);
        fl_ui_emit_rect(l, 20.0f, y, 220.0f, 50.0f, 6.0f, act ? c->accent : c->card);
        fl_ui_emit_text(l, 36.0f, y + 18.0f, 12.0f, FL_UI_ALIGN_LEFT, act ? c->bg : c->text, k_fams[i]);
        fl_ui_add_hit(ui, 20.0f, y, 220.0f, 50.0f, FL_HIT_PRST_FAMILY, (uint16_t)i, 0u);
    }

    /* Col 2: Mutate & Compare A/B actions */
    fl_ui_emit_rect(l, 260.0f, 60.0f, 190.0f, 56.0f, 7.0f, c->accent);
    fl_ui_emit_text(l, 355.0f, 80.0f, 13.0f, FL_UI_ALIGN_CENTER, c->bg, "SMART MUTATE");
    fl_ui_add_hit(ui, 260.0f, 60.0f, 190.0f, 56.0f, FL_HIT_MUTATE, 0u, 0u);

    fl_ui_emit_rect(l, 260.0f, 130.0f, 190.0f, 56.0f, 7.0f, c->accent2);
    fl_ui_emit_text(l, 355.0f, 150.0f, 13.0f, FL_UI_ALIGN_CENTER, c->bg,
                    fl_core_compare_is_b(core, at) ? "COMPARE: B" : "COMPARE: A");
    fl_ui_add_hit(ui, 260.0f, 130.0f, 190.0f, 56.0f, FL_HIT_COMPARE_AB, 0u, 0u);

    /* Col 3: Preset list */
    for (i = 0u; i < fl_preset_count() && shown < 9u; ++i) {
        const fl_preset_t *pr = fl_preset_get(i);
        if (pr == NULL) { continue; }
        if ((i % 7u) != ui->prst_family && ui->prst_family < 7u) { continue; }
        float y = 60.0f + (float)row * 48.0f;
        int act = (i == ui->active_preset_id);
        fl_ui_emit_rect(l, 470.0f, y, 470.0f, 42.0f, 6.0f, act ? c->accent : c->card);
        fl_ui_emit_outline(l, 470.0f, y, 470.0f, 42.0f, 6.0f, 1.0f, c->border);
        fl_ui_emit_text(l, 486.0f, y + 14.0f, 12.0f, FL_UI_ALIGN_LEFT,
                        act ? c->bg : c->text, pr->name ? pr->name : "Init");
        fl_ui_add_hit(ui, 470.0f, y, 470.0f, 42.0f, FL_HIT_PRST_ITEM, (uint16_t)i, 0u);
        row++; shown++;
    }
}

void fl_ui_render_sys(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                      const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    static const char *const k_pnames[FL_UI_PAL_COUNT] = {
        "FREAK", "LEVIA", "TITAN", "DAYLIGHT", "HICONTRAST"
    };
    static const char *const k_tnames[7] = {
        "12-TET", "JUST 5", "PYTH", "WERCK", "MEAN", "19-TET", "31-TET"
    };
    fl_loudness_telemetry_t loud;
    char buf[96];
    uint32_t i;
    (void)seq;

    fl_core_get_loudness_telemetry(core, &loud);
    fl_ui_emit_text(l, 24.0f, 62.0f, 11.0f, FL_UI_ALIGN_LEFT, c->accent, "CORE DISPLAY PALETTE");
    for (i = 0u; i < (uint32_t)FL_UI_PAL_COUNT; ++i) {
        float px = 24.0f + (float)i * 184.0f;
        int act = ((uint32_t)ui->palette == i);
        fl_ui_emit_rect(l, px, 86.0f, 174.0f, 44.0f, 6.0f, act ? c->accent : c->card);
        fl_ui_emit_outline(l, px, 86.0f, 174.0f, 44.0f, 6.0f, 1.0f, c->border);
        fl_ui_emit_text(l, px + 87.0f, 102.0f, 11.0f, FL_UI_ALIGN_CENTER, act ? c->bg : c->text, k_pnames[i]);
        fl_ui_add_hit(ui, px, 86.0f, 174.0f, 44.0f, FL_HIT_SYS_PAL, (uint16_t)i, 0u);
    }

    fl_ui_emit_text(l, 24.0f, 154.0f, 11.0f, FL_UI_ALIGN_LEFT, c->accent2, "MICROTUNING PRESET");
    for (i = 0u; i < 7u; ++i) {
        float tx = 24.0f + (float)i * 131.0f;
        int act = (ui->tuning_preset == i);
        fl_ui_emit_rect(l, tx, 178.0f, 123.0f, 42.0f, 6.0f, act ? c->accent2 : c->card);
        fl_ui_emit_text(l, tx + 61.5f, 193.0f, 11.0f, FL_UI_ALIGN_CENTER, act ? c->bg : c->text, k_tnames[i]);
        fl_ui_add_hit(ui, tx, 178.0f, 123.0f, 42.0f, FL_HIT_SYS_TUNING, (uint16_t)i, 0u);
    }

    fl_ui_emit_rect(l, 24.0f, 248.0f, 260.0f, 46.0f, 6.0f, ui->route_follow ? c->accent : c->card);
    fl_ui_emit_text(l, 154.0f, 265.0f, 12.0f, FL_UI_ALIGN_CENTER,
                    ui->route_follow ? c->bg : c->text,
                    ui->route_follow ? "ROUTE FOLLOW: ON" : "ROUTE FOLLOW: OFF");
    fl_ui_add_hit(ui, 24.0f, 248.0f, 260.0f, 46.0f, FL_HIT_SYS_FOLLOW, 0u, 0u);

    fl_ui_emit_rect(l, 24.0f, 320.0f, 912.0f, 170.0f, 8.0f, c->card);
    fl_ui_emit_outline(l, 24.0f, 320.0f, 912.0f, 170.0f, 8.0f, 1.0f, c->border);
    (void)snprintf(buf, sizeof(buf), "Core: %s   |   Engines: %u   |   Presets: %u",
                   fl_core_version_string(), fl_core_engine_count(core), fl_preset_count());
    fl_ui_emit_text(l, 44.0f, 348.0f, 13.0f, FL_UI_ALIGN_LEFT, c->text, buf);
    (void)snprintf(buf, sizeof(buf), "Voices: %u / 32   |   Dropped Events: %llu",
                   fl_core_active_voices(core), (unsigned long long)fl_core_get_dropped_events(core));
    fl_ui_emit_text(l, 44.0f, 388.0f, 13.0f, FL_UI_ALIGN_LEFT, c->text_dim, buf);
    (void)snprintf(buf, sizeof(buf), "BS.1770-4 M: %.1f LUFS   S: %.1f LUFS   I: %.1f LUFS   TP: %.1f dBTP",
                   (double)loud.momentary_lufs, (double)loud.short_term_lufs,
                   (double)loud.integrated_lufs, (double)loud.true_peak_db);
    fl_ui_emit_text(l, 44.0f, 428.0f, 13.0f, FL_UI_ALIGN_LEFT, c->accent2, buf);
}
