/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Clean-room isometric 3D radial ring (flat donut in silence, linear-angle 1024-pt FFT
 * spanning 32 Hz..16 kHz) & 3D spectral waterfall (zero mutable globals). */

#include "fl_ui_internal.h"

#include <math.h>
#include <string.h>

#define FL_VIS_PI 3.14159265358979323846f

static uint32_t fl_ui_lerp_color(uint32_t c0, uint32_t c1, float t)
{
    float u = fl_ui_clampf(t, 0.0f, 1.0f);
    uint32_t r0 = (c0 >> 24) & 0xFFu, g0 = (c0 >> 16) & 0xFFu, b0 = (c0 >> 8) & 0xFFu;
    uint32_t r1 = (c1 >> 24) & 0xFFu, g1 = (c1 >> 16) & 0xFFu, b1 = (c1 >> 8) & 0xFFu;
    uint32_t r = (uint32_t)((float)r0 + ((float)r1 - (float)r0) * u);
    uint32_t g = (uint32_t)((float)g0 + ((float)g1 - (float)g0) * u);
    uint32_t b = (uint32_t)((float)b0 + ((float)b1 - (float)b0) * u);
    return (r << 24) | (g << 16) | (b << 8) | 0xFFu;
}

void fl_ui_draw_vis3d_ring(fl_ui_t *ui, fl_ui_cmd_list_t *l, const fl_ui_colors_t *c,
                           const float *scope_l, const float *scope_r, uint32_t n_samples,
                           float x, float y, float w, float h)
{
    const uint32_t k_bars = 40u;
    const uint32_t k_half = 20u;
    float bands_l[20], bands_r[20], target[40];
    float cx = x + w * 0.50f;
    float cy = y + h * 0.62f;
    float rx_out = w * 0.35f;
    float ry_out = h * 0.165f;
    float rx_in  = w * 0.25f;
    float ry_in  = h * 0.115f;
    float max_h  = h * 0.34f;
    float base_h = h * 0.090f; /* Uniform crisp flat donut height in silence */
    int is_modern = (ui == NULL || ui->vis_style == FL_UI_VIS_STYLE_MODERN);
    uint32_t i;

    /* 1024-pt Hann log-FFT (32 Hz..16 kHz, 46.9 Hz/bin @ 48 kHz) mapped linearly by angle:
     *   Front center (+PI/2) -> u = 0.0 (32 Hz bass)
     *   Left / Right arcs    -> u = 0.5 (mids, L on left, R on right)
     *   Back center  (-PI/2) -> u = 1.0 (16 kHz air)
     * Linear angular distance eliminates the sin(theta) pole bunching bug. */
    if (n_samples >= 512u || is_modern) {
        fl_ui_fft1024_log_bands_mono(scope_l, n_samples, bands_l, k_half);
        fl_ui_fft1024_log_bands_mono(scope_r != NULL ? scope_r : scope_l, n_samples, bands_r, k_half);
    } else {
        fl_ui_fft256_log_bands_mono(scope_l, n_samples, bands_l, k_half);
        fl_ui_fft256_log_bands_mono(scope_r != NULL ? scope_r : scope_l, n_samples, bands_r, k_half);
    }

    for (i = 0u; i < k_bars; ++i) {
        float ang = (float)i * (6.2831853f / (float)k_bars);
        float sa = sinf(ang);
        float ca = cosf(ang);
        /* Linear angular distance from front center (+PI/2): 0 at front, 1 at back */
        float dtheta = fabsf(atan2f(ca, sa));
        float u = fl_ui_clampf(dtheta / FL_VIS_PI, 0.0f, 1.0f);
        float bf = u * (float)(k_half - 1u);
        uint32_t b0 = (uint32_t)floorf(bf);
        uint32_t b1 = (b0 + 1u < k_half) ? (b0 + 1u) : (k_half - 1u);
        float frac = bf - (float)b0;
        const float *arr = (ca <= 0.0f) ? bands_l : bands_r;
        float raw = arr[b0] * (1.0f - frac) + arr[b1] * frac;
        /* Perceptual bass/treble contour: flat in silence, clean harmonic lift on play. */
        float bass_k = powf(fl_ui_clampf(raw, 0.0f, 1.0f), 1.35f) * 0.72f;
        float treb_k = fl_ui_clampf(raw * (0.90f + 0.35f * u), 0.0f, 1.0f);
        target[i] = bass_k * (1.0f - u) + treb_k * u;
    }

    if (ui != NULL) {
        for (i = 0u; i < k_bars; ++i) {
            float cur = ui->ring_env[i];
            float next = (target[i] > cur)
                ? (cur + (target[i] - cur) * 0.70f)
                : (cur * 0.80f);
            float pk = ui->ring_peak[i];
            if (next < 0.004f) { next = 0.0f; }
            ui->ring_env[i] = fl_ui_clampf(next, 0.0f, 1.0f);
            pk = (next >= pk) ? next : (pk - 0.014f);
            ui->ring_peak[i] = (pk < 0.005f) ? 0.0f : fl_ui_clampf(pk, 0.0f, 1.0f);
        }
    }

    /* Recessed acoustic disc + clean center well */
    fl_ui_emit_circle(l, cx, cy + 4.0f, ry_out * 1.12f, c->grid);
    fl_ui_emit_circle(l, cx, cy + 2.0f, ry_in * 1.02f, c->bg);

    /* Back-to-front isometric radial harmonic bars (sin < 0 back, sin >= 0 front) */
    for (i = 0u; i < k_bars; ++i) {
        uint32_t idx = (i < k_bars / 2u) ? (k_bars / 2u + i) : (i - k_bars / 2u);
        float ang = (float)idx * (6.2831853f / (float)k_bars);
        float ca = cosf(ang);
        float sa = sinf(ang);
        float amp = (ui != NULL) ? ui->ring_env[idx] : target[idx];
        float pk = (ui != NULL) ? ui->ring_peak[idx] : 0.0f;
        float bar_h = base_h + amp * max_h;
        float x0, y0, x1, y1, xt0, yt0;
        float dtheta = fabsf(atan2f(ca, sa));
        float u = fl_ui_clampf(dtheta / FL_VIS_PI, 0.0f, 1.0f);
        uint32_t col = fl_ui_lerp_color(c->accent2, c->accent, u);
        uint32_t rim = fl_ui_lerp_color(col, 0xFFFFFFFFu, (amp > 0.02f) ? 0.45f : 0.22f);

        x0 = cx + ca * rx_in;
        y0 = cy + sa * ry_in;
        x1 = cx + ca * rx_out;
        y1 = cy + sa * ry_out;
        xt0 = x1;
        yt0 = y1 - bar_h;

        fl_ui_emit_line(l, x1, y1, xt0, yt0, is_modern ? 7.6f : 8.2f, col);
        fl_ui_emit_line(l, x0, y0 - bar_h, xt0, yt0, 3.6f, rim);

        if (is_modern && pk > 0.03f && pk > amp + 0.01f) {
            float py_pk = y1 - (base_h + pk * max_h);
            fl_ui_emit_line(l, x0, y0 - (base_h + pk * max_h), xt0, py_pk, 2.0f, c->warn);
        }
    }

    /* Outer guide rim + axis labels */
    {
        float px[41], py[41];
        for (i = 0u; i <= k_bars; ++i) {
            float ang = (float)i * (6.2831853f / (float)k_bars);
            px[i] = cx + cosf(ang) * rx_out;
            py[i] = cy + sinf(ang) * ry_out;
        }
        fl_ui_emit_poly(l, px, py, k_bars + 1u, 1.2f, c->border);
    }
    if (is_modern) {
        fl_ui_emit_text(l, cx, y + h - 8.0f, 8.2f, FL_UI_ALIGN_CENTER, c->text_dim, "32 Hz · BASS");
        fl_ui_emit_text(l, cx, y + 6.0f, 8.2f, FL_UI_ALIGN_CENTER, c->accent, "16 kHz · AIR");
    }
}

void fl_ui_draw_vis3d_waterfall(fl_ui_t *ui, fl_ui_cmd_list_t *l, const fl_ui_colors_t *c,
                                const float *scope_l, const float *scope_r, uint32_t n_samples,
                                float x, float y, float w, float h)
{
    const uint32_t k_bins = 24u;
    const uint32_t k_rows = 12u;
    float raw[24];
    uint32_t r, b;

    fl_ui_fft1024_log_bands(scope_l, scope_r, n_samples, raw, k_bins);
    if (ui != NULL) {
        uint8_t head = (uint8_t)((ui->wf_head + 1u) % k_rows);
        ui->wf_head = head;
        for (b = 0u; b < k_bins; ++b) {
            float v = raw[b];
            ui->waterfall[head][b] = (v < 0.006f) ? 0.0f : v;
        }
    }

    for (r = 0u; r < k_rows; ++r) {
        float px[24], py[24];
        float depth = (float)r / (float)(k_rows - 1u);
        float row_y = y + h * (0.28f + 0.62f * depth);
        float x_pad = w * (0.14f * (1.0f - depth) + 0.04f);
        float span_w = w - 2.0f * x_pad;
        float amp_h = h * (0.22f + 0.24f * depth);
        uint32_t src_row = (ui != NULL) ? (((uint32_t)ui->wf_head + k_rows - (k_rows - 1u - r)) % k_rows) : 0u;
        uint32_t col = fl_ui_lerp_color(c->accent2, c->accent, depth);

        for (b = 0u; b < k_bins; ++b) {
            float u = (float)b / (float)(k_bins - 1u);
            float amp = (ui != NULL) ? ui->waterfall[src_row][b] : raw[b];
            px[b] = x + x_pad + u * span_w;
            py[b] = row_y - amp * amp_h;
        }
        fl_ui_emit_poly(l, px, py, k_bins, 1.4f + depth * 1.1f, col);
    }
}
