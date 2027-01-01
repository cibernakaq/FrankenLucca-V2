/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Wave INT-3 Signal-Flow 9x22 Subpage Renderers for libs/fl_ui_core:
 *   0 HOME:   HOME | MIXER | PARTS
 *   1 EDIT:   OSC  | DUAL-CTX | VOICE
 *   2 FLT:    DUAL-ZDF | DRAW-EQ
 *   3 ENV:    ADSR | MSEG-16 | SLOPE
 *   4 MOD:    SMAT 40 | LFO 1-2
 *   5 FX:     INS 1-3 | SENDS+VOC | MASTER
 *   6 SEQ:    SEQ 1024 | ARP | WORK/FORM
 *   7 PRST:   PRESETS (9 real families) | WAYPNTS
 *   8 SYS:    SYS | TUNING */

#include "fl_ui_internal.h"
#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_fx.h"
#include "fl_v2/fl_presets.h"

#include <math.h>
#include <stdio.h>

#ifndef FL_UI_PI
#define FL_UI_PI 3.14159265358979323846f
#endif

static const char *const k_sub_0[3] = { "HOME", "MIXER", "PARTS" };
static const char *const k_sub_1[3] = { "OSC", "DUAL", "VOICE" };
static const char *const k_sub_2[2] = { "ZDF 1-2", "DRAW-EQ" };
static const char *const k_sub_3[3] = { "ADSR", "MSEG-16", "SLOPE" };
static const char *const k_sub_4[2] = { "SMAT 40", "LFO 1-2" };
static const char *const k_sub_5[3] = { "INS 1-3", "SENDS", "MASTER" };
static const char *const k_sub_6[3] = { "SEQ 1024", "ARP", "WORK" };
static const char *const k_sub_7[2] = { "PRESETS", "WAYPNTS" };
static const char *const k_sub_8[2] = { "SYS", "TUNING" };

void fl_ui_draw_subpage_pills(fl_ui_t *ui, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t cnt = fl_ui_subpage_count(ui->active_page);
    uint32_t cur = fl_ui_get_subpage(ui);
    const char *const *names = NULL;
    uint32_t i;
    if (cnt <= 1u) { return; }
    switch (ui->active_page) {
    case FL_UI_PAGE_HOME:    names = k_sub_0; break;
    case FL_UI_PAGE_EDIT:    names = k_sub_1; break;
    case FL_UI_PAGE_FLT:     names = k_sub_2; break;
    case FL_UI_PAGE_ENV:     names = k_sub_3; break;
    case FL_UI_PAGE_MOD:     names = k_sub_4; break;
    case FL_UI_PAGE_FX:      names = k_sub_5; break;
    case FL_UI_PAGE_SEQ:     names = k_sub_6; break;
    case FL_UI_PAGE_PRESETS: names = k_sub_7; break;
    case FL_UI_PAGE_SYS:     names = k_sub_8; break;
    default: return;
    }
    for (i = 0u; i < cnt; ++i) {
        float w = (cnt == 2u) ? 128.0f : 84.0f;
        float gap = (cnt == 2u) ? 8.0f : 6.0f;
        float px = 678.0f + (float)i * (w + gap);
        int act = (i == cur);
        fl_ui_emit_rect(l, px, 106.0f, w, 19.0f, 4.0f, act ? c->accent : c->card_alt);
        if (!act) { fl_ui_emit_outline(l, px, 106.0f, w, 19.0f, 4.0f, 1.0f, c->border); }
        fl_ui_emit_text(l, px + w * 0.5f, 110.5f, 8.2f, FL_UI_ALIGN_CENTER,
                        act ? c->bg : c->text_dim, names[i]);
        fl_ui_add_hit(ui, px, 104.0f, w, 23.0f, FL_HIT_SUBPAGE, (uint16_t)i, 0u);
    }
}

static void draw_card_frame(const fl_ui_colors_t *c, fl_ui_cmd_list_t *l,
                            const char *title, const char *badge)
{
    fl_ui_emit_rect(l, 12.0f, 160.0f, 936.0f, 384.0f, 8.0f, c->card);
    fl_ui_emit_outline(l, 12.0f, 160.0f, 936.0f, 384.0f, 8.0f, 1.0f, c->border);
    fl_ui_emit_text(l, 32.0f, 178.0f, 12.5f, FL_UI_ALIGN_LEFT, c->accent, title);
    if (badge != NULL) {
        fl_ui_emit_text(l, 928.0f, 180.0f, 10.0f, FL_UI_ALIGN_RIGHT, c->text_dim, badge);
    }
    fl_ui_emit_line(l, 32.0f, 204.0f, 928.0f, 204.0f, 1.0f, c->grid);
}

static void render_mixer_sub(fl_ui_t *ui, const fl_core_t *core,
                             const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t t, sb;
    uint32_t at = fl_core_get_active_track(core);
    char buf[24];
    for (t = 0u; t < 8u; ++t) {
        fl_track_telemetry_t tt;
        float x = 12.0f + (float)t * 118.0f;
        float pl, pr;
        int act = (t == at);
        fl_core_get_track_telemetry(core, t, &tt);
        fl_ui_emit_rect(l, x, 160.0f, 110.0f, 384.0f, 7.0f, act ? c->card_alt : c->card);
        fl_ui_emit_outline(l, x, 160.0f, 110.0f, 384.0f, 7.0f, act ? 2.0f : 1.0f,
                           act ? c->accent : c->border);
        (void)snprintf(buf, sizeof(buf), "T%u", t + 1u);
        fl_ui_emit_text(l, x + 55.0f, 174.0f, 12.0f, FL_UI_ALIGN_CENTER,
                        act ? c->accent : c->text, buf);
        pl = fl_ui_clampf(tt.peak_l, 0.0f, 1.0f);
        pr = fl_ui_clampf(tt.peak_r, 0.0f, 1.0f);
        fl_ui_emit_rect(l, x + 36.0f, 206.0f, 16.0f, 200.0f, 3.0f, c->grid);
        fl_ui_emit_rect(l, x + 36.0f, 406.0f - 200.0f * pl, 16.0f, 200.0f * pl, 3.0f, c->accent);
        fl_ui_emit_rect(l, x + 58.0f, 206.0f, 16.0f, 200.0f, 3.0f, c->grid);
        fl_ui_emit_rect(l, x + 58.0f, 406.0f - 200.0f * pr, 16.0f, 200.0f * pr, 3.0f, c->accent2);
        for (sb = 0u; sb < 3u; ++sb) {
            float sv = fl_core_get_track_send(core, t, sb);
            float sy = 424.0f + (float)sb * 26.0f;
            (void)snprintf(buf, sizeof(buf), "S%u", sb + 1u);
            fl_ui_emit_text(l, x + 12.0f, sy + 2.0f, 8.5f, FL_UI_ALIGN_LEFT, c->text_dim, buf);
            fl_ui_emit_rect(l, x + 34.0f, sy + 3.0f, 64.0f, 9.0f, 2.5f, c->grid);
            fl_ui_emit_rect(l, x + 34.0f, sy + 3.0f, 64.0f * sv, 9.0f, 2.5f, c->accent2);
        }
        fl_ui_emit_rect(l, x + 14.0f, 506.0f, 82.0f, 26.0f, 4.0f,
                        tt.muted ? c->danger : (tt.enabled ? c->accent : c->grid));
        fl_ui_emit_text(l, x + 55.0f, 514.0f, 9.5f, FL_UI_ALIGN_CENTER,
                        tt.enabled ? c->bg : c->text_dim, tt.muted ? "MUTED" : (tt.enabled ? "ON" : "OFF"));
        fl_ui_add_hit(ui, x, 160.0f, 110.0f, 384.0f, FL_HIT_TRACK, (uint16_t)t, 0u);
    }
}

static void render_parts_sub(const fl_core_t *core, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    static const char *const k_pm[4] = { "MONO CH", "LAYER ALL", "SPLIT KEY", "ROUND-ROBIN" };
    fl_parts_mode_t pm = fl_core_parts_get_mode(core);
    uint8_t sp = fl_core_parts_get_split_note(core);
    uint32_t i;
    char buf[64];
    draw_card_frame(c, l, "PARTS PLAY ALLOCATION", "T1..T8 KEYBOARD ROUTING");
    for (i = 0u; i < 4u; ++i) {
        float bx = 32.0f + (float)i * 224.0f;
        int act = ((uint32_t)pm == i);
        fl_ui_emit_rect(l, bx, 224.0f, 206.0f, 74.0f, 7.0f, act ? c->accent : c->card_alt);
        fl_ui_emit_outline(l, bx, 224.0f, 206.0f, 74.0f, 7.0f, 1.5f, act ? c->accent : c->border);
        fl_ui_emit_text(l, bx + 103.0f, 252.0f, 13.0f, FL_UI_ALIGN_CENTER, act ? c->bg : c->text, k_pm[i]);
    }
    (void)snprintf(buf, sizeof(buf), "SPLIT POINT: MIDI #%u  |  T1: 0..%u  |  T2..T8: %u..127",
                   (unsigned)sp, (unsigned)(sp > 0u ? sp - 1u : 0u), (unsigned)sp);
    fl_ui_emit_text(l, 32.0f, 340.0f, 12.0f, FL_UI_ALIGN_LEFT, c->accent2, buf);
    fl_ui_emit_rect(l, 32.0f, 384.0f, 896.0f, 52.0f, 6.0f, c->bg);
    fl_ui_emit_rect(l, 32.0f, 384.0f, 896.0f * ((float)sp / 127.0f), 52.0f, 6.0f, c->accent);
    fl_ui_emit_rect(l, 32.0f + 896.0f * ((float)sp / 127.0f), 384.0f,
                    896.0f * (1.0f - (float)sp / 127.0f), 52.0f, 6.0f, c->accent2);
}

static void render_dual_sub(const fl_core_t *core, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t ea = (uint32_t)fl_core_get_param(core, FL_PARAM_ENGINE_ID);
    uint32_t eb = (uint32_t)fl_core_get_param(core, FL_PARAM_ENGINE_B_ID);
    float morph = fl_ui_clampf(fl_core_get_param(core, FL_PARAM_ENGINE_MORPH), 0.0f, 1.0f);
    float px[48], py_a[48], py_b[48];
    uint32_t i;
    char buf[64];
    draw_card_frame(c, l, "DUAL-CTX ENGINE MORPH", "EQUAL-POWER COS/SIN CROSSFADE");
    /* Layer A and Layer B header boxes */
    fl_ui_emit_rect(l, 32.0f, 224.0f, 360.0f, 68.0f, 6.0f, c->card_alt);
    fl_ui_emit_outline(l, 32.0f, 224.0f, 360.0f, 68.0f, 6.0f, 1.5f, c->accent);
    fl_ui_emit_text(l, 48.0f, 236.0f, 9.5f, FL_UI_ALIGN_LEFT, c->accent, "LAYER A");
    fl_ui_emit_text(l, 48.0f, 256.0f, 15.0f, FL_UI_ALIGN_LEFT, c->text, fl_core_engine_name(core, ea));
    fl_ui_emit_rect(l, 568.0f, 224.0f, 360.0f, 68.0f, 6.0f, c->card_alt);
    fl_ui_emit_outline(l, 568.0f, 224.0f, 360.0f, 68.0f, 6.0f, 1.5f, c->accent2);
    fl_ui_emit_text(l, 584.0f, 236.0f, 9.5f, FL_UI_ALIGN_LEFT, c->accent2, "LAYER B");
    fl_ui_emit_text(l, 584.0f, 256.0f, 15.0f, FL_UI_ALIGN_LEFT, c->text, fl_core_engine_name(core, eb));
    (void)snprintf(buf, sizeof(buf), "MORPH: %d%%", (int)(morph * 100.0f + 0.5f));
    fl_ui_emit_text(l, 480.0f, 250.0f, 13.5f, FL_UI_ALIGN_CENTER, c->warn, buf);
    /* Equal-power curve plot */
    fl_ui_emit_rect(l, 32.0f, 314.0f, 896.0f, 198.0f, 6.0f, c->bg);
    fl_ui_emit_outline(l, 32.0f, 314.0f, 896.0f, 198.0f, 6.0f, 1.0f, c->border);
    for (i = 0u; i < 48u; ++i) {
        float t = (float)i / 47.0f;
        px[i] = 48.0f + t * 864.0f;
        py_a[i] = 496.0f - 160.0f * cosf(t * FL_UI_PI * 0.5f);
        py_b[i] = 496.0f - 160.0f * sinf(t * FL_UI_PI * 0.5f);
    }
    fl_ui_emit_poly(l, px, py_a, 48u, 2.5f, c->accent);
    fl_ui_emit_poly(l, px, py_b, 48u, 2.5f, c->accent2);
    {
        float mx = 48.0f + morph * 864.0f;
        fl_ui_emit_line(l, mx, 320.0f, mx, 506.0f, 2.0f, c->warn);
        fl_ui_emit_circle(l, mx, 496.0f - 160.0f * cosf(morph * FL_UI_PI * 0.5f), 6.0f, c->accent);
        fl_ui_emit_circle(l, mx, 496.0f - 160.0f * sinf(morph * FL_UI_PI * 0.5f), 6.0f, c->accent2);
    }
}

static void render_voice_sub(const fl_core_t *core, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t av = fl_core_active_voices(core);
    float porta = fl_ui_clampf(fl_core_get_param(core, FL_PARAM_PORTAMENTO_MS), 0.0f, 2000.0f);
    float flav = fl_ui_clampf(fl_core_get_param(core, FL_PARAM_VOICE_FLAVOUR), 0.0f, 1.0f);
    uint32_t i;
    char buf[64];
    draw_card_frame(c, l, "VOICE ALLOCATOR & MPE POLYPHONY", "32 VOICES · CLICK-FREE 3ms STEAL");
    for (i = 0u; i < 32u; ++i) {
        uint32_t col = i % 8u, row = i / 8u;
        float bx = 32.0f + (float)col * 112.0f;
        float by = 228.0f + (float)row * 44.0f;
        int on = (i < av);
        fl_ui_emit_rect(l, bx, by, 102.0f, 34.0f, 4.0f, on ? c->accent : c->bg);
        fl_ui_emit_outline(l, bx, by, 102.0f, 34.0f, 4.0f, 1.0f, on ? c->accent : c->border);
        (void)snprintf(buf, sizeof(buf), "V%02u", i + 1u);
        fl_ui_emit_text(l, bx + 51.0f, by + 11.0f, 10.0f, FL_UI_ALIGN_CENTER,
                        on ? c->bg : c->text_dim, buf);
    }
    (void)snprintf(buf, sizeof(buf), "PORTAMENTO: %.0f ms", (double)porta);
    fl_ui_emit_text(l, 32.0f, 424.0f, 11.0f, FL_UI_ALIGN_LEFT, c->text, buf);
    fl_ui_emit_rect(l, 32.0f, 446.0f, 420.0f, 18.0f, 4.0f, c->bg);
    fl_ui_emit_rect(l, 32.0f, 446.0f, 420.0f * (porta / 2000.0f), 18.0f, 4.0f, c->accent);
    (void)snprintf(buf, sizeof(buf), "VOICE FLAVOUR (ANALOG DRIFT): %d%%", (int)(flav * 100.0f + 0.5f));
    fl_ui_emit_text(l, 508.0f, 424.0f, 11.0f, FL_UI_ALIGN_LEFT, c->text, buf);
    fl_ui_emit_rect(l, 508.0f, 446.0f, 420.0f, 18.0f, 4.0f, c->bg);
    fl_ui_emit_rect(l, 508.0f, 446.0f, 420.0f * flav, 18.0f, 4.0f, c->accent2);
    fl_ui_emit_text(l, 32.0f, 492.0f, 10.0f, FL_UI_ALIGN_LEFT, c->text_dim,
                    "MPE Expressive Routing: Per-Note Pitch Bend, Channel/Poly Aftertouch, CC74 Slide.");
}

static void render_draweq_sub(const fl_core_t *core, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    static const char *const k_bname[4] = { "LOW SHELF", "LOW-MID", "HIGH-MID", "HIGH SHELF" };
    float cut = fl_core_get_param(core, FL_PARAM_FILTER_CUTOFF);
    float res = fl_core_get_param(core, FL_PARAM_FILTER_RESO);
    float drv = fl_core_get_param(core, FL_PARAM_FILTER_DRIVE);
    float px[64], py[64];
    float gains[4];
    uint32_t i;
    char buf[80];
    gains[0] = (drv - 1.0f) * 0.45f;
    gains[1] = (res - 0.35f) * 0.55f;
    gains[2] = ((cut > 1500.0f) ? 0.25f : -0.20f);
    gains[3] = ((cut > 4000.0f) ? 0.35f : -0.15f);
    (void)snprintf(buf, sizeof(buf), "CUT %.0f Hz · RES %d%% · DRV %.2fx",
                   (double)cut, (int)(res * 100.0f), (double)drv);
    draw_card_frame(c, l, "4-BAND PARAMETRIC DRAW-EQ & TONE", buf);
    fl_ui_emit_rect(l, 32.0f, 222.0f, 896.0f, 200.0f, 6.0f, c->bg);
    fl_ui_emit_outline(l, 32.0f, 222.0f, 896.0f, 200.0f, 6.0f, 1.0f, c->border);
    fl_ui_emit_line(l, 32.0f, 322.0f, 928.0f, 322.0f, 1.0f, c->grid);
    for (i = 0u; i < 64u; ++i) {
        float t = (float)i / 63.0f;
        float g = gains[0] * expf(-(t - 0.10f) * (t - 0.10f) * 28.0f)
                + gains[1] * expf(-(t - 0.36f) * (t - 0.36f) * 32.0f)
                + gains[2] * expf(-(t - 0.64f) * (t - 0.64f) * 32.0f)
                + gains[3] * expf(-(t - 0.90f) * (t - 0.90f) * 28.0f);
        px[i] = 44.0f + t * 872.0f;
        py[i] = fl_ui_clampf(322.0f - g * 92.0f, 234.0f, 410.0f);
    }
    fl_ui_emit_poly(l, px, py, 64u, 2.5f, c->accent);
    for (i = 0u; i < 4u; ++i) {
        float bx = 32.0f + (float)i * 228.0f;
        float g01 = fl_ui_clampf(0.5f + gains[i] * 0.6f, 0.0f, 1.0f);
        fl_ui_emit_rect(l, bx, 438.0f, 212.0f, 82.0f, 6.0f, c->card_alt);
        fl_ui_emit_outline(l, bx, 438.0f, 212.0f, 82.0f, 6.0f, 1.0f, c->border);
        fl_ui_emit_text(l, bx + 12.0f, 452.0f, 10.0f, FL_UI_ALIGN_LEFT, c->accent2, k_bname[i]);
        fl_ui_emit_rect(l, bx + 12.0f, 480.0f, 188.0f, 14.0f, 3.0f, c->grid);
        fl_ui_emit_rect(l, bx + 12.0f, 480.0f, 188.0f * g01, 14.0f, 3.0f, c->accent);
    }
}

static void render_mseg_sub(const fl_core_t *core, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    float atk = fl_ui_clampf(fl_core_get_param(core, FL_PARAM_ENV_ATTACK_MS), 1.0f, 4000.0f);
    float dec = fl_ui_clampf(fl_core_get_param(core, FL_PARAM_ENV_DECAY_MS), 1.0f, 4000.0f);
    float sus = fl_ui_clampf(fl_core_get_param(core, FL_PARAM_ENV_SUSTAIN), 0.0f, 1.0f);
    float rel = fl_ui_clampf(fl_core_get_param(core, FL_PARAM_ENV_RELEASE_MS), 1.0f, 4000.0f);
    float px[16], py[16];
    float x0 = 48.0f, y0 = 468.0f, w = 864.0f, h = 216.0f;
    float ta = atk / (atk + dec + rel + 400.0f);
    float td = dec / (atk + dec + rel + 400.0f);
    float tr = rel / (atk + dec + rel + 400.0f);
    float ts = fl_ui_clampf(1.0f - (ta + td + tr), 0.12f, 0.50f);
    uint32_t i;
    char buf[80];
    (void)snprintf(buf, sizeof(buf), "A %.0fms · D %.0fms · S %d%% · R %.0fms",
                   (double)atk, (double)dec, (int)(sus * 100.0f), (double)rel);
    draw_card_frame(c, l, "MSEG-16 MULTI-SEGMENT ENVELOPE", buf);
    fl_ui_emit_rect(l, 32.0f, 224.0f, 896.0f, 268.0f, 6.0f, c->bg);
    fl_ui_emit_outline(l, 32.0f, 224.0f, 896.0f, 268.0f, 6.0f, 1.0f, c->border);
    for (i = 0u; i < 16u; ++i) {
        float u = (float)i / 15.0f;
        float lvl = 0.0f;
        if (u < ta) {
            lvl = powf(u / (ta > 0.01f ? ta : 0.01f), 0.7f);
        } else if (u < ta + td) {
            float k = (u - ta) / (td > 0.01f ? td : 0.01f);
            lvl = 1.0f - (1.0f - sus) * k;
        } else if (u < ta + td + ts) {
            lvl = sus;
        } else {
            float k = (u - (ta + td + ts)) / (tr > 0.01f ? tr : 0.01f);
            lvl = sus * (1.0f - fl_ui_clampf(k, 0.0f, 1.0f));
        }
        px[i] = x0 + u * w;
        py[i] = y0 - fl_ui_clampf(lvl, 0.0f, 1.0f) * h;
    }
    fl_ui_emit_poly(l, px, py, 16u, 2.5f, c->accent);
    for (i = 0u; i < 16u; ++i) {
        fl_ui_emit_circle(l, px[i], py[i], 4.5f, (i == 0u || i == 15u) ? c->warn : c->accent2);
    }
    fl_ui_emit_text(l, 36.0f, 506.0f, 10.0f, FL_UI_ALIGN_LEFT, c->text_dim,
                    "16-node breakpoint envelope · Exponential curves · BPM Sync via E1-E8.");
}

static void render_slope_sub(const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    static const char *const k_ph[4] = { "0°", "90°", "180°", "270°" };
    float px[64], py[64];
    uint32_t k, i;
    draw_card_frame(c, l, "QUADRATURE SLOPE GENERATOR (4-PHASE)", "SMAT SOURCE #14 SLOPE");
    fl_ui_emit_rect(l, 32.0f, 224.0f, 896.0f, 260.0f, 6.0f, c->bg);
    fl_ui_emit_outline(l, 32.0f, 224.0f, 896.0f, 260.0f, 6.0f, 1.0f, c->border);
    for (k = 0u; k < 4u; ++k) {
        float phase = (float)k * (FL_UI_PI * 0.5f);
        uint32_t col = (k == 0u) ? c->accent : ((k == 1u) ? c->accent2 : ((k == 2u) ? c->warn : c->text_dim));
        for (i = 0u; i < 64u; ++i) {
            float t = (float)i / 63.0f;
            float cyc = sinf(t * 2.0f * FL_UI_PI + phase);
            px[i] = 48.0f + t * 864.0f;
            py[i] = 354.0f - cyc * 94.0f;
        }
        fl_ui_emit_poly(l, px, py, 64u, (k == 0u) ? 2.8f : 1.8f, col);
        fl_ui_emit_text(l, 48.0f + (float)k * 120.0f, 498.0f, 11.0f, FL_UI_ALIGN_LEFT, col, k_ph[k]);
    }
}

static void render_lfo_sub(const fl_core_t *core, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    float r1 = fl_core_get_param(core, FL_PARAM_LFO1_RATE_HZ);
    float r2 = fl_core_get_param(core, FL_PARAM_LFO2_RATE_HZ);
    float lx = 0.5f, ly = 0.5f, conf = 0.0f;
    float px[64], py[64];
    uint32_t i;
    char buf[64];
    (void)fl_core_get_npu_latent(core, &lx, &ly, &conf);
    draw_card_frame(c, l, "DUAL LFO & NPU LATENT ORBIT", "LIVE SMAT SOURCES");
    /* LFO 1 & 2 waveforms on left */
    fl_ui_emit_rect(l, 32.0f, 224.0f, 560.0f, 130.0f, 6.0f, c->bg);
    fl_ui_emit_outline(l, 32.0f, 224.0f, 560.0f, 130.0f, 6.0f, 1.0f, c->border);
    (void)snprintf(buf, sizeof(buf), "LFO 1 · %.2f Hz", (double)r1);
    fl_ui_emit_text(l, 46.0f, 234.0f, 10.5f, FL_UI_ALIGN_LEFT, c->accent, buf);
    for (i = 0u; i < 64u; ++i) {
        float t = (float)i / 63.0f;
        px[i] = 48.0f + t * 528.0f;
        py[i] = 294.0f - sinf(t * 2.0f * FL_UI_PI * (1.0f + r1 * 0.2f)) * 38.0f;
    }
    fl_ui_emit_poly(l, px, py, 64u, 2.2f, c->accent);
    fl_ui_emit_rect(l, 32.0f, 372.0f, 560.0f, 130.0f, 6.0f, c->bg);
    fl_ui_emit_outline(l, 32.0f, 372.0f, 560.0f, 130.0f, 6.0f, 1.0f, c->border);
    (void)snprintf(buf, sizeof(buf), "LFO 2 · %.2f Hz", (double)r2);
    fl_ui_emit_text(l, 46.0f, 382.0f, 10.5f, FL_UI_ALIGN_LEFT, c->accent2, buf);
    for (i = 0u; i < 64u; ++i) {
        float t = (float)i / 63.0f;
        float tri = 2.0f * fabsf(2.0f * fmodf(t * (1.0f + r2 * 0.2f), 1.0f) - 1.0f) - 1.0f;
        px[i] = 48.0f + t * 528.0f;
        py[i] = 442.0f - tri * 38.0f;
    }
    fl_ui_emit_poly(l, px, py, 64u, 2.2f, c->accent2);
    /* NPU XY Orbit Pad on right */
    fl_ui_emit_rect(l, 616.0f, 224.0f, 312.0f, 278.0f, 8.0f, c->bg);
    fl_ui_emit_outline(l, 616.0f, 224.0f, 312.0f, 278.0f, 8.0f, 1.5f, c->border);
    fl_ui_emit_text(l, 632.0f, 236.0f, 10.5f, FL_UI_ALIGN_LEFT, c->warn, "NPU LATENT XY");
    fl_ui_emit_line(l, 616.0f, 363.0f, 928.0f, 363.0f, 1.0f, c->grid);
    fl_ui_emit_line(l, 772.0f, 224.0f, 772.0f, 502.0f, 1.0f, c->grid);
    fl_ui_emit_circle(l, 632.0f + fl_ui_clampf(lx, 0.0f, 1.0f) * 280.0f,
                      256.0f + (1.0f - fl_ui_clampf(ly, 0.0f, 1.0f)) * 224.0f, 9.0f, c->warn);
    (void)snprintf(buf, sizeof(buf), "X %.2f · Y %.2f · C %.0f%%",
                   (double)lx, (double)ly, (double)(conf * 100.0f));
    fl_ui_emit_text(l, 772.0f, 514.0f, 9.5f, FL_UI_ALIGN_CENTER, c->text_dim, buf);
}

static void render_sends_sub(fl_ui_t *ui, const fl_core_t *core,
                             const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    static const char *const k_sname[3] = { "S1 · REVERB / SPACE", "S2 · DELAY / ECHO", "S3 · CHORUS / VOC" };
    uint32_t at = fl_core_get_active_track(core);
    uint32_t sb, b;
    char buf[48];
    (void)snprintf(buf, sizeof(buf), "TRACK T%u ACTIVE", at + 1u);
    draw_card_frame(c, l, "GLOBAL SEND BUSES (S1-S3) & 24-BAND VOCODER", buf);
    for (sb = 0u; sb < 3u; ++sb) {
        float sv = fl_ui_clampf(fl_core_get_track_send(core, at, sb), 0.0f, 1.0f);
        float sy = 232.0f + (float)sb * 56.0f;
        fl_ui_emit_text(l, 36.0f, sy, 11.0f, FL_UI_ALIGN_LEFT, c->text, k_sname[sb]);
        fl_ui_emit_rect(l, 36.0f, sy + 20.0f, 800.0f, 22.0f, 5.0f, c->bg);
        fl_ui_emit_outline(l, 36.0f, sy + 20.0f, 800.0f, 22.0f, 5.0f, 1.0f, c->border);
        fl_ui_emit_rect(l, 36.0f, sy + 20.0f, 800.0f * sv, 22.0f, 5.0f,
                        (sb == 0u) ? c->accent : ((sb == 1u) ? c->accent2 : c->warn));
        (void)snprintf(buf, sizeof(buf), "%d%%", (int)(sv * 100.0f + 0.5f));
        fl_ui_emit_text(l, 892.0f, sy + 24.0f, 12.0f, FL_UI_ALIGN_RIGHT, c->text, buf);
        fl_ui_add_hit(ui, 36.0f, sy + 18.0f, 800.0f, 26.0f, FL_HIT_SEND_STEP, (uint16_t)sb, 0u);
    }
    fl_ui_emit_text(l, 36.0f, 412.0f, 10.0f, FL_UI_ALIGN_LEFT, c->accent2, "24-BAND VOCODER FILTERBANK");
    for (b = 0u; b < 24u; ++b) {
        float bx = 36.0f + (float)b * 37.0f;
        float env = fl_ui_clampf(ui->spec_env[b], 0.04f, 1.0f);
        float bh = env * 82.0f;
        fl_ui_emit_rect(l, bx, 518.0f - bh, 28.0f, bh, 3.0f, c->accent);
        fl_ui_emit_outline(l, bx, 434.0f, 28.0f, 84.0f, 3.0f, 0.7f, c->grid);
    }
}

static void render_master_sub(const fl_core_t *core, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    fl_loudness_telemetry_t ld;
    fl_fx_telemetry_t ft;
    static const char *const k_lbl[4] = { "MOMENTARY", "SHORT-TERM", "INTEGRATED", "TRUE PEAK" };
    float vals[4];
    uint32_t i;
    char buf[64];
    fl_core_get_loudness_telemetry(core, &ld);
    fl_core_get_fx_telemetry(core, &ft);
    vals[0] = ld.momentary_lufs;
    vals[1] = ld.short_term_lufs;
    vals[2] = ld.integrated_lufs;
    vals[3] = ld.true_peak_db;
    draw_card_frame(c, l, "MASTER BUS (ITU-R BS.1770-4 & TRUE PEAK LIMITER)", "CEILING -1.0 dBTP · 4x OS");
    for (i = 0u; i < 4u; ++i) {
        float bx = 36.0f + (float)i * 224.0f;
        float norm = fl_ui_clampf((vals[i] + 60.0f) / 60.0f, 0.0f, 1.0f);
        uint32_t col = (i == 3u && vals[i] > -1.0f) ? c->danger : ((i == 3u) ? c->warn : c->accent);
        fl_ui_emit_rect(l, bx, 228.0f, 204.0f, 210.0f, 7.0f, c->bg);
        fl_ui_emit_outline(l, bx, 228.0f, 204.0f, 210.0f, 7.0f, 1.0f, c->border);
        fl_ui_emit_text(l, bx + 102.0f, 244.0f, 10.0f, FL_UI_ALIGN_CENTER, c->text_dim, k_lbl[i]);
        fl_ui_emit_rect(l, bx + 78.0f, 270.0f, 48.0f, 122.0f, 4.0f, c->grid);
        fl_ui_emit_rect(l, bx + 78.0f, 392.0f - 122.0f * norm, 48.0f, 122.0f * norm, 4.0f, col);
        (void)snprintf(buf, sizeof(buf), (i == 3u) ? "%.1f dBTP" : "%.1f LUFS", (double)vals[i]);
        fl_ui_emit_text(l, bx + 102.0f, 408.0f, 12.0f, FL_UI_ALIGN_CENTER, col, buf);
    }
    (void)snprintf(buf, sizeof(buf), "LIMITER GR: %.1f dB  |  DYNEQ MASK: 0x%02X  |  DISPR: %.0f Hz (%u stg)",
                   (double)ft.limiter_gr_db, (unsigned)ft.dyneq_act_mask,
                   (double)ft.dispr_fc_hz, (unsigned)ft.dispr_stages);
    fl_ui_emit_text(l, 36.0f, 476.0f, 11.5f, FL_UI_ALIGN_LEFT, c->accent2, buf);
}

static void render_tuning_sub(fl_ui_t *ui, const fl_core_t *core,
                              const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    static const char *const k_tp[7] = { "12-TET", "JUST 5", "PYTHAG", "19-TET", "24-TET", "31-TET", "BOHLEN" };
    fl_tuning_table_t tun;
    uint32_t i;
    char buf[80];
    fl_core_get_tuning_table(core, &tun);
    (void)snprintf(buf, sizeof(buf), "SCALE: %s · A4 = %.1f Hz",
                   tun.name[0] ? tun.name : "12-TET", (double)tun.ref_a4_hz);
    draw_card_frame(c, l, "MICROTUNING (.SCL) & MTS-ESP", buf);
    for (i = 0u; i < 7u; ++i) {
        float bx = 32.0f + (float)i * 129.0f;
        int act = ((uint32_t)tun.preset == i);
        fl_ui_emit_rect(l, bx, 226.0f, 120.0f, 42.0f, 6.0f, act ? c->accent : c->card_alt);
        fl_ui_emit_outline(l, bx, 226.0f, 120.0f, 42.0f, 6.0f, 1.0f, act ? c->accent : c->border);
        fl_ui_emit_text(l, bx + 60.0f, 241.0f, 10.5f, FL_UI_ALIGN_CENTER, act ? c->bg : c->text, k_tp[i]);
        fl_ui_add_hit(ui, bx, 226.0f, 120.0f, 42.0f, FL_HIT_SYS_TUNING, (uint16_t)i, 0u);
    }
    /* Cent deviation bars for octave C4..B4 (MIDI 60..71) */
    fl_ui_emit_rect(l, 32.0f, 290.0f, 896.0f, 214.0f, 6.0f, c->bg);
    fl_ui_emit_outline(l, 32.0f, 290.0f, 896.0f, 214.0f, 6.0f, 1.0f, c->border);
    fl_ui_emit_line(l, 32.0f, 397.0f, 928.0f, 397.0f, 1.0f, c->grid);
    for (i = 0u; i < 12u; ++i) {
        float ref = tun.ref_a4_hz * powf(2.0f, ((float)(60u + i) - 69.0f) / 12.0f);
        float f = (tun.freq_hz[60u + i] > 1.0f) ? tun.freq_hz[60u + i] : ref;
        float cents = 1200.0f * log2f(f / ref);
        float bh = fl_ui_clampf(cents * 1.4f, -72.0f, 72.0f);
        float bx = 62.0f + (float)i * 71.0f;
        fl_ui_emit_rect(l, bx, (bh >= 0.0f) ? (397.0f - bh) : 397.0f, 44.0f, fabsf(bh) + 2.0f, 3.0f,
                        (fabsf(cents) < 1.0f) ? c->accent2 : c->accent);
        (void)snprintf(buf, sizeof(buf), "%+.0f", (double)cents);
        fl_ui_emit_text(l, bx + 22.0f, 480.0f, 9.0f, FL_UI_ALIGN_CENTER, c->text_dim, buf);
    }
}

static void render_waypnts_sub(const fl_core_t *core, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    float wx = 0.0f, wy = 0.0f;
    float ox = 280.0f, oy = 186.0f, sz = 310.0f;
    char buf[48];
    fl_core_waypnts_get_xy(core, &wx, &wy);
    draw_card_frame(c, l, "WAYPNTS 4-CORNER MORPH DIAMOND", "BILINEAR PRESET INTERPOLATION");
    fl_ui_emit_rect(l, ox, oy + 26.0f, sz, sz, 10.0f, c->bg);
    fl_ui_emit_outline(l, ox, oy + 26.0f, sz, sz, 10.0f, 1.5f, c->border);
    fl_ui_emit_line(l, ox, oy + 26.0f + sz * 0.5f, ox + sz, oy + 26.0f + sz * 0.5f, 1.0f, c->grid);
    fl_ui_emit_line(l, ox + sz * 0.5f, oy + 26.0f, ox + sz * 0.5f, oy + 26.0f + sz, 1.0f, c->grid);
    fl_ui_emit_text(l, ox + 12.0f, oy + 38.0f, 11.0f, FL_UI_ALIGN_LEFT, c->accent, "A");
    fl_ui_emit_text(l, ox + sz - 12.0f, oy + 38.0f, 11.0f, FL_UI_ALIGN_RIGHT, c->accent2, "B");
    fl_ui_emit_text(l, ox + 12.0f, oy + sz + 2.0f, 11.0f, FL_UI_ALIGN_LEFT, c->warn, "C");
    fl_ui_emit_text(l, ox + sz - 12.0f, oy + sz + 2.0f, 11.0f, FL_UI_ALIGN_RIGHT, c->text, "D");
    fl_ui_emit_circle(l, ox + wx * sz, oy + 26.0f + wy * sz, 11.0f, c->accent);
    fl_ui_emit_circle(l, ox + wx * sz, oy + 26.0f + wy * sz, 4.5f, c->bg);
    (void)snprintf(buf, sizeof(buf), "MORPH X: %d%%   Y: %d%%",
                   (int)(wx * 100.0f + 0.5f), (int)(wy * 100.0f + 0.5f));
    fl_ui_emit_text(l, 640.0f, 260.0f, 14.0f, FL_UI_ALIGN_LEFT, c->accent2, buf);
}

int fl_ui_render_ext_subpage(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                             const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t sub = fl_ui_get_subpage(ui);
    if (sub == 0u) { return 0; }
    switch (ui->active_page) {
    case FL_UI_PAGE_HOME:
        if (sub == 1u) { render_mixer_sub(ui, core, c, l); return 1; }
        if (sub == 2u) { render_parts_sub(core, c, l); return 1; }
        break;
    case FL_UI_PAGE_EDIT:
        if (sub == 1u) { render_dual_sub(core, c, l); return 1; }
        if (sub == 2u) { render_voice_sub(core, c, l); return 1; }
        break;
    case FL_UI_PAGE_FLT:
        if (sub == 1u) { render_draweq_sub(core, c, l); return 1; }
        break;
    case FL_UI_PAGE_ENV:
        if (sub == 1u) { render_mseg_sub(core, c, l); return 1; }
        if (sub == 2u) { render_slope_sub(c, l); return 1; }
        break;
    case FL_UI_PAGE_MOD:
        if (sub == 1u) { render_lfo_sub(core, c, l); return 1; }
        break;
    case FL_UI_PAGE_FX:
        if (sub == 1u) { render_sends_sub(ui, core, c, l); return 1; }
        if (sub == 2u) { render_master_sub(core, c, l); return 1; }
        break;
    case FL_UI_PAGE_SEQ:
        if (sub == 1u) { fl_ui_render_arp(ui, core, c, l); return 1; }
        if (sub == 2u) { fl_ui_render_arranger(ui, core, seq, c, l); return 1; }
        break;
    case FL_UI_PAGE_PRESETS:
        if (sub == 1u) { render_waypnts_sub(core, c, l); return 1; }
        break;
    case FL_UI_PAGE_SYS:
        if (sub == 1u) { render_tuning_sub(ui, core, c, l); return 1; }
        break;
    default:
        break;
    }
    return 0;
}
