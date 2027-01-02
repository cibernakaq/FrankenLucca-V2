/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* v2.3.0 Group 6 (SCL: 3p) & Group 7 (ARP: 4p) interactive Core Display renderers. */

#include "fl_ui_internal.h"

#include <math.h>
#include <stdio.h>

static void render_scl_scales(fl_ui_t *ui, const fl_core_t *core,
                              const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    static const char *const k_roots[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    static const char *const k_sc[12] = {
        "CHROM", "MAJOR", "MINOR", "DORIAN", "PHRYG", "LYDIAN",
        "MIXOL", "HARM-", "PENT+", "PENT-", "BLUES", "WHOLE"
    };
    int en = 0;
    uint8_t root = 0u, sid = 0u;
    uint32_t i;
    fl_core_get_scale_lock(core, &en, &root, &sid);
    fl_ui_draw_card(c, l, "SCALES & SCALE-LOCK (GLOBAL)", en ? "LOCK: ON" : "LOCK: OFF");

    fl_ui_emit_rect(l, 32.0f, 222.0f, 210.0f, 40.0f, 6.0f, en ? c->accent : c->card_alt);
    fl_ui_emit_text(l, 137.0f, 236.0f, 11.5f, FL_UI_ALIGN_CENTER, en ? c->bg : c->text,
                    en ? "SCALE LOCK: ON" : "SCALE LOCK: OFF");
    fl_ui_add_hit(ui, 32.0f, 222.0f, 210.0f, 40.0f, FL_HIT_SCALE_CTL, 0u, 0u);

    fl_ui_emit_text(l, 32.0f, 282.0f, 10.0f, FL_UI_ALIGN_LEFT, c->accent, "ROOT NOTE");
    for (i = 0u; i < 12u; ++i) {
        float x = 32.0f + (float)i * 75.0f;
        int act = (root == i);
        fl_ui_emit_rect(l, x, 302.0f, 68.0f, 44.0f, 5.0f, act ? c->accent : c->bg);
        fl_ui_emit_outline(l, x, 302.0f, 68.0f, 44.0f, 5.0f, 1.0f, act ? c->accent : c->border);
        fl_ui_emit_text(l, x + 34.0f, 318.0f, 11.5f, FL_UI_ALIGN_CENTER, act ? c->bg : c->text, k_roots[i]);
        fl_ui_add_hit(ui, x, 302.0f, 68.0f, 44.0f, FL_HIT_SCALE_CTL, 1u, (uint16_t)i);
    }

    fl_ui_emit_text(l, 32.0f, 366.0f, 10.0f, FL_UI_ALIGN_LEFT, c->accent2, "MUSICAL SCALE");
    for (i = 0u; i < 12u; ++i) {
        uint32_t col = i % 6u, row = i / 6u;
        float x = 32.0f + (float)col * 150.0f;
        float y = 386.0f + (float)row * 56.0f;
        int act = (sid == i);
        fl_ui_emit_rect(l, x, y, 140.0f, 44.0f, 5.0f, act ? c->accent2 : c->bg);
        fl_ui_emit_outline(l, x, y, 140.0f, 44.0f, 5.0f, 1.0f, act ? c->accent2 : c->border);
        fl_ui_emit_text(l, x + 70.0f, y + 15.0f, 10.5f, FL_UI_ALIGN_CENTER, act ? c->bg : c->text, k_sc[i]);
        fl_ui_add_hit(ui, x, y, 140.0f, 44.0f, FL_HIT_SCALE_CTL, 2u, (uint16_t)i);
    }
}

static void render_scl_tuning(fl_ui_t *ui, const fl_core_t *core,
                              const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    static const char *const k_tp[7] = { "12-TET", "JUST 5", "PYTHAG", "19-TET", "24-TET", "31-TET", "BOHLEN" };
    fl_tuning_table_t tun;
    uint32_t i;
    char buf[80];
    fl_core_get_tuning_table(core, &tun);
    (void)snprintf(buf, sizeof(buf), "SCALE: %s · A4 = %.1f Hz",
                   tun.name[0] ? tun.name : "12-TET", (double)tun.ref_a4_hz);
    fl_ui_draw_card(c, l, "MICROTUNING (.SCL) & MTS-ESP", buf);
    for (i = 0u; i < 7u; ++i) {
        float bx = 32.0f + (float)i * 129.0f;
        int act = ((uint32_t)tun.preset == i);
        fl_ui_emit_rect(l, bx, 226.0f, 120.0f, 42.0f, 6.0f, act ? c->accent : c->card_alt);
        fl_ui_emit_text(l, bx + 60.0f, 241.0f, 10.5f, FL_UI_ALIGN_CENTER, act ? c->bg : c->text, k_tp[i]);
        fl_ui_add_hit(ui, bx, 226.0f, 120.0f, 42.0f, FL_HIT_SYS_TUNING, (uint16_t)i, 0u);
    }
    fl_ui_emit_rect(l, 32.0f, 290.0f, 896.0f, 214.0f, 6.0f, c->bg);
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

static void render_scl_chord(fl_ui_t *ui, const fl_core_t *core,
                             const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    static const char *const k_ch[13] = {
        "OFF", "MAJ", "MIN", "SUS2", "SUS4", "MAJ7", "MIN7", "DOM7", "MAJ9", "MIN9", "5TH", "OCT", "DIM7"
    };
    fl_arp_config_t cfg;
    uint32_t at = fl_core_get_active_track(core), i;
    (void)fl_core_get_arp_config(core, at, &cfg);
    fl_ui_draw_card(c, l, "DIATONIC CHORD MEMORY & ROUTE FOLLOW", "APPLY TO ACTIVE TRACK");
    for (i = 0u; i < 13u; ++i) {
        uint32_t col = i % 5u, row = i / 5u;
        float x = 32.0f + (float)col * 180.0f;
        float y = 232.0f + (float)row * 56.0f;
        int act = (cfg.chord_mem_mode == i);
        fl_ui_emit_rect(l, x, y, 168.0f, 44.0f, 6.0f, act ? c->accent2 : c->bg);
        fl_ui_emit_text(l, x + 84.0f, y + 16.0f, 11.5f, FL_UI_ALIGN_CENTER, act ? c->bg : c->text, k_ch[i]);
        fl_ui_add_hit(ui, x, y, 168.0f, 44.0f, FL_HIT_ARP_CHORD, (uint16_t)i, 0u);
    }
    fl_ui_emit_rect(l, 32.0f, 434.0f, 280.0f, 44.0f, 6.0f, ui->route_follow ? c->accent : c->card_alt);
    fl_ui_emit_text(l, 172.0f, 449.0f, 11.5f, FL_UI_ALIGN_CENTER, ui->route_follow ? c->bg : c->text,
                    ui->route_follow ? "CH1 ROUTE FOLLOW: ON" : "CH1 ROUTE FOLLOW: OFF");
    fl_ui_add_hit(ui, 32.0f, 434.0f, 280.0f, 44.0f, FL_HIT_SYS_FOLLOW, 0u, 0u);
}

static void render_arp_to_seq(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                              const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    static const uint32_t k_m[4] = { 1u, 2u, 4u, 8u };
    fl_arp_config_t cfg;
    uint32_t at = fl_core_get_active_track(core), i;
    char buf[72];
    (void)fl_core_get_arp_config(core, at, &cfg);
    (void)seq;
    (void)snprintf(buf, sizeof(buf), "T%u  ·  %u OCT  ·  E(%u,%u)", at + 1u,
                   (unsigned)cfg.octaves, (unsigned)cfg.euclid_k, (unsigned)cfg.euclid_n);
    fl_ui_draw_card(c, l, "ARP -> STEP SEQUENCER CAPTURE", buf);
    for (i = 0u; i < 4u; ++i) {
        float x = 32.0f + (float)i * 224.0f;
        int act = (ui->arp_copy_mult == i);
        fl_ui_emit_rect(l, x, 244.0f, 206.0f, 70.0f, 7.0f, act ? c->accent : c->card_alt);
        (void)snprintf(buf, sizeof(buf), "MULTI x%u", k_m[i]);
        fl_ui_emit_text(l, x + 103.0f, 270.0f, 15.0f, FL_UI_ALIGN_CENTER, act ? c->bg : c->text, buf);
        fl_ui_add_hit(ui, x, 244.0f, 206.0f, 70.0f, FL_HIT_ARP_SEQ_CP, (uint16_t)i, 0u);
    }
    fl_ui_emit_rect(l, 32.0f, 360.0f, 896.0f, 76.0f, 8.0f, c->accent2);
    fl_ui_emit_text(l, 480.0f, 388.0f, 18.0f, FL_UI_ALIGN_CENTER, c->bg, "COMMIT EUCLID / ARP PATTERN -> SEQ 1024");
    fl_ui_add_hit(ui, 32.0f, 360.0f, 896.0f, 76.0f, FL_HIT_ARP_SEQ_CP, 99u, 0u);
}

void fl_ui_grp_scl_render(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                          const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t sub = ui->subpage[FL_UI_GRP_SCL];
    if (sub == 0u) { render_scl_scales(ui, core, c, l); }
    else if (sub == 1u) { render_scl_tuning(ui, core, c, l); }
    else if (sub == 2u) { render_scl_chord(ui, core, c, l); }
    else { fl_ui_parity_ext_render(ui, core, seq, FL_UI_GRP_SCL, sub, c, l); }
}

static void render_arp_euclid_feel(fl_ui_t *ui, const fl_core_t *core,
                                   const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    fl_arp_config_t cfg;
    uint32_t at = fl_core_get_active_track(core), i, n, k;
    float cx = 230.0f, cy = 360.0f, rad = 112.0f;
    char buf[96];
    (void)fl_core_get_arp_config(core, at, &cfg);
    n = (cfg.euclid_n > 0u && cfg.euclid_n <= 32u) ? cfg.euclid_n : 16u;
    k = (cfg.euclid_k <= n) ? cfg.euclid_k : n;
    (void)snprintf(buf, sizeof(buf), "T%u  ·  E(%u,%u)  ·  BPM %.0f", at + 1u, k, n, (double)cfg.bpm);
    fl_ui_draw_card(c, l, "EUCLIDEAN NECKLACE & PERFORMANCE FEEL", buf);

    /* Large Euclidean necklace */
    fl_ui_emit_outline(l, cx - rad, cy - rad, rad * 2.0f, rad * 2.0f, rad, 2.0f, c->grid);
    for (i = 0u; i < n; ++i) {
        float ang = -1.5707963f + 6.2831853f * ((float)i / (float)n);
        float px = cx + cosf(ang) * rad;
        float py = cy + sinf(ang) * rad;
        int hit = (((i + 1u) * k) / n) > ((i * k) / n);
        if (hit) { fl_ui_emit_line(l, cx, cy, px, py, 1.0f, c->border); }
        fl_ui_emit_circle(l, px, py, hit ? 9.5f : 4.5f, hit ? c->accent : c->grid);
    }
    (void)snprintf(buf, sizeof(buf), "E(%u,%u)", k, n);
    fl_ui_emit_text(l, cx, cy - 10.0f, 22.0f, FL_UI_ALIGN_CENTER, c->text, buf);

    /* Right side feel steppers */
    {
        static const char *const k_lbl[6] = {
            "EUCLID K", "EUCLID N", "RATCHET", "OCT SPREAD", "STRUM MS", "GATE %"
        };
        static const uint16_t k_dec[6] = { 10u, 12u, 6u, 8u, 16u, 14u };
        static const uint16_t k_inc[6] = { 11u, 13u, 7u, 9u, 17u, 15u };
        char vals[6][20];
        (void)snprintf(vals[0], 20, "%u", k);
        (void)snprintf(vals[1], 20, "%u", n);
        (void)snprintf(vals[2], 20, "%ux", (unsigned)cfg.ratchet);
        (void)snprintf(vals[3], 20, "%+d", (int)cfg.oct_spread);
        (void)snprintf(vals[4], 20, "%.0fms", (double)cfg.strum_ms);
        (void)snprintf(vals[5], 20, "%.0f%%", (double)cfg.gate_pct);
        for (i = 0u; i < 6u; ++i) {
            uint32_t col = i & 1u, row = i >> 1u;
            float bx = 420.0f + (float)col * 252.0f;
            float by = 228.0f + (float)row * 86.0f;
            fl_ui_emit_rect(l, bx, by, 232.0f, 70.0f, 7.0f, c->bg);
            fl_ui_emit_outline(l, bx, by, 232.0f, 70.0f, 7.0f, 1.0f, c->border);
            fl_ui_emit_text(l, bx + 116.0f, by + 10.0f, 9.5f, FL_UI_ALIGN_CENTER, c->text_dim, k_lbl[i]);
            fl_ui_emit_text(l, bx + 116.0f, by + 30.0f, 16.0f, FL_UI_ALIGN_CENTER, c->accent2, vals[i]);
            fl_ui_emit_rect(l, bx + 12.0f, by + 28.0f, 44.0f, 30.0f, 5.0f, c->card_alt);
            fl_ui_emit_text(l, bx + 34.0f, by + 35.0f, 14.0f, FL_UI_ALIGN_CENTER, c->accent, "-");
            fl_ui_add_hit(ui, bx + 10.0f, by + 26.0f, 48.0f, 34.0f, FL_HIT_ARP_CTL, k_dec[i], 0u);
            fl_ui_emit_rect(l, bx + 176.0f, by + 28.0f, 44.0f, 30.0f, 5.0f, c->card_alt);
            fl_ui_emit_text(l, bx + 198.0f, by + 35.0f, 14.0f, FL_UI_ALIGN_CENTER, c->accent, "+");
            fl_ui_add_hit(ui, bx + 174.0f, by + 26.0f, 48.0f, 34.0f, FL_HIT_ARP_CTL, k_inc[i], 0u);
        }
    }
    (void)snprintf(buf, sizeof(buf), "SWING %.0f%%  ·  HUMANIZE %.0f%%  (Adjust with E5 / E7)",
                   (double)(cfg.swing * 100.0f), (double)(cfg.humanize_time * 100.0f));
    fl_ui_emit_text(l, 662.0f, 496.0f, 10.0f, FL_UI_ALIGN_CENTER, c->text_dim, buf);
}

void fl_ui_grp_arp_render(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                          const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    uint32_t sub = ui->subpage[FL_UI_GRP_ARP];
    if (sub == 0u) { fl_ui_render_arp(ui, core, c, l); }
    else if (sub == 1u) { render_arp_euclid_feel(ui, core, c, l); }
    else if (sub == 2u) { render_scl_chord(ui, core, c, l); }
    else if (sub == 3u) { render_arp_to_seq(ui, core, seq, c, l); }
    else { fl_ui_parity_ext_render(ui, core, seq, FL_UI_GRP_ARP, sub, c, l); }
}

int fl_ui_grp_scl_arp_hit(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq, const fl_ui_hit_t *h)
{
    switch ((fl_ui_hit_kind_t)h->kind) {
    case FL_HIT_SCALE_CTL: {
        int en = 0; uint8_t root = 0u, sid = 0u;
        fl_core_get_scale_lock(core, &en, &root, &sid);
        if (h->arg0 == 0u) { en = en ? 0 : 1; }
        else if (h->arg0 == 1u) { root = (uint8_t)(h->arg1 % 12u); }
        else { sid = (uint8_t)(h->arg1 % 12u); }
        fl_core_set_scale_lock(core, en, root, sid);
        return 1;
    }
    case FL_HIT_ARP_SEQ_CP:
        if (h->arg0 < 4u) { ui->arp_copy_mult = (uint8_t)h->arg0; return 1; }
        if (seq != NULL) {
            static const uint32_t k_m[4] = { 16u, 32u, 64u, 128u };
            fl_arp_config_t cfg;
            uint32_t at = fl_core_get_active_track(core), s, len = k_m[ui->arp_copy_mult & 3u];
            uint32_t n, k;
            (void)fl_core_get_arp_config(core, at, &cfg);
            n = (cfg.euclid_n > 0u) ? cfg.euclid_n : 16u;
            k = (cfg.euclid_k <= n) ? cfg.euclid_k : n;
            for (s = 0u; s < len && s < 1024u; ++s) {
                fl_seq_step_t st;
                uint32_t i = s % n;
                if (fl_seq_get_step(seq, at % FL_SEQ_MAX_TRACKS, s, &st)) {
                    st.active = ((((i + 1u) * k) / n) > ((i * k) / n)) ? 1u : 0u;
                    if (st.note == 0u) { st.note = 60u; }
                    st.velocity = 108u; st.gate_pct = (uint8_t)cfg.gate_pct; st.probability = 1.0f;
                    (void)fl_seq_set_step(seq, at % FL_SEQ_MAX_TRACKS, s, &st);
                }
            }
        }
        return 1;
    default:
        break;
    }
    return 0;
}
