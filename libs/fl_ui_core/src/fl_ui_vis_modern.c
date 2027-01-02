/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Modern HD visualizer suite (v2.6.0 default): 1024-pt Scope, RTA-24B w/ dB grid
 * & Peak Hold, and XY Lissajous Vectorscope + Correlation Bar (zero globals). */

#include "fl_ui_internal.h"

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
