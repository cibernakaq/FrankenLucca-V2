/* SPDX-License-Identifier: Apache-2.0 */
/* Core Display pages: HOME (3D Ring + T1..T8), EDIT, FLT (Dual ZDF Bode), ENV + LFO. */

#include "fl_ui_internal.h"
#include "fl_v2/fl_engines.h"

#include <math.h>
#include <stdio.h>

static void fl_ui_draw_visualizer(fl_ui_t *ui, const fl_core_t *core,
                                  const fl_ui_colors_t *c, fl_ui_cmd_list_t *l,
                                  float x, float y, float w, float h)
{
    static const char *const k_vnames[FL_UI_VIS_COUNT] = { "SCOPE", "3D RING", "SPECTRUM", "BODE" };
    float sl[128], sr[128];
    float px[64], py[64];
    uint32_t i;

    fl_ui_emit_rect(l, x, y, w, h, 8.0f, c->card);
    fl_ui_emit_outline(l, x, y, w, h, 8.0f, 1.0f, c->border);
    fl_ui_emit_text(l, x + 14.0f, y + 12.0f, 11.0f, FL_UI_ALIGN_LEFT, c->accent2, k_vnames[ui->vis_mode]);
    fl_ui_emit_text(l, x + w - 14.0f, y + 12.0f, 9.0f, FL_UI_ALIGN_RIGHT, c->text_dim, "TAP TO CYCLE");
    fl_ui_add_hit(ui, x, y, w, h, FL_HIT_VIS_CYCLE, 0u, 0u);

    (void)fl_core_read_scope(core, sl, sr, 128u);
    if (ui->vis_mode == FL_UI_VIS_SCOPE) {
        fl_ui_emit_line(l, x + 14.0f, y + h * 0.54f, x + w - 14.0f, y + h * 0.54f, 1.0f, c->grid);
        for (i = 0u; i < 64u; ++i) {
            px[i] = x + 14.0f + ((float)i / 63.0f) * (w - 28.0f);
            py[i] = y + h * 0.54f - fl_ui_clampf(sl[i * 2u], -1.0f, 1.0f) * (h * 0.36f);
        }
        fl_ui_emit_poly(l, px, py, 64u, 2.2f, c->accent);
        for (i = 0u; i < 64u; ++i) {
            py[i] = y + h * 0.54f - fl_ui_clampf(sr[i * 2u], -1.0f, 1.0f) * (h * 0.36f);
        }
        fl_ui_emit_poly(l, px, py, 64u, 1.6f, c->accent2);
    } else if (ui->vis_mode == FL_UI_VIS_RADIAL) {
        fl_ui_draw_vis3d_ring(l, c, sl, sr, 128u, x + 8.0f, y + 26.0f, w - 16.0f, h - 38.0f);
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
            mag = fl_ui_clampf(sqrtf(re * re + im * im) / 12.0f, 0.06f, 1.0f);
            fl_ui_emit_rect(l, x + 16.0f + (float)b * bw + 2.0f,
                            y + h - 22.0f - mag * (h - 68.0f),
                            bw - 4.0f, mag * (h - 68.0f), 2.5f,
                            (b < 10u) ? c->accent2 : c->accent);
        }
    } else {
        float cut = fl_core_get_param(core, FL_PARAM_FILTER_CUTOFF);
        float res = fl_core_get_param(core, FL_PARAM_FILTER_RESO);
        int mode = (int)fl_core_get_param(core, FL_PARAM_FILTER_MODE);
        fl_ui_emit_line(l, x + 14.0f, y + h * 0.54f, x + w - 14.0f, y + h * 0.54f, 1.0f, c->grid);
        for (i = 0u; i < 48u; ++i) {
            float t = (float)i / 47.0f;
            float f = 20.0f * powf(1000.0f, t);
            float db = 20.0f * log10f(fl_ui_zdf_mag_approx(f, cut, res, mode));
            px[i] = x + 14.0f + t * (w - 28.0f);
            py[i] = y + h * 0.54f - fl_ui_clampf(db / 24.0f, -1.0f, 1.0f) * (h * 0.36f);
        }
        fl_ui_emit_poly(l, px, py, 48u, 2.5f, c->accent);
    }
}

void fl_ui_render_home(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                       const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t at = fl_core_get_active_track(core);
    uint32_t t;
    float swg = seq ? fl_seq_get_swing(seq) : 0.0f;
    char buf[48];

    /* Left: 3D Ring / Scope / Spectrum / Bode Visualizer */
    fl_ui_draw_visualizer(ui, core, c, l, 12.0f, 138.0f, 462.0f, 410.0f);

    /* Right: Compact 8-Track Console List (T1..T8) */
    fl_ui_emit_rect(l, 486.0f, 138.0f, 462.0f, 410.0f, 8.0f, c->card);
    fl_ui_emit_outline(l, 486.0f, 138.0f, 462.0f, 410.0f, 8.0f, 1.0f, c->border);
    fl_ui_emit_text(l, 500.0f, 148.0f, 10.0f, FL_UI_ALIGN_LEFT, c->accent, "CONSOLE  T1-T8 MIXER");
    (void)snprintf(buf, sizeof(buf), "T%u POLY", at + 1u);
    fl_ui_emit_text(l, 934.0f, 148.0f, 10.0f, FL_UI_ALIGN_RIGHT, c->accent2, buf);

    for (t = 0u; t < 8u; ++t) {
        fl_track_telemetry_t tt;
        float ry = 168.0f + (float)t * 43.0f;
        float pl, pr;
        const char *en;
        int is_act = (t == at);

        fl_core_get_track_telemetry(core, t, &tt);
        en = fl_core_engine_name(core, tt.engine_id);
        fl_ui_emit_rect(l, 496.0f, ry, 442.0f, 38.0f, 5.0f, is_act ? c->card_alt : c->bg);
        if (is_act) {
            fl_ui_emit_outline(l, 496.0f, ry, 442.0f, 38.0f, 5.0f, 1.5f, c->accent);
        }
        (void)snprintf(buf, sizeof(buf), "T%u", t + 1u);
        fl_ui_emit_text(l, 506.0f, ry + 13.0f, 10.0f, FL_UI_ALIGN_LEFT,
                        is_act ? c->accent : c->text_dim, buf);
        {
            char ebuf[18];
            const char *src_en = en ? en : "INIT";
            (void)snprintf(ebuf, sizeof(ebuf), "%.15s", src_en);
            fl_ui_emit_text(l, 534.0f, ry + 13.0f, 9.5f, FL_UI_ALIGN_LEFT,
                            tt.enabled ? c->text : c->text_dim, ebuf);
        }

        /* ON / OFF pill */
        fl_ui_emit_rect(l, 720.0f, ry + 9.0f, 38.0f, 20.0f, 4.0f, tt.enabled ? c->accent : c->grid);
        fl_ui_emit_text(l, 739.0f, ry + 13.0f, 8.5f, FL_UI_ALIGN_CENTER,
                        tt.enabled ? c->bg : c->text_dim, tt.enabled ? "ON" : "OFF");

        /* Stereo Peak Meters */
        pl = fl_ui_clampf(tt.peak_l, 0.0f, 1.0f);
        pr = fl_ui_clampf(tt.peak_r, 0.0f, 1.0f);
        fl_ui_emit_rect(l, 768.0f, ry + 11.0f, 128.0f, 6.0f, 2.0f, c->grid);
        fl_ui_emit_rect(l, 768.0f, ry + 11.0f, 128.0f * pl, 6.0f, 2.0f, c->accent);
        fl_ui_emit_rect(l, 768.0f, ry + 21.0f, 128.0f, 6.0f, 2.0f, c->grid);
        fl_ui_emit_rect(l, 768.0f, ry + 21.0f, 128.0f * pr, 6.0f, 2.0f, c->accent2);

        (void)snprintf(buf, sizeof(buf), "%uv", tt.active_voices);
        fl_ui_emit_text(l, 928.0f, ry + 13.0f, 9.0f, FL_UI_ALIGN_RIGHT, c->text_dim, buf);
        fl_ui_add_hit(ui, 496.0f, ry, 442.0f, 38.0f, FL_HIT_TRACK, (uint16_t)t, 0u);
    }

    (void)snprintf(buf, sizeof(buf), "PLAY: %s   ·   SWG %d%%   ·   960x600 HD",
                   (seq && fl_seq_is_playing(seq)) ? "RUNNING" : "STEP SEQ",
                   (int)(swg * 100.0f + 0.5f));
    fl_ui_emit_text(l, 500.0f, 522.0f, 10.0f, FL_UI_ALIGN_LEFT, c->text_dim, buf);
}

void fl_ui_render_edit(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                       const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    float emax = (float)(fl_core_engine_count(core) > 0u ? fl_core_engine_count(core) - 1u : 55u);
    uint32_t ea = (uint32_t)fl_ui_clampf(fl_core_get_param(core, FL_PARAM_ENGINE_ID), 0.0f, emax);
    uint32_t eb = (uint32_t)fl_ui_clampf(fl_core_get_param(core, FL_PARAM_ENGINE_B_ID), 0.0f, emax);
    float morph = fl_core_get_param(core, FL_PARAM_ENGINE_MORPH);
    float flav = fl_core_get_param(core, FL_PARAM_VOICE_FLAVOUR);
    float sl[128], sr[128], px[64], py[64];
    char buf[48];
    uint32_t i, b;
    (void)ui; (void)seq;

    (void)fl_core_read_scope(core, sl, sr, 128u);

    /* Left top: Output Oscilloscope */
    fl_ui_emit_rect(l, 12.0f, 138.0f, 462.0f, 272.0f, 8.0f, c->card);
    fl_ui_emit_outline(l, 12.0f, 138.0f, 462.0f, 272.0f, 8.0f, 1.0f, c->border);
    fl_ui_emit_text(l, 26.0f, 150.0f, 11.0f, FL_UI_ALIGN_LEFT, c->accent, "OUTPUT SCOPE");
    fl_ui_emit_text(l, 460.0f, 150.0f, 10.0f, FL_UI_ALIGN_RIGHT, c->text_dim, fl_core_engine_name(core, ea));
    fl_ui_emit_line(l, 26.0f, 278.0f, 460.0f, 278.0f, 1.0f, c->grid);
    for (i = 0u; i < 64u; ++i) {
        px[i] = 26.0f + ((float)i / 63.0f) * 434.0f;
        py[i] = 278.0f - fl_ui_clampf(sl[i * 2u], -1.0f, 1.0f) * 96.0f;
    }
    fl_ui_emit_poly(l, px, py, 64u, 2.2f, c->accent);

    /* Left bottom: Engine A/B Cross-Morph Card */
    fl_ui_emit_rect(l, 12.0f, 420.0f, 462.0f, 128.0f, 8.0f, c->card);
    fl_ui_emit_outline(l, 12.0f, 420.0f, 462.0f, 128.0f, 8.0f, 1.0f, c->border);
    fl_ui_emit_text(l, 26.0f, 434.0f, 10.0f, FL_UI_ALIGN_LEFT, c->accent, "ENG A");
    fl_ui_emit_text(l, 26.0f, 452.0f, 14.0f, FL_UI_ALIGN_LEFT, c->text, fl_core_engine_name(core, ea));
    fl_ui_emit_text(l, 460.0f, 434.0f, 10.0f, FL_UI_ALIGN_RIGHT, c->accent2, "ENG B (MORPH)");
    fl_ui_emit_text(l, 460.0f, 452.0f, 14.0f, FL_UI_ALIGN_RIGHT, c->text, fl_core_engine_name(core, eb));
    fl_ui_emit_rect(l, 26.0f, 488.0f, 434.0f, 16.0f, 5.0f, c->grid);
    fl_ui_emit_rect(l, 26.0f, 488.0f, 434.0f * morph, 16.0f, 5.0f, c->accent2);
    (void)snprintf(buf, sizeof(buf), "MORPH %d%%   ·   FLAVOUR %d%%   ·   %s",
                   (int)(morph * 100.0f + 0.5f), (int)(flav * 100.0f + 0.5f), fl_engine_family_name(ea));
    fl_ui_emit_text(l, 26.0f, 518.0f, 10.0f, FL_UI_ALIGN_LEFT, c->text_dim, buf);
    if (ea == (uint32_t)FL_ENGINE_TIDAL_DS) {
        static const char *const k_sc[4] = { "A", "B", "DUAL", "SPLIT" };
        static const char *const k_os[12] = {
            "CLSC", "MODRN", "WTBL", "WINDO", "SINE", "FM2",
            "FM3", "SHNOI", "STRNG", "TWIST", "ALIAS", "AUDIN"
        };
        int sm = (int)fl_ui_clampf(fl_core_get_param(core, FL_PARAM_DS_SCENE_MODE), 0.0f, 3.0f);
        int o1 = (int)fl_ui_clampf(fl_core_get_param(core, FL_PARAM_DS_OSC1_TYPE), 0.0f, 11.0f);
        int o2 = (int)fl_ui_clampf(fl_core_get_param(core, FL_PARAM_DS_OSC2_TYPE), 0.0f, 11.0f);
        int o3 = (int)fl_ui_clampf(fl_core_get_param(core, FL_PARAM_DS_OSC3_TYPE), 0.0f, 11.0f);
        (void)snprintf(buf, sizeof(buf), "DS %s · %s/%s/%s", k_sc[sm], k_os[o1], k_os[o2], k_os[o3]);
        fl_ui_emit_text(l, 460.0f, 518.0f, 9.5f, FL_UI_ALIGN_RIGHT, c->accent2, buf);
    }

    /* Right top: 16-Band Harmonic Spectrum */
    fl_ui_emit_rect(l, 486.0f, 138.0f, 462.0f, 214.0f, 8.0f, c->card);
    fl_ui_emit_outline(l, 486.0f, 138.0f, 462.0f, 214.0f, 8.0f, 1.0f, c->border);
    fl_ui_emit_text(l, 500.0f, 150.0f, 11.0f, FL_UI_ALIGN_LEFT, c->accent2, "HARMONIC SPECTRUM");
    for (b = 0u; b < 16u; ++b) {
        float m = fl_core_get_param(core, (fl_param_id_t)((uint32_t)FL_PARAM_MACRO_0 + (b & 7u)));
        float bh = 18.0f + (m * (0.4f + 0.6f * (1.0f - (float)b / 16.0f))) * 138.0f;
        fl_ui_emit_rect(l, 504.0f + (float)b * 26.8f, 336.0f - bh, 20.0f, bh, 2.5f,
                        (b < 8u) ? c->accent2 : c->accent);
    }

    /* Right bottom: 2-Column Engine Macro Readout Table */
    fl_ui_emit_rect(l, 486.0f, 362.0f, 462.0f, 186.0f, 8.0f, c->card);
    fl_ui_emit_outline(l, 486.0f, 362.0f, 462.0f, 186.0f, 8.0f, 1.0f, c->border);
    for (i = 0u; i < 8u; ++i) {
        float col_x = (i < 4u) ? 504.0f : 726.0f;
        float row_y = 382.0f + (float)(i & 3u) * 38.0f;
        float v = fl_core_get_param(core, (fl_param_id_t)((uint32_t)FL_PARAM_MACRO_0 + i));
        fl_ui_emit_text(l, col_x, row_y, 11.0f, FL_UI_ALIGN_LEFT, c->text_dim, fl_engine_macro_name(ea, i));
        (void)snprintf(buf, sizeof(buf), "%d%%", (int)(v * 100.0f + 0.5f));
        fl_ui_emit_text(l, col_x + 202.0f, row_y, 11.0f, FL_UI_ALIGN_RIGHT, c->text, buf);
        fl_ui_emit_line(l, col_x, row_y + 24.0f, col_x + 202.0f, row_y + 24.0f, 1.0f, c->grid);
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
    float d1 = fl_core_get_param(core, FL_PARAM_FILTER_DRIVE);
    float mo = fl_core_get_param(core, FL_PARAM_FILTER_MORPH);
    int m1 = (int)fl_core_get_param(core, FL_PARAM_FILTER_MODE);
    float c2 = fl_core_get_param(core, FL_PARAM_FILTER2_CUTOFF);
    float r2 = fl_core_get_param(core, FL_PARAM_FILTER2_RESO);
    int m2 = (int)fl_core_get_param(core, FL_PARAM_FILTER2_MODE);
    float px[64], py[64];
    char buf[40];
    uint32_t i;
    (void)seq;

    /* Control Pills */
    fl_ui_emit_rect(l, 12.0f, 140.0f, 134.0f, 32.0f, 5.0f, f1_en ? c->accent : c->card);
    fl_ui_emit_text(l, 79.0f, 150.0f, 11.0f, FL_UI_ALIGN_CENTER, f1_en ? c->bg : c->text, "FLT 1 ON/OFF");
    fl_ui_add_hit(ui, 12.0f, 140.0f, 134.0f, 32.0f, FL_HIT_FLT_TOGGLE, 0u, 0u);

    fl_ui_emit_rect(l, 156.0f, 140.0f, 134.0f, 32.0f, 5.0f, f2_en ? c->accent2 : c->card);
    fl_ui_emit_text(l, 223.0f, 150.0f, 11.0f, FL_UI_ALIGN_CENTER, f2_en ? c->bg : c->text, "FLT 2 ON/OFF");
    fl_ui_add_hit(ui, 156.0f, 140.0f, 134.0f, 32.0f, FL_HIT_FLT_TOGGLE, 1u, 0u);

    for (i = 0u; i < 4u; ++i) {
        float rx = 310.0f + (float)i * 161.0f;
        int act = ((int)i == route);
        fl_ui_emit_rect(l, rx, 140.0f, 152.0f, 32.0f, 5.0f, act ? c->accent : c->card);
        fl_ui_emit_outline(l, rx, 140.0f, 152.0f, 32.0f, 5.0f, 1.0f, c->border);
        fl_ui_emit_text(l, rx + 76.0f, 150.0f, 10.0f, FL_UI_ALIGN_CENTER, act ? c->bg : c->text, k_rt[i]);
        fl_ui_add_hit(ui, rx, 140.0f, 152.0f, 32.0f, FL_HIT_FLT_ROUTE, (uint16_t)i, 0u);
    }

    /* Left: Interactive Dual Bode Plot */
    fl_ui_emit_rect(l, 12.0f, 180.0f, 608.0f, 368.0f, 8.0f, c->card);
    fl_ui_emit_outline(l, 12.0f, 180.0f, 608.0f, 368.0f, 8.0f, 1.0f, c->border);
    for (i = 1u; i < 6u; ++i) {
        float gx = 12.0f + (float)i * (608.0f / 6.0f);
        fl_ui_emit_line(l, gx, 180.0f, gx, 548.0f, 1.0f, c->grid);
    }
    fl_ui_emit_line(l, 12.0f, 364.0f, 620.0f, 364.0f, 1.0f, c->grid);

    for (i = 0u; i < 64u; ++i) {
        float t = (float)i / 63.0f;
        float f = 20.0f * powf(1000.0f, t);
        float db = 20.0f * log10f(fl_ui_zdf_mag_approx(f, c1, r1, m1));
        px[i] = 12.0f + t * 608.0f;
        py[i] = 364.0f - fl_ui_clampf(db / 24.0f, -1.0f, 1.0f) * 145.0f;
    }
    fl_ui_emit_poly(l, px, py, 64u, 2.8f, c->accent);
    for (i = 0u; i < 64u; ++i) {
        float t = (float)i / 63.0f;
        float f = 20.0f * powf(1000.0f, t);
        float db = 20.0f * log10f(fl_ui_zdf_mag_approx(f, c2, r2, m2));
        py[i] = 364.0f - fl_ui_clampf(db / 24.0f, -1.0f, 1.0f) * 145.0f;
    }
    fl_ui_emit_poly(l, px, py, 64u, 2.2f, c->accent2);
    {
        float hx = 12.0f + fl_ui_clampf(logf(c1 / 20.0f) / logf(1000.0f), 0.0f, 1.0f) * 608.0f;
        float hy = 180.0f + (1.0f - fl_ui_clampf(r1, 0.0f, 1.0f)) * 368.0f;
        fl_ui_emit_circle(l, hx, hy, 9.0f, c->accent);
        fl_ui_emit_circle(l, hx, hy, 4.0f, c->bg);
    }
    fl_ui_emit_text(l, 26.0f, 194.0f, 10.0f, FL_UI_ALIGN_LEFT, c->accent, "DUAL ZDF BODE (DRAG X=CUTOFF / Y=RESO)");
    fl_ui_add_hit(ui, 12.0f, 180.0f, 608.0f, 368.0f, FL_HIT_BODE_XY, 0u, 0u);

    /* Right: Filter Telemetry Card */
    fl_ui_emit_rect(l, 632.0f, 180.0f, 316.0f, 368.0f, 8.0f, c->card);
    fl_ui_emit_outline(l, 632.0f, 180.0f, 316.0f, 368.0f, 8.0f, 1.0f, c->border);
    fl_ui_emit_text(l, 648.0f, 194.0f, 11.0f, FL_UI_ALIGN_LEFT, c->accent2, "FILTER TELEMETRY");
    if ((uint32_t)fl_core_get_param(core, FL_PARAM_ENGINE_ID) == (uint32_t)FL_ENGINE_TIDAL_DS) {
        static const char *const k_ds_rt[8] = {
            "SER1", "SER2", "SER3", "DUAL1", "DUAL2", "STEREO", "RING", "WIDE"
        };
        static const char *const k_ds_ws[8] = {
            "OFF", "TANH", "SOFT", "HARD", "ASYM", "FOLD", "FUZZ", "SINE"
        };
        int dr = (int)fl_ui_clampf(fl_core_get_param(core, FL_PARAM_DS_FLT_ROUTE), 0.0f, 7.0f);
        int dw = (int)fl_ui_clampf(fl_core_get_param(core, FL_PARAM_DS_WS_TYPE), 0.0f, 7.0f);
        (void)snprintf(buf, sizeof(buf), "DS %s/%s", k_ds_rt[dr], k_ds_ws[dw]);
        fl_ui_emit_text(l, 932.0f, 194.0f, 9.5f, FL_UI_ALIGN_RIGHT, c->accent, buf);
    }
    {
        const char *labels[6] = { "CUTOFF 1", "RESO 1", "DRIVE 1", "MORPH 1", "CUTOFF 2", "RESO 2" };
        float norms[6];
        norms[0] = fl_ui_clampf(logf(c1 / 20.0f) / logf(1000.0f), 0.0f, 1.0f);
        norms[1] = fl_ui_clampf(r1, 0.0f, 1.0f);
        norms[2] = fl_ui_clampf((d1 - 1.0f) / 3.0f, 0.0f, 1.0f);
        norms[3] = fl_ui_clampf(mo, 0.0f, 1.0f);
        norms[4] = fl_ui_clampf(logf(c2 / 20.0f) / logf(1000.0f), 0.0f, 1.0f);
        norms[5] = fl_ui_clampf(r2, 0.0f, 1.0f);
        for (i = 0u; i < 6u; ++i) {
            float gy = 228.0f + (float)i * 50.0f;
            fl_ui_emit_text(l, 648.0f, gy, 10.0f, FL_UI_ALIGN_LEFT, c->text_dim, labels[i]);
            (void)snprintf(buf, sizeof(buf), "%d%%", (int)(norms[i] * 100.0f + 0.5f));
            fl_ui_emit_text(l, 932.0f, gy, 10.0f, FL_UI_ALIGN_RIGHT, c->text, buf);
            fl_ui_emit_rect(l, 648.0f, gy + 18.0f, 284.0f, 10.0f, 4.0f, c->grid);
            fl_ui_emit_rect(l, 648.0f, gy + 18.0f, 284.0f * norms[i], 10.0f, 4.0f,
                            (i < 4u) ? c->accent : c->accent2);
        }
    }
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
    char buf[32];
    uint32_t i;
    (void)ui; (void)seq;

    /* Left top: DAHDSR Envelope Curve */
    fl_ui_emit_rect(l, 12.0f, 138.0f, 608.0f, 212.0f, 8.0f, c->card);
    fl_ui_emit_outline(l, 12.0f, 138.0f, 608.0f, 212.0f, 8.0f, 1.0f, c->border);
    fl_ui_emit_text(l, 28.0f, 150.0f, 11.0f, FL_UI_ALIGN_LEFT, c->accent, "DAHDSR ENVELOPE");

    px[0] = 36.0f;
    px[1] = px[0] + 12.0f + dly * 80.0f;
    px[2] = px[1] + 22.0f + atk * 130.0f;
    px[3] = px[2] + 28.0f + dec * 130.0f;
    px[4] = px[3] + 110.0f;
    px[5] = px[4] + 24.0f + rel * 120.0f;
    if (px[5] > 596.0f) { px[5] = 596.0f; }

    py[0] = 326.0f;
    py[1] = 326.0f;
    py[2] = 180.0f;
    py[3] = 326.0f - sus * 146.0f;
    py[4] = py[3];
    py[5] = 326.0f;
    fl_ui_emit_poly(l, px, py, 6u, 3.0f, c->accent);
    for (i = 0u; i < 6u; ++i) { fl_ui_emit_circle(l, px[i], py[i], 5.0f, c->accent2); }

    /* Left bottom: LFO 1 & LFO 2 Waveforms with phase marker */
    fl_ui_emit_rect(l, 12.0f, 360.0f, 608.0f, 188.0f, 8.0f, c->card);
    fl_ui_emit_outline(l, 12.0f, 360.0f, 608.0f, 188.0f, 8.0f, 1.0f, c->border);
    fl_ui_emit_text(l, 28.0f, 372.0f, 11.0f, FL_UI_ALIGN_LEFT, c->accent, "LFO 1 MODULATOR");
    fl_ui_emit_text(l, 604.0f, 372.0f, 10.0f, FL_UI_ALIGN_RIGHT, c->accent2, "LFO 2");
    fl_ui_emit_line(l, 28.0f, 460.0f, 604.0f, 460.0f, 1.0f, c->grid);
    for (i = 0u; i < 64u; ++i) {
        float t = (float)i / 63.0f;
        lpx[i] = 28.0f + t * 576.0f;
        lpy[i] = 460.0f - sinf(t * 6.2831853f * (2.0f + l1 * 0.1f)) * 56.0f;
    }
    fl_ui_emit_poly(l, lpx, lpy, 64u, 2.4f, c->accent);
    for (i = 0u; i < 64u; ++i) {
        float t = (float)i / 63.0f;
        lpy[i] = 460.0f - cosf(t * 6.2831853f * (1.5f + l2 * 0.1f)) * 42.0f;
    }
    fl_ui_emit_poly(l, lpx, lpy, 64u, 1.8f, c->accent2);
    fl_ui_emit_line(l, 172.0f, 396.0f, 172.0f, 524.0f, 1.8f, c->accent2);
    fl_ui_emit_circle(l, 172.0f, 460.0f - sinf(0.25f * 6.2831853f * (2.0f + l1 * 0.1f)) * 56.0f, 5.0f, c->accent2);

    /* Right: Envelope & LFO Telemetry Bars */
    fl_ui_emit_rect(l, 632.0f, 138.0f, 316.0f, 410.0f, 8.0f, c->card);
    fl_ui_emit_outline(l, 632.0f, 138.0f, 316.0f, 410.0f, 8.0f, 1.0f, c->border);
    fl_ui_emit_text(l, 648.0f, 150.0f, 11.0f, FL_UI_ALIGN_LEFT, c->accent2, "ENV / LFO TELEMETRY");
    {
        const char *labels[7] = { "DELAY", "ATTACK", "DECAY", "SUSTAIN", "RELEASE", "LFO 1", "LFO 2" };
        float norms[7];
        norms[0] = dly; norms[1] = atk; norms[2] = dec; norms[3] = sus; norms[4] = rel;
        norms[5] = fl_ui_clampf(l1 / 20.0f, 0.0f, 1.0f);
        norms[6] = fl_ui_clampf(l2 / 20.0f, 0.0f, 1.0f);
        for (i = 0u; i < 7u; ++i) {
            float gy = 186.0f + (float)i * 50.0f;
            fl_ui_emit_text(l, 648.0f, gy, 10.0f, FL_UI_ALIGN_LEFT, c->text_dim, labels[i]);
            (void)snprintf(buf, sizeof(buf), "%d%%", (int)(norms[i] * 100.0f + 0.5f));
            fl_ui_emit_text(l, 932.0f, gy, 10.0f, FL_UI_ALIGN_RIGHT, c->text, buf);
            fl_ui_emit_rect(l, 648.0f, gy + 18.0f, 284.0f, 10.0f, 4.0f, c->grid);
            fl_ui_emit_rect(l, 648.0f, gy + 18.0f, 284.0f * norms[i], 10.0f, 4.0f,
                            (i < 5u) ? c->accent : c->accent2);
        }
    }
}
