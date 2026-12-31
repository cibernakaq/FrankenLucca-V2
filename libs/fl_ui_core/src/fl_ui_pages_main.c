/* SPDX-License-Identifier: Apache-2.0 */
/* Core Display pages: HOME (8-track + visualizer), EDIT, FLT (Bode), ENV. */

#include "fl_ui_internal.h"
#include "fl_v2/fl_engines.h"

#include <math.h>
#include <stdio.h>

static void fl_ui_draw_visualizer(fl_ui_t *ui, const fl_core_t *core,
                                  const fl_ui_colors_t *c, fl_ui_cmd_list_t *l,
                                  float x, float y, float w, float h)
{
    static const char *const k_vnames[FL_UI_VIS_COUNT] = { "SCOPE", "RADIAL", "SPECTRUM", "BODE" };
    float sl[128], sr[128];
    float px[64], py[64];
    uint32_t i;

    fl_ui_emit_rect(l, x, y, w, h, 8.0f, c->card);
    fl_ui_emit_outline(l, x, y, w, h, 8.0f, 1.0f, c->border);
    fl_ui_emit_text(l, x + 12.0f, y + 10.0f, 11.0f, FL_UI_ALIGN_LEFT, c->accent2, k_vnames[ui->vis_mode]);
    fl_ui_emit_text(l, x + w - 12.0f, y + 10.0f, 9.0f, FL_UI_ALIGN_RIGHT, c->text_dim, "TAP TO CYCLE");
    fl_ui_add_hit(ui, x, y, w, h, FL_HIT_VIS_CYCLE, 0u, 0u);

    (void)fl_core_read_scope(core, sl, sr, 128u);
    if (ui->vis_mode == FL_UI_VIS_SCOPE) {
        fl_ui_emit_line(l, x + 12.0f, y + h * 0.55f, x + w - 12.0f, y + h * 0.55f, 1.0f, c->grid);
        for (i = 0u; i < 64u; ++i) {
            px[i] = x + 12.0f + ((float)i / 63.0f) * (w - 24.0f);
            py[i] = y + h * 0.55f - fl_ui_clampf(sl[i * 2u], -1.0f, 1.0f) * (h * 0.34f);
        }
        fl_ui_emit_poly(l, px, py, 64u, 2.0f, c->accent);
        for (i = 0u; i < 64u; ++i) {
            py[i] = y + h * 0.55f - fl_ui_clampf(sr[i * 2u], -1.0f, 1.0f) * (h * 0.34f);
        }
        fl_ui_emit_poly(l, px, py, 64u, 1.5f, c->accent2);
    } else if (ui->vis_mode == FL_UI_VIS_RADIAL) {
        float cx = x + w * 0.5f, cy = y + h * 0.55f;
        float rad = (h * 0.32f);
        fl_ui_emit_circle(l, cx, cy, rad, c->grid);
        for (i = 0u; i < 64u; ++i) {
            float ang = (float)i * (6.2831853f / 63.0f);
            float amp = 0.55f + 0.45f * fl_ui_clampf(sl[i * 2u] + sr[i * 2u], -1.0f, 1.0f);
            px[i] = cx + cosf(ang) * rad * amp;
            py[i] = cy + sinf(ang) * rad * amp;
        }
        fl_ui_emit_poly(l, px, py, 64u, 2.0f, c->accent2);
    } else if (ui->vis_mode == FL_UI_VIS_SPECTRUM) {
        uint32_t b;
        float bw = (w - 32.0f) / 16.0f;
        for (b = 0u; b < 16u; ++b) {
            float re = 0.0f, im = 0.0f, mag;
            for (i = 0u; i < 64u; ++i) {
                float ph = 6.2831853f * (float)(b + 1u) * (float)i / 64.0f;
                float s = sl[i * 2u];
                re += s * cosf(ph);
                im -= s * sinf(ph);
            }
            mag = fl_ui_clampf(sqrtf(re * re + im * im) / 14.0f, 0.03f, 1.0f);
            fl_ui_emit_rect(l, x + 16.0f + (float)b * bw + 2.0f,
                            y + h - 18.0f - mag * (h - 56.0f),
                            bw - 4.0f, mag * (h - 56.0f), 2.0f,
                            (b % 2u == 0u) ? c->accent : c->accent2);
        }
    } else {
        float cut = fl_core_get_param(core, FL_PARAM_FILTER_CUTOFF);
        float res = fl_core_get_param(core, FL_PARAM_FILTER_RESO);
        int mode = (int)fl_core_get_param(core, FL_PARAM_FILTER_MODE);
        for (i = 0u; i < 48u; ++i) {
            float t = (float)i / 47.0f;
            float f = 20.0f * powf(1000.0f, t);
            float db = 20.0f * log10f(fl_ui_zdf_mag_approx(f, cut, res, mode));
            px[i] = x + 14.0f + t * (w - 28.0f);
            py[i] = y + h * 0.55f - fl_ui_clampf(db / 24.0f, -1.0f, 1.0f) * (h * 0.34f);
        }
        fl_ui_emit_poly(l, px, py, 48u, 2.2f, c->accent);
    }
}

void fl_ui_render_home(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                       const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t at = fl_core_get_active_track(core);
    uint32_t t, s;
    char buf[32];

    /* Left: 8-Track Console (4x2 cards) */
    for (t = 0u; t < 8u; ++t) {
        fl_track_telemetry_t tt;
        float col = (float)(t & 1u);
        float row = (float)(t >> 1u);
        float x = 12.0f + col * 274.0f;
        float y = 58.0f + row * 102.0f;
        float pl, pr;
        const char *en;

        fl_core_get_track_telemetry(core, t, &tt);
        en = fl_core_engine_name(core, tt.engine_id);
        fl_ui_emit_rect(l, x, y, 264.0f, 94.0f, 7.0f, (t == at) ? c->card_alt : c->card);
        fl_ui_emit_outline(l, x, y, 264.0f, 94.0f, 7.0f, (t == at) ? 2.0f : 1.0f,
                           (t == at) ? c->accent : c->border);
        fl_ui_emit_circle(l, x + 16.0f, y + 18.0f, 5.0f, tt.enabled ? c->accent2 : c->grid);
        (void)snprintf(buf, sizeof(buf), "T%u %s", t + 1u, en ? en : "INIT");
        fl_ui_emit_text(l, x + 28.0f, y + 12.0f, 12.0f, FL_UI_ALIGN_LEFT,
                        tt.enabled ? c->text : c->text_dim, buf);
        (void)snprintf(buf, sizeof(buf), "%uv  %s%s", tt.active_voices,
                       tt.muted ? "M" : "", tt.solo ? "S" : "");
        fl_ui_emit_text(l, x + 252.0f, y + 12.0f, 10.0f, FL_UI_ALIGN_RIGHT, c->text_dim, buf);

        pl = fl_ui_clampf(tt.peak_l, 0.0f, 1.0f);
        pr = fl_ui_clampf(tt.peak_r, 0.0f, 1.0f);
        fl_ui_emit_rect(l, x + 14.0f, y + 48.0f, 236.0f, 10.0f, 3.0f, c->grid);
        fl_ui_emit_rect(l, x + 14.0f, y + 48.0f, 236.0f * pl, 10.0f, 3.0f, c->accent);
        fl_ui_emit_rect(l, x + 14.0f, y + 64.0f, 236.0f, 10.0f, 3.0f, c->grid);
        fl_ui_emit_rect(l, x + 14.0f, y + 64.0f, 236.0f * pr, 10.0f, 3.0f, c->accent2);
        fl_ui_add_hit(ui, x, y, 264.0f, 94.0f, FL_HIT_TRACK, (uint16_t)t, 0u);
    }

    /* Right: Live Visualizer + Live Quad Bar */
    fl_ui_draw_visualizer(ui, core, c, l, 566.0f, 58.0f, 382.0f, 290.0f);
    {
        static const char *const q_lbl[4] = { "MASTER", "BPM", "CUTOFF", "RESO" };
        float vals[4];
        uint32_t i;
        vals[0] = fl_core_get_param(core, FL_PARAM_MASTER_GAIN);
        vals[1] = (seq ? fl_seq_get_bpm(seq) : fl_core_get_param(core, FL_PARAM_BPM));
        vals[2] = fl_core_get_param(core, FL_PARAM_FILTER_CUTOFF);
        vals[3] = fl_core_get_param(core, FL_PARAM_FILTER_RESO);
        for (i = 0u; i < 4u; ++i) {
            float qx = 566.0f + (float)i * 97.0f;
            fl_ui_emit_rect(l, qx, 358.0f, 90.0f, 64.0f, 6.0f, c->card);
            fl_ui_emit_outline(l, qx, 358.0f, 90.0f, 64.0f, 6.0f, 1.0f, c->border);
            fl_ui_emit_text(l, qx + 45.0f, 368.0f, 9.0f, FL_UI_ALIGN_CENTER, c->text_dim, q_lbl[i]);
            if (i == 1u) { (void)snprintf(buf, sizeof(buf), "%.0f", (double)vals[i]); }
            else if (i == 2u) { (void)snprintf(buf, sizeof(buf), "%.0fHz", (double)vals[i]); }
            else { (void)snprintf(buf, sizeof(buf), "%d%%", (int)(vals[i] * 100.0f + 0.5f)); }
            fl_ui_emit_text(l, qx + 45.0f, 392.0f, 12.0f, FL_UI_ALIGN_CENTER,
                            (i < 2u) ? c->accent : c->accent2, buf);
        }
    }

    /* Bottom 16-Step Sequencer LED Footer */
    fl_ui_emit_rect(l, 12.0f, 466.0f, 936.0f, 40.0f, 6.0f, c->card);
    fl_ui_emit_outline(l, 12.0f, 466.0f, 936.0f, 40.0f, 6.0f, 1.0f, c->border);
    for (s = 0u; s < 16u; ++s) {
        int on = 0, playhead = 0;
        float sx = 24.0f + (float)s * 57.5f;
        if (seq != NULL) {
            fl_seq_step_t st;
            if (fl_seq_get_step(seq, 0u, s, &st)) { on = st.active; }
            playhead = (fl_seq_is_playing(seq) && (fl_seq_track_step_index(seq, 0u) % 16u) == s);
        }
        fl_ui_emit_rect(l, sx, 474.0f, 48.0f, 24.0f, 4.0f,
                        playhead ? c->warn : (on ? c->accent : c->grid));
        fl_ui_add_hit(ui, sx, 474.0f, 48.0f, 24.0f, FL_HIT_SEQ_STEP, (uint16_t)s, 0u);
    }
}

void fl_ui_render_edit(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                       const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    float emax = (float)(fl_core_engine_count(core) > 0u ? fl_core_engine_count(core) - 1u : 55u);
    uint32_t ea = (uint32_t)fl_ui_clampf(fl_core_get_param(core, FL_PARAM_ENGINE_ID), 0.0f, emax);
    uint32_t eb = (uint32_t)fl_ui_clampf(fl_core_get_param(core, FL_PARAM_ENGINE_B_ID), 0.0f, emax);
    float morph = fl_core_get_param(core, FL_PARAM_ENGINE_MORPH);
    float flav = fl_core_get_param(core, FL_PARAM_VOICE_FLAVOUR);
    char buf[48];
    uint32_t i;
    (void)ui; (void)seq;

    fl_ui_emit_rect(l, 16.0f, 60.0f, 444.0f, 120.0f, 8.0f, c->card);
    fl_ui_emit_outline(l, 16.0f, 60.0f, 444.0f, 120.0f, 8.0f, 1.5f, c->accent);
    fl_ui_emit_text(l, 32.0f, 74.0f, 10.0f, FL_UI_ALIGN_LEFT, c->accent, "ENGINE A");
    fl_ui_emit_text(l, 32.0f, 96.0f, 20.0f, FL_UI_ALIGN_LEFT, c->text, fl_core_engine_name(core, ea));
    fl_ui_emit_text(l, 32.0f, 134.0f, 11.0f, FL_UI_ALIGN_LEFT, c->text_dim, fl_engine_family_name(ea));

    fl_ui_emit_rect(l, 500.0f, 60.0f, 444.0f, 120.0f, 8.0f, c->card);
    fl_ui_emit_outline(l, 500.0f, 60.0f, 444.0f, 120.0f, 8.0f, 1.5f, c->accent2);
    fl_ui_emit_text(l, 516.0f, 74.0f, 10.0f, FL_UI_ALIGN_LEFT, c->accent2, "ENGINE B (MORPH)");
    fl_ui_emit_text(l, 516.0f, 96.0f, 20.0f, FL_UI_ALIGN_LEFT, c->text, fl_core_engine_name(core, eb));
    (void)snprintf(buf, sizeof(buf), "MORPH %d%%   FLAVOUR %d%%",
                   (int)(morph * 100.0f + 0.5f), (int)(flav * 100.0f + 0.5f));
    fl_ui_emit_text(l, 516.0f, 134.0f, 11.0f, FL_UI_ALIGN_LEFT, c->text_dim, buf);

    /* Cross-Morph slider bar */
    fl_ui_emit_rect(l, 16.0f, 194.0f, 928.0f, 22.0f, 6.0f, c->grid);
    fl_ui_emit_rect(l, 16.0f, 194.0f, 928.0f * morph, 22.0f, 6.0f, c->accent2);

    /* 8 Named Engine Macro Bars */
    for (i = 0u; i < 8u; ++i) {
        float y = 232.0f + (float)i * 33.0f;
        float v = fl_core_get_param(core, (fl_param_id_t)((uint32_t)FL_PARAM_MACRO_0 + i));
        fl_ui_emit_text(l, 24.0f, y + 4.0f, 11.0f, FL_UI_ALIGN_LEFT, c->text, fl_engine_macro_name(ea, i));
        fl_ui_emit_rect(l, 180.0f, y, 700.0f, 20.0f, 4.0f, c->grid);
        fl_ui_emit_rect(l, 180.0f, y, 700.0f * v, 20.0f, 4.0f, (i < 4u) ? c->accent : c->accent2);
        (void)snprintf(buf, sizeof(buf), "%d%%", (int)(v * 100.0f + 0.5f));
        fl_ui_emit_text(l, 940.0f, y + 4.0f, 11.0f, FL_UI_ALIGN_RIGHT, c->text_dim, buf);
    }
}

void fl_ui_render_flt(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                      const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    static const char *const k_rt[4] = { "SERIES", "PARALLEL", "FLT1 ONLY", "SPLIT L/R" };
    int f1_en = fl_core_get_param(core, FL_PARAM_FILTER_ENABLED) >= 0.5f;
    int f2_en = fl_core_get_param(core, FL_PARAM_FILTER2_ENABLED) >= 0.5f;
    int route = (int)fl_core_get_param(core, FL_PARAM_FILTER_ROUTING);
    float c1 = fl_core_get_param(core, FL_PARAM_FILTER_CUTOFF);
    float r1 = fl_core_get_param(core, FL_PARAM_FILTER_RESO);
    int m1 = (int)fl_core_get_param(core, FL_PARAM_FILTER_MODE);
    float c2 = fl_core_get_param(core, FL_PARAM_FILTER2_CUTOFF);
    float r2 = fl_core_get_param(core, FL_PARAM_FILTER2_RESO);
    int m2 = (int)fl_core_get_param(core, FL_PARAM_FILTER2_MODE);
    float px[64], py[64];
    uint32_t i;
    (void)seq;

    /* Top Control Pills */
    fl_ui_emit_rect(l, 24.0f, 58.0f, 140.0f, 34.0f, 6.0f, f1_en ? c->accent : c->card);
    fl_ui_emit_text(l, 94.0f, 69.0f, 12.0f, FL_UI_ALIGN_CENTER, f1_en ? c->bg : c->text, "FLT 1 ON/OFF");
    fl_ui_add_hit(ui, 24.0f, 58.0f, 140.0f, 34.0f, FL_HIT_FLT_TOGGLE, 0u, 0u);

    fl_ui_emit_rect(l, 176.0f, 58.0f, 140.0f, 34.0f, 6.0f, f2_en ? c->accent2 : c->card);
    fl_ui_emit_text(l, 246.0f, 69.0f, 12.0f, FL_UI_ALIGN_CENTER, f2_en ? c->bg : c->text, "FLT 2 ON/OFF");
    fl_ui_add_hit(ui, 176.0f, 58.0f, 140.0f, 34.0f, FL_HIT_FLT_TOGGLE, 1u, 0u);

    for (i = 0u; i < 4u; ++i) {
        float rx = 360.0f + (float)i * 145.0f;
        int act = ((int)i == route);
        fl_ui_emit_rect(l, rx, 58.0f, 136.0f, 34.0f, 6.0f, act ? c->accent : c->card);
        fl_ui_emit_outline(l, rx, 58.0f, 136.0f, 34.0f, 6.0f, 1.0f, c->border);
        fl_ui_emit_text(l, rx + 68.0f, 69.0f, 11.0f, FL_UI_ALIGN_CENTER, act ? c->bg : c->text, k_rt[i]);
        fl_ui_add_hit(ui, rx, 58.0f, 136.0f, 34.0f, FL_HIT_FLT_ROUTE, (uint16_t)i, 0u);
    }

    /* Interactive Dual Bode Canvas (912 x 348) */
    fl_ui_emit_rect(l, 24.0f, 104.0f, 912.0f, 348.0f, 8.0f, c->card);
    fl_ui_emit_outline(l, 24.0f, 104.0f, 912.0f, 348.0f, 8.0f, 1.0f, c->border);
    for (i = 1u; i < 6u; ++i) {
        float gx = 24.0f + (float)i * (912.0f / 6.0f);
        fl_ui_emit_line(l, gx, 104.0f, gx, 452.0f, 1.0f, c->grid);
    }
    fl_ui_emit_line(l, 24.0f, 278.0f, 936.0f, 278.0f, 1.0f, c->grid);

    for (i = 0u; i < 64u; ++i) {
        float t = (float)i / 63.0f;
        float f = 20.0f * powf(1000.0f, t);
        float db = 20.0f * log10f(fl_ui_zdf_mag_approx(f, c1, r1, m1));
        px[i] = 24.0f + t * 912.0f;
        py[i] = 278.0f - fl_ui_clampf(db / 24.0f, -1.0f, 1.0f) * 140.0f;
    }
    fl_ui_emit_poly(l, px, py, 64u, 2.8f, c->accent);
    for (i = 0u; i < 64u; ++i) {
        float t = (float)i / 63.0f;
        float f = 20.0f * powf(1000.0f, t);
        float db = 20.0f * log10f(fl_ui_zdf_mag_approx(f, c2, r2, m2));
        py[i] = 278.0f - fl_ui_clampf(db / 24.0f, -1.0f, 1.0f) * 140.0f;
    }
    fl_ui_emit_poly(l, px, py, 64u, 2.2f, c->accent2);

    /* Cutoff/Reso draggable handle */
    {
        float hx = 24.0f + fl_ui_clampf(logf(c1 / 20.0f) / logf(1000.0f), 0.0f, 1.0f) * 912.0f;
        float hy = 104.0f + (1.0f - fl_ui_clampf(r1, 0.0f, 1.0f)) * 348.0f;
        fl_ui_emit_circle(l, hx, hy, 9.0f, c->accent);
        fl_ui_emit_circle(l, hx, hy, 4.0f, c->bg);
    }
    fl_ui_emit_text(l, 38.0f, 468.0f, 10.0f, FL_UI_ALIGN_LEFT, c->text_dim,
                    "DRAG BODE PLOT FOR CUTOFF (X) & RESONANCE (Y)");
    fl_ui_add_hit(ui, 24.0f, 104.0f, 912.0f, 348.0f, FL_HIT_BODE_XY, 0u, 0u);
}

void fl_ui_render_env(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                      const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    float dly = fl_param_to_normalized(FL_PARAM_ENV_DELAY_MS, fl_core_get_param(core, FL_PARAM_ENV_DELAY_MS));
    float atk = fl_param_to_normalized(FL_PARAM_ENV_ATTACK_MS, fl_core_get_param(core, FL_PARAM_ENV_ATTACK_MS));
    float dec = fl_param_to_normalized(FL_PARAM_ENV_DECAY_MS, fl_core_get_param(core, FL_PARAM_ENV_DECAY_MS));
    float sus = fl_core_get_param(core, FL_PARAM_ENV_SUSTAIN);
    float rel = fl_param_to_normalized(FL_PARAM_ENV_RELEASE_MS, fl_core_get_param(core, FL_PARAM_ENV_RELEASE_MS));
    float l1 = fl_core_get_param(core, FL_PARAM_LFO1_RATE_HZ);
    float l2 = fl_core_get_param(core, FL_PARAM_LFO2_RATE_HZ);
    float px[6], py[6], lpx[64], lpy[64];
    uint32_t i;
    (void)ui; (void)seq;

    fl_ui_emit_rect(l, 24.0f, 62.0f, 912.0f, 250.0f, 8.0f, c->card);
    fl_ui_emit_outline(l, 24.0f, 62.0f, 912.0f, 250.0f, 8.0f, 1.0f, c->border);
    fl_ui_emit_text(l, 40.0f, 76.0f, 12.0f, FL_UI_ALIGN_LEFT, c->accent, "DAHDSR AMPLITUDE & MOD ENVELOPE");

    px[0] = 56.0f;
    px[1] = px[0] + 20.0f + dly * 140.0f;
    px[2] = px[1] + 25.0f + atk * 180.0f;
    px[3] = px[2] + 35.0f + dec * 180.0f;
    px[4] = px[3] + 150.0f;
    px[5] = px[4] + 30.0f + rel * 180.0f;
    if (px[5] > 910.0f) { px[5] = 910.0f; }

    py[0] = 286.0f;
    py[1] = 286.0f;
    py[2] = 104.0f;
    py[3] = 286.0f - sus * 182.0f;
    py[4] = py[3];
    py[5] = 286.0f;
    fl_ui_emit_poly(l, px, py, 6u, 3.0f, c->accent);
    for (i = 0u; i < 6u; ++i) { fl_ui_emit_circle(l, px[i], py[i], 5.5f, c->accent2); }

    /* LFO 1 & LFO 2 Live Preview Cards */
    fl_ui_emit_rect(l, 24.0f, 328.0f, 446.0f, 166.0f, 8.0f, c->card);
    fl_ui_emit_rect(l, 490.0f, 328.0f, 446.0f, 166.0f, 8.0f, c->card);
    fl_ui_emit_text(l, 40.0f, 340.0f, 11.0f, FL_UI_ALIGN_LEFT, c->accent, "LFO 1");
    fl_ui_emit_text(l, 506.0f, 340.0f, 11.0f, FL_UI_ALIGN_LEFT, c->accent2, "LFO 2");
    for (i = 0u; i < 64u; ++i) {
        float t = (float)i / 63.0f;
        lpx[i] = 44.0f + t * 406.0f;
        lpy[i] = 422.0f - sinf(t * 6.2831853f * (1.0f + l1 * 0.15f)) * 46.0f;
    }
    fl_ui_emit_poly(l, lpx, lpy, 64u, 2.2f, c->accent);
    for (i = 0u; i < 64u; ++i) {
        float t = (float)i / 63.0f;
        lpx[i] = 510.0f + t * 406.0f;
        lpy[i] = 422.0f - cosf(t * 6.2831853f * (1.0f + l2 * 0.15f)) * 46.0f;
    }
    fl_ui_emit_poly(l, lpx, lpy, 64u, 2.2f, c->accent2);
}
