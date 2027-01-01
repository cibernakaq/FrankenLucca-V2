/* SPDX-License-Identifier: Apache-2.0 */
/* Clean-room isometric 3D radial ring & harmonic spectrum visualizer for fl_ui_core. */

#include "fl_ui_internal.h"

#include <math.h>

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

void fl_ui_draw_vis3d_ring(fl_ui_cmd_list_t *l, const fl_ui_colors_t *c,
                           const float *scope_l, const float *scope_r, uint32_t n_samples,
                           float x, float y, float w, float h)
{
    const uint32_t k_bars = 40u;
    float cx = x + w * 0.50f;
    float cy = y + h * 0.62f;
    float rx_out = w * 0.34f;
    float ry_out = h * 0.16f;
    float rx_in  = w * 0.25f;
    float ry_in  = h * 0.11f;
    float max_h  = h * 0.22f;
    float base_h = h * 0.08f;
    uint32_t i;

    /* Subtle dark recessed base ellipses */
    fl_ui_emit_circle(l, cx, cy + 4.0f, ry_out * 1.15f, c->grid);
    fl_ui_emit_circle(l, cx, cy + 2.0f, ry_in * 1.05f, c->bg);

    /* Back-to-front isometric radial harmonic bars (sin < 0 back, sin >= 0 front) */
    for (i = 0u; i < k_bars; ++i) {
        /* Order from back (-pi/2) outward toward front (+pi/2) */
        uint32_t idx = (i < k_bars / 2u) ? (k_bars / 2u + i) : (i - k_bars / 2u);
        float ang = (float)idx * (6.2831853f / (float)k_bars);
        float ca = cosf(ang);
        float sa = sinf(ang);
        float env = 0.0f;
        float bar_h;
        float x0, y0, x1, y1, xt0, yt0;
        float grad = 0.5f + 0.5f * sa;
        uint32_t col = fl_ui_lerp_color(c->accent, c->accent2, grad);

        if (scope_l != NULL && n_samples > 0u) {
            uint32_t sidx = (idx * n_samples) / k_bars;
            float sl = fabsf(scope_l[sidx]);
            float sr = scope_r ? fabsf(scope_r[sidx]) : sl;
            env = fl_ui_clampf(0.5f * (sl + sr) * 1.8f, 0.0f, 1.0f);
        }
        /* Subtle sculpted harmonic profile so ring looks luminous even when idle */
        {
            float idle = 0.35f + 0.22f * sinf(ang * 3.0f) + 0.14f * cosf(ang * 5.0f);
            float amp = (env > 0.02f) ? (0.28f + 0.72f * env) : idle;
            bar_h = base_h + amp * max_h;
        }

        x0 = cx + ca * rx_in;
        y0 = cy + sa * ry_in;
        x1 = cx + ca * rx_out;
        y1 = cy + sa * ry_out;
        xt0 = x1;
        yt0 = y1 - bar_h;

        /* Vertical wall pillar (solid glossy stroke) + luminous top rim */
        fl_ui_emit_line(l, x1, y1, xt0, yt0, 8.0f, col);
        fl_ui_emit_line(l, x0, y0 - bar_h, xt0, yt0, 3.8f,
                        fl_ui_lerp_color(col, 0xFFFFFFFFu, 0.38f));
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
