/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Full interactive Core LCD Piano Roll (SEQ subpage 1) — 100% portable across
 * Android Studio Pro, RPi 5 SBC, DAW plugins, and WebAssembly /demo/. */

#include "fl_ui_internal.h"

#include <stdio.h>

static int is_black_key(uint32_t midi_note)
{
    uint32_t pc = midi_note % 12u;
    return (pc == 1u || pc == 3u || pc == 6u || pc == 8u || pc == 10u);
}

void fl_ui_seq_pianoroll_render(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                                const fl_ui_colors_t *c, fl_ui_cmd_list_t *l)
{
    static const char *const k_nm[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    uint32_t at = fl_core_get_active_track(core) % FL_SEQ_MAX_TRACKS;
    uint32_t tcol = fl_ui_track_color(ui->palette, at);
    uint32_t base_step = (uint32_t)ui->seq_page * 16u;
    uint32_t base_note = (ui->pr_base_note >= 24u && ui->pr_base_note <= 84u) ? ui->pr_base_note : 48u;
    const uint32_t k_rows = 16u;
    const float gx0 = 86.0f, gy0 = 178.0f, gw = 860.0f, gh = 318.0f;
    float cw = gw / 16.0f;
    float rh = gh / (float)k_rows;
    int playing = (seq != NULL) && fl_seq_is_playing(seq);
    uint32_t ph = playing ? fl_seq_track_step_index(seq, at) : 0xFFFFFFFFu;
    uint32_t r, s;
    char buf[48];

    /* Top bar: PLAY, Octave -/+, Page </> */
    fl_ui_emit_rect(l, 12.0f, 138.0f, 74.0f, 32.0f, 5.0f, playing ? c->warn : c->accent);
    fl_ui_emit_text(l, 49.0f, 149.0f, 10.0f, FL_UI_ALIGN_CENTER, c->bg, playing ? "STOP" : "PLAY");
    fl_ui_add_hit(ui, 12.0f, 138.0f, 74.0f, 32.0f, FL_HIT_SEQ_PLAY, 0u, 0u);

    fl_ui_emit_rect(l, 96.0f, 138.0f, 44.0f, 32.0f, 5.0f, c->card_alt);
    fl_ui_emit_text(l, 118.0f, 149.0f, 10.0f, FL_UI_ALIGN_CENTER, c->accent, "OCT-");
    fl_ui_add_hit(ui, 96.0f, 138.0f, 44.0f, 32.0f, FL_HIT_PROLL_OCT, 0u, 0u);
    (void)snprintf(buf, sizeof(buf), "C%u-D#%u", (unsigned)(base_note / 12u) - 1u, (unsigned)((base_note + k_rows - 1u) / 12u) - 1u);
    fl_ui_emit_text(l, 186.0f, 149.0f, 10.0f, FL_UI_ALIGN_CENTER, c->text, buf);
    fl_ui_emit_rect(l, 232.0f, 138.0f, 44.0f, 32.0f, 5.0f, c->card_alt);
    fl_ui_emit_text(l, 254.0f, 149.0f, 10.0f, FL_UI_ALIGN_CENTER, c->accent, "OCT+");
    fl_ui_add_hit(ui, 232.0f, 138.0f, 44.0f, 32.0f, FL_HIT_PROLL_OCT, 1u, 0u);

    fl_ui_emit_rect(l, 690.0f, 138.0f, 42.0f, 32.0f, 5.0f, c->card_alt);
    fl_ui_emit_text(l, 711.0f, 149.0f, 11.0f, FL_UI_ALIGN_CENTER, c->accent, "<");
    fl_ui_add_hit(ui, 690.0f, 138.0f, 42.0f, 32.0f, FL_HIT_SEQ_PAGE, 0u, 0u);
    (void)snprintf(buf, sizeof(buf), "T%u · PG %u/64 (%u-%u)", at + 1u, ui->seq_page + 1u, base_step + 1u, base_step + 16u);
    fl_ui_emit_text(l, 818.0f, 149.0f, 9.5f, FL_UI_ALIGN_CENTER, tcol, buf);
    fl_ui_emit_rect(l, 904.0f, 138.0f, 42.0f, 32.0f, 5.0f, c->card_alt);
    fl_ui_emit_text(l, 925.0f, 149.0f, 11.0f, FL_UI_ALIGN_CENTER, c->accent, ">");
    fl_ui_add_hit(ui, 904.0f, 138.0f, 42.0f, 32.0f, FL_HIT_SEQ_PAGE, 1u, 0u);

    /* Piano Roll backdrop */
    fl_ui_emit_rect(l, gx0, gy0, gw, gh, 4.0f, c->bg);
    fl_ui_emit_outline(l, gx0, gy0, gw, gh, 4.0f, 1.0f, c->border);

    /* Key gutter & horizontal lanes */
    for (r = 0u; r < k_rows; ++r) {
        uint32_t note = base_note + (k_rows - 1u - r);
        float ry = gy0 + (float)r * rh;
        int blk = is_black_key(note);
        fl_ui_emit_rect(l, 12.0f, ry + 0.5f, 70.0f, rh - 1.0f, 2.0f, blk ? c->card : c->card_alt);
        if ((note % 12u) == 0u || r == 0u || r == k_rows - 1u) {
            (void)snprintf(buf, sizeof(buf), "%s%d", k_nm[note % 12u], (int)(note / 12u) - 1);
            fl_ui_emit_text(l, 47.0f, ry + 4.5f, 8.2f, FL_UI_ALIGN_CENTER,
                            (note % 12u) == 0u ? c->accent : c->text_dim, buf);
        }
        fl_ui_emit_line(l, gx0, ry, gx0 + gw, ry, 0.7f, blk ? c->bg : c->grid);
    }

    /* Vertical step columns + note bars */
    for (s = 0u; s < 16u; ++s) {
        float sx = gx0 + (float)s * cw;
        int beat = ((s % 4u) == 0u);
        int is_ph = (ph == base_step + s);
        fl_ui_emit_line(l, sx, gy0, sx, gy0 + gh, beat ? 1.4f : 0.7f, is_ph ? c->warn : (beat ? c->border : c->grid));
        if (is_ph) {
            fl_ui_emit_rect(l, sx + 1.0f, gy0, cw - 2.0f, gh, 0.0f, c->warn & 0xFFFFFF33u);
        }
        if (seq != NULL) {
            fl_seq_step_t st;
            if (fl_seq_get_step(seq, at, base_step + s, &st) && st.active) {
                if (st.note >= base_note && st.note < base_note + k_rows) {
                    uint32_t rr = (k_rows - 1u) - (st.note - base_note);
                    float ny = gy0 + (float)rr * rh + 1.5f;
                    float gate_w = (cw - 3.0f) * fl_ui_clampf((float)st.gate_pct / 100.0f, 0.25f, 1.0f);
                    fl_ui_emit_rect(l, sx + 1.5f, ny, gate_w, rh - 3.0f, 3.0f,
                                    (st.velocity > 100u) ? c->warn : tcol);
                }
            }
        }
        /* Hit zones in 4-row bands to stay well inside FL_UI_MAX_HITS (192) */
        for (r = 0u; r < k_rows; r += 2u) {
            uint32_t note = base_note + (k_rows - 1u - r);
            fl_ui_add_hit(ui, sx, gy0 + (float)r * rh, cw, rh * 2.0f,
                          FL_HIT_PROLL_CELL, (uint16_t)s, (uint16_t)note);
        }
    }

    /* Bottom velocity lane */
    fl_ui_emit_rect(l, gx0, 504.0f, gw, 42.0f, 4.0f, c->panel);
    fl_ui_emit_text(l, 48.0f, 520.0f, 8.5f, FL_UI_ALIGN_CENTER, c->text_dim, "VEL");
    for (s = 0u; s < 16u; ++s) {
        float sx = gx0 + (float)s * cw;
        if (seq != NULL) {
            fl_seq_step_t st;
            if (fl_seq_get_step(seq, at, base_step + s, &st) && st.active) {
                float vh = ((float)st.velocity / 127.0f) * 34.0f;
                fl_ui_emit_rect(l, sx + 6.0f, 542.0f - vh, cw - 12.0f, vh, 2.0f, tcol);
            }
        }
        (void)snprintf(buf, sizeof(buf), "%u", base_step + s + 1u);
        fl_ui_emit_text(l, sx + cw * 0.5f, 542.0f, 6.8f, FL_UI_ALIGN_CENTER, c->text_dim, buf);
    }
}

int fl_ui_seq_pianoroll_hit(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq, const fl_ui_hit_t *h)
{
    uint32_t at = fl_core_get_active_track(core) % FL_SEQ_MAX_TRACKS;
    if (h->kind == FL_HIT_PROLL_OCT) {
        int base = (ui->pr_base_note >= 24u && ui->pr_base_note <= 84u) ? (int)ui->pr_base_note : 48;
        base += (h->arg0 != 0u) ? 12 : -12;
        if (base < 24) { base = 24; }
        if (base > 84) { base = 84; }
        ui->pr_base_note = (uint8_t)base;
        return 1;
    }
    if (h->kind == FL_HIT_PROLL_CELL && seq != NULL) {
        uint32_t sidx = (uint32_t)ui->seq_page * 16u + (uint32_t)h->arg0;
        uint8_t note = (uint8_t)(h->arg1 & 0x7Fu);
        fl_seq_step_t st;
        if (fl_seq_get_step(seq, at, sidx, &st)) {
            if (st.active && st.note == note) {
                st.active = 0u;
            } else {
                st.active = 1u;
                st.note = note;
                if (st.velocity == 0u) { st.velocity = 104u; }
                if (st.gate_pct == 0u) { st.gate_pct = 75u; }
                st.probability = 1.0f;
            }
            (void)fl_seq_set_step(seq, at, sidx, &st);
        }
        return 1;
    }
    return 0;
}
