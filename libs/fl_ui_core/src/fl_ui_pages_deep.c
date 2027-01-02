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
    "PRESS", "SLIDE", "PITCH", "KEY", "MW", "FLAV", "RND",
    "SLOPE", "NPU_X", "NPU_Y", "LFO3", "ENV3", "MOT1", "MOT2",
    "VEL_I", "MAC1", "MAC2", "MAC3", "MAC4", "MAC5", "MAC6",
    "MAC7", "MAC8", "BPM_P", "CHAOS", "VID", "MOT3", "MOT4",
    "TIDE1", "TIDE2", "TIDE3", "SWARM"
};

static const char *const k_dst_names[FL_MOD_DST_COUNT] = {
    "OFF", "PITCH", "DETUNE", "PW", "AMP", "PAN", "LFO1R",
    "CUTOFF", "RESO", "M1", "M2", "M3", "M4", "MORPH", "FXMIX",
    "M5", "M6", "M7", "M8", "SEND1", "SEND2"
};

static const char *const k_trig_names[17] = {
    "", "FILL", "!FIL", "PRE", "!PRE", "NEI", "!NEI", "1ST", "!1ST",
    "1:2", "2:2", "1:3", "2:3", "3:3", "1:4", "2:4", "4:4"
};

void fl_ui_render_mod(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                      const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t at = fl_core_get_active_track(core);
    uint32_t p, r;
    char buf[40];
    (void)seq;

    for (p = 0u; p < 5u; ++p) {
        float px = 12.0f + (float)p * 100.0f;
        int act = (ui->smat_page == p);
        fl_ui_emit_rect(l, px, 140.0f, 92.0f, 28.0f, 5.0f, act ? c->accent : c->card);
        (void)snprintf(buf, sizeof(buf), "S%u-%u", p * 8u + 1u, p * 8u + 8u);
        fl_ui_emit_text(l, px + 46.0f, 149.0f, 11.0f, FL_UI_ALIGN_CENTER, act ? c->bg : c->text, buf);
        fl_ui_add_hit(ui, px, 140.0f, 92.0f, 28.0f, FL_HIT_MOD_PAGE, (uint16_t)p, 0u);
    }
    /* Dual-LFO + NPU XY mini-orbit badge */
    {
        float mods[FL_MOD_DST_COUNT];
        float ox = 796.0f, oy = 140.0f, ow = 152.0f, oh = 28.0f;
        float lx = fl_ui_clampf(fl_core_get_param(core, FL_PARAM_LFO1_RATE_HZ) / 20.0f, 0.0f, 1.0f);
        float ly = fl_ui_clampf(fl_core_get_param(core, FL_PARAM_LFO2_RATE_HZ) / 20.0f, 0.0f, 1.0f);
        float lfo_x, lfo_y;
        fl_core_get_mod_telemetry(core, at, mods);
        lfo_x = ox + 12.0f + fl_ui_clampf(0.5f + mods[FL_MOD_DST_MACRO_0] * 0.5f, 0.0f, 1.0f) * 20.0f;
        lfo_y = oy + 6.0f + fl_ui_clampf(0.5f - mods[FL_MOD_DST_FILTER_CUTOFF] * 0.5f, 0.0f, 1.0f) * 16.0f;
        fl_ui_emit_rect(l, ox, oy, ow, oh, 5.0f, c->card);
        fl_ui_emit_outline(l, ox, oy, ow, oh, 5.0f, 1.0f, c->border);
        fl_ui_emit_circle(l, ox + 22.0f, oy + 14.0f, 9.0f, c->grid);
        fl_ui_emit_circle(l, lfo_x, lfo_y, 3.0f, c->accent2);
        (void)snprintf(buf, sizeof(buf), "L1:%.1f L2:%.1fHz", (double)(lx * 20.0f), (double)(ly * 20.0f));
        fl_ui_emit_text(l, ox + 38.0f, oy + 9.0f, 9.5f, FL_UI_ALIGN_LEFT, c->accent2, buf);
    }

    for (r = 0u; r < 8u; ++r) {
        uint32_t slot = (uint32_t)ui->smat_page * 8u + r;
        fl_smat_slot_t sl;
        float y = 178.0f + (float)r * 46.0f;
        float cx = 690.0f;
        int ok = fl_core_get_smat_slot(core, at, slot, &sl);
        fl_ui_emit_rect(l, 12.0f, y, 936.0f, 40.0f, 6.0f, c->card);
        fl_ui_emit_outline(l, 12.0f, y, 936.0f, 40.0f, 6.0f, 1.0f, c->border);

        (void)snprintf(buf, sizeof(buf), "#%02u", slot + 1u);
        fl_ui_emit_text(l, 28.0f, y + 14.0f, 11.0f, FL_UI_ALIGN_LEFT, c->text_dim, buf);
        if (ok) {
            static const char *const k_crv[5] = { "LIN", "EXP", "LOG", "SCRV", "STEP" };
            static const char *const k_pol[4] = { "BI", "UNI", "ABS", "GATE" };
            const char *sn = (sl.src < FL_MOD_SRC_COUNT) ? k_src_names[sl.src] : "?";
            const char *dn = (sl.dst < FL_MOD_DST_COUNT) ? k_dst_names[sl.dst] : "?";
            const char *cn = (sl.curve < 5u) ? k_crv[sl.curve] : "LIN";
            const char *pn = (sl.polarity < 4u) ? k_pol[sl.polarity] : "BI";
            (void)snprintf(buf, sizeof(buf), "%s -> %s", sn, dn);
            fl_ui_emit_text(l, 82.0f, y + 14.0f, 12.0f, FL_UI_ALIGN_LEFT,
                            sl.enabled ? c->text : c->text_dim, buf);
            (void)snprintf(buf, sizeof(buf), "%s/%s", cn, pn);
            fl_ui_emit_rect(l, 388.0f, y + 9.0f, 118.0f, 22.0f, 4.0f, c->card_alt);
            fl_ui_emit_text(l, 447.0f, y + 15.0f, 9.5f, FL_UI_ALIGN_CENTER, c->accent2, buf);
            fl_ui_emit_rect(l, 520.0f, y + 13.0f, 340.0f, 14.0f, 3.0f, c->grid);
            if (sl.amount >= 0.0f) {
                fl_ui_emit_rect(l, cx, y + 13.0f, 170.0f * sl.amount, 14.0f, 3.0f, c->accent2);
            } else {
                float w = 170.0f * (-sl.amount);
                fl_ui_emit_rect(l, cx - w, y + 13.0f, w, 14.0f, 3.0f, c->accent);
            }
            fl_ui_emit_rect(l, 874.0f, y + 6.0f, 58.0f, 28.0f, 4.0f, sl.bypass ? c->grid : c->accent);
            fl_ui_emit_text(l, 903.0f, y + 14.0f, 10.0f, FL_UI_ALIGN_CENTER,
                            sl.bypass ? c->text_dim : c->bg, sl.bypass ? "BYP" : "ON");
            fl_ui_add_hit(ui, 874.0f, y + 6.0f, 58.0f, 28.0f, FL_HIT_MOD_BYPASS, (uint16_t)slot, 0u);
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
        float sx = 12.0f + (float)i * 194.0f;
        int sel = (ui->fx_slot_sel == i);
        fl_ui_emit_rect(l, sx, 140.0f, 184.0f, 52.0f, 7.0f, sel ? c->card_alt : c->card);
        fl_ui_emit_outline(l, sx, 140.0f, 184.0f, 52.0f, 7.0f, sel ? 2.0f : 1.0f, sel ? c->accent : c->border);
        (void)snprintf(buf, sizeof(buf), "INS %u", i + 1u);
        fl_ui_emit_text(l, sx + 12.0f, 148.0f, 9.0f, FL_UI_ALIGN_LEFT, c->text_dim, buf);
        fl_ui_emit_text(l, sx + 12.0f, 166.0f, 13.0f, FL_UI_ALIGN_LEFT, c->text, fl_fx_type_name((fl_fx_type_t)ft));
        fl_ui_add_hit(ui, sx, 140.0f, 184.0f, 52.0f, FL_HIT_FX_SLOT, (uint16_t)i, 0u);
    }

    for (i = 0u; i < 3u; ++i) {
        float mx = 602.0f + (float)i * 70.0f;
        int act = (pfx == (int)i);
        fl_ui_emit_rect(l, mx, 146.0f, 64.0f, 38.0f, 5.0f, act ? c->accent2 : c->card);
        fl_ui_emit_text(l, mx + 32.0f, 160.0f, 10.0f, FL_UI_ALIGN_CENTER, act ? c->bg : c->text, k_fxm[i]);
        fl_ui_add_hit(ui, mx, 146.0f, 64.0f, 38.0f, FL_HIT_FX_MODE, (uint16_t)i, 0u);
    }
    fl_ui_emit_rect(l, 820.0f, 146.0f, 128.0f, 38.0f, 5.0f, lim_on ? c->accent : c->card);
    fl_ui_emit_text(l, 884.0f, 160.0f, 10.0f, FL_UI_ALIGN_CENTER, lim_on ? c->bg : c->text,
                    lim_on ? "TP LIM: ON" : "TP LIM: OFF");
    fl_ui_add_hit(ui, 820.0f, 146.0f, 128.0f, 38.0f, FL_HIT_LIM_TOGGLE, 0u, 0u);

    /* #60 DISPR Group-Delay Curve */
    fl_ui_emit_rect(l, 12.0f, 202.0f, 462.0f, 346.0f, 8.0f, c->card);
    fl_ui_emit_outline(l, 12.0f, 202.0f, 462.0f, 346.0f, 8.0f, 1.0f, c->border);
    (void)snprintf(buf, sizeof(buf), "#60 DISPR GROUP DELAY (%u stg)", fx.dispr_stages);
    fl_ui_emit_text(l, 28.0f, 216.0f, 11.0f, FL_UI_ALIGN_LEFT, c->accent, buf);
    for (i = 0u; i < 48u; ++i) {
        float t = (float)i / 47.0f;
        float hz = 40.0f * powf(400.0f, t);
        float ms = fl_dispr_group_delay_ms(fx.dispr_fc_hz, fx.dispr_r, fx.dispr_stages, hz, 48000.0f);
        px[i] = 28.0f + t * 428.0f;
        py[i] = 524.0f - fl_ui_clampf(ms / 40.0f, 0.0f, 1.0f) * 268.0f;
    }
    fl_ui_emit_poly(l, px, py, 48u, 2.5f, c->accent2);

    /* #61 DYNEQ 8-Band Hanging GR Meters + Rolling BS.1770-4 LUFS/GR History */
    fl_ui_emit_rect(l, 486.0f, 202.0f, 462.0f, 346.0f, 8.0f, c->card);
    fl_ui_emit_outline(l, 486.0f, 202.0f, 462.0f, 346.0f, 8.0f, 1.0f, c->border);
    (void)snprintf(buf, sizeof(buf), "#61 DYNEQ 8-BAND GR  |  LIM %.1f dB", (double)fx.limiter_gr_db);
    fl_ui_emit_text(l, 502.0f, 216.0f, 11.0f, FL_UI_ALIGN_LEFT, c->accent, buf);
    for (i = 0u; i < FL_DYNEQ_BANDS; ++i) {
        float bx = 508.0f + (float)i * 53.0f;
        float gr_norm = fl_ui_clampf(fabsf(fx.dyneq_gr_db[i]) / 18.0f, 0.02f, 1.0f);
        fl_ui_emit_rect(l, bx, 244.0f, 40.0f, 182.0f, 4.0f, c->grid);
        fl_ui_emit_rect(l, bx, 244.0f, 40.0f, 182.0f * gr_norm, 4.0f,
                        (fx.dyneq_gr_db[i] < -1.0f) ? c->warn : c->accent2);
    }
    {
        fl_loudness_telemetry_t ld;
        uint32_t h;
        fl_core_get_loudness_telemetry(core, &ld);
        ui->lufs_hist[ui->hist_head % 48u] = fl_ui_clampf((ld.momentary_lufs + 48.0f) / 48.0f, 0.0f, 1.0f);
        ui->gr_hist[ui->hist_head % 48u] = fl_ui_clampf(fabsf(fx.limiter_gr_db) / 18.0f, 0.0f, 1.0f);
        ui->hist_head = (uint8_t)((ui->hist_head + 1u) % 48u);
        fl_ui_emit_rect(l, 502.0f, 438.0f, 430.0f, 96.0f, 5.0f, c->bg);
        fl_ui_emit_outline(l, 502.0f, 438.0f, 430.0f, 96.0f, 5.0f, 1.0f, c->grid);
        fl_ui_emit_text(l, 512.0f, 444.0f, 9.0f, FL_UI_ALIGN_LEFT, c->accent2, "BS.1770-4 LUFS / GR HISTORY");
        for (h = 0u; h < 48u; ++h) {
            uint32_t idx = (ui->hist_head + h) % 48u;
            px[h] = 510.0f + ((float)h / 47.0f) * 414.0f;
            py[h] = 526.0f - ui->lufs_hist[idx] * 64.0f;
        }
        fl_ui_emit_poly(l, px, py, 48u, 2.0f, c->accent2);
        for (h = 0u; h < 48u; ++h) {
            uint32_t idx = (ui->hist_head + h) % 48u;
            py[h] = 462.0f + ui->gr_hist[idx] * 60.0f;
        }
        fl_ui_emit_poly(l, px, py, 48u, 1.6f, c->danger);
    }
}

void fl_ui_render_seq(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                      const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    static const char *const k_gen_labels[5] = {
        "AKSAK", "FL-PAT", "GROOVE", "POLY", "CANON"
    };
    int playing = (seq != NULL) && fl_seq_is_playing(seq);
    int fill_on = (seq != NULL) && fl_seq_get_fill(seq);
    uint32_t s, a;
    if (ui->seq_subview == 1u) {
        fl_ui_render_arranger(ui, core, seq, c, l);
        return;
    }
    if (ui->seq_subview == 2u) {
        fl_ui_render_livegen(ui, core, seq, c, l);
        return;
    }
    (void)core;

    fl_ui_emit_rect(l, 12.0f, 140.0f, 44.0f, 36.0f, 5.0f, c->accent);
    fl_ui_emit_text(l, 34.0f, 152.0f, 9.5f, FL_UI_ALIGN_CENTER, c->bg, "PAT");
    fl_ui_add_hit(ui, 12.0f, 140.0f, 44.0f, 36.0f, FL_HIT_SEQ_SUBVIEW, 0u, 0u);

    fl_ui_emit_rect(l, 59.0f, 140.0f, 48.0f, 36.0f, 5.0f, c->card);
    fl_ui_emit_text(l, 83.0f, 152.0f, 9.5f, FL_UI_ALIGN_CENTER, c->text, "WORK");
    fl_ui_add_hit(ui, 59.0f, 140.0f, 48.0f, 36.0f, FL_HIT_SEQ_SUBVIEW, 1u, 0u);

    fl_ui_emit_rect(l, 110.0f, 140.0f, 44.0f, 36.0f, 5.0f, c->card);
    fl_ui_emit_text(l, 132.0f, 152.0f, 9.5f, FL_UI_ALIGN_CENTER, c->text, "LIVE");
    fl_ui_add_hit(ui, 110.0f, 140.0f, 44.0f, 36.0f, FL_HIT_SEQ_SUBVIEW, 2u, 0u);

    fl_ui_emit_rect(l, 158.0f, 140.0f, 56.0f, 36.0f, 6.0f, playing ? c->warn : c->accent);
    fl_ui_emit_text(l, 186.0f, 152.0f, 10.5f, FL_UI_ALIGN_CENTER, c->bg, playing ? "STOP" : "PLAY");
    fl_ui_add_hit(ui, 158.0f, 140.0f, 56.0f, 36.0f, FL_HIT_SEQ_PLAY, 0u, 0u);

    for (a = 0u; a < 5u; ++a) {
        float ax = 220.0f + (float)a * 102.0f;
        int act = (ui->gen_algo == a);
        fl_ui_emit_rect(l, ax, 142.0f, 94.0f, 32.0f, 5.0f, act ? c->accent : c->card);
        fl_ui_emit_text(l, ax + 47.0f, 153.0f, 9.5f, FL_UI_ALIGN_CENTER, act ? c->bg : c->text,
                        k_gen_labels[a]);
        fl_ui_add_hit(ui, ax, 142.0f, 94.0f, 32.0f, FL_HIT_GEN_ALGO, (uint16_t)a, 0u);
    }

    fl_ui_emit_rect(l, 742.0f, 140.0f, 70.0f, 36.0f, 6.0f, fill_on ? c->warn : c->card);
    fl_ui_emit_text(l, 777.0f, 152.0f, 10.0f, FL_UI_ALIGN_CENTER, fill_on ? c->bg : c->text, "FILL");

    fl_ui_emit_rect(l, 822.0f, 140.0f, 126.0f, 36.0f, 6.0f, c->accent2);
    fl_ui_emit_text(l, 885.0f, 152.0f, 11.0f, FL_UI_ALIGN_CENTER, c->bg, "GEN LAB");
    fl_ui_add_hit(ui, 822.0f, 140.0f, 126.0f, 36.0f, FL_HIT_GEN_RUN, 0u, 0u);

    for (s = 0u; s < 16u; ++s) {
        float col = (float)(s % 8u);
        float row = (float)(s / 8u);
        float sx = 12.0f + col * 118.0f;
        float sy = 192.0f + row * 182.0f;
        int on = 0, ph = 0, tc = 0;
        float vel = 0.0f;
        if (seq != NULL) {
            fl_seq_step_t st;
            if (fl_seq_get_step(seq, 0u, s, &st)) {
                on = st.active;
                vel = (float)st.velocity / 127.0f;
                tc = (int)(st.trig_cond % 17u);
            }
            ph = (playing && (fl_seq_track_step_index(seq, 0u) % 16u) == s);
        }
        fl_ui_emit_rect(l, sx, sy, 108.0f, 166.0f, 8.0f, ph ? c->warn : (on ? c->card_alt : c->card));
        fl_ui_emit_outline(l, sx, sy, 108.0f, 166.0f, 8.0f, 1.5f, on ? c->accent : c->border);
        {
            char buf[12];
            (void)snprintf(buf, sizeof(buf), "%02u", s + 1u);
            fl_ui_emit_text(l, sx + 12.0f, sy + 12.0f, 11.0f, FL_UI_ALIGN_LEFT,
                            ph ? c->bg : c->text_dim, buf);
            if (tc > 0) {
                fl_ui_emit_text(l, sx + 96.0f, sy + 12.0f, 9.0f, FL_UI_ALIGN_RIGHT, c->accent2, k_trig_names[tc]);
            }
            fl_ui_emit_rect(l, sx + 12.0f, sy + 144.0f, 84.0f, 10.0f, 3.0f, c->grid);
            if (on) {
                fl_ui_emit_rect(l, sx + 12.0f, sy + 144.0f, 84.0f * vel, 10.0f, 3.0f,
                                ph ? c->bg : c->accent);
            }
        }
        fl_ui_add_hit(ui, sx, sy, 108.0f, 166.0f, FL_HIT_SEQ_STEP, (uint16_t)s, 0u);
    }
}

void fl_ui_render_presets(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                          const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    static const char *const k_fams[9] = {
        "VA/Analog", "FM/Phase", "Wavetable", "Physical", "Vocal",
        "Granular", "Spectral", "Noise/Perc", "Hybrid/SF"
    };
    uint32_t i, row = 0u, shown = 0u;
    uint32_t at = fl_core_get_active_track(core);
    (void)seq;

    for (i = 0u; i < 9u; ++i) {
        float y = 142.0f + (float)i * 44.0f;
        int act = (ui->prst_family == i);
        fl_ui_emit_rect(l, 12.0f, y, 224.0f, 38.0f, 6.0f, act ? c->accent : c->card);
        fl_ui_emit_text(l, 28.0f, y + 13.0f, 11.0f, FL_UI_ALIGN_LEFT, act ? c->bg : c->text, k_fams[i]);
        fl_ui_add_hit(ui, 12.0f, y, 224.0f, 38.0f, FL_HIT_PRST_FAMILY, (uint16_t)i, 0u);
    }

    fl_ui_emit_rect(l, 250.0f, 142.0f, 198.0f, 54.0f, 7.0f, c->accent);
    fl_ui_emit_text(l, 349.0f, 162.0f, 13.0f, FL_UI_ALIGN_CENTER, c->bg, "SMART MUTATE");
    fl_ui_add_hit(ui, 250.0f, 142.0f, 198.0f, 54.0f, FL_HIT_MUTATE, 0u, 0u);

    fl_ui_emit_rect(l, 250.0f, 208.0f, 198.0f, 54.0f, 7.0f, c->accent2);
    fl_ui_emit_text(l, 349.0f, 228.0f, 13.0f, FL_UI_ALIGN_CENTER, c->bg,
                    fl_core_compare_is_b(core, at) ? "COMPARE: B" : "COMPARE: A");
    fl_ui_add_hit(ui, 250.0f, 208.0f, 198.0f, 54.0f, FL_HIT_COMPARE_AB, 0u, 0u);

    for (i = 0u; i < fl_preset_count() && shown < 9u; ++i) {
        const fl_preset_t *pr = fl_preset_get(i);
        const char *fam;
        uint32_t fam_idx = 0u;
        if (pr == NULL) { continue; }
        fam = fl_engine_family_name(pr->engine_id);
        if (fam != NULL) {
            if (fam[0] == 'F') { fam_idx = 1u; }
            else if (fam[0] == 'W') { fam_idx = 2u; }
            else if (fam[0] == 'P') { fam_idx = 3u; }
            else if (fam[0] == 'V') { fam_idx = 4u; }
            else if (fam[0] == 'G') { fam_idx = 5u; }
            else if (fam[0] == 'S') { fam_idx = 6u; }
            else if (fam[0] == 'N' || fam[0] == 'D') { fam_idx = 7u; }
            else if (fam[0] == 'H' || fam[0] == 'R') { fam_idx = 8u; }
        }
        if (fam_idx != ui->prst_family && ui->prst_family < 9u) { continue; }
        {
            float y = 142.0f + (float)row * 44.0f;
            int act = (i == ui->active_preset_id);
            fl_ui_emit_rect(l, 464.0f, y, 484.0f, 38.0f, 6.0f, act ? c->accent : c->card);
            fl_ui_emit_outline(l, 464.0f, y, 484.0f, 38.0f, 6.0f, 1.0f, c->border);
            fl_ui_emit_text(l, 480.0f, y + 13.0f, 12.0f, FL_UI_ALIGN_LEFT,
                            act ? c->bg : c->text, pr->name ? pr->name : "Init");
            fl_ui_add_hit(ui, 464.0f, y, 484.0f, 38.0f, FL_HIT_PRST_ITEM, (uint16_t)i, 0u);
            row++; shown++;
        }
    }
}

void fl_ui_render_sys(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                      const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    static const char *const k_tnames[7] = {
        "12-TET", "JUST 5", "PYTH", "WERCK", "MEAN", "19-TET", "31-TET"
    };
    fl_loudness_telemetry_t loud;
    char buf[96];
    uint32_t i;
    (void)seq;

    fl_core_get_loudness_telemetry(core, &loud);
    fl_ui_emit_text(l, 16.0f, 140.0f, 10.0f, FL_UI_ALIGN_LEFT, c->accent,
                    "CORE DISPLAY PALETTE (33 THEMES: 16 DARK / 6 DUSK / 11 LIGHT)");
    for (i = 0u; i < (uint32_t)FL_UI_PAL_COUNT; ++i) {
        uint32_t row = i / 11u;
        uint32_t col = i % 11u;
        float px = 12.0f + (float)col * 85.4f;
        float py = 156.0f + (float)row * 34.0f;
        int act = ((uint32_t)ui->palette == i);
        fl_ui_emit_rect(l, px, py, 81.5f, 29.0f, 5.0f, act ? c->accent : c->card);
        fl_ui_emit_outline(l, px, py, 81.5f, 29.0f, 5.0f, 1.0f, act ? c->accent : c->border);
        fl_ui_emit_text(l, px + 40.75f, py + 10.0f, 7.6f, FL_UI_ALIGN_CENTER,
                        act ? c->bg : c->text, fl_ui_palette_name((fl_ui_palette_t)i));
        fl_ui_add_hit(ui, px, py, 81.5f, 29.0f, FL_HIT_SYS_PAL, (uint16_t)i, 0u);
    }

    fl_ui_emit_text(l, 16.0f, 264.0f, 10.0f, FL_UI_ALIGN_LEFT, c->accent2, "MICROTUNING PRESET");
    for (i = 0u; i < 7u; ++i) {
        float tx = 12.0f + (float)i * 135.0f;
        int act = (ui->tuning_preset == i);
        fl_ui_emit_rect(l, tx, 280.0f, 128.0f, 34.0f, 5.0f, act ? c->accent2 : c->card);
        fl_ui_emit_text(l, tx + 64.0f, 292.0f, 10.0f, FL_UI_ALIGN_CENTER, act ? c->bg : c->text, k_tnames[i]);
        fl_ui_add_hit(ui, tx, 280.0f, 128.0f, 34.0f, FL_HIT_SYS_TUNING, (uint16_t)i, 0u);
    }

    fl_ui_emit_rect(l, 12.0f, 326.0f, 260.0f, 38.0f, 6.0f, ui->route_follow ? c->accent : c->card);
    fl_ui_emit_outline(l, 12.0f, 326.0f, 260.0f, 38.0f, 6.0f, 1.0f, c->border);
    fl_ui_emit_text(l, 142.0f, 340.0f, 10.5f, FL_UI_ALIGN_CENTER,
                    ui->route_follow ? c->bg : c->text,
                    ui->route_follow ? "ROUTE FOLLOW: ON" : "ROUTE FOLLOW: OFF");
    fl_ui_add_hit(ui, 12.0f, 326.0f, 260.0f, 38.0f, FL_HIT_SYS_FOLLOW, 0u, 0u);

    fl_ui_emit_rect(l, 284.0f, 326.0f, 260.0f, 38.0f, 6.0f, ui->show_nav_tabs ? c->accent2 : c->card);
    fl_ui_emit_outline(l, 284.0f, 326.0f, 260.0f, 38.0f, 6.0f, 1.0f, c->border);
    fl_ui_emit_text(l, 414.0f, 340.0f, 10.5f, FL_UI_ALIGN_CENTER,
                    ui->show_nav_tabs ? c->bg : c->text,
                    ui->show_nav_tabs ? "TOP NAV TABS: ON" : "TOP NAV TABS: OFF");
    fl_ui_add_hit(ui, 284.0f, 326.0f, 260.0f, 38.0f, FL_HIT_SYS_NAVTABS, 0u, 0u);

    fl_ui_emit_rect(l, 556.0f, 326.0f, 260.0f, 38.0f, 6.0f,
                    (ui->vis_style == FL_UI_VIS_STYLE_MODERN) ? c->accent : c->card);
    fl_ui_emit_outline(l, 556.0f, 326.0f, 260.0f, 38.0f, 6.0f, 1.0f, c->border);
    fl_ui_emit_text(l, 686.0f, 340.0f, 10.5f, FL_UI_ALIGN_CENTER,
                    (ui->vis_style == FL_UI_VIS_STYLE_MODERN) ? c->bg : c->text,
                    (ui->vis_style == FL_UI_VIS_STYLE_MODERN) ? "VIS: MODERN PRO" : "VIS: CLASSIC");
    fl_ui_add_hit(ui, 556.0f, 326.0f, 260.0f, 38.0f, FL_HIT_SYS_VIS_STYLE, 0u, 0u);

    fl_ui_emit_rect(l, 12.0f, 378.0f, 936.0f, 168.0f, 8.0f, c->card);
    fl_ui_emit_outline(l, 12.0f, 378.0f, 936.0f, 168.0f, 8.0f, 1.0f, c->border);
    (void)snprintf(buf, sizeof(buf), "Core: %s   |   Engines: %u   |   Presets: %u",
                   fl_core_version_string(), fl_core_engine_count(core), fl_preset_count());
    fl_ui_emit_text(l, 32.0f, 404.0f, 13.0f, FL_UI_ALIGN_LEFT, c->text, buf);
    (void)snprintf(buf, sizeof(buf), "Voices: %u / 32   |   Dropped Events: %llu",
                   fl_core_active_voices(core), (unsigned long long)fl_core_get_dropped_events(core));
    fl_ui_emit_text(l, 32.0f, 444.0f, 13.0f, FL_UI_ALIGN_LEFT, c->text_dim, buf);
    (void)snprintf(buf, sizeof(buf), "BS.1770-4 M: %.1f LUFS   S: %.1f LUFS   I: %.1f LUFS   TP: %.1f dBTP",
                   (double)loud.momentary_lufs, (double)loud.short_term_lufs,
                   (double)loud.integrated_lufs, (double)loud.true_peak_db);
    fl_ui_emit_text(l, 32.0f, 484.0f, 13.0f, FL_UI_ALIGN_LEFT, c->accent2, buf);
}
