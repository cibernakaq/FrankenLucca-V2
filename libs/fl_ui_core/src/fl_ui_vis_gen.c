/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* MODERN 2.0 live generative visualizers (BOUNC, CNSTL, TURNG, QUAD, LIFE2, BOIDS,
 * LABYRINTH dual shift register, TIDE Sprott phase portrait & CORDS 32 web). */

#include "fl_ui_internal.h"
#include "fl_v2/fl_gen_pro.h"

#include <math.h>
#include <stdio.h>

#define FL_VG_TAU 6.28318530717958647692f

void fl_ui_vis_draw_gen_canvas(const fl_gen_vis_snapshot_t *snap, uint32_t algo_id,
                               const fl_ui_colors_t *c, fl_ui_cmd_list_t *l,
                               float x, float y, float w, float h)
{
    uint32_t i, r, col;
    float cx = x + w * 0.5f, cy = y + h * 0.5f;
    float rad = (w < h ? w : h) * 0.38f;
    fl_ui_emit_rect(l, x, y, w, h, 8.0f, c->bg);
    fl_ui_emit_outline(l, x, y, w, h, 8.0f, 1.2f, c->border);
    if (snap == NULL) { return; }

    switch (algo_id) {
    case FL_GEN_PRO_TURNG: { /* 32-LED shift register ring */
        for (i = 0u; i < 32u; ++i) {
            float a = ((float)i / 32.0f) * FL_VG_TAU - 1.5707963f;
            int on = (snap->turing_bits >> i) & 1u;
            fl_ui_emit_circle(l, cx + cosf(a) * rad, cy + sinf(a) * rad,
                              on ? 5.5f : 3.0f, on ? c->accent : c->grid);
        }
        break;
    }
    case FL_GEN_PRO_BOUNC: { /* Elastic 2D billiards */
        float bx = x + 16.0f + snap->bounce_x * (w - 32.0f);
        float by = y + 16.0f + snap->bounce_y * (h - 32.0f);
        fl_ui_emit_outline(l, x + 14.0f, y + 14.0f, w - 28.0f, h - 28.0f, 6.0f, 1.0f, c->grid);
        fl_ui_emit_circle(l, bx, by, 9.0f, c->warn);
        break;
    }
    case FL_GEN_PRO_CNSTL: { /* Differential polar harmonic orbits */
        for (i = 0u; i < 4u; ++i) {
            float rr = rad * (0.35f + 0.22f * (float)i);
            float a = snap->constel_ph[i] * FL_VG_TAU;
            fl_ui_emit_arc(l, cx, cy, rr, 0.0f, 360.0f, 1.0f, c->grid);
            fl_ui_emit_circle(l, cx + cosf(a) * rr, cy + sinf(a) * rr, 6.0f, (i & 1u) ? c->accent2 : c->accent);
        }
        break;
    }
    case FL_GEN_PRO_QUAD: { /* 4x4 matrix */
        float cw = (w - 40.0f) / 4.0f, ch = (h - 40.0f) / 4.0f;
        for (r = 0u; r < 4u; ++r) {
            for (col = 0u; col < 4u; ++col) {
                int on = snap->quad_grid[r][col];
                int cur = (col == snap->quad_col);
                fl_ui_emit_rect(l, x + 20.0f + (float)col * cw + 3.0f, y + 20.0f + (float)r * ch + 3.0f,
                                cw - 6.0f, ch - 6.0f, 4.0f,
                                on ? (cur ? c->warn : c->accent) : (cur ? c->card_alt : c->grid));
            }
        }
        break;
    }
    case FL_GEN_PRO_LIFE2: { /* Conway 16x16 toroidal grid */
        float cw = (w - 28.0f) / 16.0f, ch = (h - 28.0f) / 16.0f;
        for (r = 0u; r < 16u; ++r) {
            for (col = 0u; col < 16u; ++col) {
                if ((snap->life_rows[r] >> col) & 1u) {
                    fl_ui_emit_rect(l, x + 14.0f + (float)col * cw, y + 14.0f + (float)r * ch,
                                    cw - 1.0f, ch - 1.0f, 1.5f, c->accent2);
                }
            }
        }
        break;
    }
    case FL_GEN_PRO_BOIDS: { /* Flocking dots */
        for (i = 0u; i < 8u; ++i) {
            fl_ui_emit_circle(l, x + 16.0f + snap->boids_x[i] * (w - 32.0f),
                              y + 16.0f + snap->boids_y[i] * (h - 32.0f), 6.0f,
                              (i & 1u) ? c->accent : c->accent2);
        }
        break;
    }
    case FL_GEN_PRO_LABYRINTH:
    default: { /* Dual 8/16-bit shift register */
        uint32_t nb = (snap->lab_bits >= 2u && snap->lab_bits <= 16u) ? snap->lab_bits : 8u;
        float cw = (w - 36.0f) / (float)nb;
        for (i = 0u; i < nb; ++i) {
            int oa = (snap->lab_reg_a >> i) & 1u;
            int ob = (snap->lab_reg_b >> i) & 1u;
            fl_ui_emit_rect(l, x + 18.0f + (float)i * cw + 2.0f, cy - 30.0f, cw - 4.0f, 24.0f, 4.0f, oa ? c->accent : c->grid);
            fl_ui_emit_rect(l, x + 18.0f + (float)i * cw + 2.0f, cy + 6.0f, cw - 4.0f, 24.0f, 4.0f, ob ? c->warn : c->grid);
        }
        fl_ui_emit_text(l, cx, y + h - 18.0f, 9.0f, FL_UI_ALIGN_CENTER,
                        snap->lab_freeze ? c->warn : c->text_dim,
                        snap->lab_freeze ? "LABYRINTH [FROZEN]" : "LABYRINTH DUAL SR");
        break;
    }
    }
}
