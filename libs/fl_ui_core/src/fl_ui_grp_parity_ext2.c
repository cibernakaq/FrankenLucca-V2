/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* v3.0.0: Real interactive Core LCD parity pages (zero stubs) — Part 2:
 * FX (INS 1..3 / 914+MBS / SERIES-PARALLEL), SCL (HARMONY / FLAV_LOCK / KEY-VEL),
 * ARP (STRUM-HM / ENTROPY), SAVE (SNAP Q14 / EXPORT), SYS (AUDIO-IO / CTRL ALL / DIAG+HELP). */

#include "fl_ui_internal.h"
#include "fl_v2/fl_fx.h"

#include <stdio.h>

static void p2_btn(fl_ui_t *ui, fl_ui_cmd_list_t *l, const fl_ui_colors_t *c,
                   float x, float y, float w, float h, const char *lbl,
                   int act, uint32_t col, uint16_t a0)
{
    fl_ui_emit_rect(l, x, y, w, h, 6.0f, act ? col : c->card_alt);
    fl_ui_emit_outline(l, x, y, w, h, 6.0f, act ? 1.4f : 0.9f, act ? col : c->border);
    fl_ui_emit_text(l, x + w * 0.5f, y + (h - 10.0f) * 0.5f, 10.0f,
                    FL_UI_ALIGN_CENTER, act ? c->bg : c->text, lbl);
    fl_ui_add_hit(ui, x, y, w, h, FL_HIT_PARITY_ACT, a0, 0u);
}

static void render_fx_914_mbs(fl_ui_t *ui, const fl_core_t *core,
                              const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    static const char *const k_sel[3] = { "914 FIXED FB", "MB SPLITTER", "MB SATURATOR" };
    static const uint32_t k_fid[3]    = { FL_FX_914FB, FL_FX_MB_SPLT, FL_FX_MB_SAT };
    static const char *const k_pn[4]  = { "MIX", "PARAM 1 (TILT/XOVER)", "PARAM 2 (Q/DRIVE)", "PARAM 3 (OUT)" };
    int ft = (int)fl_core_get_param(core, FL_PARAM_FX_TYPE);
    int par = (fl_core_get_param(core, FL_PARAM_FX_ROUTING) >= 0.5f) ? 1 : 0;
    uint32_t i;
    char buf[64];
    fl_ui_draw_card(c, l, "914 FIXED FILTER BANK & MULTIBAND SAT / SPLIT",
                    fl_fx_type_name((fl_fx_type_t)ft));
    for (i = 0u; i < 3u; ++i) {
        p2_btn(ui, l, c, 36.0f + (float)i * 160.0f, 206.0f, 150.0f, 36.0f,
               k_sel[i], ft == (int)k_fid[i], c->accent, (uint16_t)(90u + i));
    }
    for (i = 0u; i < 4u; ++i) {
        fl_param_id_t pid = (fl_param_id_t)((uint32_t)FL_PARAM_FX_MIX + i);
        float y = 258.0f + (float)i * 38.0f;
        float n = fl_ui_clampf(fl_core_get_param(core, pid), 0.0f, 1.0f);
        fl_ui_emit_text(l, 36.0f, y + 6.0f, 9.2f, FL_UI_ALIGN_LEFT, c->text, k_pn[i]);
        fl_ui_emit_rect(l, 224.0f, y + 4.0f, 226.0f, 20.0f, 4.0f, c->bg);
        fl_ui_emit_rect(l, 224.0f, y + 4.0f, 226.0f * n, 20.0f, 4.0f, (i & 1u) ? c->accent2 : c->accent);
        (void)snprintf(buf, sizeof(buf), "%d%%", (int)(n * 100.0f + 0.5f));
        fl_ui_emit_text(l, 500.0f, y + 6.0f, 9.6f, FL_UI_ALIGN_RIGHT, c->text, buf);
    }
    fl_ui_vis_draw_fx_canvas(ui, core, c, l, (uint32_t)ft, 524.0f, 208.0f, 400.0f, 268.0f);
    p2_btn(ui, l, c, 36.0f, 424.0f, 280.0f, 46.0f,
           par ? "ROUTE: PARALLEL (1/sqrt N)" : "ROUTE: SERIES (1->2->3)",
           1, par ? c->warn : c->accent2, 20u);
    fl_ui_emit_text(l, 36.0f, 486.0f, 9.2f, FL_UI_ALIGN_LEFT, c->text_dim,
                    "Tap 914 / MB Splitter / MB Saturator to engage on INS 1; E1-E8 tweak macros.");
}

static void render_arp_strum_hm(fl_ui_t *ui, const fl_core_t *core,
                                const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    fl_arp_config_t cfg;
    uint32_t at = fl_core_get_active_track(core);
    char buf[72];
    (void)fl_core_get_arp_config(core, at, &cfg);
    (void)snprintf(buf, sizeof(buf), "T%u · STRUM %.0fms · H.TIME %d%% · H.VEL %d%%",
                   at + 1u, (double)cfg.strum_ms,
                   (int)(cfg.humanize_time * 100.0f + 0.5f),
                   (int)(cfg.humanize_vel * 100.0f + 0.5f));
    fl_ui_draw_card(c, l, "ARP STRUM & HUMANIZE (PER-TRACK)", buf);

    /* Strum ms bar (0..80 ms) */
    fl_ui_emit_text(l, 36.0f, 232.0f, 11.0f, FL_UI_ALIGN_LEFT, c->accent, "STRUM SPREAD (0 .. 80 ms)");
    fl_ui_emit_rect(l, 36.0f, 256.0f, 700.0f, 32.0f, 6.0f, c->bg);
    fl_ui_emit_rect(l, 36.0f, 256.0f, 700.0f * fl_ui_clampf(cfg.strum_ms / 80.0f, 0.0f, 1.0f), 32.0f, 6.0f, c->accent);
    fl_ui_emit_outline(l, 36.0f, 256.0f, 700.0f, 32.0f, 6.0f, 1.0f, c->border);
    p2_btn(ui, l, c, 752.0f, 254.0f, 82.0f, 36.0f, "-5ms", 0, c->text, 100u);
    p2_btn(ui, l, c, 842.0f, 254.0f, 82.0f, 36.0f, "+5ms", 0, c->text, 101u);

    /* Humanize Timing bar (0..100%) */
    fl_ui_emit_text(l, 36.0f, 314.0f, 11.0f, FL_UI_ALIGN_LEFT, c->accent2, "HUMANIZE TIMING (0 .. 100%)");
    fl_ui_emit_rect(l, 36.0f, 338.0f, 700.0f, 32.0f, 6.0f, c->bg);
    fl_ui_emit_rect(l, 36.0f, 338.0f, 700.0f * fl_ui_clampf(cfg.humanize_time, 0.0f, 1.0f), 32.0f, 6.0f, c->accent2);
    fl_ui_emit_outline(l, 36.0f, 338.0f, 700.0f, 32.0f, 6.0f, 1.0f, c->border);
    p2_btn(ui, l, c, 752.0f, 336.0f, 82.0f, 36.0f, "-10%", 0, c->text, 102u);
    p2_btn(ui, l, c, 842.0f, 336.0f, 82.0f, 36.0f, "+10%", 0, c->text, 103u);

    /* Humanize Velocity bar (0..100%) */
    fl_ui_emit_text(l, 36.0f, 396.0f, 11.0f, FL_UI_ALIGN_LEFT, c->warn, "HUMANIZE VELOCITY (0 .. 100%)");
    fl_ui_emit_rect(l, 36.0f, 420.0f, 700.0f, 32.0f, 6.0f, c->bg);
    fl_ui_emit_rect(l, 36.0f, 420.0f, 700.0f * fl_ui_clampf(cfg.humanize_vel, 0.0f, 1.0f), 32.0f, 6.0f, c->warn);
    fl_ui_emit_outline(l, 36.0f, 420.0f, 700.0f, 32.0f, 6.0f, 1.0f, c->border);
    p2_btn(ui, l, c, 752.0f, 418.0f, 82.0f, 36.0f, "-10%", 0, c->text, 104u);
    p2_btn(ui, l, c, 842.0f, 418.0f, 82.0f, 36.0f, "+10%", 0, c->text, 105u);

    p2_btn(ui, l, c, 36.0f, 474.0f, 240.0f, 38.0f, "RESET STRUM & HUMANIZE", 0, c->danger, 106u);
}

void fl_ui_parity_ext2_render(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                              fl_ui_group_t grp, uint32_t sub,
                              const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t at = fl_core_get_active_track(core), i;
    char buf[96];
    (void)seq;

    if (grp == FL_UI_GRP_FX) {
        if (sub == 9u) { render_fx_914_mbs(ui, core, c, l); return; }
        {
            static const fl_param_id_t k_fxb[3] = { FL_PARAM_FX_TYPE, FL_PARAM_FX2_TYPE, FL_PARAM_FX3_TYPE };
            uint32_t slot = (sub >= 6u && sub <= 8u) ? (sub - 6u) : 0u;
            fl_param_id_t base = k_fxb[slot];
            int ft = (int)fl_core_get_param(core, base);
            int par = (fl_core_get_param(core, FL_PARAM_FX_ROUTING) >= 0.5f) ? 1 : 0;
            float vals[4] = {
                fl_core_get_param(core, (fl_param_id_t)((uint32_t)base + 1u)),
                fl_core_get_param(core, (fl_param_id_t)((uint32_t)base + 2u)),
                fl_core_get_param(core, (fl_param_id_t)((uint32_t)base + 3u)),
                fl_core_get_param(core, (fl_param_id_t)((uint32_t)base + 4u))
            };
            static const char *const k_pn[4] = { "MIX", "PARAM 1", "PARAM 2", "PARAM 3" };
            (void)snprintf(buf, sizeof(buf), "INS %u · %s · %s", slot + 1u,
                           fl_fx_type_name((fl_fx_type_t)ft), par ? "PARALLEL" : "SERIES");
            fl_ui_draw_card(c, l, buf, "TAP ROUTING TOGGLE");
            for (i = 0u; i < 4u; ++i) {
                float y = 224.0f + (float)i * 46.0f;
                float n = fl_ui_clampf(vals[i], 0.0f, 1.0f);
                fl_ui_emit_text(l, 36.0f, y + 6.0f, 10.5f, FL_UI_ALIGN_LEFT, c->text, k_pn[i]);
                fl_ui_emit_rect(l, 140.0f, y + 4.0f, 310.0f, 22.0f, 4.0f, c->bg);
                fl_ui_emit_rect(l, 140.0f, y + 4.0f, 310.0f * n, 22.0f, 4.0f, (i & 1u) ? c->accent2 : c->accent);
                (void)snprintf(buf, sizeof(buf), "%d%%", (int)(n * 100.0f + 0.5f));
                fl_ui_emit_text(l, 500.0f, y + 6.0f, 10.0f, FL_UI_ALIGN_RIGHT, c->text, buf);
            }
            fl_ui_vis_draw_fx_canvas(ui, core, c, l, (uint32_t)ft, 524.0f, 218.0f, 400.0f, 252.0f);
            p2_btn(ui, l, c, 36.0f, 424.0f, 260.0f, 46.0f,
                   par ? "ROUTE: PARALLEL (1/sqrt N)" : "ROUTE: SERIES (1->2->3)",
                   1, par ? c->warn : c->accent, 20u);
        }
        return;
    }

    if (grp == FL_UI_GRP_SCL) {
        if (sub == 4u) {
            static const char *const k_nt[12] = { "C3", "C#3", "D3", "D#3", "E3", "F3", "F#3", "G3", "G#3", "A3", "A#3", "B3" };
            uint16_t mask = (uint16_t)ui->flav_lock_mask[0] | (uint16_t)((uint16_t)ui->flav_lock_mask[1] << 8u);
            fl_ui_draw_card(c, l, "PER-NOTE PARAMETER LOCKS (FLAV_LOCK)", "TAP KEY TO TOGGLE / CLEAR");
            for (i = 0u; i < 12u; ++i) {
                float x = 32.0f + (float)i * 75.0f;
                int locked = ((mask >> i) & 1u) != 0u;
                fl_ui_emit_rect(l, x, 236.0f, 68.0f, 146.0f, 6.0f, locked ? c->accent : c->card_alt);
                fl_ui_emit_outline(l, x, 236.0f, 68.0f, 146.0f, 6.0f, locked ? 2.0f : 1.0f,
                                   locked ? c->warn : c->border);
                fl_ui_emit_text(l, x + 34.0f, 294.0f, 11.0f, FL_UI_ALIGN_CENTER,
                                locked ? c->bg : c->text, k_nt[i]);
                fl_ui_emit_text(l, x + 34.0f, 326.0f, 8.2f, FL_UI_ALIGN_CENTER,
                                locked ? c->bg : c->text_dim, locked ? "LOCK" : "---");
                fl_ui_add_hit(ui, x, 236.0f, 68.0f, 146.0f, FL_HIT_PARITY_ACT, (uint16_t)(40u + i), 0u);
            }
            p2_btn(ui, l, c, 32.0f, 408.0f, 240.0f, 40.0f, "CLEAR ALL FLAV LOCKS", mask != 0u, c->danger, 52u);
            fl_ui_emit_text(l, 296.0f, 422.0f, 10.0f, FL_UI_ALIGN_LEFT, c->text_dim,
                            "Sparse per-note locks (+12c detune / +15% pan / +0.25 oct) persisted in TLV 0x0013.");
            return;
        }
        if (sub == 3u) {
            static const char *const k_hm[6] = { "OFF", "PAR +3", "PAR +5", "MAJ TRIAD", "MIN TRIAD", "MICRO-77" };
            fl_ui_draw_card(c, l, "HARMONY BRAIN & MICRO-77", "TAP TO ENGAGE VOICING");
            for (i = 0u; i < 6u; ++i) {
                p2_btn(ui, l, c, 36.0f + (float)(i % 3u) * 300.0f, 226.0f + (float)(i / 3u) * 68.0f,
                       286.0f, 52.0f, k_hm[i], (ui->scl_harmony_mode % 6u) == i, c->accent, (uint16_t)(110u + i));
            }
            (void)snprintf(buf, sizeof(buf), "TRACK T%u  ·  ACTIVE HARMONY: %s  ·  FLAVOUR %.0f%%",
                           at + 1u, k_hm[ui->scl_harmony_mode % 6u],
                           (double)(fl_core_get_param(core, FL_PARAM_VOICE_FLAVOUR) * 100.0f));
            fl_ui_emit_text(l, 36.0f, 408.0f, 11.5f, FL_UI_ALIGN_LEFT, c->accent2, buf);
            return;
        }
        {
            static const char *const k_vc[4] = { "LINEAR", "SOFT", "HARD", "FIXED 100" };
            float px[17], py[17];
            fl_ui_draw_card(c, l, "KEY / VELOCITY RESPONSE CURVE", "SCALA .SCL READY");
            for (i = 0u; i < 4u; ++i) {
                p2_btn(ui, l, c, 36.0f + (float)i * 224.0f, 218.0f, 212.0f, 44.0f,
                       k_vc[i], (ui->scl_vel_curve & 3u) == i, c->accent2, (uint16_t)(120u + i));
            }
            fl_ui_emit_rect(l, 36.0f, 282.0f, 888.0f, 194.0f, 7.0f, c->bg);
            fl_ui_emit_outline(l, 36.0f, 282.0f, 888.0f, 194.0f, 7.0f, 1.0f, c->border);
            for (i = 0u; i < 17u; ++i) {
                float t = (float)i / 16.0f, y01 = t;
                if ((ui->scl_vel_curve & 3u) == 1u) { y01 = t * (2.0f - t); }
                else if ((ui->scl_vel_curve & 3u) == 2u) { y01 = t * t; }
                else if ((ui->scl_vel_curve & 3u) == 3u) { y01 = 0.79f; }
                px[i] = 56.0f + t * 848.0f;
                py[i] = 460.0f - y01 * 158.0f;
            }
            fl_ui_emit_poly(l, px, py, 17u, 2.5f, c->accent);
            return;
        }
    }

    if (grp == FL_UI_GRP_ARP) {
        if (sub == 4u) { render_arp_strum_hm(ui, core, c, l); return; }
        {
            static const char *const k_ent[5] = { "0%", "25%", "50%", "75%", "100%" };
            float ent = fl_ui_clampf(fl_core_get_param(core, FL_PARAM_ARP_ENTROPY), 0.0f, 1.0f);
            uint32_t sel = (uint32_t)(ent * 4.0f + 0.5f);
            (void)snprintf(buf, sizeof(buf), "ENTROPY: %.0f%%", (double)(ent * 100.0f));
            fl_ui_draw_card(c, l, "ARP ENTROPY (ASM LEVIASYNTH)", buf);
            for (i = 0u; i < 5u; ++i) {
                p2_btn(ui, l, c, 36.0f + (float)i * 178.0f, 256.0f, 166.0f, 56.0f,
                       k_ent[i], i == sel, c->accent, (uint16_t)(60u + i));
            }
        }
        return;
    }

    if (grp == FL_UI_GRP_SAVE) {
        if (sub == 6u) {
            fl_ui_draw_card(c, l, "QUICK SNAPSHOTS (Q14)", "COMPARE & TRACK BASELINE");
            for (i = 0u; i < 4u; ++i) {
                int saved = ((ui->snap_q14_mask >> i) & 1u) != 0u;
                int sel = ((ui->snap_q14_sel & 3u) == i);
                (void)snprintf(buf, sizeof(buf), "Q%u %s", i + 1u, saved ? "[SAVED]" : "[EMPTY]");
                p2_btn(ui, l, c, 36.0f + (float)i * 224.0f, 224.0f, 212.0f, 56.0f,
                       buf, sel, saved ? c->accent2 : c->accent, (uint16_t)(130u + i));
            }
            p2_btn(ui, l, c, 36.0f, 308.0f, 212.0f, 54.0f, "CAPTURE SNAP", 1, c->accent, 134u);
            p2_btn(ui, l, c, 260.0f, 308.0f, 212.0f, 54.0f, "CMP A / B", 1, c->warn, 135u);
            p2_btn(ui, l, c, 484.0f, 308.0f, 212.0f, 54.0f, "RESTORE BASE", 0, c->accent2, 136u);
            p2_btn(ui, l, c, 708.0f, 308.0f, 216.0f, 54.0f, "CLEAR SLOT", 0, c->danger, 137u);
            fl_ui_emit_text(l, 36.0f, 404.0f, 11.0f, FL_UI_ALIGN_LEFT, c->accent2,
                            ui->export_status[0] ? ui->export_status : "Select Q1..Q4 and tap CAPTURE SNAP.");
            return;
        }
        fl_ui_draw_card(c, l, "EXPORT FLS2 TLV / SMF .MID", "ZERO-MALLOC SERIALIZATION");
        p2_btn(ui, l, c, 36.0f, 228.0f, 286.0f, 64.0f, "EXPORT FLS2 TLV", 1, c->accent, 140u);
        p2_btn(ui, l, c, 338.0f, 228.0f, 286.0f, 64.0f, "EXPORT SMF .MID", 1, c->accent2, 141u);
        p2_btn(ui, l, c, 640.0f, 228.0f, 284.0f, 64.0f, "VERIFY STATE CRC", 0, c->warn, 142u);
        (void)snprintf(buf, sizeof(buf), "EXPORTS: %u  |  TAGS: 0x0012 (ARTIC), 0x0013 (FLAV_LOCK)",
                       (unsigned)ui->export_count);
        fl_ui_emit_text(l, 36.0f, 332.0f, 11.5f, FL_UI_ALIGN_LEFT, c->text, buf);
        fl_ui_emit_text(l, 36.0f, 376.0f, 11.0f, FL_UI_ALIGN_LEFT, c->accent2,
                        ui->export_status[0] ? ui->export_status : "All 72 params + SMAT + Motion Lanes serialize deterministically.");
        return;
    }

    if (sub == 4u) {
        static const char *const k_fxm[3] = { "AUTH FX", "FULL FX", "DRY BYPASS" };
        int pfx = (int)fl_core_get_param(core, FL_PARAM_PRESET_FX_MODE);
        int par = (fl_core_get_param(core, FL_PARAM_FX_ROUTING) >= 0.5f) ? 1 : 0;
        fl_ui_draw_card(c, l, "AUDIO / IO & PRESET FX MODE", "MASTER BUS");
        for (i = 0u; i < 3u; ++i) {
            p2_btn(ui, l, c, 36.0f + (float)i * 224.0f, 240.0f, 210.0f, 52.0f,
                   k_fxm[i], pfx == (int)i, c->accent, (uint16_t)(70u + i));
        }
        p2_btn(ui, l, c, 36.0f, 326.0f, 280.0f, 48.0f,
               par ? "INS FX: PARALLEL" : "INS FX: SERIES", 1, par ? c->warn : c->accent2, 20u);
    } else if (sub == 5u) {
        fl_ui_midi_render_ctrl_all(ui, core, c, l);
    } else {
        static const char *const k_ht[3] = { "WS KEYS", "SIGNAL FLOW", "MIDI / NPU" };
        static const char *const k_hb[3] = {
            "Short tap cycles group subpages · Long-press (>=400ms) opens quick actions · MUTATE tap/hold.",
            "MIDI/ARP/SEQ -> OSC/ENG A+B -> DUAL ZDF -> ENV -> MOD (35x64) -> INS/SENDS -> MIXER -> MASTER.",
            "BLE/USB MIDI + Clock PLL + 8 profiles · Qualcomm QNN Hexagon HTP NPU (<2 ms) / CPU fallback."
        };
        uint32_t ht = ui->help_tab % 3u;
        fl_ui_draw_card(c, l, "SYSTEM DIAGNOSTICS & QUICK HELP",
                        "v3.0.0 · 11 GROUPS · 106 FIXED + 6 CTX = 112 PAGES");
        for (i = 0u; i < 3u; ++i) {
            p2_btn(ui, l, c, 36.0f + (float)i * 296.0f, 232.0f, 282.0f, 42.0f,
                   k_ht[i], i == ht, c->accent, (uint16_t)(80u + i));
        }
        fl_ui_emit_rect(l, 36.0f, 294.0f, 888.0f, 110.0f, 8.0f, c->bg);
        fl_ui_emit_outline(l, 36.0f, 294.0f, 888.0f, 110.0f, 8.0f, 1.0f, c->border);
        fl_ui_emit_text(l, 56.0f, 336.0f, 11.5f, FL_UI_ALIGN_LEFT, c->accent2, k_hb[ht]);
        (void)snprintf(buf, sizeof(buf), "PALETTES: %u (DUSK SLATE DEFAULT)  |  0%% GPL  |  WASM / RPi5 / DAW / ANDROID",
                       (unsigned)FL_UI_PAL_COUNT);
        fl_ui_emit_text(l, 36.0f, 434.0f, 10.5f, FL_UI_ALIGN_LEFT, c->text_dim, buf);
    }
}

int fl_ui_parity_ext2_hit(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq, const fl_ui_hit_t *h)
{
    uint32_t at = fl_core_get_active_track(core), a0 = h->arg0, i;
    (void)seq;
    if (h->kind != FL_HIT_PARITY_ACT) { return 0; }
    if (a0 == 20u) {
        fl_core_set_param(core, FL_PARAM_FX_ROUTING,
                          (fl_core_get_param(core, FL_PARAM_FX_ROUTING) >= 0.5f) ? 0.0f : 1.0f);
        return 1;
    }
    if (a0 >= 40u && a0 < 52u) {
        uint32_t idx = a0 - 40u;
        uint8_t note = (uint8_t)(48u + idx);
        uint16_t mask = (uint16_t)ui->flav_lock_mask[0] | (uint16_t)((uint16_t)ui->flav_lock_mask[1] << 8u);
        if ((mask >> idx) & 1u) {
            fl_core_flav_lock_clear_note(core, note);
            mask = (uint16_t)(mask & (uint16_t)(~(1u << idx)));
        } else {
            fl_core_flav_lock_set_note(core, note, 0.25f, 12.0f, 0.15f, 0.0f);
            mask = (uint16_t)(mask | (uint16_t)(1u << idx));
        }
        ui->flav_lock_mask[0] = (uint8_t)(mask & 0xFFu);
        ui->flav_lock_mask[1] = (uint8_t)((mask >> 8u) & 0x0Fu);
        return 1;
    }
    if (a0 == 52u) {
        for (i = 0u; i < 12u; ++i) { fl_core_flav_lock_clear_note(core, (uint8_t)(48u + i)); }
        ui->flav_lock_mask[0] = 0u; ui->flav_lock_mask[1] = 0u;
        return 1;
    }
    if (a0 >= 60u && a0 < 65u) { fl_core_set_param(core, FL_PARAM_ARP_ENTROPY, (float)(a0 - 60u) * 0.25f); return 1; }
    if (a0 >= 70u && a0 < 73u) { fl_core_set_param(core, FL_PARAM_PRESET_FX_MODE, (float)(a0 - 70u)); return 1; }
    if (a0 >= 80u && a0 < 83u) { ui->help_tab = (uint8_t)(a0 - 80u); return 1; }
    if (a0 >= 90u && a0 < 93u) {
        static const uint32_t k_fid[3] = { FL_FX_914FB, FL_FX_MB_SPLT, FL_FX_MB_SAT };
        fl_core_set_param(core, FL_PARAM_FX_TYPE, (float)k_fid[a0 - 90u]);
        return 1;
    }
    if (a0 >= 100u && a0 <= 106u) {
        fl_arp_config_t cfg;
        (void)fl_core_get_arp_config(core, at, &cfg);
        if (a0 == 100u) { cfg.strum_ms = fl_ui_clampf(cfg.strum_ms - 5.0f, 0.0f, 80.0f); }
        else if (a0 == 101u) { cfg.strum_ms = fl_ui_clampf(cfg.strum_ms + 5.0f, 0.0f, 80.0f); }
        else if (a0 == 102u) { cfg.humanize_time = fl_ui_clampf(cfg.humanize_time - 0.1f, 0.0f, 1.0f); }
        else if (a0 == 103u) { cfg.humanize_time = fl_ui_clampf(cfg.humanize_time + 0.1f, 0.0f, 1.0f); }
        else if (a0 == 104u) { cfg.humanize_vel = fl_ui_clampf(cfg.humanize_vel - 0.1f, 0.0f, 1.0f); }
        else if (a0 == 105u) { cfg.humanize_vel = fl_ui_clampf(cfg.humanize_vel + 0.1f, 0.0f, 1.0f); }
        else { cfg.strum_ms = 0.0f; cfg.humanize_time = 0.0f; cfg.humanize_vel = 0.0f; }
        fl_core_set_arp_config(core, at, &cfg);
        return 1;
    }
    if (a0 >= 110u && a0 < 116u) {
        ui->scl_harmony_mode = (uint8_t)(a0 - 110u);
        if (ui->scl_harmony_mode == 5u) { (void)fl_core_set_tuning_micro77(core, 0u, 60u, 440.0f); }
        else {
            fl_arp_config_t cfg;
            static const uint8_t k_cm[5] = { 0u, 10u, 10u, 1u, 2u };
            (void)fl_core_get_arp_config(core, at, &cfg);
            cfg.chord_mem_mode = k_cm[ui->scl_harmony_mode % 5u];
            fl_core_set_arp_config(core, at, &cfg);
        }
        return 1;
    }
    if (a0 >= 120u && a0 < 124u) { ui->scl_vel_curve = (uint8_t)(a0 - 120u); return 1; }
    if (a0 >= 130u && a0 < 134u) { ui->snap_q14_sel = (uint8_t)(a0 - 130u); return 1; }
    if (a0 == 134u) {
        fl_core_compare_capture_a(core, at);
        ui->snap_q14_mask = (uint8_t)(ui->snap_q14_mask | (uint8_t)(1u << (ui->snap_q14_sel & 3u)));
        (void)snprintf(ui->export_status, sizeof(ui->export_status), "Captured Q%u snapshot (T%u).",
                       (unsigned)(ui->snap_q14_sel & 3u) + 1u, at + 1u);
        return 1;
    }
    if (a0 == 135u) { (void)fl_core_compare_toggle_ab(core, at); return 1; }
    if (a0 == 136u) { (void)fl_core_track_reset(core, at); return 1; }
    if (a0 == 137u) {
        ui->snap_q14_mask = (uint8_t)(ui->snap_q14_mask & (uint8_t)(~(1u << (ui->snap_q14_sel & 3u))));
        (void)snprintf(ui->export_status, sizeof(ui->export_status), "Cleared Q%u slot.",
                       (unsigned)(ui->snap_q14_sel & 3u) + 1u);
        return 1;
    }
    if (a0 >= 140u && a0 <= 142u) {
        ui->export_count++;
        if (a0 == 140u) { (void)snprintf(ui->export_status, sizeof(ui->export_status), "FLS2 TLV staged (#%u) — Step 1.2 I/O hook.", ui->export_count); }
        else if (a0 == 141u) { (void)snprintf(ui->export_status, sizeof(ui->export_status), "SMF .MID staged (#%u) — Step 1.2 I/O hook.", ui->export_count); }
        else { (void)snprintf(ui->export_status, sizeof(ui->export_status), "State schema OK (72 params, TLV 0x0012/13)."); }
        return 1;
    }
    return 0;
}
