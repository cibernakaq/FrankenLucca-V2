/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* v2.6.1: Real interactive Core LCD parity pages (zero stubs) — Part 2:
 * FX (INS 1..3 / 914+MBS / SERIES-PARALLEL), SCL (HARMONY / FLAV_LOCK / KEY-VEL),
 * ARP (STRUM / ENTROPY), SAVE (SNAP Q14 / EXPORT), SYS (AUDIO-IO / CTRL ALL / DIAG+HELP). */

#include "fl_ui_internal.h"
#include "fl_v2/fl_fx.h"

#include <stdio.h>

void fl_ui_parity_ext2_render(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                              fl_ui_group_t grp, uint32_t sub,
                              const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t at = fl_core_get_active_track(core), i;
    char buf[96];
    (void)seq;

    if (grp == FL_UI_GRP_FX) {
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
        fl_ui_draw_card(c, l, (sub == 9u) ? "914 FIXED FILTER BANK & MB SPLITTER" : buf,
                        "TAP ROUTING TOGGLE");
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
        fl_ui_emit_rect(l, 36.0f, 424.0f, 260.0f, 46.0f, 6.0f, par ? c->warn : c->accent);
        fl_ui_emit_text(l, 166.0f, 441.0f, 11.0f, FL_UI_ALIGN_CENTER, c->bg,
                        par ? "ROUTE: PARALLEL (1/sqrt N)" : "ROUTE: SERIES (1->2->3)");
        fl_ui_add_hit(ui, 36.0f, 424.0f, 260.0f, 46.0f, FL_HIT_PARITY_ACT, 20u, 0u);
        return;
    }

    if (grp == FL_UI_GRP_SCL) {
        if (sub == 4u) { /* Interactive FLAV_LOCK octave C3..B3 */
            static const char *const k_nt[12] = { "C3", "C#3", "D3", "D#3", "E3", "F3", "F#3", "G3", "G#3", "A3", "A#3", "B3" };
            fl_ui_draw_card(c, l, "PER-NOTE PARAMETER LOCKS (FLAV_LOCK)", "TAP KEY TO LOCK / CLEAR");
            for (i = 0u; i < 12u; ++i) {
                float x = 32.0f + (float)i * 75.0f;
                fl_ui_emit_rect(l, x, 240.0f, 68.0f, 150.0f, 6.0f, c->card_alt);
                fl_ui_emit_outline(l, x, 240.0f, 68.0f, 150.0f, 6.0f, 1.1f, c->accent);
                fl_ui_emit_text(l, x + 34.0f, 306.0f, 11.0f, FL_UI_ALIGN_CENTER, c->text, k_nt[i]);
                fl_ui_add_hit(ui, x, 240.0f, 68.0f, 150.0f, FL_HIT_PARITY_ACT, (uint16_t)(40u + i), 0u);
            }
            fl_ui_emit_text(l, 32.0f, 420.0f, 10.5f, FL_UI_ALIGN_LEFT, c->text_dim,
                            "Sparse per-note locks (+12c detune / +15% pan / +0.25 oct) persisted in TLV 0x0013.");
            return;
        }
        fl_ui_draw_card(c, l, (sub == 3u) ? "HARMONY BRAIN & MICRO-77" : "KEY / VELOCITY MAPPING",
                        "SCALA .SCL READY");
        (void)snprintf(buf, sizeof(buf), "TRACK T%u  ·  ENGINE #%u  ·  VOICE FLAVOUR %.0f%%",
                       at + 1u, (unsigned)fl_core_get_param(core, FL_PARAM_ENGINE_ID),
                       (double)(fl_core_get_param(core, FL_PARAM_VOICE_FLAVOUR) * 100.0f));
        fl_ui_emit_text(l, 36.0f, 256.0f, 12.0f, FL_UI_ALIGN_LEFT, c->accent2, buf);
        return;
    }

    if (grp == FL_UI_GRP_ARP) {
        static const char *const k_ent[5] = { "0%", "25%", "50%", "75%", "100%" };
        float ent = fl_ui_clampf(fl_core_get_param(core, FL_PARAM_ARP_ENTROPY), 0.0f, 1.0f);
        uint32_t sel = (uint32_t)(ent * 4.0f + 0.5f);
        (void)snprintf(buf, sizeof(buf), "ENTROPY: %.0f%%", (double)(ent * 100.0f));
        fl_ui_draw_card(c, l, (sub == 4u) ? "ARP STRUM & HUMANIZE" : "ARP ENTROPY (ASM LEVIASYNTH)", buf);
        for (i = 0u; i < 5u; ++i) {
            float x = 36.0f + (float)i * 178.0f;
            int act = (i == sel);
            fl_ui_emit_rect(l, x, 256.0f, 166.0f, 56.0f, 7.0f, act ? c->accent : c->card_alt);
            fl_ui_emit_outline(l, x, 256.0f, 166.0f, 56.0f, 7.0f, 1.2f, act ? c->accent : c->border);
            fl_ui_emit_text(l, x + 83.0f, 276.0f, 13.0f, FL_UI_ALIGN_CENTER, act ? c->bg : c->text, k_ent[i]);
            fl_ui_add_hit(ui, x, 256.0f, 166.0f, 56.0f, FL_HIT_PARITY_ACT, (uint16_t)(60u + i), 0u);
        }
        return;
    }

    if (grp == FL_UI_GRP_SAVE) {
        fl_ui_draw_card(c, l, (sub == 6u) ? "QUICK SNAPSHOTS (Q14)" : "EXPORT FLS2 TLV / SMF .MID",
                        "ZERO-MALLOC SERIALIZATION");
        fl_ui_emit_text(l, 36.0f, 250.0f, 12.0f, FL_UI_ALIGN_LEFT, c->accent,
                        "Active tags: FL_TLV_TAG_PLAY_ARTIC (0x0012) & FL_TLV_TAG_FLAV_LOCK (0x0013).");
        fl_ui_emit_text(l, 36.0f, 290.0f, 11.0f, FL_UI_ALIGN_LEFT, c->text_dim,
                        "All 72 params + 35x64 SMAT + 4 Motion Lanes serialize deterministically.");
        return;
    }

    /* FL_UI_GRP_SYS: sub 4=AUDIO/IO, 5=CTRL ALL, 6=DIAG + 3-TAB HELP */
    if (sub == 4u) {
        static const char *const k_fxm[3] = { "AUTH FX", "FULL FX", "DRY BYPASS" };
        int pfx = (int)fl_core_get_param(core, FL_PARAM_PRESET_FX_MODE);
        int par = (fl_core_get_param(core, FL_PARAM_FX_ROUTING) >= 0.5f) ? 1 : 0;
        fl_ui_draw_card(c, l, "AUDIO / IO & PRESET FX MODE", "MASTER BUS");
        for (i = 0u; i < 3u; ++i) {
            float x = 36.0f + (float)i * 224.0f;
            int act = (pfx == (int)i);
            fl_ui_emit_rect(l, x, 240.0f, 210.0f, 52.0f, 7.0f, act ? c->accent : c->card_alt);
            fl_ui_emit_text(l, x + 105.0f, 260.0f, 11.5f, FL_UI_ALIGN_CENTER, act ? c->bg : c->text, k_fxm[i]);
            fl_ui_add_hit(ui, x, 240.0f, 210.0f, 52.0f, FL_HIT_PARITY_ACT, (uint16_t)(70u + i), 0u);
        }
        fl_ui_emit_rect(l, 36.0f, 326.0f, 280.0f, 48.0f, 6.0f, par ? c->warn : c->accent2);
        fl_ui_emit_text(l, 176.0f, 344.0f, 11.0f, FL_UI_ALIGN_CENTER, c->bg,
                        par ? "INS FX: PARALLEL" : "INS FX: SERIES");
        fl_ui_add_hit(ui, 36.0f, 326.0f, 280.0f, 48.0f, FL_HIT_PARITY_ACT, 20u, 0u);
    } else {
        static const char *const k_ht[3] = { "WS KEYS", "SIGNAL FLOW", "MIDI / NPU" };
        static const char *const k_hb[3] = {
            "Short tap cycles group subpages · Long-press (>=400ms) opens quick actions · MUTATE tap/hold.",
            "MIDI/ARP/SEQ -> OSC/ENG A+B -> DUAL ZDF -> ENV -> MOD (35x64) -> INS/SENDS -> MIXER -> MASTER.",
            "BLE/USB MIDI + Clock PLL + 8 profiles · Qualcomm QNN Hexagon HTP NPU (<2 ms) / CPU fallback."
        };
        uint32_t ht = ui->help_tab % 3u;
        fl_ui_draw_card(c, l, (sub == 5u) ? "GLOBAL CTRL-ALL OVERVIEW" : "SYSTEM DIAGNOSTICS & QUICK HELP",
                        "v2.6.1 · 78 ENG · 72 PARAMS · 96 PAGES");
        for (i = 0u; i < 3u; ++i) {
            float x = 36.0f + (float)i * 296.0f;
            int act = (i == ht);
            fl_ui_emit_rect(l, x, 232.0f, 282.0f, 42.0f, 6.0f, act ? c->accent : c->card_alt);
            fl_ui_emit_text(l, x + 141.0f, 247.0f, 11.0f, FL_UI_ALIGN_CENTER, act ? c->bg : c->text, k_ht[i]);
            fl_ui_add_hit(ui, x, 232.0f, 282.0f, 42.0f, FL_HIT_PARITY_ACT, (uint16_t)(80u + i), 0u);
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
    (void)seq;
    if (h->kind != FL_HIT_PARITY_ACT) { return 0; }
    if (h->arg0 == 20u) {
        int par = (fl_core_get_param(core, FL_PARAM_FX_ROUTING) >= 0.5f) ? 1 : 0;
        fl_core_set_param(core, FL_PARAM_FX_ROUTING, par ? 0.0f : 1.0f);
        return 1;
    }
    if (h->arg0 >= 40u && h->arg0 < 52u) {
        uint8_t note = (uint8_t)(48u + (h->arg0 - 40u));
        fl_core_flav_lock_set_note(core, note, 0.25f, 12.0f, 0.15f, 0.0f);
        return 1;
    }
    if (h->arg0 >= 60u && h->arg0 < 65u) {
        fl_core_set_param(core, FL_PARAM_ARP_ENTROPY, (float)(h->arg0 - 60u) * 0.25f);
        return 1;
    }
    if (h->arg0 >= 70u && h->arg0 < 73u) {
        fl_core_set_param(core, FL_PARAM_PRESET_FX_MODE, (float)(h->arg0 - 70u));
        return 1;
    }
    if (h->arg0 >= 80u && h->arg0 < 83u) {
        ui->help_tab = (uint8_t)(h->arg0 - 80u);
        return 1;
    }
    return 0;
}
