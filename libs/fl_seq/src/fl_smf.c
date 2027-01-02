/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Pure C11 Standard MIDI File (SMF Type 0/1) parser/exporter (zero malloc, zero globals). */

#include "fl_v2/fl_smf.h"

#include <string.h>

static uint16_t smf_be16(const uint8_t *p) { return (uint16_t)(((uint16_t)p[0] << 8u) | p[1]); }
static uint32_t smf_be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24u) | ((uint32_t)p[1] << 16u) |
           ((uint32_t)p[2] << 8u)  | (uint32_t)p[3];
}
static void put_be16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v >> 8u); p[1] = (uint8_t)(v & 0xFFu); }
static void put_be32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24u); p[1] = (uint8_t)((v >> 16u) & 0xFFu);
    p[2] = (uint8_t)((v >> 8u) & 0xFFu); p[3] = (uint8_t)(v & 0xFFu);
}

static uint32_t read_vlq(const uint8_t *d, size_t end, size_t *pos)
{
    uint32_t val = 0u;
    uint32_t i;
    for (i = 0u; i < 4u && *pos < end; ++i) {
        uint8_t b = d[(*pos)++];
        val = (val << 7u) | (b & 0x7Fu);
        if ((b & 0x80u) == 0u) { break; }
    }
    return val;
}

static size_t write_vlq(uint8_t *out, size_t cap, uint32_t val)
{
    uint8_t tmp[4];
    uint32_t n = 0u, i;
    tmp[n++] = (uint8_t)(val & 0x7Fu);
    while ((val >>= 7u) != 0u && n < 4u) { tmp[n++] = (uint8_t)((val & 0x7Fu) | 0x80u); }
    if (n > cap) { return 0u; }
    for (i = 0u; i < n; ++i) { out[i] = tmp[n - 1u - i]; }
    return (size_t)n;
}

int fl_smf_parse_notes(const uint8_t *data, size_t len,
                       fl_smf_note_t *out_notes, uint32_t max_notes,
                       fl_smf_info_t *out_info)
{
    size_t pos = 14u;
    uint16_t t;
    uint32_t ncount = 0u;
    float bpm = 120.0f;
    if (data == NULL || len < 14u || memcmp(data, "MThd", 4u) != 0) { return 0; }
    if (smf_be32(data + 4u) < 6u) { return 0; }
    {
        uint16_t fmt = smf_be16(data + 8u);
        uint16_t ntr = smf_be16(data + 10u);
        uint16_t ppq = smf_be16(data + 12u);
        if (ppq == 0u || (ppq & 0x8000u) != 0u) { ppq = 480u; }
        for (t = 0u; t < ntr && pos + 8u <= len; ++t) {
            uint32_t tlen, tick = 0u;
            size_t tend;
            uint8_t running = 0u;
            if (memcmp(data + pos, "MTrk", 4u) != 0) { break; }
            tlen = smf_be32(data + pos + 4u);
            pos += 8u;
            tend = (pos + tlen <= len) ? (pos + tlen) : len;
            while (pos < tend) {
                uint8_t st;
                tick += read_vlq(data, tend, &pos);
                if (pos >= tend) { break; }
                st = data[pos];
                if (st < 0x80u) { st = running; }
                else { pos++; if (st < 0xF0u) { running = st; } }
                if (st == 0xFFu && pos + 1u <= tend) {
                    uint8_t mt = data[pos++];
                    uint32_t ml = read_vlq(data, tend, &pos);
                    if (mt == 0x51u && ml == 3u && pos + 3u <= tend) {
                        uint32_t us = ((uint32_t)data[pos] << 16u) | ((uint32_t)data[pos + 1u] << 8u) | data[pos + 2u];
                        if (us > 0u) { bpm = 60000000.0f / (float)us; }
                    }
                    pos = (pos + ml <= tend) ? (pos + ml) : tend;
                } else if (st == 0xF0u || st == 0xF7u) {
                    uint32_t sl = read_vlq(data, tend, &pos);
                    pos = (pos + sl <= tend) ? (pos + sl) : tend;
                } else {
                    uint8_t hi = st & 0xF0u;
                    uint8_t d1 = (pos < tend) ? data[pos++] : 0u;
                    uint8_t d2 = 0u;
                    if (hi != 0xC0u && hi != 0xD0u) { d2 = (pos < tend) ? data[pos++] : 0u; }
                    if (hi == 0x90u && d2 > 0u && out_notes != NULL && ncount < max_notes) {
                        out_notes[ncount].tick = tick;
                        out_notes[ncount].dur_ticks = (uint32_t)(ppq / 4u);
                        out_notes[ncount].channel = st & 0x0Fu;
                        out_notes[ncount].note = d1 & 0x7Fu;
                        out_notes[ncount].velocity = d2 & 0x7Fu;
                        out_notes[ncount].track_idx = (uint8_t)(t & 0xFFu);
                        ncount++;
                    }
                }
            }
            pos = tend;
        }
        if (out_info != NULL) {
            out_info->format = fmt;
            out_info->num_tracks = ntr;
            out_info->ppq = ppq;
            out_info->bpm = bpm;
            out_info->note_count = ncount;
        }
    }
    return 1;
}

uint32_t fl_smf_extract_to_seq(fl_seq_t *seq, uint32_t track_idx,
                               const fl_smf_note_t *notes, uint32_t note_count,
                               uint16_t ppq, uint32_t start_tick, uint32_t end_tick)
{
    uint32_t i, added = 0u;
    uint32_t tps;
    if (seq == NULL || notes == NULL || ppq == 0u) { return 0u; }
    tps = (uint32_t)(ppq / 4u); /* 16th-note step */
    if (tps == 0u) { tps = 1u; }
    for (i = 0u; i < note_count; ++i) {
        uint32_t step;
        fl_seq_step_t st;
        if (notes[i].tick < start_tick) { continue; }
        if (end_tick > start_tick && notes[i].tick >= end_tick) { continue; }
        step = (notes[i].tick - start_tick) / tps;
        if (step >= FL_SEQ_MAX_STEPS) { continue; }
        if (fl_seq_get_step(seq, track_idx % FL_SEQ_MAX_TRACKS, step, &st)) {
            st.active = 1u;
            st.note = notes[i].note;
            st.velocity = notes[i].velocity;
            st.gate_pct = 75u;
            st.probability = 1.0f;
            if (fl_seq_set_step(seq, track_idx % FL_SEQ_MAX_TRACKS, step, &st)) { added++; }
        }
    }
    return added;
}

size_t fl_smf_export_track(const fl_seq_t *seq, uint32_t track_idx,
                           uint8_t *out_buf, size_t capacity)
{
    uint16_t ppq = 480u, tps = 120u;
    uint32_t s, last_tick = 0u;
    size_t pos = 0u, trk_len_off;
    uint32_t us_per_q;
    float bpm;
    if (seq == NULL || out_buf == NULL || capacity < 64u) { return 0u; }
    bpm = fl_seq_get_bpm(seq);
    if (bpm < 40.0f) { bpm = 120.0f; }
    us_per_q = (uint32_t)(60000000.0f / bpm);
    /* MThd */
    memcpy(out_buf + pos, "MThd", 4u); pos += 4u;
    put_be32(out_buf + pos, 6u); pos += 4u;
    put_be16(out_buf + pos, 0u); pos += 2u;
    put_be16(out_buf + pos, 1u); pos += 2u;
    put_be16(out_buf + pos, ppq); pos += 2u;
    /* MTrk */
    memcpy(out_buf + pos, "MTrk", 4u); pos += 4u;
    trk_len_off = pos; pos += 4u;
    /* Set tempo meta event */
    if (pos + 8u >= capacity) { return 0u; }
    out_buf[pos++] = 0x00u; out_buf[pos++] = 0xFFu; out_buf[pos++] = 0x51u; out_buf[pos++] = 0x03u;
    out_buf[pos++] = (uint8_t)((us_per_q >> 16u) & 0xFFu);
    out_buf[pos++] = (uint8_t)((us_per_q >> 8u) & 0xFFu);
    out_buf[pos++] = (uint8_t)(us_per_q & 0xFFu);

    for (s = 0u; s < 64u; ++s) {
        fl_seq_step_t st;
        if (!fl_seq_get_step(seq, track_idx % FL_SEQ_MAX_TRACKS, s, &st) || !st.active) { continue; }
        {
            uint32_t on_t = s * tps;
            uint32_t off_t = on_t + (uint32_t)((tps * (st.gate_pct > 5u ? st.gate_pct : 50u)) / 100u);
            if (pos + 16u >= capacity) { break; }
            pos += write_vlq(out_buf + pos, capacity - pos, on_t - last_tick);
            out_buf[pos++] = 0x90u; out_buf[pos++] = st.note & 0x7Fu; out_buf[pos++] = st.velocity & 0x7Fu;
            pos += write_vlq(out_buf + pos, capacity - pos, off_t - on_t);
            out_buf[pos++] = 0x80u; out_buf[pos++] = st.note & 0x7Fu; out_buf[pos++] = 0u;
            last_tick = off_t;
        }
    }
    if (pos + 4u > capacity) { return 0u; }
    out_buf[pos++] = 0x00u; out_buf[pos++] = 0xFFu; out_buf[pos++] = 0x2Fu; out_buf[pos++] = 0x00u;
    put_be32(out_buf + trk_len_off, (uint32_t)(pos - (trk_len_off + 4u)));
    return pos;
}
