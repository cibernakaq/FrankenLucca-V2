/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* v2.6.1: Real interactive Core LCD parity pages (zero placeholder stubs) — Part 1:
 * HOME (MACROS/PERF), EDIT (UNISON/ARTIC/CTX/PITCH/DUAL ROUTE), FLT (DRV/KEYTRK),
 * ENV (MOD/ROUT), LFO (LFO3/VIA/CORDS). Companion Part 2 in fl_ui_grp_parity_ext2.c. */

#include "fl_ui_internal.h"
#include "fl_v2/fl_fx.h"
#include "fl_v2/fl_play_artic.h"

#include <math.h>
#include <stdio.h>

void fl_ui_parity_ext2_render(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                              fl_ui_group_t grp, uint32_t sub,
                              const fl_ui_colors_t *c, fl_ui_cmd_list_t *l);
int  fl_ui_parity_ext2_hit(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq, const fl_ui_hit_t *h);

static void draw_param_bars(const fl_core_t *core, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l,
                            const char *const *labels, const fl_param_id_t *pids, uint32_t n)
{
    uint32_t i;
    char vbuf[32];
    for (i = 0u; i < n; ++i) {
        float y = 222.0f + (float)i * 42.0f;
        float val = fl_core_get_param(core, pids[i]);
        float norm = fl_ui_clampf(fl_param_to_normalized(pids[i], val), 0.0f, 1.0f);
        fl_ui_emit_text(l, 36.0f, y + 6.0f, 10.5f, FL_UI_ALIGN_LEFT, c->text, labels[i]);
        fl_ui_emit_rect(l, 224.0f, y + 4.0f, 600.0f, 20.0f, 4.0f, c->bg);
        fl_ui_emit_outline(l, 224.0f, y + 4.0f, 600.0f, 20.0f, 4.0f, 0.9f, c->border);
        fl_ui_emit_rect(l, 224.0f, y + 4.0f, 600.0f * norm, 20.0f, 4.0f,
                        (i & 1u) ? c->accent2 : c->accent);
        (void)snprintf(vbuf, sizeof(vbuf), "%d%%", (int)(norm * 100.0f + 0.5f));
        fl_ui_emit_text(l, 920.0f, y + 6.0f, 10.5f, FL_UI_ALIGN_RIGHT, c->text, vbuf);
    }
}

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
        uint8_t on[6] = { pa.keyswitch_en, pa.at_palm_mute, pa.mw_pinch_hrm,
                          (uint8_t)(pa.note_repeat_div > 0u), pa.flam_en, pa.hh_choke_en };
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
        "FM/PM ALGORITHM MATRIX (MORPH A <-> B)", "WAVETABLE 3D FRAME & SPECTRAL MORPH",
        "GRANULAR CLOUD & PER-GRAIN SCATTER", "PHYSICAL / GUITAR ARTICULATION WAVEGUIDE",
        "DUAL-SCENE A/B CROSS-MODULATION", "SPECTRAL / DDSP HARMONICS + NOISE"
    };
    char buf[96];
    uint32_t b;
    (void)snprintf(buf, sizeof(buf), "ENGINE #%u  ·  %s", eid,
                   fl_core_engine_name(core, eid) ? fl_core_engine_name(core, eid) : "SYNTH");
    fl_ui_draw_card(c, l, k_ctx_names[eid % 6u], buf);
    fl_ui_emit_rect(l, 36.0f, 232.0f, 888.0f, 232.0f, 8.0f, c->bg);
    fl_ui_emit_outline(l, 36.0f, 232.0f, 888.0f, 232.0f, 8.0f, 1.0f, c->border);
    for (b = 0u; b < 8u; ++b) {
        float m = fl_ui_clampf(fl_core_get_param(core, (fl_param_id_t)(FL_PARAM_MACRO_0 + b)), 0.0f, 1.0f);
        float bx = 56.0f + (float)b * 108.0f;
        float bh = 16.0f + m * 170.0f;
        fl_ui_emit_rect(l, bx, 434.0f - bh, 76.0f, bh, 4.0f, (b < 4u) ? c->accent : c->accent2);
        (void)snprintf(buf, sizeof(buf), "M%u %.0f%%", b + 1u, (double)(m * 100.0f));
        fl_ui_emit_text(l, bx + 38.0f, 440.0f, 9.0f, FL_UI_ALIGN_CENTER, c->text_dim, buf);
    }
}

static void render_edit_dual_route(fl_ui_t *ui, const fl_core_t *core,
                                   const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    static const char *const k_dr[4] = { "MORPH", "RING AxB", "FM A->B", "SERIES A->B" };
    static const char *const k_lb[3] = { "ENG A/B MORPH", "FM ALG MORPH", "DS CROSS MOD" };
    static const fl_param_id_t k_pid[3] = { FL_PARAM_ENGINE_MORPH, FL_PARAM_FM_ALG_MORPH, FL_PARAM_DS_CROSS_MOD };
    uint32_t dr = (uint32_t)fl_ui_clampf(fl_core_get_param(core, FL_PARAM_DUAL_ROUTE), 0.0f, 3.0f);
    uint32_t i;
    fl_ui_draw_card(c, l, "DUAL ENGINE ROUTING & FM ALGORITHM MORPH", "MINIFREAK 49 + LEVIASYNTH");
    for (i = 0u; i < 4u; ++i) {
        float x = 36.0f + (float)i * 224.0f;
        int act = (dr == i);
        fl_ui_emit_rect(l, x, 376.0f, 210.0f, 52.0f, 7.0f, act ? c->accent : c->card_alt);
        fl_ui_emit_outline(l, x, 376.0f, 210.0f, 52.0f, 7.0f, 1.2f, act ? c->accent : c->border);
        fl_ui_emit_text(l, x + 105.0f, 396.0f, 12.0f, FL_UI_ALIGN_CENTER, act ? c->bg : c->text, k_dr[i]);
        fl_ui_add_hit(ui, x, 376.0f, 210.0f, 52.0f, FL_HIT_PARITY_ACT, (uint16_t)(10u + i), 0u);
    }
    draw_param_bars(core, c, l, k_lb, k_pid, 3u);
}

void fl_ui_parity_ext_render(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                             fl_ui_group_t grp, uint32_t sub,
                             const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    if (grp == FL_UI_GRP_HOME && sub == 5u) {
        static const char *const k_lb[6] = { "MACRO 1", "MACRO 2", "MACRO 3", "MACRO 4", "MACRO 5", "MACRO 6" };
        static const fl_param_id_t k_p[6] = { FL_PARAM_MACRO_0, FL_PARAM_MACRO_1, FL_PARAM_MACRO_2, FL_PARAM_MACRO_3, FL_PARAM_MACRO_4, FL_PARAM_MACRO_5 };
        fl_ui_draw_card(c, l, "PERFORMANCE MACROS (M1..M8)", "E1..E8 LIVE BANK");
        draw_param_bars(core, c, l, k_lb, k_p, 6u);
        return;
    }
    if (grp == FL_UI_GRP_HOME && sub == 6u) {
        fl_loudness_telemetry_t ld;
        char buf[96];
        fl_core_get_loudness_telemetry(core, &ld);
        fl_ui_draw_card(c, l, "LIVE PERFORMANCE TELEMETRY", "8-TRACK WORKSTATION");
        (void)snprintf(buf, sizeof(buf), "MOMENTARY %.1f LUFS  |  SHORT-TERM %.1f LUFS  |  TP %.1f dBTP",
                       (double)ld.momentary_lufs, (double)ld.short_term_lufs, (double)ld.true_peak_db);
        fl_ui_emit_text(l, 36.0f, 240.0f, 13.0f, FL_UI_ALIGN_LEFT, c->accent, buf);
        (void)snprintf(buf, sizeof(buf), "MASTER %.0f%%  |  FX ROUTE: %s  |  DUAL ROUTE: %.0f  |  BINAURAL %.0f%%",
                       (double)(fl_core_get_param(core, FL_PARAM_MASTER_GAIN) * 100.0f),
                       fl_core_get_param(core, FL_PARAM_FX_ROUTING) >= 0.5f ? "PARALLEL" : "SERIES",
                       (double)fl_core_get_param(core, FL_PARAM_DUAL_ROUTE),
                       (double)(fl_core_get_param(core, FL_PARAM_VOICE_BINAURAL) * 100.0f));
        fl_ui_emit_text(l, 36.0f, 286.0f, 11.5f, FL_UI_ALIGN_LEFT, c->accent2, buf);
        return;
    }
    if (grp == FL_UI_GRP_EDIT && sub == 5u) {
        static const char *const k_lb[4] = { "DETUNE", "BINAURAL SPREAD", "VOICE FLAVOUR", "PULSE WIDTH" };
        static const fl_param_id_t k_p[4] = { FL_PARAM_OSC_DETUNE_CENTS, FL_PARAM_VOICE_BINAURAL, FL_PARAM_VOICE_FLAVOUR, FL_PARAM_OSC_PULSE_WIDTH };
        fl_ui_draw_card(c, l, "UNISON, BINAURAL PAIRING & ANALOG FLAVOUR", "ASM LEVIASYNTH INSPIRED");
        draw_param_bars(core, c, l, k_lb, k_p, 4u);
        return;
    }
    if (grp == FL_UI_GRP_EDIT && sub == 6u) { render_edit_artic(ui, core, c, l); return; }
    if (grp == FL_UI_GRP_EDIT && sub == 7u) { render_edit_ctx_engine(core, c, l); return; }
    if (grp == FL_UI_GRP_EDIT && sub == 8u) {
        static const char *const k_lb[3] = { "PORTAMENTO / GLIDE", "MPE PITCH RANGE", "DETUNE CENTS" };
        static const fl_param_id_t k_p[3] = { FL_PARAM_PORTAMENTO_MS, FL_PARAM_MPE_PITCH_RANGE, FL_PARAM_OSC_DETUNE_CENTS };
        fl_ui_draw_card(c, l, "PITCH, PORTAMENTO & MPE BEND RANGE", "TRACK ACTIVE");
        draw_param_bars(core, c, l, k_lb, k_p, 3u);
        return;
    }
    if (grp == FL_UI_GRP_EDIT && sub == 9u) { render_edit_dual_route(ui, core, c, l); return; }
    if (grp == FL_UI_GRP_FLT && (sub == 4u || sub == 5u)) {
        static const char *const k_lb[5] = { "FLT 1 CUTOFF", "FLT 1 RESO", "FLT 1 DRIVE (ADAA2)", "FLT 2 CUTOFF", "FILTER MORPH" };
        static const fl_param_id_t k_p[5] = { FL_PARAM_FILTER_CUTOFF, FL_PARAM_FILTER_RESO, FL_PARAM_FILTER_DRIVE, FL_PARAM_FILTER2_CUTOFF, FL_PARAM_FILTER_MORPH };
        fl_ui_draw_card(c, l, (sub == 4u) ? "FILTER DRIVE & ADAA2 SATURATION" : "FILTER KEYTRACK & DUAL CUTOFF", "ZDF 1 + 2");
        draw_param_bars(core, c, l, k_lb, k_p, 5u);
        return;
    }
    if (grp == FL_UI_GRP_ENV && (sub == 4u || sub == 5u)) {
        static const char *const k_lb[4] = { "ATTACK MS", "DECAY MS", "SUSTAIN", "RELEASE MS" };
        static const fl_param_id_t k_p[4] = { FL_PARAM_ENV_ATTACK_MS, FL_PARAM_ENV_DECAY_MS, FL_PARAM_ENV_SUSTAIN, FL_PARAM_ENV_RELEASE_MS };
        fl_ui_draw_card(c, l, (sub == 4u) ? "MOD ENVELOPE & SHAPING" : "ENVELOPE ROUTING (SMAT 35x64)", "ACTIVE TRACK");
        draw_param_bars(core, c, l, k_lb, k_p, 4u);
        return;
    }
    if (grp == FL_UI_GRP_LFO && sub >= 5u) {
        uint32_t at = fl_core_get_active_track(core), r;
        char buf[80];
        fl_ui_draw_card(c, l, (sub == 5u) ? "LFO 3 RATE & DEPTH" : "SMAT 35x64 ACTIVE CORDS & VIA",
                        "LIVE MATRIX VIEW");
        for (r = 0u; r < 6u; ++r) {
            fl_smat_slot_t sl;
            if (!fl_core_get_smat_slot(core, at, r, &sl)) { continue; }
            (void)snprintf(buf, sizeof(buf), "SLOT #%02u  |  SRC:%02u -> DST:%02u  |  VIA:%02u  |  AMT:%+.2f  |  %s",
                           r + 1u, (unsigned)sl.src, (unsigned)sl.dst, (unsigned)sl.via_src,
                           (double)sl.amount, sl.bypass ? "BYP" : "ON");
            fl_ui_emit_text(l, 36.0f, 226.0f + (float)r * 38.0f, 11.0f, FL_UI_ALIGN_LEFT,
                            sl.bypass ? c->text_dim : c->accent2, buf);
        }
        return;
    }
    fl_ui_parity_ext2_render(ui, core, seq, grp, sub, c, l);
}

int fl_ui_parity_ext_hit(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq, const fl_ui_hit_t *h)
{
    uint32_t at = fl_core_get_active_track(core);
    fl_play_artic_cfg_t pa;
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
    if (h->kind == FL_HIT_PARITY_ACT && h->arg0 >= 10u && h->arg0 < 14u) {
        fl_core_set_param(core, FL_PARAM_DUAL_ROUTE, (float)(h->arg0 - 10u));
        return 1;
    }
    return fl_ui_parity_ext2_hit(ui, core, seq, h);
}
