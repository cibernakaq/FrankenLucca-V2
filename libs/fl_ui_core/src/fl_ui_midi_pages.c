/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* v3.0.0 Core Display MIDI & Control-All pages (960x600, zero globals, zero RT malloc):
 * - SYS>MIDI (Clock Int/Ext/Out, Channel/Omni, GM Bus route, Route Follow, Profile)
 * - MIDI LIB (8 SMF slots, tempo scale, GM Bus toggle, Play/Stop, Loop A/B)
 * - MIDI MIX (16-channel GM Bus compact fader / mute / solo / pan visual matrix)
 * - SYS>CC LRN (8-slot interactive table, clear/restore/persist indicator)
 * - SYS>CTRL ALL (macro broadcast toggle, capture, live offset strip, reset baseline) */

#include "fl_ui_internal.h"
#include "fl_v2/fl_midi_profiles.h"

#include <stdio.h>

static const char *const k_smf_slots[8] = {
    "01 DEMO GROOVE", "02 AMBIENT PAD", "03 ACID 303",   "04 BREAKBEAT",
    "05 BACH INVENT", "06 JAZZ WALK",   "07 CINEMATIC",  "08 USER SLOT"
};

static const char *const k_clk_modes[3] = { "INT MASTER", "EXT 0xF8 PLL", "INT + OUT TX" };

static const uint8_t k_cc_nums[8] = { 1u, 5u, 7u, 10u, 71u, 74u, 91u, 93u };
static const char *const k_cc_dsts[8] = {
    "MOD WHEEL", "PORTAMENTO", "TRACK LEVEL", "TRACK PAN",
    "ZDF RESO",  "ZDF CUTOFF", "REVERB SEND", "CHORUS SEND"
};

static const char *const k_ca_lbl[6] = {
    "CUTOFF", "RESO", "ATTACK", "RELEASE", "FX MIX", "FLAVOUR"
};
static const fl_param_id_t k_ca_pid[6] = {
    FL_PARAM_FILTER_CUTOFF, FL_PARAM_FILTER_RESO, FL_PARAM_ENV_ATTACK_MS,
    FL_PARAM_ENV_RELEASE_MS, FL_PARAM_FX_MIX, FL_PARAM_VOICE_FLAVOUR
};

static void draw_btn(fl_ui_t *ui, fl_ui_cmd_list_t *l, const fl_ui_colors_t *c,
                     float x, float y, float w, float h, const char *lbl,
                     int act, uint32_t col, uint16_t a0, uint16_t a1)
{
    fl_ui_emit_rect(l, x, y, w, h, 5.0f, act ? col : c->card_alt);
    fl_ui_emit_outline(l, x, y, w, h, 5.0f, act ? 1.4f : 0.9f, act ? col : c->border);
    fl_ui_emit_text(l, x + w * 0.5f, y + (h - 9.5f) * 0.5f, 9.2f,
                    FL_UI_ALIGN_CENTER, act ? c->bg : c->text, lbl);
    fl_ui_add_hit(ui, x, y, w, h, FL_HIT_MIDI_ACT, a0, a1);
}

static void draw_midi_view_tabs(fl_ui_t *ui, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    static const char *const k_tabs[3] = { "SYS > MIDI", "MIDI LIB", "MIDI MIX (16CH)" };
    uint32_t i;
    for (i = 0u; i < 3u; ++i) {
        draw_btn(ui, l, c, 32.0f + (float)i * 150.0f, 198.0f, 142.0f, 24.0f,
                 k_tabs[i], (ui->midi_view_mode % 3u) == i, c->accent, (uint16_t)(1u + i), 0u);
    }
}

static void render_sys_midi_cfg(fl_ui_t *ui, const fl_core_t *core,
                                const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t i;
    char buf[96];
    (void)core;
    fl_ui_draw_card(c, l, "SYS > MIDI — CLOCK, CHANNEL, GM BUS & PROFILES",
                    "UMP / MIDI 1.0 + 2.0 READY");
    draw_midi_view_tabs(ui, c, l);

    fl_ui_emit_text(l, 32.0f, 236.0f, 9.5f, FL_UI_ALIGN_LEFT, c->accent, "CLOCK SYNC MODE");
    for (i = 0u; i < 3u; ++i) {
        draw_btn(ui, l, c, 32.0f + (float)i * 224.0f, 254.0f, 212.0f, 38.0f,
                 k_clk_modes[i], (ui->midi_clk_mode % 3u) == i, c->accent, (uint16_t)(10u + i), 0u);
    }

    fl_ui_emit_text(l, 32.0f, 310.0f, 9.5f, FL_UI_ALIGN_LEFT, c->accent2, "INPUT CHANNEL");
    draw_btn(ui, l, c, 32.0f, 328.0f, 52.0f, 38.0f, "-", 0, c->text, 20u, 0u);
    if (ui->midi_ch_mode == 0u) { (void)snprintf(buf, sizeof(buf), "OMNI (ALL)"); }
    else { (void)snprintf(buf, sizeof(buf), "CH %u", (unsigned)ui->midi_ch_mode); }
    fl_ui_emit_rect(l, 90.0f, 328.0f, 150.0f, 38.0f, 5.0f, c->bg);
    fl_ui_emit_outline(l, 90.0f, 328.0f, 150.0f, 38.0f, 5.0f, 1.0f, c->accent2);
    fl_ui_emit_text(l, 165.0f, 342.0f, 11.0f, FL_UI_ALIGN_CENTER, c->accent2, buf);
    draw_btn(ui, l, c, 246.0f, 328.0f, 52.0f, 38.0f, "+", 0, c->text, 21u, 0u);

    draw_btn(ui, l, c, 320.0f, 328.0f, 286.0f, 38.0f,
             ui->midi_gm_route ? "GM BUS ROUTE: ON" : "GM BUS ROUTE: OFF",
             ui->midi_gm_route, c->warn, 22u, 0u);
    draw_btn(ui, l, c, 622.0f, 328.0f, 306.0f, 38.0f,
             ui->route_follow ? "ROUTE FOLLOW: ON" : "ROUTE FOLLOW: OFF",
             ui->route_follow, c->accent, 23u, 0u);

    fl_ui_emit_text(l, 32.0f, 386.0f, 9.5f, FL_UI_ALIGN_LEFT, c->text_dim, "HARDWARE CONTROLLER PROFILE");
    (void)snprintf(buf, sizeof(buf), "PROFILE: %s  (TAP TO CYCLE 1..8)",
                   fl_midi_profile_name((fl_midi_profile_id_t)(ui->midi_profile % FL_MPROF_COUNT)));
    draw_btn(ui, l, c, 32.0f, 404.0f, 574.0f, 40.0f, buf, 1, c->card_alt, 24u, 0u);
    draw_btn(ui, l, c, 622.0f, 404.0f, 148.0f, 40.0f, "OPEN LIB >", 1, c->accent2, 2u, 0u);
    draw_btn(ui, l, c, 780.0f, 404.0f, 148.0f, 40.0f, "OPEN MIX >", 1, c->accent, 3u, 0u);

    fl_ui_emit_text(l, 32.0f, 470.0f, 9.8f, FL_UI_ALIGN_LEFT, c->text_dim,
                    "MPE (+/-2..+/-48 st), Channel/Poly AT, CC74 Slide & 24-PPQN Clock (0xF8/FA/FB/FC) active.");
    fl_ui_emit_text(l, 32.0f, 494.0f, 9.0f, FL_UI_ALIGN_LEFT, c->accent2,
                    "LIVE: GM Bus (16ch/32v), SMF Player & MIDI 2.0 UMP 1.1 active.");
}

void fl_ui_midi_render_lib(fl_ui_t *ui, const fl_core_t *core,
                           const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t i;
    char buf[80];
    (void)core;
    (void)snprintf(buf, sizeof(buf), "SLOT %u · %.2fx · GM %s",
                   (unsigned)(ui->midi_lib_slot & 7u) + 1u,
                   (double)ui->midi_lib_tempo_scale,
                   ui->midi_gm_route ? "BUS" : "T1-T8");
    fl_ui_draw_card(c, l, "MIDI LIB — SMF FILE BROWSER, TEMPO & LOOP A/B", buf);
    draw_midi_view_tabs(ui, c, l);

    for (i = 0u; i < 8u; ++i) {
        float x = 32.0f + (float)(i & 3u) * 226.0f;
        float y = 234.0f + (float)(i >> 2u) * 52.0f;
        draw_btn(ui, l, c, x, y, 214.0f, 42.0f, k_smf_slots[i],
                 (ui->midi_lib_slot & 7u) == i, c->accent2, (uint16_t)(30u + i), 0u);
    }

    draw_btn(ui, l, c, 32.0f, 348.0f, 190.0f, 44.0f,
             ui->midi_lib_playing ? "STOP SMF []" : "PLAY SMF >",
             ui->midi_lib_playing, ui->midi_lib_playing ? c->danger : c->accent, 40u, 0u);
    draw_btn(ui, l, c, 234.0f, 348.0f, 226.0f, 44.0f,
             ui->midi_gm_route ? "ROUTE: GM 16CH BUS" : "ROUTE: TRACKS T1-T8",
             ui->midi_gm_route, c->warn, 22u, 0u);
    draw_btn(ui, l, c, 472.0f, 348.0f, 150.0f, 44.0f,
             ui->midi_lib_loop ? "LOOP: ON" : "LOOP: OFF",
             ui->midi_lib_loop, c->accent2, 41u, 0u);
    draw_btn(ui, l, c, 634.0f, 348.0f, 140.0f, 44.0f, "SET A", 0, c->text, 42u, 0u);
    draw_btn(ui, l, c, 786.0f, 348.0f, 142.0f, 44.0f, "SET B / CLR", 0, c->text, 43u, 0u);

    /* Tempo scale bar (0.5x .. 2.0x) */
    {
        float tn = fl_ui_clampf((ui->midi_lib_tempo_scale - 0.5f) / 1.5f, 0.0f, 1.0f);
        (void)snprintf(buf, sizeof(buf), "TEMPO SCALE: %.2fx (0.50x .. 2.00x)", (double)ui->midi_lib_tempo_scale);
        fl_ui_emit_rect(l, 32.0f, 410.0f, 896.0f, 30.0f, 6.0f, c->bg);
        fl_ui_emit_rect(l, 32.0f, 410.0f, 896.0f * tn, 30.0f, 6.0f, c->accent);
        fl_ui_emit_outline(l, 32.0f, 410.0f, 896.0f, 30.0f, 6.0f, 1.0f, c->border);
        fl_ui_emit_text(l, 480.0f, 420.0f, 10.0f, FL_UI_ALIGN_CENTER, c->text, buf);
        fl_ui_add_hit(ui, 32.0f, 410.0f, 896.0f, 30.0f, FL_HIT_MIDI_ACT, 44u, 0u);
    }

    /* Loop A/B range bar */
    {
        float ax = 32.0f + fl_ui_clampf(ui->midi_lib_loop_a, 0.0f, 1.0f) * 896.0f;
        float bx = 32.0f + fl_ui_clampf(ui->midi_lib_loop_b, 0.0f, 1.0f) * 896.0f;
        if (bx < ax + 8.0f) { bx = ax + 8.0f; }
        fl_ui_emit_rect(l, 32.0f, 456.0f, 896.0f, 34.0f, 6.0f, c->bg);
        fl_ui_emit_rect(l, ax, 456.0f, bx - ax, 34.0f, 6.0f, c->accent2);
        fl_ui_emit_outline(l, 32.0f, 456.0f, 896.0f, 34.0f, 6.0f, 1.0f, c->border);
        (void)snprintf(buf, sizeof(buf), "LOOP RANGE  A: %d%%   B: %d%%  (TAP BAR TO SET)",
                       (int)(ui->midi_lib_loop_a * 100.0f + 0.5f),
                       (int)(ui->midi_lib_loop_b * 100.0f + 0.5f));
        fl_ui_emit_text(l, 480.0f, 468.0f, 9.8f, FL_UI_ALIGN_CENTER, c->bg, buf);
        fl_ui_add_hit(ui, 32.0f, 456.0f, 896.0f, 34.0f, FL_HIT_MIDI_ACT, 45u, 0u);
    }
    fl_ui_emit_text(l, 32.0f, 504.0f, 9.2f, FL_UI_ALIGN_LEFT, c->text_dim,
                    "Leaves T1-T8 free when routed to 16-ch GM Bus · Step 1.2 binds fl_midi_player_*");
}

void fl_ui_midi_render_mix(fl_ui_t *ui, const fl_core_t *core,
                           const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t ch;
    char buf[24];
    (void)core;
    fl_ui_draw_card(c, l, "MIDI MIX — 16-CHANNEL GM BUS MATRIX",
                    ui->midi_gm_route ? "GM BUS: ACTIVE" : "GM BUS: STANDBY");
    draw_midi_view_tabs(ui, c, l);

    for (ch = 0u; ch < 16u; ++ch) {
        float x = 32.0f + (float)ch * 56.0f;
        float vn = fl_ui_clampf((float)ui->midi_gm_vol[ch] / 127.0f, 0.0f, 1.0f);
        float pn = fl_ui_clampf(((float)ui->midi_gm_pan[ch] + 64.0f) / 127.0f, 0.0f, 1.0f);
        int mute = (ui->midi_gm_mute[ch] != 0u);
        int solo = (ui->midi_gm_solo[ch] != 0u);
        uint32_t bar_col = mute ? c->grid : ((ch == 9u) ? c->warn : ((ch & 1u) ? c->accent2 : c->accent));

        fl_ui_emit_rect(l, x, 232.0f, 52.0f, 276.0f, 5.0f, c->bg);
        fl_ui_emit_outline(l, x, 232.0f, 52.0f, 276.0f, 5.0f, 0.8f, solo ? c->warn : c->border);

        (void)snprintf(buf, sizeof(buf), (ch == 9u) ? "DR" : "%02u", ch + 1u);
        fl_ui_emit_text(l, x + 26.0f, 238.0f, 8.8f, FL_UI_ALIGN_CENTER,
                        (ch == 9u) ? c->warn : c->text, buf);

        /* Pan indicator bar */
        fl_ui_emit_rect(l, x + 6.0f, 256.0f, 40.0f, 10.0f, 3.0f, c->card_alt);
        fl_ui_emit_line(l, x + 26.0f, 255.0f, x + 26.0f, 267.0f, 0.8f, c->border);
        fl_ui_emit_circle(l, x + 8.0f + pn * 36.0f, 261.0f, 4.0f, c->accent2);
        fl_ui_add_hit(ui, x + 4.0f, 252.0f, 44.0f, 18.0f, FL_HIT_MIDI_ACT, 53u, (uint16_t)ch);

        /* Vertical Volume Fader (0..127) */
        fl_ui_emit_rect(l, x + 15.0f, 278.0f, 22.0f, 160.0f, 3.0f, c->card_alt);
        fl_ui_emit_rect(l, x + 15.0f, 438.0f - vn * 160.0f, 22.0f, vn * 160.0f, 3.0f, bar_col);
        fl_ui_add_hit(ui, x + 6.0f, 274.0f, 40.0f, 168.0f, FL_HIT_MIDI_ACT, 50u, (uint16_t)ch);

        (void)snprintf(buf, sizeof(buf), "%u", (unsigned)ui->midi_gm_vol[ch]);
        fl_ui_emit_text(l, x + 26.0f, 444.0f, 7.6f, FL_UI_ALIGN_CENTER, c->text_dim, buf);

        /* Mute & Solo compact buttons */
        draw_btn(ui, l, c, x + 4.0f, 460.0f, 21.0f, 20.0f, "M", mute, c->danger, 51u, (uint16_t)ch);
        draw_btn(ui, l, c, x + 27.0f, 460.0f, 21.0f, 20.0f, "S", solo, c->warn, 52u, (uint16_t)ch);
    }
    fl_ui_emit_text(l, 32.0f, 516.0f, 8.8f, FL_UI_ALIGN_LEFT, c->text_dim,
                    "CH10=DRUMS · Tap fader/pan/M/S · Step 1.2 binds fl_gm_bus volume/mute/solo/pan");
}

static void render_sys_cc_learn(fl_ui_t *ui, const fl_core_t *core,
                                const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t i;
    char buf[64];
    (void)core;
    fl_ui_draw_card(c, l, "SYS > CC LRN — INTERACTIVE CC BINDING TABLE",
                    ui->midi_cc_dirty ? "UNSAVED CHANGES" : "FLC1 TLV SYNCED");
    for (i = 0u; i < 8u; ++i) {
        float x = 32.0f + (float)(i & 1u) * 456.0f;
        float y = 208.0f + (float)(i >> 1u) * 52.0f;
        int sel = ((ui->midi_cc_sel & 7u) == i);
        int on = (ui->midi_cc_active[i] != 0u);
        if (on) { (void)snprintf(buf, sizeof(buf), "SLOT %u  ·  CC %u  ->  %s", i + 1u, (unsigned)k_cc_nums[i], k_cc_dsts[i]); }
        else { (void)snprintf(buf, sizeof(buf), "SLOT %u  ·  [EMPTY / CLEARED]", i + 1u); }
        draw_btn(ui, l, c, x, y, 440.0f, 42.0f, buf, sel, on ? c->accent : c->card_alt, (uint16_t)(60u + i), 0u);
    }
    draw_btn(ui, l, c, 32.0f, 434.0f, 210.0f, 46.0f, "CLEAR SLOT", 0, c->danger, 70u, 0u);
    draw_btn(ui, l, c, 256.0f, 434.0f, 210.0f, 46.0f, "CLEAR ALL", 0, c->danger, 71u, 0u);
    draw_btn(ui, l, c, 480.0f, 434.0f, 210.0f, 46.0f, "RESTORE DEF", 1, c->card_alt, 72u, 0u);
    draw_btn(ui, l, c, 704.0f, 434.0f, 224.0f, 46.0f,
             ui->midi_cc_dirty ? "PERSIST FLC1 *" : "FLC1 PERSISTED",
             !ui->midi_cc_dirty, ui->midi_cc_dirty ? c->warn : c->accent2, 73u, 0u);
    fl_ui_emit_text(l, 32.0f, 496.0f, 9.2f, FL_UI_ALIGN_LEFT, c->text_dim,
                    "Schema-validated FLC1 TLV with IEEE CRC-32 (fl_cc_learn.h).");
}

void fl_ui_midi_render_ctrl_all(fl_ui_t *ui, const fl_core_t *core,
                                const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t i;
    char buf[64];
    (void)core;
    fl_ui_draw_card(c, l, "SYS > CTRL ALL — GLOBAL 8-TRACK MACRO BROADCAST",
                    ui->midi_ctrl_all_en ? "BROADCAST: ARMED" : "BROADCAST: SAFE");
    draw_btn(ui, l, c, 32.0f, 208.0f, 286.0f, 44.0f,
             ui->midi_ctrl_all_en ? "CTRL ALL: ON (T1-T8)" : "CTRL ALL: OFF",
             ui->midi_ctrl_all_en, ui->midi_ctrl_all_en ? c->warn : c->card_alt, 80u, 0u);
    draw_btn(ui, l, c, 336.0f, 208.0f, 286.0f, 44.0f, "CAPTURE BASELINE", 1, c->accent, 81u, 0u);
    draw_btn(ui, l, c, 640.0f, 208.0f, 288.0f, 44.0f, "RESET ALL (RESTORE)", 1, c->danger, 82u, 0u);

    for (i = 0u; i < 6u; ++i) {
        float y = 268.0f + (float)i * 36.0f;
        float dn = fl_ui_clampf(0.5f + ui->midi_ctrl_all_delta * 0.5f, 0.0f, 1.0f);
        fl_ui_emit_text(l, 36.0f, y + 6.0f, 10.0f, FL_UI_ALIGN_LEFT, c->text, k_ca_lbl[i]);
        fl_ui_emit_rect(l, 150.0f, y + 2.0f, 670.0f, 24.0f, 5.0f, c->bg);
        fl_ui_emit_line(l, 485.0f, y + 2.0f, 485.0f, y + 26.0f, 1.2f, c->border);
        fl_ui_emit_rect(l, 150.0f, y + 2.0f, 670.0f * dn, 24.0f, 5.0f,
                        ui->midi_ctrl_all_en ? ((i & 1u) ? c->accent2 : c->accent) : c->grid);
        fl_ui_emit_outline(l, 150.0f, y + 2.0f, 670.0f, 24.0f, 5.0f, 0.9f, c->border);
        fl_ui_add_hit(ui, 150.0f, y + 2.0f, 670.0f, 24.0f, FL_HIT_MIDI_ACT, (uint16_t)(90u + i), 0u);
        (void)snprintf(buf, sizeof(buf), "%+d%%", (int)(ui->midi_ctrl_all_delta * 100.0f));
        fl_ui_emit_text(l, 922.0f, y + 6.0f, 10.0f, FL_UI_ALIGN_RIGHT, c->text_dim, buf);
    }
    fl_ui_emit_text(l, 32.0f, 496.0f, 9.2f, FL_UI_ALIGN_LEFT, c->text_dim,
                    "Tap any bar while ARMED to broadcast offset via fl_core_control_all_apply_offset().");
}

int fl_ui_midi_try_render(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                          const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t sub = ui->subpage[FL_UI_GRP_SYS];
    (void)seq;
    if (ui->active_group != FL_UI_GRP_SYS) { return 0; }
    if (sub == 1u) {
        if (ui->midi_view_mode == 1u) { fl_ui_midi_render_lib(ui, core, c, l); }
        else if (ui->midi_view_mode == 2u) { fl_ui_midi_render_mix(ui, core, c, l); }
        else { render_sys_midi_cfg(ui, core, c, l); }
        return 1;
    }
    if (sub == 2u) { render_sys_cc_learn(ui, core, c, l); return 1; }
    if (sub == 5u) { fl_ui_midi_render_ctrl_all(ui, core, c, l); return 1; }
    return 0;
}

int fl_ui_midi_hit(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq,
                   const fl_ui_hit_t *h, float x, float y)
{
    uint32_t a0 = h->arg0, a1 = h->arg1, i;
    float tx = (h->w > 1.0f) ? fl_ui_clampf((x - h->x) / h->w, 0.0f, 1.0f) : 0.5f;
    float ty = (h->h > 1.0f) ? fl_ui_clampf(1.0f - (y - h->y) / h->h, 0.0f, 1.0f) : 0.5f;
    (void)seq;
    if (h->kind != FL_HIT_MIDI_ACT) { return 0; }

    if (a0 >= 1u && a0 <= 3u) { ui->midi_view_mode = (uint8_t)(a0 - 1u); return 1; }
    if (a0 >= 10u && a0 <= 12u) {
        ui->midi_clk_mode = (uint8_t)(a0 - 10u);
        /* HOOK(Step 1.2): fl_core_set_midi_clock_mode(core, ui->midi_clk_mode); */
        return 1;
    }
    if (a0 == 20u) { ui->midi_ch_mode = (uint8_t)((ui->midi_ch_mode + 16u) % 17u); return 1; }
    if (a0 == 21u) { ui->midi_ch_mode = (uint8_t)((ui->midi_ch_mode + 1u) % 17u); return 1; }
    if (a0 == 22u) {
        ui->midi_gm_route = ui->midi_gm_route ? 0u : 1u;
        fl_core_gm_bus_set_enabled(core, ui->midi_gm_route);
        return 1;
    }
    if (a0 == 23u) {
        ui->route_follow = ui->route_follow ? 0u : 1u;
        fl_core_set_route_follow(core, ui->route_follow);
        return 1;
    }
    if (a0 == 24u) { ui->midi_profile = (uint8_t)((ui->midi_profile + 1u) % FL_MPROF_COUNT); return 1; }
    if (a0 >= 30u && a0 < 38u) { ui->midi_lib_slot = (uint8_t)(a0 - 30u); return 1; }
    if (a0 == 40u) {
        ui->midi_lib_playing = ui->midi_lib_playing ? 0u : 1u;
        /* HOOK(Step 1.2): fl_core_midi_player_set_playing(core, ui->midi_lib_playing); */
        return 1;
    }
    if (a0 == 41u) { ui->midi_lib_loop = ui->midi_lib_loop ? 0u : 1u; return 1; }
    if (a0 == 42u) { ui->midi_lib_loop_a = 0.25f; if (ui->midi_lib_loop_b < 0.35f) { ui->midi_lib_loop_b = 1.0f; } return 1; }
    if (a0 == 43u) { ui->midi_lib_loop_a = 0.0f; ui->midi_lib_loop_b = 1.0f; return 1; }
    if (a0 == 44u) { ui->midi_lib_tempo_scale = 0.5f + tx * 1.5f; return 1; }
    if (a0 == 45u) {
        if (tx < ui->midi_lib_loop_b - 0.05f && tx < 0.5f) { ui->midi_lib_loop_a = tx; }
        else if (tx > ui->midi_lib_loop_a + 0.05f) { ui->midi_lib_loop_b = tx; }
        return 1;
    }
    if (a0 == 50u && a1 < 16u) {
        ui->midi_gm_vol[a1] = (uint8_t)(ty * 127.0f + 0.5f);
        fl_core_gm_bus_set_ch_vol(core, (uint8_t)a1, ui->midi_gm_vol[a1]);
        return 1;
    }
    if (a0 == 51u && a1 < 16u) {
        ui->midi_gm_mute[a1] = ui->midi_gm_mute[a1] ? 0u : 1u;
        fl_core_gm_bus_set_ch_mute(core, (uint8_t)a1, ui->midi_gm_mute[a1]);
        return 1;
    }
    if (a0 == 52u && a1 < 16u) {
        ui->midi_gm_solo[a1] = ui->midi_gm_solo[a1] ? 0u : 1u;
        fl_core_gm_bus_set_ch_solo(core, (uint8_t)a1, ui->midi_gm_solo[a1]);
        return 1;
    }
    if (a0 == 53u && a1 < 16u) {
        ui->midi_gm_pan[a1] = (int8_t)(tx * 127.0f - 64.0f);
        fl_core_gm_bus_set_ch_pan(core, (uint8_t)a1, (uint8_t)(tx * 127.0f + 0.5f));
        return 1;
    }
    if (a0 >= 60u && a0 < 68u) { ui->midi_cc_sel = (uint8_t)(a0 - 60u); return 1; }
    if (a0 == 70u) { ui->midi_cc_active[ui->midi_cc_sel & 7u] = 0u; ui->midi_cc_dirty = 1u; return 1; }
    if (a0 == 71u) { for (i = 0u; i < 8u; ++i) { ui->midi_cc_active[i] = 0u; } ui->midi_cc_dirty = 1u; return 1; }
    if (a0 == 72u) { for (i = 0u; i < 8u; ++i) { ui->midi_cc_active[i] = 1u; } ui->midi_cc_dirty = 1u; return 1; }
    if (a0 == 73u) {
        ui->midi_cc_dirty = 0u;
        /* HOOK(Step 1.2): fl_core_cc_learn_save_tlv(core); */
        return 1;
    }
    if (a0 == 80u) {
        ui->midi_ctrl_all_en = ui->midi_ctrl_all_en ? 0u : 1u;
        if (ui->midi_ctrl_all_en) { fl_core_control_all_capture(core); }
        return 1;
    }
    if (a0 == 81u) { fl_core_control_all_capture(core); ui->midi_ctrl_all_delta = 0.0f; return 1; }
    if (a0 == 82u) { fl_core_control_all_restore(core); ui->midi_ctrl_all_delta = 0.0f; return 1; }
    if (a0 >= 90u && a0 < 96u) {
        float d = tx * 2.0f - 1.0f;
        ui->midi_ctrl_all_delta = d;
        if (ui->midi_ctrl_all_en) {
            fl_core_control_all_apply_offset(core, k_ca_pid[a0 - 90u], d);
        }
        return 1;
    }
    return 0;
}
