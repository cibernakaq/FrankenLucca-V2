/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Full Core-First 30-mode Arpeggiator page inside libs/fl_ui_core (PG 7/9 subpage 1).
 * Replaces host-only floating ARP dialogs so RPi 5, DAW GUIs, WASM, and Studio Pro
 * share identical interactive ARP controls and 8-encoder mappings. */

#include "fl_ui_internal.h"

#include <math.h>
#include <stdio.h>

static const char *const k_arp_modes[30] = {
    "UP", "DOWN", "UP-DN", "DN-UP", "RANDOM", "AS PLAY", "CHORD", "EUCLID",
    "UP-DN+", "DN-UP+", "CONVRG", "DIVRG", "CV-DV", "THUMB+", "THUMB-", "PINKY+",
    "PINKY-", "BROWN", "EU-CHD", "POLY3:2", "POLY5:4", "STRM UP", "STRM DN", "BOUNCE",
    "OCT JMP", "BASSLN", "ACID303", "TRNC16", "BRKN-3", "GLISS"
};

static const char *const k_arp_chords[13] = {
    "OFF", "MAJ", "MIN", "SUS2", "SUS4", "MAJ7", "MIN7",
    "DOM7", "MAJ9", "MIN9", "5TH", "OCT", "DIM7"
};

static const char *const k_arp_divs[10] = {
    "1/1", "1/2", "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/4D", "1/8D"
};

static uint8_t clamp_u8_i(int32_t v, int32_t lo, int32_t hi)
{
    if (v < lo) { return (uint8_t)lo; }
    if (v > hi) { return (uint8_t)hi; }
    return (uint8_t)v;
}

static void draw_stepper(fl_ui_t *ui, fl_ui_cmd_list_t *l, const fl_ui_colors_t *c,
                         float x, float y, float w, const char *label, const char *val,
                         uint16_t dec_arg, uint16_t inc_arg)
{
    fl_ui_emit_rect(l, x, y, w, 40.0f, 5.0f, c->panel);
    fl_ui_emit_outline(l, x, y, w, 40.0f, 5.0f, 1.0f, c->border);
    fl_ui_emit_text(l, x + w * 0.5f, y + 4.0f, 8.2f, FL_UI_ALIGN_CENTER, c->text_dim, label);
    fl_ui_emit_text(l, x + w * 0.5f, y + 19.0f, 11.5f, FL_UI_ALIGN_CENTER, c->text, val);

    fl_ui_emit_rect(l, x + 3.0f, y + 16.0f, 20.0f, 20.0f, 3.0f, c->card_alt);
    fl_ui_emit_text(l, x + 13.0f, y + 20.0f, 11.0f, FL_UI_ALIGN_CENTER, c->accent, "-");
    fl_ui_add_hit(ui, x + 2.0f, y + 14.0f, 24.0f, 24.0f, FL_HIT_ARP_CTL, dec_arg, 0u);

    fl_ui_emit_rect(l, x + w - 23.0f, y + 16.0f, 20.0f, 20.0f, 3.0f, c->card_alt);
    fl_ui_emit_text(l, x + w - 13.0f, y + 20.0f, 11.0f, FL_UI_ALIGN_CENTER, c->accent, "+");
    fl_ui_add_hit(ui, x + w - 26.0f, y + 14.0f, 24.0f, 24.0f, FL_HIT_ARP_CTL, inc_arg, 0u);
}

void fl_ui_render_arp(fl_ui_t *ui, const fl_core_t *core,
                      const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    fl_arp_config_t cfg;
    uint32_t at = fl_core_get_active_track(core);
    uint32_t i, n, k;
    float cx = 152.0f, cy = 344.0f, rad = 102.0f;
    char buf[48];
    (void)fl_core_get_arp_config(core, at, &cfg);
    n = (cfg.euclid_n > 0u && cfg.euclid_n <= 32u) ? cfg.euclid_n : 16u;
    k = (cfg.euclid_k <= n) ? cfg.euclid_k : n;

    /* Left panel: ON/OFF, LATCH & Euclidean Necklace */
    fl_ui_emit_rect(l, 12.0f, 138.0f, 280.0f, 404.0f, 8.0f, c->card);
    fl_ui_emit_outline(l, 12.0f, 138.0f, 280.0f, 404.0f, 8.0f, 1.0f, c->border);

    fl_ui_emit_rect(l, 24.0f, 150.0f, 122.0f, 34.0f, 5.0f, cfg.enabled ? c->accent : c->card_alt);
    fl_ui_emit_text(l, 85.0f, 161.0f, 11.0f, FL_UI_ALIGN_CENTER,
                    cfg.enabled ? c->bg : c->text, cfg.enabled ? "ARP: ON" : "ARP: OFF");
    fl_ui_add_hit(ui, 24.0f, 150.0f, 122.0f, 34.0f, FL_HIT_ARP_CTL, 0u, 0u);

    fl_ui_emit_rect(l, 156.0f, 150.0f, 122.0f, 34.0f, 5.0f, cfg.latch ? c->warn : c->card_alt);
    fl_ui_emit_text(l, 217.0f, 161.0f, 11.0f, FL_UI_ALIGN_CENTER,
                    cfg.latch ? c->bg : c->text, cfg.latch ? "LATCH: ON" : "LATCH: OFF");
    fl_ui_add_hit(ui, 156.0f, 150.0f, 122.0f, 34.0f, FL_HIT_ARP_CTL, 1u, 0u);

    fl_ui_emit_outline(l, cx - rad, cy - rad, rad * 2.0f, rad * 2.0f, rad, 1.5f, c->grid);
    for (i = 0u; i < n; ++i) {
        float ang = -1.5707963f + 6.2831853f * ((float)i / (float)n);
        float px = cx + cosf(ang) * rad;
        float py = cy + sinf(ang) * rad;
        int hit = (((i + 1u) * k) / n) > ((i * k) / n);
        fl_ui_emit_circle(l, px, py, hit ? 7.5f : 3.5f, hit ? c->accent : c->grid);
    }
    (void)snprintf(buf, sizeof(buf), "E(%u,%u)", k, n);
    fl_ui_emit_text(l, cx, cy - 10.0f, 18.0f, FL_UI_ALIGN_CENTER, c->text, buf);
    (void)snprintf(buf, sizeof(buf), "T%u · FLA3 v2", at + 1u);
    fl_ui_emit_text(l, cx, cy + 16.0f, 9.5f, FL_UI_ALIGN_CENTER, c->accent2, buf);

    /* Euclid K / N / Ratchet / Spread steppers */
    (void)snprintf(buf, sizeof(buf), "%u", k);
    draw_stepper(ui, l, c, 24.0f, 464.0f, 122.0f, "EUCLID K", buf, 10u, 11u);
    (void)snprintf(buf, sizeof(buf), "%u", n);
    draw_stepper(ui, l, c, 156.0f, 464.0f, 122.0f, "EUCLID N", buf, 12u, 13u);

    /* Right panel: Core controls + 30-mode grid + 13 Chord Memory chips */
    fl_ui_emit_rect(l, 304.0f, 138.0f, 644.0f, 404.0f, 8.0f, c->card);
    fl_ui_emit_outline(l, 304.0f, 138.0f, 644.0f, 404.0f, 8.0f, 1.0f, c->border);

    (void)snprintf(buf, sizeof(buf), "%u OCT", (unsigned)cfg.octaves);
    draw_stepper(ui, l, c, 316.0f, 150.0f, 98.0f, "E2 OCT", buf, 2u, 3u);
    draw_stepper(ui, l, c, 420.0f, 150.0f, 98.0f, "E3 DIV", k_arp_divs[cfg.div_idx % 10u], 4u, 5u);
    (void)snprintf(buf, sizeof(buf), "%ux", (unsigned)cfg.ratchet);
    draw_stepper(ui, l, c, 524.0f, 150.0f, 98.0f, "RATCHET", buf, 6u, 7u);
    (void)snprintf(buf, sizeof(buf), "%+d", (int)cfg.oct_spread);
    draw_stepper(ui, l, c, 628.0f, 150.0f, 98.0f, "SPREAD", buf, 8u, 9u);
    (void)snprintf(buf, sizeof(buf), "%.0f%%", (double)cfg.gate_pct);
    draw_stepper(ui, l, c, 732.0f, 150.0f, 98.0f, "E4 GATE", buf, 14u, 15u);
    (void)snprintf(buf, sizeof(buf), "%.0fms", (double)cfg.strum_ms);
    draw_stepper(ui, l, c, 836.0f, 150.0f, 100.0f, "E6 STRUM", buf, 16u, 17u);

    /* 30-mode grid (6 cols x 5 rows) */
    fl_ui_emit_text(l, 316.0f, 200.0f, 9.0f, FL_UI_ALIGN_LEFT, c->accent,
                    "30 REAL-TIME MODES  (E1 MODE · E5 SWING · E7 HUMANIZE · E8 CHORD)");
    for (i = 0u; i < 30u; ++i) {
        uint32_t col = i % 6u, row = i / 6u;
        float mx = 316.0f + (float)col * 104.0f;
        float my = 218.0f + (float)row * 44.0f;
        int sel = ((uint32_t)cfg.mode == i);
        fl_ui_emit_rect(l, mx, my, 98.0f, 36.0f, 5.0f, sel ? c->accent : c->panel);
        fl_ui_emit_outline(l, mx, my, 98.0f, 36.0f, 5.0f, sel ? 1.5f : 1.0f, sel ? c->accent : c->border);
        fl_ui_emit_text(l, mx + 49.0f, my + 12.0f, 10.0f, FL_UI_ALIGN_CENTER,
                        sel ? c->bg : c->text, k_arp_modes[i]);
        fl_ui_add_hit(ui, mx, my, 98.0f, 36.0f, FL_HIT_ARP_MODE, (uint16_t)i, 0u);
    }

    /* Chord Memory row (13 modes) */
    fl_ui_emit_text(l, 316.0f, 448.0f, 9.0f, FL_UI_ALIGN_LEFT, c->accent2, "CHORD MEMORY (E8)");
    for (i = 0u; i < 13u; ++i) {
        float cx0 = 316.0f + (float)i * 48.0f;
        int sel = ((uint32_t)cfg.chord_mem_mode == i);
        fl_ui_emit_rect(l, cx0, 466.0f, 44.0f, 34.0f, 4.0f, sel ? c->accent2 : c->panel);
        fl_ui_emit_text(l, cx0 + 22.0f, 478.0f, 8.2f, FL_UI_ALIGN_CENTER,
                        sel ? c->bg : c->text, k_arp_chords[i]);
        fl_ui_add_hit(ui, cx0, 466.0f, 44.0f, 34.0f, FL_HIT_ARP_CHORD, (uint16_t)i, 0u);
    }

    (void)snprintf(buf, sizeof(buf), "SWING %.0f%%  ·  HUM %.0f%%  ·  BPM %.0f",
                   (double)(cfg.swing * 100.0f), (double)(cfg.humanize_time * 100.0f), (double)cfg.bpm);
    fl_ui_emit_text(l, 626.0f, 514.0f, 10.0f, FL_UI_ALIGN_CENTER, c->text_dim, buf);
}

int fl_ui_arp_handle_hit(fl_core_t *core, const fl_ui_hit_t *h)
{
    fl_arp_config_t cfg;
    uint32_t at = fl_core_get_active_track(core);
    if (fl_core_get_arp_config(core, at, &cfg) == 0) {
        return 0;
    }
    switch ((fl_ui_hit_kind_t)h->kind) {
    case FL_HIT_ARP_MODE:
        cfg.mode = clamp_u8_i((int32_t)h->arg0, 0, (int32_t)FL_ARP_MODE_COUNT - 1);
        break;
    case FL_HIT_ARP_CHORD:
        cfg.chord_mem_mode = clamp_u8_i((int32_t)h->arg0, 0, (int32_t)FL_ARP_CHORD_MODES - 1);
        break;
    case FL_HIT_ARP_CTL:
        switch (h->arg0) {
        case 0u:  cfg.enabled = cfg.enabled ? 0u : 1u; break;
        case 1u:  cfg.latch = cfg.latch ? 0u : 1u; break;
        case 2u:  cfg.octaves = clamp_u8_i((int32_t)cfg.octaves - 1, 1, 4); break;
        case 3u:  cfg.octaves = clamp_u8_i((int32_t)cfg.octaves + 1, 1, 4); break;
        case 4u:  cfg.div_idx = clamp_u8_i((int32_t)cfg.div_idx - 1, 0, 9); break;
        case 5u:  cfg.div_idx = clamp_u8_i((int32_t)cfg.div_idx + 1, 0, 9); break;
        case 6u:  cfg.ratchet = clamp_u8_i((int32_t)cfg.ratchet - 1, 1, 4); break;
        case 7u:  cfg.ratchet = clamp_u8_i((int32_t)cfg.ratchet + 1, 1, 4); break;
        case 8u:  cfg.oct_spread = (int8_t)((int32_t)cfg.oct_spread > -2 ? cfg.oct_spread - 1 : -2); break;
        case 9u:  cfg.oct_spread = (int8_t)((int32_t)cfg.oct_spread < 2 ? cfg.oct_spread + 1 : 2); break;
        case 10u: cfg.euclid_k = clamp_u8_i((int32_t)cfg.euclid_k - 1, 0, (int32_t)cfg.euclid_n); break;
        case 11u: cfg.euclid_k = clamp_u8_i((int32_t)cfg.euclid_k + 1, 0, (int32_t)cfg.euclid_n); break;
        case 12u:
            cfg.euclid_n = clamp_u8_i((int32_t)cfg.euclid_n - 1, 1, 32);
            if (cfg.euclid_k > cfg.euclid_n) { cfg.euclid_k = cfg.euclid_n; }
            break;
        case 13u: cfg.euclid_n = clamp_u8_i((int32_t)cfg.euclid_n + 1, 1, 32); break;
        case 14u: cfg.gate_pct = fl_ui_clampf(cfg.gate_pct - 5.0f, 5.0f, 100.0f); break;
        case 15u: cfg.gate_pct = fl_ui_clampf(cfg.gate_pct + 5.0f, 5.0f, 100.0f); break;
        case 16u: cfg.strum_ms = fl_ui_clampf(cfg.strum_ms - 5.0f, 0.0f, 80.0f); break;
        case 17u: cfg.strum_ms = fl_ui_clampf(cfg.strum_ms + 5.0f, 0.0f, 80.0f); break;
        default: return 0;
        }
        break;
    default:
        return 0;
    }
    fl_core_set_arp_config(core, at, &cfg);
    return 1;
}

int fl_ui_arp_handle_encoder(fl_core_t *core, uint32_t enc_idx, int32_t detents, int fine)
{
    fl_arp_config_t cfg;
    uint32_t at = fl_core_get_active_track(core);
    float s = fine ? 0.25f : 1.0f;
    if (enc_idx >= 8u || detents == 0) { return 0; }
    if (fl_core_get_arp_config(core, at, &cfg) == 0) {
        return 0;
    }
    switch (enc_idx) {
    case 0u: cfg.mode = clamp_u8_i((int32_t)cfg.mode + detents, 0, (int32_t)FL_ARP_MODE_COUNT - 1); break;
    case 1u: cfg.octaves = clamp_u8_i((int32_t)cfg.octaves + detents, 1, 4); break;
    case 2u: cfg.div_idx = clamp_u8_i((int32_t)cfg.div_idx + detents, 0, 9); break;
    case 3u: cfg.gate_pct = fl_ui_clampf(cfg.gate_pct + (float)detents * 4.0f * s, 5.0f, 100.0f); break;
    case 4u: cfg.swing = fl_ui_clampf(cfg.swing + (float)detents * 0.02f * s, 0.0f, 0.45f); break;
    case 5u: cfg.strum_ms = fl_ui_clampf(cfg.strum_ms + (float)detents * 4.0f * s, 0.0f, 80.0f); break;
    case 6u:
        cfg.humanize_time = fl_ui_clampf(cfg.humanize_time + (float)detents * 0.05f * s, 0.0f, 1.0f);
        cfg.humanize_vel = cfg.humanize_time;
        break;
    case 7u: cfg.chord_mem_mode = clamp_u8_i((int32_t)cfg.chord_mem_mode + detents, 0, (int32_t)FL_ARP_CHORD_MODES - 1); break;
    default: return 0;
    }
    fl_core_set_arp_config(core, at, &cfg);
    return 1;
}
