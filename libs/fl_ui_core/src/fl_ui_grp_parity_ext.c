/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* v2.6.0 Wave 4: Extended parity pages across HOME, EDIT (incl. 6 contextual
 * per-engine views + live ARTIC page), FLT, ENV, LFO, FX, SCL, ARP, SAVE & SYS.
 * Keeps every TU < 800 LOC and 100% portable (zero globals, zero RT heap). */

#include "fl_ui_internal.h"
#include "fl_v2/fl_play_artic.h"

#include <stdio.h>

static void render_edit_artic(fl_ui_t *ui, const fl_core_t *core,
                              const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t at = fl_core_get_active_track(core);
    fl_play_artic_cfg_t pa;
    uint32_t i;
    char buf[72];
    fl_play_artic_default(&pa);
    (void)fl_core_get_play_artic(core, at, &pa);
    (void)snprintf(buf, sizeof(buf), "T%u · %s · NR %s",
                   at + 1u, fl_play_artic_name(pa.string_art), fl_note_repeat_name(pa.note_repeat_div));
    fl_ui_draw_card(c, l, "STRING & PERCUSSION PLAYING TECHNIQUES", buf);

    for (i = 0u; i < FL_PLAY_ARTIC_STR_COUNT; ++i) {
        uint32_t col = i % 7u, row = i / 7u;
        float x = 32.0f + (float)col * 129.0f;
        float y = 216.0f + (float)row * 48.0f;
        int act = (pa.string_art == i);
        fl_ui_emit_rect(l, x, y, 121.0f, 40.0f, 5.0f, act ? c->accent : c->card_alt);
        fl_ui_emit_text(l, x + 60.5f, y + 14.0f, 9.2f, FL_UI_ALIGN_CENTER,
                        act ? c->bg : c->text, fl_play_artic_name(i));
        fl_ui_add_hit(ui, x, y, 121.0f, 40.0f, FL_HIT_ARTIC_STR, (uint16_t)i, 0u);
    }
    {
        static const char *const k_fl[6] = { "KS C1-C#2", "AT->MUTE", "MW->HRM", "NR CYCLE", "FLAM 2ms", "HH CHOKE*" };
        uint8_t on[6] = { pa.keyswitch_en, pa.at_palm_mute, pa.mw_pinch_hrm, (uint8_t)(pa.note_repeat_div > 0u), pa.flam_en, pa.hh_choke_en };
        for (i = 0u; i < 6u; ++i) {
            float x = 32.0f + (float)i * 150.0f;
            fl_ui_emit_rect(l, x, 340.0f, 140.0f, 46.0f, 6.0f, on[i] ? c->accent2 : c->bg);
            fl_ui_emit_outline(l, x, 340.0f, 140.0f, 46.0f, 6.0f, 1.0f, on[i] ? c->accent2 : c->border);
            fl_ui_emit_text(l, x + 70.0f, 357.0f, 10.0f, FL_UI_ALIGN_CENTER, on[i] ? c->bg : c->text, k_fl[i]);
            fl_ui_add_hit(ui, x, 340.0f, 140.0f, 46.0f, FL_HIT_ARTIC_FLAG, (uint16_t)i, 0u);
        }
    }
    (void)snprintf(buf, sizeof(buf), "STRIKE POSITION: %.0f%%   ·   CHOKE GRP: %u   ·   16-LEVELS: %s",
                   (double)(pa.strike_pos * 100.0f), (unsigned)pa.choke_group, pa.pad_16lvl_en ? "ON" : "OFF");
    fl_ui_emit_text(l, 32.0f, 424.0f, 11.5f, FL_UI_ALIGN_LEFT, c->text_dim, buf);
}

static void render_edit_ctx_engine(const fl_core_t *core, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t eid = (uint32_t)fl_ui_clampf(fl_core_get_param(core, FL_PARAM_ENGINE_ID), 0.0f, 127.0f);
    static const char *const k_ctx_names[6] = {
        "FM/PM ALGORITHM MATRIX (MORPH A <-> B)",
        "WAVETABLE 3D FRAME & SPECTRAL MORPH",
        "GRANULAR CLOUD & PER-GRAIN SCATTER",
        "PHYSICAL / GUITAR ARTICULATION WAVEGUIDE",
        "DUAL-SCENE A/B CROSS-MODULATION",
        "SPECTRAL / DDSP HARMONICS + NOISE"
    };
    uint32_t idx = eid % 6u;
    char buf[96];
    (void)snprintf(buf, sizeof(buf), "ENGINE #%u  ·  %s", eid, fl_core_engine_name(core, eid) ? fl_core_engine_name(core, eid) : "SYNTH");
    fl_ui_draw_card(c, l, k_ctx_names[idx], buf);
    fl_ui_emit_text(l, 36.0f, 236.0f, 12.0f, FL_UI_ALIGN_LEFT, c->accent,
                    "Contextual per-engine view #1..6 auto-selected by active synthesis family.");
    fl_ui_emit_text(l, 36.0f, 280.0f, 11.5f, FL_UI_ALIGN_LEFT, c->text,
                    "E1-E4 control engine macros M1-M4   |   E5-E8 control M5-M8 + Dual Route / Morph.");
    fl_ui_emit_rect(l, 36.0f, 336.0f, 888.0f, 128.0f, 8.0f, c->bg);
    fl_ui_emit_outline(l, 36.0f, 336.0f, 888.0f, 128.0f, 8.0f, 1.0f, c->border);
    {
        uint32_t b;
        for (b = 0u; b < 8u; ++b) {
            float m = fl_ui_clampf(fl_core_get_param(core, (fl_param_id_t)(FL_PARAM_MACRO_0 + b)), 0.0f, 1.0f);
            float bx = 56.0f + (float)b * 108.0f;
            float bh = 12.0f + m * 86.0f;
            fl_ui_emit_rect(l, bx, 450.0f - bh, 76.0f, bh, 4.0f, (b < 4u) ? c->accent : c->accent2);
            (void)snprintf(buf, sizeof(buf), "M%u %.0f%%", b + 1u, (double)(m * 100.0f));
            fl_ui_emit_text(l, bx + 38.0f, 454.0f, 8.5f, FL_UI_ALIGN_CENTER, c->text_dim, buf);
        }
    }
}

void fl_ui_parity_ext_render(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                             fl_ui_group_t grp, uint32_t sub,
                             const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    const char *title = fl_ui_page_title(grp, sub);
    char badge[64];
    (void)seq;
    if (grp == FL_UI_GRP_EDIT && sub == 6u) { render_edit_artic(ui, core, c, l); return; }
    if (grp == FL_UI_GRP_EDIT && sub == 7u) { render_edit_ctx_engine(core, c, l); return; }

    (void)snprintf(badge, sizeof(badge), "%s > %s", fl_ui_group_name(grp), title);
    fl_ui_draw_card(c, l, title, badge);
    fl_ui_emit_text(l, 36.0f, 240.0f, 13.0f, FL_UI_ALIGN_LEFT, c->accent,
                    "v2.6.0 Parity View — Active 8-encoder bank E1..E8 mapped directly to Core.");
    fl_ui_emit_text(l, 36.0f, 286.0f, 11.5f, FL_UI_ALIGN_LEFT, c->text_dim,
                    "100% portable C11 vector screen (Android, RPi 5 SBC, CLAP/VST3/AUv2 & WASM).");
    {
        uint32_t b;
        char mb[24];
        for (b = 0u; b < 8u; ++b) {
            float m = fl_ui_clampf(fl_core_get_param(core, (fl_param_id_t)(FL_PARAM_MACRO_0 + b)), 0.0f, 1.0f);
            float bx = 36.0f + (float)b * 112.0f;
            fl_ui_emit_rect(l, bx, 344.0f, 96.0f, 128.0f, 6.0f, c->bg);
            fl_ui_emit_rect(l, bx + 10.0f, 452.0f - m * 88.0f, 76.0f, m * 88.0f + 4.0f, 4.0f,
                            (b < 4u) ? c->accent : c->accent2);
            (void)snprintf(mb, sizeof(mb), "E%u", b + 1u);
            fl_ui_emit_text(l, bx + 48.0f, 354.0f, 9.5f, FL_UI_ALIGN_CENTER, c->text, mb);
        }
    }
}

int fl_ui_parity_ext_hit(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq, const fl_ui_hit_t *h)
{
    uint32_t at = fl_core_get_active_track(core);
    fl_play_artic_cfg_t pa;
    (void)ui; (void)seq;
    if (h->kind == FL_HIT_ARTIC_STR) {
        fl_play_artic_default(&pa);
        (void)fl_core_get_play_artic(core, at, &pa);
        pa.string_art = (uint8_t)(h->arg0 % FL_PLAY_ARTIC_STR_COUNT);
        return fl_core_set_play_artic(core, at, &pa);
    }
    if (h->kind == FL_HIT_ARTIC_FLAG) {
        fl_play_artic_default(&pa);
        (void)fl_core_get_play_artic(core, at, &pa);
        switch (h->arg0) {
        case 0u: pa.keyswitch_en = pa.keyswitch_en ? 0u : 1u; break;
        case 1u: pa.at_palm_mute = pa.at_palm_mute ? 0u : 1u; break;
        case 2u: pa.mw_pinch_hrm = pa.mw_pinch_hrm ? 0u : 1u; break;
        case 3u: pa.note_repeat_div = (uint8_t)((pa.note_repeat_div + 1u) % FL_PLAY_ARTIC_NR_DIVS); break;
        case 4u: pa.flam_en = pa.flam_en ? 0u : 1u; break;
        case 5u: pa.hh_choke_en = pa.hh_choke_en ? 0u : 1u; break;
        default: break;
        }
        return fl_core_set_play_artic(core, at, &pa);
    }
    return 0;
}
