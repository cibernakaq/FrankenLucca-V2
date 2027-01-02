/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* v2.10.0 Extended contextual engine visualizers covering VA/Analog, FM/PM Ops,
 * Wavetable/Additive/Vector, Granular/Slice, Physical/Modal/Drums & Chaos/Neural. */

#include "fl_ui_internal.h"
#include "fl_v2/fl_engines.h"

#include <math.h>
#include <stdio.h>

#define FL_VEE_TAU 6.28318530717958647692f

static void draw_analog_va(const fl_core_t *core, const fl_ui_colors_t *c,
                           fl_ui_cmd_list_t *l, const float m[8], float x, float y, float w, float h)
{
    float sl[256], sr[256], px[64], py[64];
    uint32_t i, n = fl_core_read_scope(core, sl, sr, 256u);
    uint32_t trig = fl_ui_find_zero_crossing(sl, n);
    float mid_y = y + h * 0.50f, amp = h * 0.28f;
    float spread = m[2];

    fl_ui_emit_text(l, x + 14.0f, y + 10.0f, 8.8f, FL_UI_ALIGN_LEFT, c->accent, "ANALOG / VA · SCOPE + UNISON");
    fl_ui_emit_line(l, x + 14.0f, mid_y, x + w - 14.0f, mid_y, 0.9f, c->grid);
    for (i = 0u; i < 64u; ++i) {
        float sv = 0.0f;
        if (n > 0u) {
            uint32_t si = trig + (i * ((n > trig + 1u ? (n - trig) : 1u) - 1u)) / 63u;
            if (si >= n) { si = n - 1u; }
            sv = fl_ui_clampf(sl[si], -1.0f, 1.0f);
        }
        px[i] = x + 14.0f + ((float)i / 63.0f) * (w - 28.0f);
        py[i] = mid_y - sv * amp;
    }
    fl_ui_emit_poly(l, px, py, 64u, 2.3f, c->accent);
    /* Unison detune spread fan */
    for (i = 0u; i < 7u; ++i) {
        float off = ((float)i - 3.0f) * (10.0f + spread * 46.0f);
        float vx = x + w * 0.5f + off;
        fl_ui_emit_line(l, vx, y + h - 38.0f, vx, y + h - 18.0f, (i == 3u) ? 2.6f : 1.6f,
                        (i == 3u) ? c->warn : c->accent2);
    }
    fl_ui_emit_text(l, x + 14.0f, y + h - 22.0f, 7.8f, FL_UI_ALIGN_LEFT, c->text_dim, "UNISON");
}

static void draw_fm_ops(const fl_ui_colors_t *c, fl_ui_cmd_list_t *l,
                        const float m[8], float x, float y, float w, float h)
{
    float cx_m[3], cx_c[3];
    uint32_t i;
    char lbl[8];
    fl_ui_emit_text(l, x + 14.0f, y + 10.0f, 8.8f, FL_UI_ALIGN_LEFT, c->accent, "FM / PM OPERATOR MATRIX");
    for (i = 0u; i < 3u; ++i) {
        cx_m[i] = x + w * (0.22f + 0.28f * (float)i);
        cx_c[i] = x + w * (0.22f + 0.28f * (float)i);
        /* Mod -> Carrier edges */
        fl_ui_emit_line(l, cx_m[i], y + h * 0.34f + 22.0f, cx_c[i], y + h * 0.72f - 22.0f, 2.0f, c->accent2);
        if (i < 2u) {
            fl_ui_emit_line(l, cx_m[i] + 22.0f, y + h * 0.34f, cx_m[i + 1u] - 22.0f, y + h * 0.34f, 1.4f, c->border);
        }
    }
    /* Feedback arc on Op 6/Mod 3 */
    fl_ui_emit_arc(l, cx_m[2] + 24.0f, y + h * 0.34f, 18.0f, -120.0f, 240.0f, 2.0f, c->warn);
    for (i = 0u; i < 3u; ++i) {
        float lvl_m = m[i * 2u], lvl_c = m[i * 2u + 1u];
        fl_ui_emit_rect(l, cx_m[i] - 22.0f, y + h * 0.34f - 22.0f, 44.0f, 44.0f, 6.0f, c->card);
        fl_ui_emit_outline(l, cx_m[i] - 22.0f, y + h * 0.34f - 22.0f, 44.0f, 44.0f, 6.0f, 1.6f, c->accent2);
        fl_ui_emit_rect(l, cx_m[i] - 18.0f, y + h * 0.34f + 18.0f - lvl_m * 36.0f, 36.0f, lvl_m * 36.0f, 3.0f, c->accent2 & 0xFFFFFF55u);
        (void)snprintf(lbl, sizeof(lbl), "M%u", i + 1u);
        fl_ui_emit_text(l, cx_m[i], y + h * 0.34f - 5.0f, 9.5f, FL_UI_ALIGN_CENTER, c->text, lbl);

        fl_ui_emit_rect(l, cx_c[i] - 22.0f, y + h * 0.72f - 22.0f, 44.0f, 44.0f, 6.0f, c->card);
        fl_ui_emit_outline(l, cx_c[i] - 22.0f, y + h * 0.72f - 22.0f, 44.0f, 44.0f, 6.0f, 1.8f, c->accent);
        fl_ui_emit_rect(l, cx_c[i] - 18.0f, y + h * 0.72f + 18.0f - lvl_c * 36.0f, 36.0f, lvl_c * 36.0f, 3.0f, c->accent & 0xFFFFFF55u);
        (void)snprintf(lbl, sizeof(lbl), "C%u", i + 1u);
        fl_ui_emit_text(l, cx_c[i], y + h * 0.72f - 5.0f, 9.5f, FL_UI_ALIGN_CENTER, c->text, lbl);
    }
}

static void draw_granular_slice(const fl_core_t *core, const fl_ui_colors_t *c,
                                fl_ui_cmd_list_t *l, uint32_t engine_id, const float m[8],
                                float x, float y, float w, float h)
{
    uint32_t i;
    if (engine_id == (uint32_t)FL_ENGINE_SLICE || engine_id == (uint32_t)FL_ENGINE_STRETCH_RESYN) {
        float bw = (w - 32.0f) / 16.0f;
        fl_ui_emit_text(l, x + 14.0f, y + 10.0f, 8.8f, FL_UI_ALIGN_LEFT, c->accent,
                        (engine_id == (uint32_t)FL_ENGINE_SLICE) ? "SLICE PRO · 16 CHOPS" : "STFT STRETCH-RESYN");
        for (i = 0u; i < 16u; ++i) {
            float amp = 0.18f + 0.78f * fabsf(sinf((float)i * 1.13f + m[0] * 3.0f));
            float bh = (h - 68.0f) * amp;
            float sx = x + 16.0f + (float)i * bw;
            fl_ui_emit_rect(l, sx + 2.0f, y + h * 0.56f - bh * 0.5f, bw - 4.0f, bh, 2.0f,
                            (i == (uint32_t)(m[1] * 15.0f)) ? c->warn : c->accent2);
            fl_ui_emit_line(l, sx, y + 34.0f, sx, y + h - 24.0f, 0.7f, c->grid);
        }
        fl_ui_emit_text(l, x + w - 14.0f, y + 10.0f, 8.2f, FL_UI_ALIGN_RIGHT, c->accent2, "TIME-LOCK STFT");
    } else {
        float sl[128], sr[128], px[48], py[48];
        uint32_t n = fl_core_read_scope(core, sl, sr, 128u);
        fl_ui_emit_text(l, x + 14.0f, y + 10.0f, 8.8f, FL_UI_ALIGN_LEFT, c->accent2, "GRANULAR CLOUD / PLAYHEAD");
        for (i = 0u; i < 48u; ++i) {
            uint32_t si = (n > 0u) ? ((i * (n - 1u)) / 47u) : 0u;
            float sv = (n > 0u) ? fl_ui_clampf(sl[si], -1.0f, 1.0f) : 0.0f;
            px[i] = x + 16.0f + ((float)i / 47.0f) * (w - 32.0f);
            py[i] = y + h * 0.52f - sv * 38.0f;
        }
        fl_ui_emit_poly(l, px, py, 48u, 1.2f, c->border);
        for (i = 0u; i < 18u; ++i) {
            float u = fmodf(m[0] + (float)i * 0.17f, 1.0f);
            float v = 0.22f + 0.58f * fabsf(sinf((float)i * 2.1f + m[2] * 4.0f));
            float r = 4.0f + 9.0f * (0.3f + 0.7f * m[1]);
            fl_ui_emit_circle(l, x + 24.0f + u * (w - 48.0f), y + 36.0f + v * (h - 68.0f),
                              r, ((i & 1u) ? c->accent : c->accent2) & 0xFFFFFF88u);
        }
    }
}

static void draw_physical_modal(const fl_ui_colors_t *c, fl_ui_cmd_list_t *l,
                                const float m[8], float x, float y, float w, float h)
{
    uint32_t i;
    fl_ui_emit_text(l, x + 14.0f, y + 10.0f, 8.8f, FL_UI_ALIGN_LEFT, c->accent, "PHYSICAL / MODAL RESONATORS");
    fl_ui_emit_line(l, x + 18.0f, y + h - 30.0f, x + w - 18.0f, y + h - 30.0f, 1.2f, c->border);
    for (i = 0u; i < 16u; ++i) {
        float u = (float)i / 15.0f;
        float freq_warp = powf(u, 0.75f + 0.5f * m[1]);
        float px = x + 22.0f + freq_warp * (w - 44.0f);
        float ph = (h - 72.0f) * (1.0f - 0.55f * u) * (0.35f + 0.65f * fabsf(cosf((float)i * 0.9f + m[0] * 3.0f)));
        uint32_t col = (i < 5u) ? c->warn : ((i < 11u) ? c->accent : c->accent2);
        fl_ui_emit_line(l, px, y + h - 30.0f, px, y + h - 30.0f - ph, 3.0f, col);
        fl_ui_emit_circle(l, px, y + h - 30.0f - ph, 4.0f, c->text);
    }
    fl_ui_emit_text(l, x + 14.0f, y + h - 18.0f, 7.8f, FL_UI_ALIGN_LEFT, c->text_dim, "FUNDAMENTAL -> INHARMONIC MODES");
}

static void draw_wavetable_fft(const fl_core_t *core, const fl_ui_colors_t *c,
                               fl_ui_cmd_list_t *l, uint32_t engine_id, const float m[8],
                               float x, float y, float w, float h)
{
    uint32_t k, i;
    if (engine_id == (uint32_t)FL_ENGINE_VECTOR_4P) {
        float cx = x + w * 0.5f, cy = y + h * 0.54f, rx = w * 0.34f, ry = h * 0.34f;
        float vx = cx + (m[0] * 2.0f - 1.0f) * rx, vy = cy - (m[1] * 2.0f - 1.0f) * ry;
        fl_ui_emit_text(l, x + 14.0f, y + 10.0f, 8.8f, FL_UI_ALIGN_LEFT, c->accent, "VECTOR-4P XY PLANE");
        fl_ui_emit_outline(l, cx - rx, cy - ry, rx * 2.0f, ry * 2.0f, 6.0f, 1.2f, c->border);
        fl_ui_emit_line(l, cx - rx, cy, cx + rx, cy, 0.8f, c->grid);
        fl_ui_emit_line(l, cx, cy - ry, cx, cy + ry, 0.8f, c->grid);
        fl_ui_emit_text(l, cx, cy - ry - 12.0f, 8.0f, FL_UI_ALIGN_CENTER, c->accent, "A");
        fl_ui_emit_text(l, cx + rx + 10.0f, cy - 4.0f, 8.0f, FL_UI_ALIGN_LEFT, c->accent2, "B");
        fl_ui_emit_text(l, cx, cy + ry + 4.0f, 8.0f, FL_UI_ALIGN_CENTER, c->warn, "C");
        fl_ui_emit_text(l, cx - rx - 10.0f, cy - 4.0f, 8.0f, FL_UI_ALIGN_RIGHT, c->text, "D");
        fl_ui_emit_circle(l, vx, vy, 8.0f, c->warn);
        return;
    }
    if (engine_id == (uint32_t)FL_ENGINE_ADD512 || engine_id == (uint32_t)FL_ENGINE_ADD64) {
        float bw = (w - 32.0f) / 24.0f;
        fl_ui_emit_text(l, x + 14.0f, y + 10.0f, 8.8f, FL_UI_ALIGN_LEFT, c->accent, "ADDITIVE PARTIALS 1..24");
        for (i = 0u; i < 24u; ++i) {
            float amp = (1.0f / (1.0f + 0.28f * (float)i)) * (0.4f + 0.6f * fabsf(sinf((float)i * 0.55f + m[0] * 3.0f)));
            float bh = amp * (h - 56.0f);
            fl_ui_emit_rect(l, x + 16.0f + (float)i * bw + 1.0f, y + h - 22.0f - bh, bw - 2.0f, bh, 1.5f,
                            (i < 8u) ? c->accent : c->accent2);
        }
        return;
    }
    {
        float sl[256], sr[256], b[16];
        uint32_t n = fl_core_read_scope(core, sl, sr, 256u);
        fl_ui_fft256_log_bands(sl, sr, n, b, 16u);
        fl_ui_emit_text(l, x + 14.0f, y + 10.0f, 8.8f, FL_UI_ALIGN_LEFT, c->accent, "WAVETABLE / SPECTRAL 3D");
        for (k = 0u; k < 6u; ++k) {
            float px[48], py[48];
            float depth = (float)k / 5.0f;
            float oy = y + 52.0f + depth * (h - 82.0f);
            for (i = 0u; i < 48u; ++i) {
                float t = (float)i / 47.0f;
                float bi = b[(i / 3u) & 15u];
                float wv = (0.35f + 0.65f * bi) * sinf(t * FL_VEE_TAU * (1.0f + depth * 2.0f) + m[1] * 3.0f)
                         + 0.35f * m[2] * sinf(t * FL_VEE_TAU * 3.0f + depth * 4.0f);
                px[i] = x + 16.0f + t * (w - 48.0f) + depth * 18.0f;
                py[i] = oy - wv * (12.0f + 12.0f * m[0]);
            }
            fl_ui_emit_poly(l, px, py, 48u, 1.8f, (k == 5u) ? c->accent : ((k & 1u) ? c->accent2 : c->border));
        }
    }
}

static void draw_chaos_neural(const fl_core_t *core, const fl_ui_colors_t *c,
                              fl_ui_cmd_list_t *l, const float m[8], float x, float y, float w, float h)
{
    float px[64], py[64], lx = 0.5f, ly = 0.5f, conf = 0.0f;
    uint32_t i;
    (void)fl_core_get_npu_latent(core, &lx, &ly, &conf);
    lx = fl_ui_clampf(lx, 0.0f, 1.0f);
    ly = fl_ui_clampf(ly, 0.0f, 1.0f);
    conf = fl_ui_clampf(conf, 0.0f, 1.0f);
    fl_ui_emit_text(l, x + 14.0f, y + 10.0f, 8.8f, FL_UI_ALIGN_LEFT, c->accent2, "ATTRACTOR / MODULAR / NPU");
    for (i = 0u; i < 64u; ++i) {
        float t = ((float)i / 63.0f) * FL_VEE_TAU * 2.0f;
        float r = (0.4f + 0.6f * cosf(t * 0.5f + m[0] * 2.0f));
        px[i] = x + w * 0.5f + sinf(t * (1.5f + m[1])) * (w * 0.34f) * r;
        py[i] = y + h * 0.54f + cosf(t * 1.0f + m[2]) * (h * 0.30f);
    }
    fl_ui_emit_poly(l, px, py, 64u, 2.0f, c->accent2);
    fl_ui_emit_circle(l, x + 28.0f + lx * (w - 56.0f), y + 34.0f + (1.0f - ly) * (h - 62.0f),
                      6.5f, conf > 0.01f ? c->warn : c->accent);
}

void fl_ui_vis_draw_engine_ext(const fl_core_t *core, const fl_ui_colors_t *c,
                               fl_ui_cmd_list_t *l, uint32_t engine_id,
                               const float m[8], float x, float y, float w, float h)
{
    switch ((fl_engine_index_t)engine_id) {
    case FL_ENGINE_POLYBLEP: case FL_ENGINE_VAPRO: case FL_ENGINE_ACID_303:
    case FL_ENGINE_PROPHET_R4: case FL_ENGINE_BS2: case FL_ENGINE_SUPERSAW_7:
    case FL_ENGINE_SID8580: case FL_ENGINE_STRING_BBD: case FL_ENGINE_CHORD_MEM:
    case FL_ENGINE_NOISE_PRO:
        draw_analog_va(core, c, l, m, x, y, w, h);
        break;
    case FL_ENGINE_HYPER8: case FL_ENGINE_FM6_DX: case FL_ENGINE_TZFM_LPG:
    case FL_ENGINE_PHASE_DIST: case FL_ENGINE_MI_WARPS:
        draw_fm_ops(c, l, m, x, y, w, h);
        break;
    case FL_ENGINE_SEEDS: case FL_ENGINE_GRNSM: case FL_ENGINE_MOSAIC:
    case FL_ENGINE_GLISSON: case FL_ENGINE_TEXTURA: case FL_ENGINE_MI_BEADS:
    case FL_ENGINE_STRETCH_RESYN: case FL_ENGINE_SLICE: case FL_ENGINE_ROMPLER_SF:
    case FL_ENGINE_TAPETRON:
        draw_granular_slice(core, c, l, engine_id, m, x, y, w, h);
        break;
    case FL_ENGINE_PIANO_PM: case FL_ENGINE_PLATE_2D: case FL_ENGINE_WIND_BOW:
    case FL_ENGINE_BRASS_LIP: case FL_ENGINE_WGUIDE_K: case FL_ENGINE_MODAL_BAR:
    case FL_ENGINE_MEMBRANE_DR: case FL_ENGINE_SYMP_SITAR: case FL_ENGINE_COLLIDE_NL:
    case FL_ENGINE_PHISEM: case FL_ENGINE_MI_RINGS: case FL_ENGINE_MI_ELEMENTS:
    case FL_ENGINE_DRUM_SYN: case FL_ENGINE_X0X_KIT:
        draw_physical_modal(c, l, m, x, y, w, h);
        break;
    case FL_ENGINE_VITALIS: case FL_ENGINE_VECTOR_4P: case FL_ENGINE_ADD512:
    case FL_ENGINE_ADD64: case FL_ENGINE_SPECTRA_SMS: case FL_ENGINE_PHASE_VOC:
    case FL_ENGINE_WAVELET: case FL_ENGINE_WASSERSTEIN: case FL_ENGINE_CHEBYSHEV:
    case FL_ENGINE_TERRAIN_2D: case FL_ENGINE_SCANNED: case FL_ENGINE_MI_BRAIDS:
    case FL_ENGINE_MI_PLAITS:
        draw_wavetable_fft(core, c, l, engine_id, m, x, y, w, h);
        break;
    default:
        draw_chaos_neural(core, c, l, m, x, y, w, h);
        break;
    }
}
