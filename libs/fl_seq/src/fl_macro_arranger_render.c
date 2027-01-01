/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Clean-room Macro Arranger RT streaming, 1024-step render-to-seq, and full
 * multi-tempo / multi-meter SMF Type 1 .mid exporter (no 1024-step ceiling). */

#include "fl_macro_arranger_internal.h"

#include <math.h>
#include <string.h>

#define FL_ARR_SMF_PPQ 480u

static void arr_queue_off(fl_macro_arranger_t *arr, uint8_t ch, uint8_t note, uint64_t off_sample)
{
    uint32_t i, oldest = 0u;
    uint64_t earliest = UINT64_MAX;
    for (i = 0u; i < FL_ARR_PENDING_OFFS; ++i) {
        if (!arr->pending_offs[i].active) {
            arr->pending_offs[i].active = 1u;
            arr->pending_offs[i].channel = ch;
            arr->pending_offs[i].note = note;
            arr->pending_offs[i].off_sample = off_sample;
            return;
        }
        if (arr->pending_offs[i].off_sample < earliest) {
            earliest = arr->pending_offs[i].off_sample;
            oldest = i;
        }
    }
    arr->pending_offs[oldest].channel = ch;
    arr->pending_offs[oldest].note = note;
    arr->pending_offs[oldest].off_sample = off_sample;
}

static void arr_flush_offs(fl_macro_arranger_t *arr, fl_core_t *core)
{
    uint32_t i;
    for (i = 0u; i < FL_ARR_PENDING_OFFS; ++i) {
        if (arr->pending_offs[i].active) {
            if (core != NULL) {
                fl_core_note_off_ch(core, arr->pending_offs[i].channel,
                                    arr->pending_offs[i].note, 0u);
            }
            arr->pending_offs[i].active = 0u;
        }
    }
}

void fl_macro_arranger_set_playing(fl_macro_arranger_t *arr, int playing, fl_core_t *core)
{
    if (arr == NULL) { return; }
    if (!playing && arr->playing) {
        arr_flush_offs(arr, core);
        if (core != NULL) { fl_core_all_notes_off(core); }
    }
    arr->playing = playing ? 1u : 0u;
}

int fl_macro_arranger_is_playing(const fl_macro_arranger_t *arr)
{
    return (arr != NULL && arr->playing != 0u) ? 1 : 0;
}

int fl_macro_arranger_jump_section(fl_macro_arranger_t *arr, uint32_t section_idx,
                                   fl_core_t *core)
{
    uint32_t i, bar_sum = 0u;
    if (arr == NULL || section_idx >= (uint32_t)arr->section_count) { return 0; }
    arr_flush_offs(arr, core);
    for (i = 0u; i < section_idx; ++i) {
        bar_sum += (uint32_t)arr->sections[i].bars;
    }
    arr->cur_section = section_idx;
    arr->cur_bar_in_sec = 0u;
    arr->cur_step_in_bar = 0u;
    arr->total_bar_pos = bar_sum;
    arr->step_accum_samples = 0.0;
    arr->cur_bpm = arr->sections[section_idx].bpm;
    arr->cur_tension = arr->sections[section_idx].tension_start;
    return 1;
}

void fl_macro_arranger_get_telemetry(const fl_macro_arranger_t *arr, fl_arr_telemetry_t *out)
{
    if (arr == NULL || out == NULL) { return; }
    memset(out, 0, sizeof(*out));
    out->playing = arr->playing;
    out->auto_fill_active = arr->auto_fill_active;
    out->section_count = arr->section_count;
    out->section_idx = arr->cur_section;
    out->bar_in_section = arr->cur_bar_in_sec;
    out->total_bar = arr->total_bar_pos;
    out->total_bars = fl_macro_arranger_total_bars(arr);
    out->current_bpm = arr->cur_bpm;
    out->current_tension = arr->cur_tension;
    if (arr->cur_section < (uint32_t)arr->section_count) {
        const fl_arr_section_t *sec = &arr->sections[arr->cur_section];
        out->speac = (uint8_t)sec->speac;
        out->time_num = sec->time_num;
        out->time_den = sec->time_den;
    }
}

void fl_macro_arranger_process_block(fl_macro_arranger_t *arr, fl_core_t *core, uint32_t frames)
{
    uint32_t i, guard = 0u;
    uint64_t block_end;
    if (arr == NULL || core == NULL || !arr->playing || frames == 0u ||
        arr->section_count == 0u) {
        return;
    }
    block_end = arr->sample_pos + (uint64_t)frames;

    for (i = 0u; i < FL_ARR_PENDING_OFFS; ++i) {
        if (arr->pending_offs[i].active && arr->pending_offs[i].off_sample < block_end) {
            fl_core_note_off_ch(core, arr->pending_offs[i].channel,
                                arr->pending_offs[i].note, 0u);
            arr->pending_offs[i].active = 0u;
        }
    }

    while (arr->step_accum_samples < (double)frames && guard < 16u) {
        const fl_arr_section_t *sec = &arr->sections[arr->cur_section % arr->section_count];
        const fl_arr_compiled_sec_t *cs = &arr->compiled[arr->cur_section % arr->section_count];
        uint32_t spb = (cs->step_count >= 4u) ? (uint32_t)cs->step_count : 16u;
        float u = (sec->bars > 0u)
            ? ((float)arr->cur_bar_in_sec + (float)arr->cur_step_in_bar / (float)spb) / (float)sec->bars
            : 0.0f;
        float bpm = fl_arr_eval_bpm(sec, u);
        float ten = fl_arr_eval_tension(sec, u);
        double base_step = (arr->sample_rate * 60.0) / ((double)bpm * 4.0);
        double dur = (sec->aksak_mode != FL_AKSAK_OFF)
            ? (double)fl_aksak_step_len_for_mode(sec->aksak_mode, arr->cur_step_in_bar, (uint32_t)base_step)
            : base_step;
        uint64_t fire_at = arr->sample_pos + (uint64_t)(arr->step_accum_samples + 0.5);
        uint32_t t;
        int is_fill = (sec->auto_fill != 0u && arr->cur_bar_in_sec + 1u == (uint32_t)sec->bars);

        if (dur < 16.0) { dur = 16.0; }
        arr->cur_bpm = bpm;
        arr->cur_tension = ten;
        arr->auto_fill_active = is_fill ? 1u : 0u;

        /* Modulate filter cutoff gently with tension curve (zero allocation) */
        fl_core_set_param(core, FL_PARAM_FILTER_CUTOFF, 900.0f + ten * 12000.0f);

        for (t = 0u; t < FL_SEQ_MAX_TRACKS; ++t) {
            const fl_arr_note_cell_t *c = &cs->cells[t][arr->cur_step_in_bar % spb];
            int fire = c->active || (is_fill && t == 1u && (arr->cur_step_in_bar % 2u == 1u));
            if (fire && ((sec->track_mask >> t) & 1u) != 0u) {
                uint8_t note = c->active ? c->note : (uint8_t)(48u + sec->root_pc);
                uint8_t vel = c->active ? c->vel : 108u;
                uint64_t gate_s = (uint64_t)(dur * (double)(c->gate_pct ? c->gate_pct : 55u) * 0.01);
                if (gate_s < 8u) { gate_s = 8u; }
                fl_core_note_on_ch(core, (uint8_t)(t & 0x0Fu), note, vel);
                arr_queue_off(arr, (uint8_t)(t & 0x0Fu), note, fire_at + gate_s);
            }
        }

        arr->cur_step_in_bar++;
        if (arr->cur_step_in_bar >= spb) {
            arr->cur_step_in_bar = 0u;
            arr->cur_bar_in_sec++;
            arr->total_bar_pos++;
            if (arr->cur_bar_in_sec >= (uint32_t)sec->bars) {
                arr->cur_bar_in_sec = 0u;
                arr->cur_section = (arr->cur_section + 1u) % (uint32_t)arr->section_count;
                if (arr->cur_section == 0u) {
                    arr->total_bar_pos = 0u;
                }
            }
        }
        arr->step_accum_samples += dur;
        guard++;
    }

    arr->step_accum_samples -= (double)frames;
    if (arr->step_accum_samples < 0.0) { arr->step_accum_samples = 0.0; }
    arr->sample_pos = block_end;
}

int fl_macro_arranger_render_to_seq(const fl_macro_arranger_t *arr, fl_seq_t *seq)
{
    uint32_t t, s, b, st, dst_step = 0u, max_used = 0u;
    if (arr == NULL || seq == NULL || arr->section_count == 0u) { return 0; }
    for (t = 0u; t < FL_SEQ_MAX_TRACKS; ++t) {
        fl_seq_clear_track(seq, t);
    }
    fl_seq_set_bpm(seq, arr->sections[0].bpm);
    for (s = 0u; s < (uint32_t)arr->section_count && dst_step < FL_SEQ_MAX_STEPS; ++s) {
        const fl_arr_section_t *sec = &arr->sections[s];
        const fl_arr_compiled_sec_t *cs = &arr->compiled[s];
        uint32_t spb = (cs->step_count >= 4u) ? (uint32_t)cs->step_count : 16u;
        for (b = 0u; b < (uint32_t)sec->bars && dst_step < FL_SEQ_MAX_STEPS; ++b) {
            int is_fill = (sec->auto_fill != 0u && b + 1u == (uint32_t)sec->bars);
            for (st = 0u; st < spb && dst_step < FL_SEQ_MAX_STEPS; ++st) {
                for (t = 0u; t < FL_SEQ_MAX_TRACKS; ++t) {
                    const fl_arr_note_cell_t *c = &cs->cells[t][st];
                    int fire = c->active || (is_fill && t == 1u && (st % 2u == 1u));
                    if (fire && ((sec->track_mask >> t) & 1u) != 0u) {
                        fl_seq_step_t out;
                        memset(&out, 0, sizeof(out));
                        out.active = 1u;
                        out.note = c->active ? c->note : (uint8_t)(48u + sec->root_pc);
                        out.velocity = c->active ? c->vel : 108u;
                        out.gate_pct = c->gate_pct ? c->gate_pct : 55u;
                        out.ratchet = 1u;
                        out.probability = 1.0f;
                        if (is_fill && st == spb - 1u) {
                            out.trig_cond = (uint8_t)FL_TRIG_FILL;
                        }
                        (void)fl_seq_set_step(seq, t, dst_step, &out);
                    }
                }
                dst_step++;
            }
        }
    }
    max_used = (dst_step > 0u) ? dst_step : 16u;
    for (t = 0u; t < FL_SEQ_MAX_TRACKS; ++t) {
        (void)fl_seq_set_track_length(seq, t, max_used);
    }
    return 1;
}

/* --- Multi-Tempo / Multi-Meter SMF Type 1 Writer --- */
static int smf_wb(uint8_t *buf, size_t cap, size_t *off, uint8_t v)
{
    if (*off >= cap) { return 0; }
    buf[(*off)++] = v;
    return 1;
}

static int smf_w16(uint8_t *buf, size_t cap, size_t *off, uint16_t v)
{
    return smf_wb(buf, cap, off, (uint8_t)(v >> 8u)) &&
           smf_wb(buf, cap, off, (uint8_t)(v & 0xFFu));
}

static int smf_w32(uint8_t *buf, size_t cap, size_t *off, uint32_t v)
{
    return smf_wb(buf, cap, off, (uint8_t)(v >> 24u)) &&
           smf_wb(buf, cap, off, (uint8_t)(v >> 16u)) &&
           smf_wb(buf, cap, off, (uint8_t)(v >> 8u)) &&
           smf_wb(buf, cap, off, (uint8_t)(v & 0xFFu));
}

static int smf_wvlq(uint8_t *buf, size_t cap, size_t *off, uint32_t v)
{
    uint8_t tmp[4];
    int n = 1;
    tmp[0] = (uint8_t)(v & 0x7Fu);
    while ((v >>= 7u) != 0u && n < 4) { tmp[n++] = (uint8_t)((v & 0x7Fu) | 0x80u); }
    while (n > 0) { if (!smf_wb(buf, cap, off, tmp[--n])) { return 0; } }
    return 1;
}

static uint8_t smf_log2_den(uint8_t den)
{
    if (den == 2u) { return 1u; }
    if (den == 8u) { return 3u; }
    if (den == 16u) { return 4u; }
    return 2u;
}

size_t fl_macro_arranger_export_smf(const fl_macro_arranger_t *arr,
                                    uint8_t *buf, size_t capacity)
{
    size_t off = 0u, len_pos, trk_start;
    uint32_t s, b, t, st, step_ticks = FL_ARR_SMF_PPQ / 4u;

    if (arr == NULL || buf == NULL || capacity < 128u || arr->section_count == 0u) {
        return 0u;
    }

    /* MThd: Format 1, 9 tracks (Track 0 tempo/meter/markers + Tracks 1..8) */
    if (!smf_wb(buf, capacity, &off, 'M') || !smf_wb(buf, capacity, &off, 'T') ||
        !smf_wb(buf, capacity, &off, 'h') || !smf_wb(buf, capacity, &off, 'd') ||
        !smf_w32(buf, capacity, &off, 6u) ||
        !smf_w16(buf, capacity, &off, 1u) ||
        !smf_w16(buf, capacity, &off, (uint16_t)(1u + FL_SEQ_MAX_TRACKS)) ||
        !smf_w16(buf, capacity, &off, FL_ARR_SMF_PPQ)) {
        return 0u;
    }

    /* Track 0: Set Tempo (FF 51), Time Signature (FF 58), Marker (FF 06) per section */
    if (!smf_wb(buf, capacity, &off, 'M') || !smf_wb(buf, capacity, &off, 'T') ||
        !smf_wb(buf, capacity, &off, 'r') || !smf_wb(buf, capacity, &off, 'k')) {
        return 0u;
    }
    len_pos = off;
    if (!smf_w32(buf, capacity, &off, 0u)) { return 0u; }
    trk_start = off;
    {
        uint32_t tick = 0u, last_tick = 0u;
        for (s = 0u; s < (uint32_t)arr->section_count; ++s) {
            const fl_arr_section_t *sec = &arr->sections[s];
            uint32_t spb = (arr->compiled[s].step_count >= 4u) ? (uint32_t)arr->compiled[s].step_count : 16u;
            uint32_t us_per_q = (uint32_t)(60000000.0 / (double)sec->bpm);
            uint32_t name_len = (uint32_t)strlen(sec->name);
            uint32_t k;
            if (name_len > 20u) { name_len = 20u; }

            if (!smf_wvlq(buf, capacity, &off, tick - last_tick) ||
                !smf_wb(buf, capacity, &off, 0xFFu) || !smf_wb(buf, capacity, &off, 0x58u) ||
                !smf_wb(buf, capacity, &off, 4u) ||
                !smf_wb(buf, capacity, &off, sec->time_num) ||
                !smf_wb(buf, capacity, &off, smf_log2_den(sec->time_den)) ||
                !smf_wb(buf, capacity, &off, 24u) || !smf_wb(buf, capacity, &off, 8u)) {
                return 0u;
            }
            last_tick = tick;

            if (!smf_wvlq(buf, capacity, &off, 0u) ||
                !smf_wb(buf, capacity, &off, 0xFFu) || !smf_wb(buf, capacity, &off, 0x51u) ||
                !smf_wb(buf, capacity, &off, 3u) ||
                !smf_wb(buf, capacity, &off, (uint8_t)(us_per_q >> 16u)) ||
                !smf_wb(buf, capacity, &off, (uint8_t)(us_per_q >> 8u)) ||
                !smf_wb(buf, capacity, &off, (uint8_t)(us_per_q & 0xFFu))) {
                return 0u;
            }
            if (!smf_wvlq(buf, capacity, &off, 0u) ||
                !smf_wb(buf, capacity, &off, 0xFFu) || !smf_wb(buf, capacity, &off, 0x06u) ||
                !smf_wb(buf, capacity, &off, (uint8_t)name_len)) {
                return 0u;
            }
            for (k = 0u; k < name_len; ++k) {
                if (!smf_wb(buf, capacity, &off, (uint8_t)sec->name[k])) { return 0u; }
            }
            tick += (uint32_t)sec->bars * spb * step_ticks;
        }
        if (!smf_wvlq(buf, capacity, &off, 0u) ||
            !smf_wb(buf, capacity, &off, 0xFFu) || !smf_wb(buf, capacity, &off, 0x2Fu) ||
            !smf_wb(buf, capacity, &off, 0u)) {
            return 0u;
        }
        {
            size_t tmp = len_pos;
            (void)smf_w32(buf, capacity, &tmp, (uint32_t)(off - trk_start));
        }
    }

    /* Tracks 1..8 across full arranged work (no 1024-step cap) */
    for (t = 0u; t < FL_SEQ_MAX_TRACKS; ++t) {
        uint32_t tick = 0u, last_tick = 0u;
        uint8_t ch = (uint8_t)(t & 0x0Fu);
        if (!smf_wb(buf, capacity, &off, 'M') || !smf_wb(buf, capacity, &off, 'T') ||
            !smf_wb(buf, capacity, &off, 'r') || !smf_wb(buf, capacity, &off, 'k')) {
            return 0u;
        }
        len_pos = off;
        if (!smf_w32(buf, capacity, &off, 0u)) { return 0u; }
        trk_start = off;

        for (s = 0u; s < (uint32_t)arr->section_count; ++s) {
            const fl_arr_section_t *sec = &arr->sections[s];
            const fl_arr_compiled_sec_t *cs = &arr->compiled[s];
            uint32_t spb = (cs->step_count >= 4u) ? (uint32_t)cs->step_count : 16u;
            for (b = 0u; b < (uint32_t)sec->bars; ++b) {
                int is_fill = (sec->auto_fill != 0u && b + 1u == (uint32_t)sec->bars);
                for (st = 0u; st < spb; ++st) {
                    const fl_arr_note_cell_t *c = &cs->cells[t][st];
                    int fire = c->active || (is_fill && t == 1u && (st % 2u == 1u));
                    if (fire && ((sec->track_mask >> t) & 1u) != 0u) {
                        uint8_t note = c->active ? c->note : (uint8_t)(48u + sec->root_pc);
                        uint8_t vel = c->active ? c->vel : 108u;
                        uint32_t gate_t = (step_ticks * (uint32_t)(c->gate_pct ? c->gate_pct : 55u)) / 100u;
                        if (gate_t < 10u) { gate_t = 10u; }
                        if (gate_t >= step_ticks) { gate_t = step_ticks - 1u; }
                        if (!smf_wvlq(buf, capacity, &off, tick - last_tick) ||
                            !smf_wb(buf, capacity, &off, (uint8_t)(0x90u | ch)) ||
                            !smf_wb(buf, capacity, &off, (uint8_t)(note & 0x7Fu)) ||
                            !smf_wb(buf, capacity, &off, (uint8_t)(vel & 0x7Fu))) {
                            return 0u;
                        }
                        if (!smf_wvlq(buf, capacity, &off, gate_t) ||
                            !smf_wb(buf, capacity, &off, (uint8_t)(0x80u | ch)) ||
                            !smf_wb(buf, capacity, &off, (uint8_t)(note & 0x7Fu)) ||
                            !smf_wb(buf, capacity, &off, 0u)) {
                            return 0u;
                        }
                        last_tick = tick + gate_t;
                    }
                    tick += step_ticks;
                }
            }
        }
        if (!smf_wvlq(buf, capacity, &off, 0u) ||
            !smf_wb(buf, capacity, &off, 0xFFu) || !smf_wb(buf, capacity, &off, 0x2Fu) ||
            !smf_wb(buf, capacity, &off, 0u)) {
            return 0u;
        }
        {
            size_t tmp = len_pos;
            (void)smf_w32(buf, capacity, &tmp, (uint32_t)(off - trk_start));
        }
    }
    return off;
}
