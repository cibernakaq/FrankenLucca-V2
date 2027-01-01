/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Clean-room isometric 3D radial ring (flat donut in silence!) & 3D spectral waterfall
 * driven by real 256-pt Hann FFT log-frequency bands (zero mutable globals). */

#include "fl_ui_internal.h"

#include <math.h>
#include <string.h>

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
    float base_h = h * 0.095f; /* Uniform crisp flat donut height in silence */
    uint32_t i;

    /* Real L/R 20-band log-frequency FFT mapped onto acoustic horseshoe:
     *   Front center (+PI/2) = lowest bass (attenuated unless very energetic)
     *   Left/Right arcs      = rising mids (L on left, R on right)
     *   Back center  (-PI/2) = highest treble (perceptually boosted) */
    fl_ui_fft256_log_bands_mono(scope_l, n_samples, bands_l, k_half);
    fl_ui_fft256_log_bands_mono(scope_r != NULL ? scope_r : scope_l, n_samples, bands_r, k_half);

    for (i = 0u; i < k_bars; ++i) {
        float ang = (float)i * (6.2831853f / (float)k_bars);
        /* dist_back: 0.0 at front center (+PI/2), 1.0 at back center (-PI/2) */
        float sa = sinf(ang);
        float ca = cosf(ang);
        float dist_back = (1.0f - sa) * 0.5f;
        uint32_t b = (uint32_t)fl_ui_clampf(dist_back * (float)(k_half - 1u) + 0.5f, 0.0f, (float)(k_half - 1u));
        float raw = (ca <= 0.0f) ? bands_l[b] : bands_r[b];
        float u = (float)b / (float)(k_half - 1u);
        /* Perceptual knee: bass stays modest in front unless energy is high; treble lifts back center. */
        float bass_shaped = powf(fl_ui_clampf(raw, 0.0f, 1.0f), 1.55f) * 0.56f;
        float treb_shaped = fl_ui_clampf(raw * (0.85f + 0.45f * u), 0.0f, 1.0f);
        target[i] = bass_shaped * (1.0f - u) + treb_shaped * u;
    }

    if (ui != NULL) {
        for (i = 0u; i < k_bars; ++i) {
            float cur = ui->ring_env[i];
            float next = (target[i] > cur)
                ? (cur + (target[i] - cur) * 0.68f)
                : (cur * 0.80f);
            ui->ring_env[i] = (next < 0.004f) ? 0.0f : fl_ui_clampf(next, 0.0f, 1.0f);
        }
    }

    /* Subtle dark recessed base disc + center hole */
    fl_ui_emit_circle(l, cx, cy + 4.0f, ry_out * 1.12f, c->grid);
    fl_ui_emit_circle(l, cx, cy + 2.0f, ry_in * 1.02f, c->bg);

    /* Back-to-front isometric radial harmonic bars (sin < 0 back, sin >= 0 front) */
    for (i = 0u; i < k_bars; ++i) {
        uint32_t idx = (i < k_bars / 2u) ? (k_bars / 2u + i) : (i - k_bars / 2u);
        float ang = (float)idx * (6.2831853f / (float)k_bars);
        float ca = cosf(ang);
        float sa = sinf(ang);
        float amp = (ui != NULL) ? ui->ring_env[idx] : target[idx];
        float bar_h = base_h + amp * max_h;
        float x0, y0, x1, y1, xt0, yt0;
        float grad = 0.5f + 0.5f * sa;
        uint32_t col = fl_ui_lerp_color(c->accent, c->accent2, grad);
        uint32_t rim = fl_ui_lerp_color(col, 0xFFFFFFFFu, (amp > 0.02f) ? 0.42f : 0.24f);

        x0 = cx + ca * rx_in;
        y0 = cy + sa * ry_in;
        x1 = cx + ca * rx_out;
        y1 = cy + sa * ry_out;
        xt0 = x1;
        yt0 = y1 - bar_h;

        /* Uniform vertical wall + crisp top rim (perfect flat donut when amp == 0) */
        fl_ui_emit_line(l, x1, y1, xt0, yt0, 8.2f, col);
        fl_ui_emit_line(l, x0, y0 - bar_h, xt0, yt0, 3.8f, rim);
    }

    /* Outer guide baseline rim */
    {
        float px[41], py[41];
        for (i = 0u; i <= k_bars; ++i) {
            float ang = (float)i * (6.2831853f / (float)k_bars);
            px[i] = cx + cosf(ang) * rx_out;
            py[i] = cy + sinf(ang) * ry_out;
        }
        fl_ui_emit_poly(l, px, py, k_bars + 1u, 1.2f, c->border);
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

    fl_ui_fft256_log_bands(scope_l, scope_r, n_samples, raw, k_bins);
    if (ui != NULL) {
        uint8_t head = (uint8_t)((ui->wf_head + 1u) % k_rows);
        ui->wf_head = head;
        for (b = 0u; b < k_bins; ++b) {
            float v = raw[b];
            ui->waterfall[head][b] = (v < 0.006f) ? 0.0f : v;
        }
    }

    /* Draw back-to-front isometric spectral slices */
    for (r = 0u; r < k_rows; ++r) {
        float px[24], py[24];
        float depth = (float)r / (float)(k_rows - 1u); /* 0 = back, 1 = front */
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
