/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* MODERN 2.0 contextual synth engine visualizers & FX micro-loop ring (zero globals). */

#include "fl_ui_internal.h"
#include "fl_v2/fl_engines.h"

#include <math.h>
#include <stdio.h>

#define FL_VE_TAU 6.28318530717958647692f

void fl_ui_vis_draw_engine_canvas(const fl_core_t *core, const fl_ui_colors_t *c,
                                  fl_ui_cmd_list_t *l, uint32_t engine_id,
                                  float x, float y, float w, float h)
{
    float m[8];
    uint32_t i, k;
    for (i = 0u; i < 8u; ++i) {
        m[i] = fl_ui_clampf(fl_core_get_param(core, (fl_param_id_t)(FL_PARAM_MACRO_0 + i)), 0.0f, 1.0f);
    }

    fl_ui_emit_rect(l, x, y, w, h, 8.0f, c->bg);
    fl_ui_emit_outline(l, x, y, w, h, 8.0f, 1.2f, c->border);

    if (engine_id == (uint32_t)FL_ENGINE_WSEQ) {
        /* WSEQ 2.0: 5-lane polymetric WaveSeq strip */
        static const char *const k_ln[5] = { "WAVE", "TIME", "PTCH", "SHAP", "PROB" };
        for (k = 0u; k < 5u; ++k) {
            float ry = y + 14.0f + (float)k * ((h - 28.0f) / 5.0f);
            float rh = (h - 38.0f) / 5.0f;
            fl_ui_emit_text(l, x + 8.0f, ry + rh * 0.25f, 8.5f, FL_UI_ALIGN_LEFT, c->accent2, k_ln[k]);
            for (i = 0u; i < 16u; ++i) {
                float cx = x + 52.0f + (float)i * ((w - 64.0f) / 16.0f);
                float cw = ((w - 64.0f) / 16.0f) - 2.0f;
                float lvl = 0.25f + 0.7f * fabsf(sinf((float)(i * 2u + k) * 0.7f + m[k] * 4.0f));
                uint32_t col = (k == 0u) ? c->accent : ((k == 2u) ? c->warn : c->accent2);
                fl_ui_emit_rect(l, cx, ry + rh * (1.0f - lvl), cw, rh * lvl, 2.0f, col);
            }
        }
    } else if (engine_id == (uint32_t)FL_ENGINE_DRAWBAR_R) {
        /* TONEWHEEL B3: 9 drawbars */
        static const char *const k_b[9] = { "16", "5+", "8", "4", "2+", "2", "1+", "1-", "1" };
        float bw = (w - 36.0f) / 9.0f;
        for (i = 0u; i < 9u; ++i) {
            float lvl = 0.15f + 0.85f * m[i < 8u ? i : 7u];
            float bx = x + 18.0f + (float)i * bw;
            float bh = (h - 46.0f) * lvl;
            fl_ui_emit_rect(l, bx + 4.0f, y + h - 26.0f - bh, bw - 8.0f, bh, 3.0f,
                            (i < 3u) ? c->warn : ((i < 6u) ? c->accent : c->accent2));
            fl_ui_emit_text(l, bx + bw * 0.5f, y + h - 18.0f, 8.5f, FL_UI_ALIGN_CENTER, c->text_dim, k_b[i]);
        }
    } else if (engine_id == (uint32_t)FL_ENGINE_LABYRINTH) {
        /* LABYRINTH: East/West Parallel Wavefolder <-> SVF + Dual 8-bit LED registers */
        float bx = x + 18.0f, bw = w * 0.44f;
        float px[48], py[48];
        for (i = 0u; i < 48u; ++i) {
            float t = (float)i / 47.0f;
            float sig = sinf(t * FL_VE_TAU * 2.0f) * (1.0f + m[0] * 3.5f) + (m[1] - 0.5f);
            float folded = sinf(sig * 1.4f);
            px[i] = bx + t * bw;
            py[i] = y + h * 0.42f - folded * h * 0.28f;
        }
        fl_ui_emit_poly(l, px, py, 48u, 2.2f, c->warn);
        fl_ui_emit_text(l, bx, y + 10.0f, 9.0f, FL_UI_ALIGN_LEFT, c->warn, "WEST FOLD");
        /* Right half: Dual 8-bit shift registers */
        for (k = 0u; k < 2u; ++k) {
            float ry = y + h * 0.28f + (float)k * 36.0f;
            for (i = 0u; i < 8u; ++i) {
                float lx = x + w * 0.54f + (float)i * ((w * 0.40f) / 8.0f);
                int on = (((uint32_t)(m[6] * 255.0f) + k * 0x5Au) >> i) & 1u;
                fl_ui_emit_rect(l, lx, ry, 18.0f, 18.0f, 4.0f, on ? (k ? c->accent2 : c->accent) : c->grid);
            }
        }
        fl_ui_emit_text(l, x + w * 0.54f, y + h - 22.0f, 8.5f, FL_UI_ALIGN_LEFT, c->text_dim, "DUAL 8-BIT SR (CORRUPT/FREEZE)");
    } else if (engine_id == (uint32_t)FL_ENGINE_VOXPRO || engine_id == (uint32_t)FL_ENGINE_LYRIC_VOX) {
        /* VOX PRO: F1-F5 formant resonance curve */
        float px[64], py[64];
        float f_pk[5] = { 0.14f, 0.30f + 0.18f * m[1], 0.56f, 0.72f, 0.86f };
        for (i = 0u; i < 64u; ++i) {
            float u = (float)i / 63.0f;
            float env = 0.0f;
            for (k = 0u; k < 5u; ++k) {
                float d = (u - f_pk[k]) * 10.0f;
                env += (1.0f - 0.14f * (float)k) * expf(-d * d);
            }
            if (env > 1.2f) { env = 1.2f; }
            px[i] = x + 14.0f + u * (w - 28.0f);
            py[i] = y + h - 22.0f - env * (h - 46.0f) * 0.78f;
        }
        fl_ui_emit_poly(l, px, py, 64u, 2.3f, c->accent2);
        fl_ui_emit_text(l, x + 14.0f, y + 10.0f, 9.0f, FL_UI_ALIGN_LEFT, c->accent, "FORMANT F1-F5 ENVELOPE");
    } else {
        /* Default flagship 3D wavetable mountain (VITALIS / TIDAL-DS / WAVE / VA) */
        for (k = 0u; k < 6u; ++k) {
            float px[48], py[48];
            float depth = (float)k / 5.0f;
            float oy = y + 46.0f + depth * (h - 76.0f);
            for (i = 0u; i < 48u; ++i) {
                float t = (float)i / 47.0f;
                float wv = sinf(t * FL_VE_TAU * (1.0f + depth * 2.0f) + m[1] * 3.0f)
                         + 0.45f * m[2] * sinf(t * FL_VE_TAU * 3.0f + depth * 4.0f);
                px[i] = x + 16.0f + t * (w - 48.0f) + depth * 18.0f;
                py[i] = oy - wv * (12.0f + 10.0f * m[0]);
            }
            fl_ui_emit_poly(l, px, py, 48u, 1.8f, (k == 5u) ? c->accent : ((k & 1u) ? c->accent2 : c->border));
        }
    }
}

void fl_ui_vis_draw_microloop_ring(const fl_ui_colors_t *c, fl_ui_cmd_list_t *l,
                                   float cx, float cy, float r, float phase01, float dub01)
{
    fl_ui_emit_circle(l, cx, cy, r, c->bg);
    fl_ui_emit_arc(l, cx, cy, r, -90.0f, 360.0f, 2.0f, c->grid);
    fl_ui_emit_arc(l, cx, cy, r, -90.0f, 360.0f * fl_ui_clampf(dub01, 0.05f, 1.0f), 4.0f, c->accent2);
    {
        float ang = (phase01 * FL_VE_TAU) - 1.5707963f;
        fl_ui_emit_line(l, cx, cy, cx + cosf(ang) * r, cy + sinf(ang) * r, 2.4f, c->warn);
    }
    fl_ui_emit_text(l, cx, cy + r + 8.0f, 8.5f, FL_UI_ALIGN_CENTER, c->text_dim, "MICRO-LOOP");
}
