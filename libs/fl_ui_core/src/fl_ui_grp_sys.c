/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* v2.3.0 Group 10 (SYS: 5p) — Display/27 Themes, MIDI/Clock, CC Learn, Assets, Diag/Bench. */

#include "fl_ui_internal.h"
#include "fl_v2/fl_bench.h"
#include "fl_v2/fl_presets.h"

#include <stdio.h>

static void render_sys_midi(fl_ui_t *ui, const fl_core_t *core,
                            const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    (void)core;
    fl_ui_draw_card(c, l, "MIDI ROUTING, MPE & CLOCK SYNC", "PORTABLE CORE SETTINGS");
    fl_ui_emit_rect(l, 32.0f, 232.0f, 280.0f, 48.0f, 6.0f, ui->route_follow ? c->accent : c->card_alt);
    fl_ui_emit_text(l, 172.0f, 249.0f, 12.0f, FL_UI_ALIGN_CENTER, ui->route_follow ? c->bg : c->text,
                    ui->route_follow ? "ROUTE FOLLOW: ON" : "ROUTE FOLLOW: OFF");
    fl_ui_add_hit(ui, 32.0f, 232.0f, 280.0f, 48.0f, FL_HIT_SYS_FOLLOW, 0u, 0u);
    fl_ui_emit_text(l, 32.0f, 308.0f, 12.0f, FL_UI_ALIGN_LEFT, c->accent2,
                    "MIDI Clock Sync: 0xF8 / 0xFA / 0xFB / 0xFC In/Out supported via fl_midi_clock.");
    fl_ui_emit_text(l, 32.0f, 344.0f, 11.5f, FL_UI_ALIGN_LEFT, c->text,
                    "MPE Expression: Per-channel Pitch Bend (+/-2..+/-48 st), Channel/Poly Pressure, CC74 Slide.");
    fl_ui_emit_text(l, 32.0f, 380.0f, 11.5f, FL_UI_ALIGN_LEFT, c->text_dim,
                    "8 Hardware Controller Profiles (Launchkey, Launchpad, Arturia, Akai, M-Audio, Nektar, Generic).");
}

static void render_sys_cc(const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    fl_ui_draw_card(c, l, "MIDI CC LEARN TABLE (TLV PERSISTED)", "fl_cc_learn.h");
    fl_ui_emit_text(l, 36.0f, 246.0f, 12.0f, FL_UI_ALIGN_LEFT, c->accent,
                    "CC 1 -> Mod Wheel   |   CC 5 -> Glide   |   CC 7 -> Track Level   |   CC 10 -> Pan");
    fl_ui_emit_text(l, 36.0f, 286.0f, 12.0f, FL_UI_ALIGN_LEFT, c->accent2,
                    "CC 56-63 -> Macros 1-8   |   CC 71 -> Reso   |   CC 74 -> Cutoff / MPE Slide");
    fl_ui_emit_text(l, 36.0f, 326.0f, 12.0f, FL_UI_ALIGN_LEFT, c->text,
                    "CC 85-88 -> XYZ Pad   |   CC 91/93/94 -> Rev/Chor/Dly   |   CC 120/123 -> Panic");
    fl_ui_emit_text(l, 36.0f, 382.0f, 11.0f, FL_UI_ALIGN_LEFT, c->text_dim,
                    "Custom CC Learn bindings persist automatically in little-endian FLV2 TLV state.");
}

static void render_sys_assets(fl_ui_t *ui, const fl_core_t *core,
                              const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t at = fl_core_get_active_track(core);
    int wasm = fl_core_is_user_wasm_loaded(core, at);
    char buf[80];
    fl_ui_draw_card(c, l, "ASSETS: SOUNDFONTS (.SF2), WASM & UPOLS IR", "ZERO RT MALLOC");
    (void)snprintf(buf, sizeof(buf), "ROMPLER-SF LOADED ZONES: %u", fl_core_get_rompler_zone_count(core));
    fl_ui_emit_text(l, 36.0f, 246.0f, 14.0f, FL_UI_ALIGN_LEFT, c->accent, buf);
    (void)snprintf(buf, sizeof(buf), "USER DSP WASM (T%u): %s", at + 1u, wasm ? "ACTIVE" : "EMPTY");
    fl_ui_emit_text(l, 36.0f, 294.0f, 14.0f, FL_UI_ALIGN_LEFT, wasm ? c->accent2 : c->text_dim, buf);
    if (wasm) {
        fl_ui_emit_rect(l, 420.0f, 286.0f, 150.0f, 34.0f, 6.0f, c->danger);
        fl_ui_emit_text(l, 495.0f, 297.0f, 11.0f, FL_UI_ALIGN_CENTER, c->bg, "UNLOAD WASM");
        fl_ui_add_hit(ui, 420.0f, 286.0f, 150.0f, 34.0f, FL_HIT_WASM_UNLOAD, 0u, 0u);
    }
    fl_ui_emit_text(l, 36.0f, 354.0f, 12.0f, FL_UI_ALIGN_LEFT, c->text,
                    "UPOLS Convolution IR Loader: Ready (fl_core_load_conv_ir).");
    fl_ui_emit_text(l, 36.0f, 394.0f, 12.0f, FL_UI_ALIGN_LEFT, c->text_dim,
                    "DX7 .SYX Importer: Ready (fl_core_load_fm6_syx)  ·  User .FXP Importer: fl_fxp.c");
}

static void render_sys_diag(fl_ui_t *ui, const fl_core_t *core,
                            const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    fl_loudness_telemetry_t loud;
    char buf[96];
    fl_core_get_loudness_telemetry(core, &loud);
    fl_ui_draw_card(c, l, "DIAGNOSTICS, BENCHMARK & ABOUT", "APACHE-2.0 · OPEN-CORE · NPU READY");
    (void)snprintf(buf, sizeof(buf), "Core: %s   |   Engines: %u   |   Presets: %u",
                   fl_core_version_string(), fl_core_engine_count(core), fl_preset_count());
    fl_ui_emit_text(l, 36.0f, 236.0f, 14.0f, FL_UI_ALIGN_LEFT, c->text, buf);
    (void)snprintf(buf, sizeof(buf), "Active Voices: %u / 32   |   SPSC Drops: %llu",
                   fl_core_active_voices(core), (unsigned long long)fl_core_get_dropped_events(core));
    fl_ui_emit_text(l, 36.0f, 276.0f, 13.5f, FL_UI_ALIGN_LEFT, c->text_dim, buf);
    (void)snprintf(buf, sizeof(buf), "BS.1770-4 M: %.1f  S: %.1f  I: %.1f LUFS  |  TP: %.1f dBTP",
                   (double)loud.momentary_lufs, (double)loud.short_term_lufs,
                   (double)loud.integrated_lufs, (double)loud.true_peak_db);
    fl_ui_emit_text(l, 36.0f, 316.0f, 13.0f, FL_UI_ALIGN_LEFT, c->accent2, buf);

    fl_ui_emit_rect(l, 36.0f, 376.0f, 280.0f, 52.0f, 7.0f, c->accent);
    fl_ui_emit_text(l, 176.0f, 395.0f, 13.0f, FL_UI_ALIGN_CENTER, c->bg, "RUN 32-VOICE BENCH");
    fl_ui_add_hit(ui, 36.0f, 376.0f, 280.0f, 52.0f, FL_HIT_SYS_BENCH, 0u, 0u);
    if (ui->bench_valid) {
        (void)snprintf(buf, sizeof(buf), "p50: %.1f us  ·  p99: %.1f us  ·  RT Margin: %.0f%%",
                       (double)ui->bench_p50_us, (double)ui->bench_p99_us, (double)ui->bench_margin_pct);
        fl_ui_emit_text(l, 340.0f, 395.0f, 13.0f, FL_UI_ALIGN_LEFT, c->warn, buf);
    }
}

void fl_ui_grp_sys_render(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                          const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t sub = ui->subpage[FL_UI_GRP_SYS];
    if (sub == 0u) { fl_ui_render_sys(ui, core, seq, c, l); }
    else if (sub == 1u) { render_sys_midi(ui, core, c, l); }
    else if (sub == 2u) { render_sys_cc(c, l); }
    else if (sub == 3u) { render_sys_assets(ui, core, c, l); }
    else if (sub == 6u) { render_sys_diag(ui, core, c, l); }
    else { fl_ui_parity_ext_render(ui, core, seq, FL_UI_GRP_SYS, sub, c, l); }
}

int fl_ui_grp_sys_hit(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq, const fl_ui_hit_t *h)
{
    (void)seq;
    if (h->kind == FL_HIT_WASM_UNLOAD) {
        fl_core_unload_user_wasm(core, fl_core_get_active_track(core));
        return 1;
    }
    if (h->kind == FL_HIT_SYS_BENCH) {
        fl_bench_result_t br;
        fl_core_run_stress_bench(0u, 48000.0, &br);
        ui->bench_valid = 1u;
        ui->bench_p50_us = br.p50_us;
        ui->bench_p99_us = br.p99_us;
        ui->bench_margin_pct = br.rt_margin_pct;
        return 1;
    }
    return 0;
}
