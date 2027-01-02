/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* v2.10.0 Functional FX visualizers (8 classes covering all 62 Insert/Send FX). */

#include "fl_ui_internal.h"
#include "fl_v2/fl_fx.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define FL_VF_TAU 6.28318530717958647692f

static void fx_draw_dynamics(const fl_core_t *core, const fl_ui_colors_t *c,
                             fl_ui_cmd_list_t *l, float x, float y, float w, float h,
                             float p0, float p1)
{
    fl_fx_telemetry_t ft;
    float px[32], py[32];
    float thr = 0.25f + 0.60f * p0;
    float ratio = 1.0f + 11.0f * p1;
    uint32_t i;
    float gw = w - 64.0f, gh = h - 54.0f;
    float gx = x + 18.0f, gy = y + 32.0f;
    float gr_norm;
    char buf[32];

    fl_core_get_fx_telemetry(core, &ft);
    fl_ui_emit_text(l, gx, y + 10.0f, 8.8f, FL_UI_ALIGN_LEFT, c->accent, "DYNAMICS · I/O KNEE + GR");
    fl_ui_emit_line(l, gx, gy + gh, gx + gw, gy, 0.9f, c->grid);
    for (i = 0u; i < 32u; ++i) {
        float xin = (float)i / 31.0f;
        float yout = (xin <= thr) ? xin : (thr + (xin - thr) / ratio);
        px[i] = gx + xin * gw;
        py[i] = gy + gh - fl_ui_clampf(yout, 0.0f, 1.0f) * gh;
    }
    fl_ui_emit_poly(l, px, py, 32u, 2.3f, c->accent);
    /* Live GR bar on right */
    gr_norm = fl_ui_clampf(-ft.limiter_gr_db / 12.0f, 0.0f, 1.0f);
    fl_ui_emit_rect(l, gx + gw + 14.0f, gy, 22.0f, gh, 4.0f, c->grid);
    fl_ui_emit_rect(l, gx + gw + 14.0f, gy, 22.0f, gh * gr_norm, 4.0f, c->warn);
    (void)snprintf(buf, sizeof(buf), "%.1fdB", (double)ft.limiter_gr_db);
    fl_ui_emit_text(l, gx + gw + 25.0f, gy + gh + 6.0f, 7.2f, FL_UI_ALIGN_CENTER, c->warn, buf);
}

static void fx_draw_saturation(const fl_ui_colors_t *c, fl_ui_cmd_list_t *l,
                               float x, float y, float w, float h, float p0, float p1)
{
    float px[48], py[48];
    float drive = 1.0f + 5.0f * p0;
    float bias = (p1 - 0.5f) * 1.2f;
    float gx = x + 18.0f, gw = w - 36.0f, gy = y + 32.0f, gh = h - 54.0f;
    uint32_t i;
    fl_ui_emit_text(l, gx, y + 10.0f, 8.8f, FL_UI_ALIGN_LEFT, c->warn, "TRANSFER CURVE · y = f(x)");
    fl_ui_emit_line(l, gx, gy + gh * 0.5f, gx + gw, gy + gh * 0.5f, 0.8f, c->grid);
    fl_ui_emit_line(l, gx + gw * 0.5f, gy, gx + gw * 0.5f, gy + gh, 0.8f, c->grid);
    fl_ui_emit_line(l, gx, gy + gh, gx + gw, gy, 0.9f, c->border);
    for (i = 0u; i < 48u; ++i) {
        float u = (float)i / 47.0f;
        float xv = u * 2.0f - 1.0f;
        float yv = tanhf(xv * drive + bias);
        px[i] = gx + u * gw;
        py[i] = gy + gh * 0.5f - yv * gh * 0.44f;
    }
    fl_ui_emit_poly(l, px, py, 48u, 2.4f, c->warn);
}

static void fx_draw_filter_eq(const fl_core_t *core, const fl_ui_colors_t *c,
                              fl_ui_cmd_list_t *l, float x, float y, float w, float h,
                              float p0, float p1)
{
    float sl[256], sr[256], b[16], px[48], py[48];
    float gx = x + 18.0f, gw = w - 36.0f, gy = y + 32.0f, gh = h - 54.0f;
    float bw = gw / 16.0f;
    float fc = 80.0f * powf(100.0f, p0);
    uint32_t i, n = fl_core_read_scope(core, sl, sr, 256u);
    fl_ui_fft256_log_bands(sl, sr, n, b, 16u);
    fl_ui_emit_text(l, gx, y + 10.0f, 8.8f, FL_UI_ALIGN_LEFT, c->accent2, "FILTER / EQ RESPONSE + FFT");
    for (i = 0u; i < 16u; ++i) {
        float bh = b[i] * gh;
        if (bh > 1.0f) {
            fl_ui_emit_rect(l, gx + (float)i * bw + 1.0f, gy + gh - bh, bw - 2.0f, bh, 1.5f, c->accent2 & 0xFFFFFF44u);
        }
    }
    for (i = 0u; i < 48u; ++i) {
        float t = (float)i / 47.0f;
        float f = 32.0f * powf(500.0f, t);
        float db = 20.0f * log10f(fl_ui_zdf_mag_approx(f, fc, p1, 1));
        px[i] = gx + t * gw;
        py[i] = gy + gh * 0.55f - fl_ui_clampf(db / 24.0f, -1.0f, 1.0f) * gh * 0.42f;
    }
    fl_ui_emit_poly(l, px, py, 48u, 2.3f, c->accent);
}

static void fx_draw_delay_echo(const fl_ui_colors_t *c, fl_ui_cmd_list_t *l,
                               uint32_t fx_type, float x, float y, float w, float h,
                               float p0, float p1)
{
    uint32_t i;
    float gx = x + 18.0f, gw = w - 36.0f, gy = y + 32.0f, gh = h - 54.0f;
    float fb = 0.25f + 0.65f * p1;
    if (fx_type == (uint32_t)FL_FX_MICRO_LOOP) {
        fl_ui_emit_text(l, gx, y + 10.0f, 8.8f, FL_UI_ALIGN_LEFT, c->accent2, "MICRO-LOOP BUFFER");
        fl_ui_vis_draw_microloop_ring(c, l, x + w * 0.5f, y + h * 0.54f,
                                      (w < h ? w : h) * 0.30f, p0, p1);
        return;
    }
    fl_ui_emit_text(l, gx, y + 10.0f, 8.8f, FL_UI_ALIGN_LEFT, c->accent2, "DELAY TAPS L/R DECAY");
    fl_ui_emit_line(l, gx, gy + gh, gx + gw, gy + gh, 1.0f, c->border);
    for (i = 0u; i < 8u; ++i) {
        float amp = powf(fb, (float)i);
        float tx = gx + 8.0f + (float)i * ((gw - 16.0f) / 8.0f) * (0.65f + 0.35f * p0);
        float th = amp * gh * 0.88f;
        uint32_t col = (i & 1u) ? c->accent2 : c->accent;
        if (tx > gx + gw - 4.0f) { break; }
        fl_ui_emit_line(l, tx, gy + gh, tx, gy + gh - th, 4.0f, col);
        fl_ui_emit_circle(l, tx, gy + gh - th, 3.5f, c->text);
    }
}

static void fx_draw_reverb(const fl_ui_colors_t *c, fl_ui_cmd_list_t *l,
                           float x, float y, float w, float h, float p0, float p1)
{
    float px[48], py[48];
    float gx = x + 18.0f, gw = w - 36.0f, gy = y + 32.0f, gh = h - 54.0f;
    float decay = 1.4f + 4.2f * (1.0f - p0);
    uint32_t i;
    fl_ui_emit_text(l, gx, y + 10.0f, 8.8f, FL_UI_ALIGN_LEFT, c->accent2, "REVERB ER + RT60 TAIL");
    for (i = 0u; i < 5u; ++i) {
        float tx = gx + (float)i * 14.0f + 4.0f;
        float th = gh * (0.90f - 0.14f * (float)i);
        fl_ui_emit_line(l, tx, gy + gh, tx, gy + gh - th, 2.2f, c->warn);
    }
    for (i = 0u; i < 48u; ++i) {
        float t = (float)i / 47.0f;
        float env = expf(-t * decay) * (0.65f + 0.35f * sinf(t * 28.0f) * p1);
        px[i] = gx + t * gw;
        py[i] = gy + gh - fl_ui_clampf(env, 0.0f, 1.0f) * gh * 0.88f;
    }
    fl_ui_emit_poly(l, px, py, 48u, 2.2f, c->accent2);
}

static void fx_draw_mod_orbit(const fl_ui_colors_t *c, fl_ui_cmd_list_t *l,
                              float x, float y, float w, float h, float p0, float p1)
{
    float px[48], py[48];
    float cx = x + w * 0.5f, cy = y + h * 0.55f, r = (w < h ? w : h) * 0.30f;
    uint32_t i;
    fl_ui_emit_text(l, x + 18.0f, y + 10.0f, 8.8f, FL_UI_ALIGN_LEFT, c->accent, "STEREO MOD ORBIT / NOTCH");
    fl_ui_emit_arc(l, cx, cy, r, 0.0f, 360.0f, 1.0f, c->grid);
    for (i = 0u; i < 48u; ++i) {
        float t = ((float)i / 47.0f) * FL_VF_TAU;
        px[i] = cx + sinf(t * (1.0f + p0 * 2.0f)) * r;
        py[i] = cy + cosf(t + p1 * 1.57f) * r * 0.85f;
    }
    fl_ui_emit_poly(l, px, py, 48u, 2.2f, c->accent2);
}

void fl_ui_vis_draw_fx_canvas(const fl_ui_t *ui, const fl_core_t *core,
                              const fl_ui_colors_t *c, fl_ui_cmd_list_t *l,
                              uint32_t fx_type, float x, float y, float w, float h)
{
    float p0 = fl_ui_clampf(fl_core_get_param(core, FL_PARAM_FX_P0), 0.0f, 1.0f);
    float p1 = fl_ui_clampf(fl_core_get_param(core, FL_PARAM_FX_P1), 0.0f, 1.0f);
    const char *nm = fl_fx_type_name((fl_fx_type_t)fx_type);
    fl_ui_emit_rect(l, x, y, w, h, 8.0f, c->bg);
    fl_ui_emit_outline(l, x, y, w, h, 8.0f, 1.2f, c->border);

    if (ui != NULL && ui->vis_style == FL_UI_VIS_STYLE_CLASSIC) {
        fl_ui_emit_text(l, x + w * 0.5f, y + h * 0.45f, 11.0f, FL_UI_ALIGN_CENTER, c->text_dim, nm);
        return;
    }

    if (strstr(nm, "COMP") || strstr(nm, "GATE") || strstr(nm, "LIMIT") ||
        strstr(nm, "DYNEQ") || strstr(nm, "DE-ESS") || strstr(nm, "DUCK")) {
        fx_draw_dynamics(core, c, l, x, y, w, h, p0, p1);
    } else if (strstr(nm, "DRIVE") || strstr(nm, "FUZZ") || strstr(nm, "TUBE") ||
               strstr(nm, "TAPE") || strstr(nm, "FOLD") || strstr(nm, "CLIP") ||
               strstr(nm, "AMP") || strstr(nm, "SAT") || strstr(nm, "EXCIT") ||
               strstr(nm, "RTN") || strstr(nm, "DIST") || strstr(nm, "CRUSH")) {
        fx_draw_saturation(c, l, x, y, w, h, p0, p1);
    } else if (strstr(nm, "ECHO") || strstr(nm, "DELAY") || strstr(nm, "DUB") ||
               strstr(nm, "PING") || strstr(nm, "LOOP") || fx_type == (uint32_t)FL_FX_MICRO_LOOP) {
        fx_draw_delay_echo(c, l, fx_type, x, y, w, h, p0, p1);
    } else if (strstr(nm, "HALL") || strstr(nm, "REV") || strstr(nm, "SHIM") ||
               strstr(nm, "SPRING") || strstr(nm, "PLATE") || strstr(nm, "FEM")) {
        fx_draw_reverb(c, l, x, y, w, h, p0, p1);
    } else if (strstr(nm, "CHOR") || strstr(nm, "JUNO") || strstr(nm, "PHAS") ||
               strstr(nm, "FLANG") || strstr(nm, "VIBR") || strstr(nm, "PAN") ||
               strstr(nm, "TREM") || strstr(nm, "ROT") || strstr(nm, "FREQ")) {
        fx_draw_mod_orbit(c, l, x, y, w, h, p0, p1);
    } else if (strstr(nm, "EQ") || strstr(nm, "WAH") || strstr(nm, "FILT") ||
               strstr(nm, "FORM") || strstr(nm, "COMB") || strstr(nm, "DISPR") ||
               strstr(nm, "914") || strstr(nm, "MBS") || strstr(nm, "SUB")) {
        fx_draw_filter_eq(core, c, l, x, y, w, h, p0, p1);
    } else {
        /* Clean signal-flow passthrough schematic */
        fl_ui_emit_text(l, x + 18.0f, y + 10.0f, 8.8f, FL_UI_ALIGN_LEFT, c->accent2, "FX SIGNAL PATH");
        fl_ui_emit_line(l, x + 28.0f, y + h * 0.54f, x + w - 28.0f, y + h * 0.54f, 2.0f, c->border);
        fl_ui_emit_rect(l, x + w * 0.25f, y + h * 0.36f, w * 0.50f, h * 0.36f, 6.0f, c->card);
        fl_ui_emit_outline(l, x + w * 0.25f, y + h * 0.36f, w * 0.50f, h * 0.36f, 6.0f, 1.4f, c->accent);
        fl_ui_emit_text(l, x + w * 0.5f, y + h * 0.50f, 10.0f, FL_UI_ALIGN_CENTER, c->text, nm);
    }
}
