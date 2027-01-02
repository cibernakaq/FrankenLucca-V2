/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Modern HD visualizer suite (v2.6.0 default): 1024-pt Scope, RTA-24B w/ dB grid
 * & Peak Hold, and XY Lissajous Vectorscope + Correlation Bar (zero globals). */

#include "fl_ui_internal.h"

#include <math.h>
#include <stdio.h>

void fl_ui_vis_draw_modern_scope(fl_ui_cmd_list_t *l, const fl_ui_colors_t *c,
                                 const float *sl, const float *sr, uint32_t n,
                                 float x, float y, float w, float h)
{
    float px[96], py[96];
    uint32_t trig = fl_ui_find_zero_crossing(sl, n);
    uint32_t span = (n > trig + 1u) ? (n - trig) : 1u;
    float mid_y = y + h * 0.54f;
    float amp_y = h * 0.36f;
    uint32_t i;

    if (span > 512u) { span = 512u; }
    /* Subtle graticule lines */
    for (i = 1u; i < 4u; ++i) {
        float gx = x + 14.0f + ((float)i / 4.0f) * (w - 28.0f);
        fl_ui_emit_line(l, gx, y + 32.0f, gx, y + h - 18.0f, 0.8f, c->grid);
    }
    fl_ui_emit_line(l, x + 14.0f, mid_y - amp_y * 0.5f, x + w - 14.0f, mid_y - amp_y * 0.5f, 0.8f, c->grid);
    fl_ui_emit_line(l, x + 14.0f, mid_y, x + w - 14.0f, mid_y, 1.2f, c->border);
    fl_ui_emit_line(l, x + 14.0f, mid_y + amp_y * 0.5f, x + w - 14.0f, mid_y + amp_y * 0.5f, 0.8f, c->grid);

    for (i = 0u; i < 96u; ++i) {
        uint32_t si = trig + (i * (span - 1u)) / 95u;
        if (si >= n) { si = (n > 0u) ? (n - 1u) : 0u; }
        px[i] = x + 14.0f + ((float)i / 95.0f) * (w - 28.0f);
        py[i] = mid_y - fl_ui_clampf(sl[si], -1.0f, 1.0f) * amp_y;
    }
    fl_ui_emit_poly(l, px, py, 96u, 2.4f, c->accent);
    for (i = 0u; i < 96u; ++i) {
        uint32_t si = trig + (i * (span - 1u)) / 95u;
        if (si >= n) { si = (n > 0u) ? (n - 1u) : 0u; }
        py[i] = mid_y - fl_ui_clampf(sr[si], -1.0f, 1.0f) * amp_y;
    }
    fl_ui_emit_poly(l, px, py, 96u, 1.6f, c->accent2);
    fl_ui_emit_text(l, x + 16.0f, y + h - 16.0f, 8.0f, FL_UI_ALIGN_LEFT, c->text_dim, "TRIG+ · 1024-SAMP L/R");
}

void fl_ui_vis_draw_modern_rta(fl_ui_t *ui, fl_ui_cmd_list_t *l, const fl_ui_colors_t *c,
                               const float *sl, const float *sr, uint32_t n,
                               float x, float y, float w, float h)
{
    static const char *const k_db[4] = { "0", "-18", "-36", "-54" };
    static const char *const k_hz[4] = { "32", "250", "2k", "16k" };
    float bands[24];
    float gx0 = x + 36.0f, gw = w - 50.0f;
    float gy0 = y + 34.0f, gh = h - 68.0f;
    float bw = gw / 24.0f;
    uint32_t b, i;

    for (i = 0u; i < 4u; ++i) {
        float ly = gy0 + ((float)i / 3.0f) * gh;
        fl_ui_emit_line(l, gx0, ly, gx0 + gw, ly, 0.8f, c->grid);
        fl_ui_emit_text(l, gx0 - 4.0f, ly - 4.0f, 7.6f, FL_UI_ALIGN_RIGHT, c->text_dim, k_db[i]);
        fl_ui_emit_text(l, gx0 + ((float)i / 3.0f) * gw, gy0 + gh + 8.0f, 7.6f, FL_UI_ALIGN_CENTER, c->text_dim, k_hz[i]);
    }

    fl_ui_fft1024_log_bands(sl, sr, n, bands, 24u);
    for (b = 0u; b < 24u; ++b) {
        float cur = ui->spec_env[b];
        float nxt = (bands[b] > cur) ? (cur + (bands[b] - cur) * 0.72f) : (cur * 0.82f);
        float pk = ui->spec_peak[b];
        float bh;
        if (nxt < 0.004f) { nxt = 0.0f; }
        ui->spec_env[b] = nxt;
        pk = (nxt >= pk) ? nxt : (pk - 0.012f);
        if (pk < 0.004f) { pk = 0.0f; }
        ui->spec_peak[b] = pk;
        bh = nxt * gh;
        if (bh > 1.0f) {
            uint32_t col = (b < 6u) ? c->accent2 : ((b < 16u) ? c->accent : c->warn);
            fl_ui_emit_rect(l, gx0 + (float)b * bw + 1.5f, gy0 + gh - bh, bw - 3.0f, bh, 2.0f, col);
        }
        if (pk > 0.01f) {
            float py_pk = gy0 + gh - pk * gh;
            fl_ui_emit_line(l, gx0 + (float)b * bw + 1.5f, py_pk,
                            gx0 + (float)(b + 1u) * bw - 1.5f, py_pk, 1.8f, c->text);
        }
    }
    fl_ui_emit_line(l, gx0, gy0 + gh, gx0 + gw, gy0 + gh, 1.2f, c->border);
}

void fl_ui_vis_draw_modern_xy(fl_ui_cmd_list_t *l, const fl_ui_colors_t *c,
                              const float *sl, const float *sr, uint32_t n,
                              float x, float y, float w, float h)
{
    float px[96], py[96];
    float corr = fl_ui_stereo_correlation(sl, sr, n);
    float mcx = x + w * 0.50f;
    float mcy = y + h * 0.49f;
    float rad = (w < h ? w : h) * 0.34f;
    char cbuf[32];
    uint32_t i;

    fl_ui_emit_circle(l, mcx, mcy, rad, c->bg);
    fl_ui_emit_outline(l, mcx - rad, mcy - rad, rad * 2.0f, rad * 2.0f, rad, 1.1f, c->border);
    fl_ui_emit_line(l, mcx - rad, mcy, mcx + rad, mcy, 0.9f, c->grid);
    fl_ui_emit_line(l, mcx, mcy - rad, mcx, mcy + rad, 0.9f, c->grid);
    fl_ui_emit_line(l, mcx - rad * 0.707f, mcy - rad * 0.707f,
                    mcx + rad * 0.707f, mcy + rad * 0.707f, 0.8f, c->grid);
    fl_ui_emit_line(l, mcx - rad * 0.707f, mcy + rad * 0.707f,
                    mcx + rad * 0.707f, mcy - rad * 0.707f, 0.8f, c->grid);

    for (i = 0u; i < 96u; ++i) {
        uint32_t si = (n > 0u) ? ((i * (n - 1u)) / 95u) : 0u;
        px[i] = mcx + fl_ui_clampf(sl[si], -1.0f, 1.0f) * rad;
        py[i] = mcy - fl_ui_clampf(sr[si], -1.0f, 1.0f) * rad;
    }
    fl_ui_emit_poly(l, px, py, 96u, 2.1f, c->accent2);
    fl_ui_emit_rect(l, x + 36.0f, y + h - 22.0f, w - 72.0f, 8.0f, 3.0f, c->grid);
    {
        float cn = 0.5f * (corr + 1.0f);
        fl_ui_emit_rect(l, x + 36.0f + (w - 72.0f) * cn - 4.0f, y + h - 24.0f, 8.0f, 12.0f, 2.0f,
                        (corr < 0.0f) ? c->danger : c->accent);
    }
    (void)snprintf(cbuf, sizeof(cbuf), "PHASE CORR %+.2f", (double)corr);
    fl_ui_emit_text(l, mcx, y + h - 38.0f, 9.0f, FL_UI_ALIGN_CENTER, c->text_dim, cbuf);
}

static uint32_t vis_lerp_rgba(uint32_t c0, uint32_t c1, float t)
{
    float u = fl_ui_clampf(t, 0.0f, 1.0f);
    uint32_t r0 = (c0 >> 24) & 0xFFu, g0 = (c0 >> 16) & 0xFFu, b0 = (c0 >> 8) & 0xFFu;
    uint32_t r1 = (c1 >> 24) & 0xFFu, g1 = (c1 >> 16) & 0xFFu, b1 = (c1 >> 8) & 0xFFu;
    uint32_t r = (uint32_t)((float)r0 + ((float)r1 - (float)r0) * u);
    uint32_t g = (uint32_t)((float)g0 + ((float)g1 - (float)g0) * u);
    uint32_t b = (uint32_t)((float)b0 + ((float)b1 - (float)b0) * u);
    return (r << 24) | (g << 16) | (b << 8) | 0xFFu;
}

/* v2.10.0 Flagship Default (Option A): HYBRID = RTA-24B backdrop + Zero-Cross Scope L/R + M/S Corr. */
void fl_ui_vis_draw_modern_hybrid(fl_ui_t *ui, fl_ui_cmd_list_t *l, const fl_ui_colors_t *c,
                                  const float *sl, const float *sr, uint32_t n,
                                  float x, float y, float w, float h)
{
    static const char *const k_hz[4] = { "32", "250", "2k", "16k" };
    float bands[24], px[96], py[96];
    float gx0 = x + 16.0f, gw = w - 32.0f;
    float gy0 = y + 32.0f, gh = h - 72.0f;
    float bw = gw / 24.0f;
    float mid_y = gy0 + gh * 0.50f;
    float amp_y = gh * 0.44f;
    uint32_t trig = fl_ui_find_zero_crossing(sl, n);
    uint32_t span = (n > trig + 1u) ? (n - trig) : 1u;
    float peak = 0.0f, corr = fl_ui_stereo_correlation(sl, sr, n);
    uint32_t b, i;
    char pbuf[48];

    if (span > 512u) { span = 512u; }
    for (i = 0u; i < n; ++i) {
        float al = (sl[i] < 0.0f) ? -sl[i] : sl[i];
        float ar = (sr[i] < 0.0f) ? -sr[i] : sr[i];
        if (al > peak) { peak = al; }
        if (ar > peak) { peak = ar; }
    }
    /* Subtle graticule & Hz ticks */
    for (i = 0u; i < 4u; ++i) {
        float lx = gx0 + ((float)i / 3.0f) * gw;
        fl_ui_emit_line(l, lx, gy0, lx, gy0 + gh, 0.7f, c->grid);
        fl_ui_emit_text(l, lx, gy0 + gh + 4.0f, 7.6f, FL_UI_ALIGN_CENTER, c->text_dim, k_hz[i]);
    }
    fl_ui_emit_line(l, gx0, mid_y, gx0 + gw, mid_y, 1.0f, c->border);

    /* Translucent 1024-pt RTA-24B backdrop + peak-hold ticks */
    fl_ui_fft1024_log_bands(sl, sr, n, bands, 24u);
    for (b = 0u; b < 24u; ++b) {
        float cur = ui->spec_env[b];
        float nxt = (bands[b] > cur) ? (cur + (bands[b] - cur) * 0.72f) : (cur * 0.82f);
        float pk = ui->spec_peak[b];
        float bh;
        if (nxt < 0.004f) { nxt = 0.0f; }
        ui->spec_env[b] = nxt;
        pk = (nxt >= pk) ? nxt : (pk - 0.012f);
        if (pk < 0.004f) { pk = 0.0f; }
        ui->spec_peak[b] = pk;
        bh = nxt * (gh - 4.0f);
        if (bh > 1.0f) {
            uint32_t col = ((b < 8u) ? c->accent2 : c->accent);
            col = (col & 0xFFFFFF00u) | 0x44u;
            fl_ui_emit_rect(l, gx0 + (float)b * bw + 1.5f, gy0 + gh - bh, bw - 3.0f, bh, 2.0f, col);
        }
        if (pk > 0.015f) {
            float py_pk = gy0 + gh - pk * (gh - 4.0f);
            fl_ui_emit_line(l, gx0 + (float)b * bw + 2.0f, py_pk,
                            gx0 + (float)(b + 1u) * bw - 2.0f, py_pk, 1.4f, c->accent2 & 0xFFFFFFB8u);
        }
    }

    /* Overlaid dual L/R oscilloscope trace */
    for (i = 0u; i < 96u; ++i) {
        uint32_t si = trig + (i * (span - 1u)) / 95u;
        if (si >= n) { si = (n > 0u) ? (n - 1u) : 0u; }
        px[i] = gx0 + ((float)i / 95.0f) * gw;
        py[i] = mid_y - fl_ui_clampf(sl[si], -1.0f, 1.0f) * amp_y;
    }
    fl_ui_emit_poly(l, px, py, 96u, 2.3f, c->accent);
    for (i = 0u; i < 96u; ++i) {
        uint32_t si = trig + (i * (span - 1u)) / 95u;
        if (si >= n) { si = (n > 0u) ? (n - 1u) : 0u; }
        py[i] = mid_y - fl_ui_clampf(sr[si], -1.0f, 1.0f) * amp_y;
    }
    fl_ui_emit_poly(l, px, py, 96u, 1.5f, c->accent2);

    /* Footer: peak dBFS + stereo correlation bar */
    {
        float bar_x = gx0 + gw * 0.56f, bar_w = gw * 0.44f, bar_y = y + h - 18.0f;
        float cn = 0.5f * (corr + 1.0f);
        float pk_db = (peak > 1e-4f) ? (20.0f * (float)log10((double)peak)) : -80.0f;
        fl_ui_emit_rect(l, bar_x, bar_y, bar_w, 7.0f, 3.0f, c->grid);
        fl_ui_emit_line(l, bar_x + bar_w * 0.5f, bar_y - 2.0f, bar_x + bar_w * 0.5f, bar_y + 9.0f, 1.0f, c->border);
        fl_ui_emit_rect(l, bar_x + bar_w * cn - 4.0f, bar_y - 2.0f, 8.0f, 11.0f, 2.0f,
                        (corr < 0.0f) ? c->danger : c->accent2);
        (void)snprintf(pbuf, sizeof(pbuf), "PK %.1f dB · CORR %+.2f", (double)pk_db, (double)corr);
        fl_ui_emit_text(l, gx0, bar_y - 1.0f, 8.0f, FL_UI_ALIGN_LEFT, c->text_dim, pbuf);
    }
}

/* v2.10.0 Scrolling 20x16 thermal spectrogram (320 rects max, well under FL_UI_MAX_CMDS). */
void fl_ui_vis_draw_modern_sonogram(fl_ui_t *ui, fl_ui_cmd_list_t *l, const fl_ui_colors_t *c,
                                    const float *sl, const float *sr, uint32_t n,
                                    float x, float y, float w, float h)
{
    static const char *const k_hz[4] = { "16k", "4k", "500", "32" };
    float bands[16];
    float gx0 = x + 36.0f, gw = w - 50.0f;
    float gy0 = y + 32.0f, gh = h - 54.0f;
    float cw = gw / 20.0f, ch = gh / 16.0f;
    uint32_t col_i, b, head;

    fl_ui_fft1024_log_bands(sl, sr, n, bands, 16u);
    head = ((uint32_t)ui->sono_head + 1u) % 20u;
    ui->sono_head = (uint8_t)head;
    for (b = 0u; b < 16u; ++b) {
        ui->sonogram[head][b] = (bands[b] < 0.01f) ? 0.0f : fl_ui_clampf(bands[b], 0.0f, 1.0f);
    }
    fl_ui_emit_rect(l, gx0, gy0, gw, gh, 4.0f, c->bg);
    for (col_i = 0u; col_i < 20u; ++col_i) {
        uint32_t src = (head + 20u - (19u - col_i)) % 20u;
        float cx = gx0 + (float)col_i * cw;
        for (b = 0u; b < 16u; ++b) {
            float v = ui->sonogram[src][b];
            uint32_t col;
            if (v < 0.02f) { continue; }
            if (v < 0.40f) { col = vis_lerp_rgba(c->grid, c->accent2, v / 0.40f); }
            else if (v < 0.78f) { col = vis_lerp_rgba(c->accent2, c->accent, (v - 0.40f) / 0.38f); }
            else { col = vis_lerp_rgba(c->accent, c->warn, (v - 0.78f) / 0.22f); }
            fl_ui_emit_rect(l, cx + 0.5f, gy0 + (float)(15u - b) * ch + 0.5f,
                            cw - 1.0f, ch - 1.0f, 1.0f, col);
        }
    }
    for (b = 0u; b < 4u; ++b) {
        float ly = gy0 + ((float)b / 3.0f) * (gh - 6.0f);
        fl_ui_emit_text(l, gx0 - 4.0f, ly, 7.6f, FL_UI_ALIGN_RIGHT, c->text_dim, k_hz[b]);
    }
    fl_ui_emit_outline(l, gx0, gy0, gw, gh, 4.0f, 1.0f, c->border);
    fl_ui_emit_text(l, gx0 + gw, y + h - 16.0f, 7.8f, FL_UI_ALIGN_RIGHT, c->text_dim, "TIME →  ·  FFT 1024");
}

/* v2.10.0 Mid/Side Harmonic Density Analyzer + Live Spectral Centroid & Width %. */
void fl_ui_vis_draw_modern_harmonics(fl_ui_t *ui, fl_ui_cmd_list_t *l, const fl_ui_colors_t *c,
                                     const float *sl, const float *sr, uint32_t n,
                                     float x, float y, float w, float h)
{
    float mid_buf[1024], side_buf[1024], bm[24], bs[24];
    uint32_t cnt = (n > 1024u) ? 1024u : n;
    float gx0 = x + 16.0f, gw = w - 32.0f;
    float mid_y = y + 32.0f + (h - 68.0f) * 0.55f;
    float max_up = (h - 68.0f) * 0.52f;
    float max_dn = (h - 68.0f) * 0.42f;
    float bw = gw / 24.0f;
    float num = 0.0f, den = 0.0f, sum_m = 0.0f, sum_s = 0.0f;
    uint32_t i, b;
    char buf[64];
    (void)ui;

    for (i = 0u; i < cnt; ++i) {
        mid_buf[i]  = 0.5f * (sl[i] + sr[i]);
        side_buf[i] = 0.5f * (sl[i] - sr[i]);
    }
    fl_ui_fft1024_log_bands_mono(mid_buf, cnt, bm, 24u);
    fl_ui_fft1024_log_bands_mono(side_buf, cnt, bs, 24u);
    fl_ui_emit_line(l, gx0, mid_y, gx0 + gw, mid_y, 1.2f, c->border);

    for (b = 0u; b < 24u; ++b) {
        float mu = bm[b], su = bs[b];
        float bx = gx0 + (float)b * bw + 1.5f;
        if (mu > 0.01f) {
            fl_ui_emit_rect(l, bx, mid_y - mu * max_up, bw - 3.0f, mu * max_up, 2.0f, c->accent);
        }
        if (su > 0.01f) {
            fl_ui_emit_rect(l, bx, mid_y + 2.0f, bw - 3.0f, su * max_dn, 2.0f, c->accent2);
        }
        num += mu * ((float)b + 0.5f) / 24.0f;
        den += mu;
        sum_m += mu;
        sum_s += su;
    }
    if (den > 0.02f) {
        float cx_cent = gx0 + fl_ui_clampf(num / den, 0.0f, 1.0f) * gw;
        fl_ui_emit_line(l, cx_cent, y + 32.0f, cx_cent, y + h - 34.0f, 1.8f, c->warn);
        fl_ui_emit_circle(l, cx_cent, mid_y, 4.5f, c->warn);
    }
    {
        float width_pct = (sum_m + sum_s > 0.02f) ? (100.0f * sum_s / (sum_m + sum_s)) : 0.0f;
        float cent_hz = (den > 0.02f) ? (32.0f * powf(500.0f, num / den)) : 0.0f;
        (void)snprintf(buf, sizeof(buf), "MID ↑ · SIDE ↓   CENTROID %.0f Hz   WIDTH %.0f%%",
                       (double)cent_hz, (double)width_pct);
        fl_ui_emit_text(l, x + w * 0.5f, y + h - 18.0f, 8.0f, FL_UI_ALIGN_CENTER, c->text_dim, buf);
    }
}
