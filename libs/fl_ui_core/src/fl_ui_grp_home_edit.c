/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* v2.3.0 Group 0 (HOME: 4p) & Group 1 (EDIT: 5p) interactive Core Display renderers. */

#include "fl_ui_internal.h"
#include "fl_v2/fl_engines.h"

#include <math.h>
#include <stdio.h>

#ifndef FL_UI_PI
#define FL_UI_PI 3.14159265358979323846f
#endif

static void render_home_mixer(fl_ui_t *ui, const fl_core_t *core,
                              const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t t, sb, at = fl_core_get_active_track(core);
    char buf[24];
    for (t = 0u; t < 8u; ++t) {
        fl_track_telemetry_t tt;
        float x = 12.0f + (float)t * 118.0f;
        float pl, pr;
        int act = (t == at);
        fl_core_get_track_telemetry(core, t, &tt);
        fl_ui_emit_rect(l, x, 140.0f, 110.0f, 404.0f, 7.0f, act ? c->card_alt : c->card);
        fl_ui_emit_outline(l, x, 140.0f, 110.0f, 404.0f, 7.0f, act ? 2.0f : 1.0f,
                           act ? c->accent : c->border);
        (void)snprintf(buf, sizeof(buf), "T%u", t + 1u);
        fl_ui_emit_text(l, x + 55.0f, 152.0f, 12.0f, FL_UI_ALIGN_CENTER,
                        act ? c->accent : c->text, buf);
        pl = fl_ui_clampf(tt.peak_l, 0.0f, 1.0f);
        pr = fl_ui_clampf(tt.peak_r, 0.0f, 1.0f);
        fl_ui_emit_rect(l, x + 34.0f, 184.0f, 18.0f, 224.0f, 3.0f, c->grid);
        fl_ui_emit_rect(l, x + 34.0f, 408.0f - 224.0f * pl, 18.0f, 224.0f * pl, 3.0f, c->accent);
        fl_ui_emit_rect(l, x + 58.0f, 184.0f, 18.0f, 224.0f, 3.0f, c->grid);
        fl_ui_emit_rect(l, x + 58.0f, 408.0f - 224.0f * pr, 18.0f, 224.0f * pr, 3.0f, c->accent2);
        for (sb = 0u; sb < 3u; ++sb) {
            float sv = fl_core_get_track_send(core, t, sb);
            float sy = 424.0f + (float)sb * 26.0f;
            (void)snprintf(buf, sizeof(buf), "S%u", sb + 1u);
            fl_ui_emit_text(l, x + 12.0f, sy + 2.0f, 8.5f, FL_UI_ALIGN_LEFT, c->text_dim, buf);
            fl_ui_emit_rect(l, x + 34.0f, sy + 3.0f, 64.0f, 10.0f, 2.5f, c->grid);
            fl_ui_emit_rect(l, x + 34.0f, sy + 3.0f, 64.0f * sv, 10.0f, 2.5f, c->accent2);
            if (act) { fl_ui_add_hit(ui, x + 30.0f, sy, 72.0f, 18.0f, FL_HIT_SEND_STEP, (uint16_t)sb, 0u); }
        }
        fl_ui_emit_rect(l, x + 14.0f, 506.0f, 82.0f, 26.0f, 4.0f,
                        tt.muted ? c->danger : (tt.enabled ? c->accent : c->grid));
        fl_ui_emit_text(l, x + 55.0f, 514.0f, 9.5f, FL_UI_ALIGN_CENTER,
                        tt.enabled ? c->bg : c->text_dim, tt.muted ? "MUTED" : (tt.enabled ? "ON" : "OFF"));
        fl_ui_add_hit(ui, x, 140.0f, 110.0f, 396.0f, FL_HIT_TRACK, (uint16_t)t, 0u);
    }
}

static void render_home_parts(fl_ui_t *ui, const fl_core_t *core,
                              const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    static const char *const k_pm[4] = { "MONO CH", "LAYER ALL", "SPLIT KEY", "ROUND-ROBIN" };
    fl_parts_mode_t pm = fl_core_parts_get_mode(core);
    uint8_t sp = fl_core_parts_get_split_note(core);
    uint32_t i;
    char buf[72];
    fl_ui_draw_card(c, l, "PARTS PLAY ALLOCATION (T1-T8)", "TAP MODE OR SPLIT BAR");
    for (i = 0u; i < 4u; ++i) {
        float bx = 32.0f + (float)i * 224.0f;
        int act = ((uint32_t)pm == i);
        fl_ui_emit_rect(l, bx, 224.0f, 206.0f, 74.0f, 7.0f, act ? c->accent : c->card_alt);
        fl_ui_emit_outline(l, bx, 224.0f, 206.0f, 74.0f, 7.0f, 1.5f, act ? c->accent : c->border);
        fl_ui_emit_text(l, bx + 103.0f, 252.0f, 13.0f, FL_UI_ALIGN_CENTER, act ? c->bg : c->text, k_pm[i]);
        fl_ui_add_hit(ui, bx, 224.0f, 206.0f, 74.0f, FL_HIT_PARTS_MODE, (uint16_t)i, 0u);
    }
    (void)snprintf(buf, sizeof(buf), "SPLIT POINT: MIDI #%u  |  T1: 0..%u  |  T2..T8: %u..127",
                   (unsigned)sp, (unsigned)(sp > 0u ? sp - 1u : 0u), (unsigned)sp);
    fl_ui_emit_text(l, 32.0f, 340.0f, 12.0f, FL_UI_ALIGN_LEFT, c->accent2, buf);
    fl_ui_emit_rect(l, 32.0f, 384.0f, 896.0f, 64.0f, 6.0f, c->bg);
    fl_ui_emit_rect(l, 32.0f, 384.0f, 896.0f * ((float)sp / 127.0f), 64.0f, 6.0f, c->accent);
    fl_ui_emit_rect(l, 32.0f + 896.0f * ((float)sp / 127.0f), 384.0f,
                    896.0f * (1.0f - (float)sp / 127.0f), 64.0f, 6.0f, c->accent2);
    fl_ui_add_hit(ui, 32.0f, 384.0f, 896.0f, 64.0f, FL_HIT_PARTS_SPLIT, 0u, 0u);
    fl_ui_emit_text(l, 32.0f, 472.0f, 10.5f, FL_UI_ALIGN_LEFT, c->text_dim,
                    "Tap split bar to set key boundary between T1 (Lower) and T2-T8 (Upper).");
}

static void render_home_clock(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                              const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    float bpm = seq ? fl_seq_get_bpm(seq) : fl_core_get_param(core, FL_PARAM_BPM);
    float swg = seq ? fl_seq_get_swing(seq) : 0.0f;
    int playing = seq ? fl_seq_is_playing(seq) : 0;
    uint32_t m;
    char buf[64];
    fl_ui_draw_card(c, l, "CLOCK, TRANSPORT & LIVE MACROS", "GLOBAL PERFORMANCE");
    (void)snprintf(buf, sizeof(buf), "%.0f BPM", (double)bpm);
    fl_ui_emit_rect(l, 32.0f, 224.0f, 220.0f, 76.0f, 7.0f, c->bg);
    fl_ui_emit_outline(l, 32.0f, 224.0f, 220.0f, 76.0f, 7.0f, 1.5f, c->accent);
    fl_ui_emit_text(l, 142.0f, 246.0f, 24.0f, FL_UI_ALIGN_CENTER, c->accent, buf);
    fl_ui_emit_rect(l, 266.0f, 224.0f, 74.0f, 34.0f, 5.0f, c->card_alt);
    fl_ui_emit_text(l, 303.0f, 235.0f, 12.0f, FL_UI_ALIGN_CENTER, c->text, "-5");
    fl_ui_add_hit(ui, 266.0f, 224.0f, 74.0f, 34.0f, FL_HIT_CLOCK_CTL, 0u, 0u);
    fl_ui_emit_rect(l, 266.0f, 266.0f, 74.0f, 34.0f, 5.0f, c->card_alt);
    fl_ui_emit_text(l, 303.0f, 277.0f, 12.0f, FL_UI_ALIGN_CENTER, c->text, "+5");
    fl_ui_add_hit(ui, 266.0f, 266.0f, 74.0f, 34.0f, FL_HIT_CLOCK_CTL, 1u, 0u);

    fl_ui_emit_rect(l, 360.0f, 224.0f, 170.0f, 76.0f, 7.0f, playing ? c->warn : c->accent);
    fl_ui_emit_text(l, 445.0f, 252.0f, 16.0f, FL_UI_ALIGN_CENTER, c->bg, playing ? "STOP" : "PLAY");
    fl_ui_add_hit(ui, 360.0f, 224.0f, 170.0f, 76.0f, FL_HIT_SEQ_PLAY, 0u, 0u);

    (void)snprintf(buf, sizeof(buf), "SWING %d%%", (int)(swg * 100.0f + 0.5f));
    fl_ui_emit_rect(l, 550.0f, 224.0f, 190.0f, 76.0f, 7.0f, c->bg);
    fl_ui_emit_outline(l, 550.0f, 224.0f, 190.0f, 76.0f, 7.0f, 1.0f, c->border);
    fl_ui_emit_text(l, 645.0f, 250.0f, 16.0f, FL_UI_ALIGN_CENTER, c->accent2, buf);
    fl_ui_emit_rect(l, 756.0f, 224.0f, 80.0f, 76.0f, 6.0f, c->card_alt);
    fl_ui_emit_text(l, 796.0f, 254.0f, 14.0f, FL_UI_ALIGN_CENTER, c->text, "SWG-");
    fl_ui_add_hit(ui, 756.0f, 224.0f, 80.0f, 76.0f, FL_HIT_CLOCK_CTL, 2u, 0u);
    fl_ui_emit_rect(l, 846.0f, 224.0f, 80.0f, 76.0f, 6.0f, c->card_alt);
    fl_ui_emit_text(l, 886.0f, 254.0f, 14.0f, FL_UI_ALIGN_CENTER, c->text, "SWG+");
    fl_ui_add_hit(ui, 846.0f, 224.0f, 80.0f, 76.0f, FL_HIT_CLOCK_CTL, 3u, 0u);

    for (m = 0u; m < 8u; ++m) {
        float x = 32.0f + (float)m * 114.0f;
        float v = fl_ui_clampf(fl_core_get_param(core, (fl_param_id_t)((uint32_t)FL_PARAM_MACRO_0 + m)), 0.0f, 1.0f);
        fl_ui_emit_rect(l, x, 330.0f, 96.0f, 180.0f, 6.0f, c->bg);
        fl_ui_emit_rect(l, x + 22.0f, 360.0f, 52.0f, 120.0f, 4.0f, c->grid);
        fl_ui_emit_rect(l, x + 22.0f, 480.0f - 120.0f * v, 52.0f, 120.0f * v, 4.0f,
                        (m < 4u) ? c->accent : c->accent2);
        (void)snprintf(buf, sizeof(buf), "M%u %d%%", m + 1u, (int)(v * 100.0f + 0.5f));
        fl_ui_emit_text(l, x + 48.0f, 490.0f, 8.8f, FL_UI_ALIGN_CENTER, c->text, buf);
    }
}

static void render_edit_deep(fl_ui_t *ui, const fl_core_t *core,
                             const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t ecnt = fl_core_engine_count(core);
    uint32_t eid = (uint32_t)fl_ui_clampf(fl_core_get_param(core, FL_PARAM_ENGINE_ID), 0.0f,
                                           (float)(ecnt > 0u ? ecnt - 1u : 0u));
    const char *ename = fl_core_engine_name(core, eid);
    const char *fam = fl_engine_family_name(eid);
    uint32_t i;
    char buf[96];
    (void)snprintf(buf, sizeof(buf), "#%u %s  (%s)", eid, ename ? ename : "ENG", fam ? fam : "SYNTH");
    fl_ui_draw_card(c, l, "ENGINE DEEP EDITOR & SELECTOR", buf);

    /* Engine stepper strip */
    fl_ui_emit_rect(l, 32.0f, 220.0f, 110.0f, 42.0f, 6.0f, c->card_alt);
    fl_ui_emit_outline(l, 32.0f, 220.0f, 110.0f, 42.0f, 6.0f, 1.0f, c->accent);
    fl_ui_emit_text(l, 87.0f, 235.0f, 12.0f, FL_UI_ALIGN_CENTER, c->accent, "< PREV ENG");
    fl_ui_add_hit(ui, 32.0f, 220.0f, 110.0f, 42.0f, FL_HIT_ENG_STEP, 0u, 0u);

    fl_ui_emit_rect(l, 152.0f, 220.0f, 656.0f, 42.0f, 6.0f, c->bg);
    fl_ui_emit_outline(l, 152.0f, 220.0f, 656.0f, 42.0f, 6.0f, 1.5f, c->accent2);
    fl_ui_emit_text(l, 480.0f, 234.0f, 14.0f, FL_UI_ALIGN_CENTER, c->text, buf);

    fl_ui_emit_rect(l, 818.0f, 220.0f, 110.0f, 42.0f, 6.0f, c->card_alt);
    fl_ui_emit_outline(l, 818.0f, 220.0f, 110.0f, 42.0f, 6.0f, 1.0f, c->accent);
    fl_ui_emit_text(l, 873.0f, 235.0f, 12.0f, FL_UI_ALIGN_CENTER, c->accent, "NEXT ENG >");
    fl_ui_add_hit(ui, 818.0f, 220.0f, 110.0f, 42.0f, FL_HIT_ENG_STEP, 1u, 0u);

    /* Context readout for active engine's 8 deep macros */
    for (i = 0u; i < 8u; ++i) {
        uint32_t col = i & 3u, row = i >> 2u;
        float x = 32.0f + (float)col * 228.0f;
        float y = 282.0f + (float)row * 86.0f;
        float v = fl_ui_clampf(fl_core_get_param(core, (fl_param_id_t)((uint32_t)FL_PARAM_MACRO_0 + i)), 0.0f, 1.0f);
        fl_ui_emit_rect(l, x, y, 212.0f, 74.0f, 6.0f, c->bg);
        fl_ui_emit_outline(l, x, y, 212.0f, 74.0f, 6.0f, 1.0f, c->border);
        fl_ui_emit_text(l, x + 12.0f, y + 12.0f, 10.5f, FL_UI_ALIGN_LEFT,
                        (i < 4u) ? c->accent : c->accent2, fl_engine_macro_name(eid, i));
        (void)snprintf(buf, sizeof(buf), "%d%%", (int)(v * 100.0f + 0.5f));
        fl_ui_emit_text(l, x + 200.0f, y + 12.0f, 13.0f, FL_UI_ALIGN_RIGHT, c->text, buf);
        fl_ui_emit_rect(l, x + 12.0f, y + 46.0f, 188.0f, 12.0f, 4.0f, c->grid);
        fl_ui_emit_rect(l, x + 12.0f, y + 46.0f, 188.0f * v, 12.0f, 4.0f,
                        (i < 4u) ? c->accent : c->accent2);
    }

    /* Special badge for Tidal-DS / Rompler-SF / UserDSP */
    if (eid == (uint32_t)FL_ENGINE_TIDAL_DS) {
        static const char *const k_sc[4] = { "SINGLE A", "SINGLE B", "DUAL A+B", "KEY SPLIT" };
        int sm = (int)fl_ui_clampf(fl_core_get_param(core, FL_PARAM_DS_SCENE_MODE), 0.0f, 3.0f);
        (void)snprintf(buf, sizeof(buf), "TIDAL-DS DUAL SCENE: %s  ·  Edit Scene/Osc/Route via DECK or E1-E8", k_sc[sm]);
        fl_ui_emit_text(l, 32.0f, 480.0f, 11.0f, FL_UI_ALIGN_LEFT, c->accent2, buf);
    } else {
        (void)snprintf(buf, sizeof(buf), "ROMPLER ZONES: %u  ·  WASM T%u: %s",
                       fl_core_get_rompler_zone_count(core), fl_core_get_active_track(core) + 1u,
                       fl_core_is_user_wasm_loaded(core, fl_core_get_active_track(core)) ? "LOADED" : "NONE");
        fl_ui_emit_text(l, 32.0f, 480.0f, 11.0f, FL_UI_ALIGN_LEFT, c->text_dim, buf);
    }
    fl_ui_emit_text(l, 32.0f, 506.0f, 9.8f, FL_UI_ALIGN_LEFT, c->text_dim,
                    "Turn E1-E8 to sculpt all 8 deep parameters; press EDIT again for DUAL A/B, VOICE, DNA.");
}

static void render_edit_dual(fl_ui_t *ui, const fl_core_t *core,
                             const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t ea = (uint32_t)fl_core_get_param(core, FL_PARAM_ENGINE_ID);
    uint32_t eb = (uint32_t)fl_core_get_param(core, FL_PARAM_ENGINE_B_ID);
    float morph = fl_ui_clampf(fl_core_get_param(core, FL_PARAM_ENGINE_MORPH), 0.0f, 1.0f);
    float px[48], py_a[48], py_b[48];
    uint32_t i;
    char buf[64];
    fl_ui_draw_card(c, l, "DUAL-CTX ENGINE MORPH (A <-> B)", "EQUAL-POWER COS/SIN CROSSFADE");
    fl_ui_emit_rect(l, 32.0f, 224.0f, 340.0f, 68.0f, 6.0f, c->card_alt);
    fl_ui_emit_outline(l, 32.0f, 224.0f, 340.0f, 68.0f, 6.0f, 1.5f, c->accent);
    fl_ui_emit_text(l, 48.0f, 236.0f, 9.5f, FL_UI_ALIGN_LEFT, c->accent, "LAYER A");
    fl_ui_emit_text(l, 48.0f, 256.0f, 15.0f, FL_UI_ALIGN_LEFT, c->text, fl_core_engine_name(core, ea));

    fl_ui_emit_rect(l, 588.0f, 224.0f, 270.0f, 68.0f, 6.0f, c->card_alt);
    fl_ui_emit_outline(l, 588.0f, 224.0f, 270.0f, 68.0f, 6.0f, 1.5f, c->accent2);
    fl_ui_emit_text(l, 604.0f, 236.0f, 9.5f, FL_UI_ALIGN_LEFT, c->accent2, "LAYER B");
    fl_ui_emit_text(l, 604.0f, 256.0f, 14.0f, FL_UI_ALIGN_LEFT, c->text, fl_core_engine_name(core, eb));
    fl_ui_emit_rect(l, 864.0f, 224.0f, 64.0f, 32.0f, 5.0f, c->card_alt);
    fl_ui_emit_text(l, 896.0f, 234.0f, 11.0f, FL_UI_ALIGN_CENTER, c->accent2, "B+");
    fl_ui_add_hit(ui, 864.0f, 224.0f, 64.0f, 32.0f, FL_HIT_ENGB_STEP, 1u, 0u);
    fl_ui_emit_rect(l, 864.0f, 260.0f, 64.0f, 32.0f, 5.0f, c->card_alt);
    fl_ui_emit_text(l, 896.0f, 270.0f, 11.0f, FL_UI_ALIGN_CENTER, c->accent2, "B-");
    fl_ui_add_hit(ui, 864.0f, 260.0f, 64.0f, 32.0f, FL_HIT_ENGB_STEP, 0u, 0u);

    (void)snprintf(buf, sizeof(buf), "MORPH: %d%%", (int)(morph * 100.0f + 0.5f));
    fl_ui_emit_text(l, 480.0f, 250.0f, 13.5f, FL_UI_ALIGN_CENTER, c->warn, buf);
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

static void render_edit_voice(const fl_core_t *core, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t av = fl_core_active_voices(core), i;
    float porta = fl_ui_clampf(fl_core_get_param(core, FL_PARAM_PORTAMENTO_MS), 0.0f, 2000.0f);
    float flav = fl_ui_clampf(fl_core_get_param(core, FL_PARAM_VOICE_FLAVOUR), 0.0f, 1.0f);
    char buf[64];
    fl_ui_draw_card(c, l, "VOICE ALLOCATOR, FLAVOUR & MPE", "32 VOICES · CLICK-FREE 3ms STEAL");
    for (i = 0u; i < 32u; ++i) {
        uint32_t col = i & 7u, row = i >> 3u;
        float bx = 32.0f + (float)col * 112.0f;
        float by = 224.0f + (float)row * 44.0f;
        int on = (i < av);
        fl_ui_emit_rect(l, bx, by, 102.0f, 34.0f, 4.0f, on ? c->accent : c->bg);
        fl_ui_emit_outline(l, bx, by, 102.0f, 34.0f, 4.0f, 1.0f, on ? c->accent : c->border);
        (void)snprintf(buf, sizeof(buf), "V%02u", i + 1u);
        fl_ui_emit_text(l, bx + 51.0f, by + 11.0f, 10.0f, FL_UI_ALIGN_CENTER, on ? c->bg : c->text_dim, buf);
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

static void render_edit_dna(fl_ui_t *ui, const fl_core_t *core,
                            const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t at = fl_core_get_active_track(core), i;
    char buf[72];
    fl_ui_draw_card(c, l, "GENO-DNA PATCH EVOLUTION", "BREED & EVOLVE TRACK SOUND");
    for (i = 0u; i < 8u; ++i) {
        float x = 32.0f + (float)i * 114.0f;
        float v = fl_ui_clampf(fl_core_get_param(core, (fl_param_id_t)((uint32_t)FL_PARAM_MACRO_0 + i)), 0.0f, 1.0f);
        fl_ui_emit_rect(l, x, 240.0f, 96.0f, 150.0f, 6.0f, c->bg);
        fl_ui_emit_rect(l, x + 18.0f, 370.0f - 110.0f * v, 60.0f, 110.0f * v, 4.0f,
                        (i & 1u) ? c->accent2 : c->accent);
        (void)snprintf(buf, sizeof(buf), "G%u", i + 1u);
        fl_ui_emit_text(l, x + 48.0f, 396.0f, 10.0f, FL_UI_ALIGN_CENTER, c->text_dim, buf);
    }
    fl_ui_emit_rect(l, 32.0f, 434.0f, 280.0f, 54.0f, 7.0f, c->accent);
    fl_ui_emit_text(l, 172.0f, 454.0f, 13.0f, FL_UI_ALIGN_CENTER, c->bg, "EVOLVE DNA (MUTATE)");
    fl_ui_add_hit(ui, 32.0f, 434.0f, 280.0f, 54.0f, FL_HIT_MUTATE, 0u, 0u);
    fl_ui_emit_rect(l, 330.0f, 434.0f, 220.0f, 54.0f, 7.0f, c->accent2);
    fl_ui_emit_text(l, 440.0f, 454.0f, 13.0f, FL_UI_ALIGN_CENTER, c->bg,
                    fl_core_compare_is_b(core, at) ? "COMPARE: B" : "COMPARE: A");
    fl_ui_add_hit(ui, 330.0f, 434.0f, 220.0f, 54.0f, FL_HIT_COMPARE_AB, 0u, 0u);
    (void)snprintf(buf, sizeof(buf), "UNDO DEPTH: %u / 4", fl_core_undo_depth(core, at));
    fl_ui_emit_text(l, 580.0f, 454.0f, 12.0f, FL_UI_ALIGN_LEFT, c->text, buf);
}

void fl_ui_grp_home_render(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                           const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t sub = ui->subpage[FL_UI_GRP_HOME];
    if (sub == 1u) { render_home_mixer(ui, core, c, l); }
    else if (sub == 2u) { render_home_parts(ui, core, c, l); }
    else if (sub == 3u) { render_home_clock(ui, core, seq, c, l); }
    else { fl_ui_render_home(ui, core, seq, c, l); }
}

void fl_ui_grp_edit_render(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                           const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t sub = ui->subpage[FL_UI_GRP_EDIT];
    if (sub == 1u) { render_edit_deep(ui, core, c, l); }
    else if (sub == 2u) { render_edit_dual(ui, core, c, l); }
    else if (sub == 3u) { render_edit_voice(core, c, l); }
    else if (sub == 4u) { render_edit_dna(ui, core, c, l); }
    else { fl_ui_render_edit(ui, core, seq, c, l); }
}

int fl_ui_grp_home_edit_hit(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq,
                            const fl_ui_hit_t *h, float x, float y)
{
    uint32_t ecnt = fl_core_engine_count(core);
    (void)y;
    switch ((fl_ui_hit_kind_t)h->kind) {
    case FL_HIT_PARTS_MODE:
        fl_core_parts_set_mode(core, (fl_parts_mode_t)(h->arg0 % 4u), fl_core_parts_get_split_note(core));
        return 1;
    case FL_HIT_PARTS_SPLIT: {
        uint8_t sp = (uint8_t)fl_ui_clampf(((x - h->x) / h->w) * 127.0f, 12.0f, 108.0f);
        fl_core_parts_set_mode(core, FL_PARTS_SPLIT, sp);
        return 1;
    }
    case FL_HIT_CLOCK_CTL:
        if (h->arg0 == 0u || h->arg0 == 1u) {
            float bpm = fl_core_get_param(core, FL_PARAM_BPM) + ((h->arg0 == 1u) ? 5.0f : -5.0f);
            bpm = fl_ui_clampf(bpm, 40.0f, 240.0f);
            fl_core_set_param(core, FL_PARAM_BPM, bpm);
            if (seq != NULL) { fl_seq_set_bpm(seq, bpm); }
        } else if (seq != NULL) {
            float swg = fl_seq_get_swing(seq) + ((h->arg0 == 3u) ? 0.05f : -0.05f);
            fl_seq_set_swing(seq, fl_ui_clampf(swg, 0.0f, 0.45f));
        }
        return 1;
    case FL_HIT_ENG_STEP:
        if (ecnt > 0u) {
            uint32_t eid = (uint32_t)fl_core_get_param(core, FL_PARAM_ENGINE_ID);
            eid = (h->arg0 != 0u) ? ((eid + 1u) % ecnt) : ((eid + ecnt - 1u) % ecnt);
            fl_core_set_param(core, FL_PARAM_ENGINE_ID, (float)eid);
        }
        return 1;
    case FL_HIT_ENGB_STEP:
        if (ecnt > 0u) {
            uint32_t eb = (uint32_t)fl_core_get_param(core, FL_PARAM_ENGINE_B_ID);
            eb = (h->arg0 != 0u) ? ((eb + 1u) % ecnt) : ((eb + ecnt - 1u) % ecnt);
            fl_core_set_param(core, FL_PARAM_ENGINE_B_ID, (float)eb);
        }
        return 1;
    default:
        break;
    }
    (void)ui;
    return 0;
}
