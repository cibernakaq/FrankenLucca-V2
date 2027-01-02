/* SPDX-License-Identifier: Apache-2.0 */
/* RT-safe 1024-step x 4-track polymetric sequencer engine (zero globals, zero malloc in RT). */

#include "fl_v2/fl_harmony_brain.h"
#include "fl_v2/fl_seq.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static uint32_t fl_splitmix32(uint32_t *state)
{
    uint32_t z = (*state += 0x9E3779B9u);
    z = (z ^ (z >> 16u)) * 0x85EBCA6Bu;
    z = (z ^ (z >> 13u)) * 0xC2B2AE35u;
    return z ^ (z >> 16u);
}

static uint32_t fl_rotl32(uint32_t x, uint32_t k)
{
    return (x << k) | (x >> (32u - k));
}

static void fl_rng_seed(fl_seq_t *seq, uint32_t seed)
{
    uint32_t sm = seed != 0u ? seed : 0x51A7F00Du;
    seq->rng_seed = seed;
    seq->rng_state[0] = fl_splitmix32(&sm);
    seq->rng_state[1] = fl_splitmix32(&sm);
    seq->rng_state[2] = fl_splitmix32(&sm);
    seq->rng_state[3] = fl_splitmix32(&sm);
}

extern uint32_t fl_seq_live_advance_step(fl_seq_track_t *tr, uint32_t rand_u32, int *wrapped);
extern int      fl_seq_v28_alloc(fl_seq_t *seq, uint32_t seed);
extern void     fl_seq_v28_free(fl_seq_t *seq);
extern void     fl_seq_v28_reset(fl_seq_t *seq, uint32_t seed);
extern void     fl_seq_v28_on_bar(fl_seq_t *seq);
extern int      fl_seq_v28_step_live(fl_seq_t *seq, uint32_t track, uint8_t *out_note, uint8_t *out_vel);

static uint32_t fl_rng_next_u32(fl_seq_t *seq)
{
    uint32_t *s = seq->rng_state;
    uint32_t result = s[0] + s[3];
    uint32_t t = s[1] << 9u;
    s[2] ^= s[0];
    s[3] ^= s[1];
    s[1] ^= s[2];
    s[0] ^= s[3];
    s[2] ^= t;
    s[3] = fl_rotl32(s[3], 11u);
    return result;
}

static float fl_rng_unit_f(fl_seq_t *seq)
{
    return (float)(fl_rng_next_u32(seq) >> 8u) * (1.0f / 16777216.0f);
}

static float fl_seq_clampf(float v, float lo, float hi, float fallback)
{
    if (!isfinite(v)) {
        return fallback;
    }
    if (v < lo) {
        return lo;
    }
    if (v > hi) {
        return hi;
    }
    return v;
}

static void fl_queue_note_off(fl_seq_t *seq, uint8_t ch, uint8_t note, uint64_t off_sample)
{
    uint32_t i;
    uint32_t oldest_idx = 0u;
    uint64_t earliest = UINT64_MAX;
    for (i = 0u; i < FL_SEQ_MAX_PENDING_OFFS; ++i) {
        if (!seq->pending_offs[i].active) {
            seq->pending_offs[i].active = 1u;
            seq->pending_offs[i].channel = ch;
            seq->pending_offs[i].note = note;
            seq->pending_offs[i].off_sample = off_sample;
            return;
        }
        if (seq->pending_offs[i].off_sample < earliest) {
            earliest = seq->pending_offs[i].off_sample;
            oldest_idx = i;
        }
    }
    seq->pending_offs[oldest_idx].channel = ch;
    seq->pending_offs[oldest_idx].note = note;
    seq->pending_offs[oldest_idx].off_sample = off_sample;
}

static void fl_queue_ratchet(fl_seq_t *seq, uint8_t ch, uint8_t note, uint8_t vel,
                             uint64_t fire_sample, uint64_t off_sample)
{
    uint32_t i;
    for (i = 0u; i < FL_SEQ_MAX_PENDING_RATCH; ++i) {
        if (!seq->pending_ratchets[i].active) {
            seq->pending_ratchets[i].active = 1u;
            seq->pending_ratchets[i].channel = ch;
            seq->pending_ratchets[i].note = note;
            seq->pending_ratchets[i].velocity = vel;
            seq->pending_ratchets[i].fire_sample = fire_sample;
            seq->pending_ratchets[i].off_sample = off_sample;
            return;
        }
    }
}

static void fl_queue_micro(fl_seq_t *seq, uint32_t track_idx, uint32_t step_idx,
                           uint64_t fire_sample, double step_samples)
{
    uint32_t i;
    uint32_t oldest_idx = 0u;
    uint64_t earliest = UINT64_MAX;
    for (i = 0u; i < FL_SEQ_MAX_PENDING_OFFS; ++i) {
        if (!seq->pending_micro[i].active) {
            seq->pending_micro[i].active = 1u;
            seq->pending_micro[i].track_idx = track_idx;
            seq->pending_micro[i].step_idx = step_idx;
            seq->pending_micro[i].fire_sample = fire_sample;
            seq->pending_micro[i].step_samples = step_samples;
            return;
        }
        if (seq->pending_micro[i].fire_sample < earliest) {
            earliest = seq->pending_micro[i].fire_sample;
            oldest_idx = i;
        }
    }
    seq->pending_micro[oldest_idx].track_idx = track_idx;
    seq->pending_micro[oldest_idx].step_idx = step_idx;
    seq->pending_micro[oldest_idx].fire_sample = fire_sample;
    seq->pending_micro[oldest_idx].step_samples = step_samples;
}

static void fl_flush_pending(fl_seq_t *seq, fl_core_t *core)
{
    uint32_t i;
    for (i = 0u; i < FL_SEQ_MAX_PENDING_OFFS; ++i) {
        if (seq->pending_offs[i].active) {
            if (core != NULL) {
                fl_core_note_off_ch(core, seq->pending_offs[i].channel,
                                    seq->pending_offs[i].note, 0u);
            }
            seq->pending_offs[i].active = 0u;
        }
        seq->pending_micro[i].active = 0u;
    }
    for (i = 0u; i < FL_SEQ_MAX_PENDING_RATCH; ++i) {
        seq->pending_ratchets[i].active = 0u;
    }
}

/* Friberg & Sundstrom (2002) tempo-dependent swing scaling:
 * swing depth compresses smoothly above 100 BPM toward fast-tempo straightness. */
static double fl_seq_effective_swing(const fl_seq_t *seq)
{
    double bpm = (double)fl_seq_clampf(seq->bpm, 20.0f, 300.0f, 120.0f);
    double tempo_scale = 1.0;
    if (bpm > 100.0) {
        tempo_scale = 1.0 - 0.55 * (bpm - 100.0) / 200.0;
        if (tempo_scale < 0.45) { tempo_scale = 0.45; }
        if (tempo_scale > 1.0) { tempo_scale = 1.0; }
    }
    return (double)seq->swing * tempo_scale;
}

static double fl_track_step_samples(const fl_seq_t *seq, const fl_seq_track_t *tr)
{
    double bpm = (double)fl_seq_clampf(seq->bpm, 20.0f, 300.0f, 120.0f);
    double mul = (tr->clock_mul >= 1u) ? (double)tr->clock_mul : 1.0;
    double div = (tr->clock_div >= 1u) ? (double)tr->clock_div : 1.0;
    double base = (seq->sample_rate * 60.0) / (bpm * 4.0);
    double out = base * (div / mul);
    return (out >= 16.0) ? out : 16.0;
}

static int fl_eval_trig_cond(const fl_seq_t *seq, uint32_t track_idx,
                             const fl_seq_track_t *tr, uint8_t cond)
{
    uint32_t lc = tr->loop_count;
    uint8_t nei;
    switch (cond) {
    case FL_TRIG_ALWAYS:    return 1;
    case FL_TRIG_FILL:      return seq->fill_active != 0u;
    case FL_TRIG_NOT_FILL:  return seq->fill_active == 0u;
    case FL_TRIG_PRE:       return tr->last_step_fired != 0u;
    case FL_TRIG_NOT_PRE:   return tr->last_step_fired == 0u;
    case FL_TRIG_NEI:
        nei = (track_idx > 0u) ? seq->tracks[track_idx - 1u].last_step_fired : tr->last_step_fired;
        return nei != 0u;
    case FL_TRIG_NOT_NEI:
        nei = (track_idx > 0u) ? seq->tracks[track_idx - 1u].last_step_fired : tr->last_step_fired;
        return nei == 0u;
    case FL_TRIG_FIRST:     return lc == 0u;
    case FL_TRIG_NOT_FIRST: return lc > 0u;
    case FL_TRIG_1_2:       return (lc % 2u) == 0u;
    case FL_TRIG_2_2:       return (lc % 2u) == 1u;
    case FL_TRIG_1_3:       return (lc % 3u) == 0u;
    case FL_TRIG_2_3:       return (lc % 3u) == 1u;
    case FL_TRIG_3_3:       return (lc % 3u) == 2u;
    case FL_TRIG_1_4:       return (lc % 4u) == 0u;
    case FL_TRIG_2_4:       return (lc % 4u) == 1u;
    case FL_TRIG_4_4:       return (lc % 4u) == 3u;
    default:                return 1;
    }
}

/* Map fl_chord_cond_t quality index (0..17) to Harmony Brain quality (0..11). */
static int fl_ccond_qual_to_hb(uint8_t q, fl_hb_quality_t *out_q)
{
    switch (q) {
    case 0u:  *out_q = FL_HB_MAJ;    return 1;
    case 1u:  *out_q = FL_HB_MIN;    return 1;
    case 2u:  *out_q = FL_HB_DIM;    return 1;
    case 3u:  *out_q = FL_HB_AUG;    return 1;
    case 4u:  *out_q = FL_HB_SUS2;   return 1;
    case 5u:  *out_q = FL_HB_SUS4;   return 1;
    case 6u:  *out_q = FL_HB_POWER5; return 1;
    case 7u:  *out_q = FL_HB_MAJ7;   return 1;
    case 8u:  *out_q = FL_HB_MIN7;   return 1;
    case 9u:  *out_q = FL_HB_DOM7;   return 1;
    case 16u: *out_q = FL_HB_MIN9;   return 1;
    default:  return 0;
    }
}

/* Route harmonic voice-leading quantization through fl_harmony_brain when enabled
 * and chord quality matches (zero cost / exact bypass when disabled). */
static int fl_apply_harmony_quant(const fl_seq_t *seq, uint32_t track_idx, int note_i)
{
    const fl_chord_cond_t *cc = &seq->chord_cond;
    fl_hb_quality_t hb_q;
    if (!cc->enabled) {
        return note_i;
    }
    if (cc->voice_lead == FL_CCOND_VL_NEAREST && cc->count > 0u) {
        uint8_t si = (uint8_t)(cc->cur_slot % cc->count);
        const fl_ccond_slot_t *slot = &cc->slots[si];
        if (fl_ccond_qual_to_hb(slot->quality, &hb_q)) {
            fl_harmony_brain_t hb;
            int clamped = note_i;
            if (clamped < 0) { clamped = 0; }
            if (clamped > 127) { clamped = 127; }
            fl_harmony_brain_init(&hb);
            hb.enabled = 1u;
            fl_harmony_brain_set_chord(&hb, slot->root, hb_q);
            fl_harmony_brain_set_track_mask(&hb, cc->follow_mask);
            return (int)fl_harmony_brain_quantize_note(&hb, track_idx, (uint8_t)clamped);
        }
    }
    return (int)fl_ccond_apply(cc, track_idx, note_i);
}

static void fl_fire_step(fl_seq_t *seq, fl_core_t *core, uint32_t track_idx,
                         fl_seq_track_t *tr, const fl_seq_step_t *st,
                         uint64_t now_sample, double step_samples)
{
    int note_i;
    uint8_t note;
    uint8_t vel;
    uint8_t ratch;
    double gate_frac;
    uint64_t sub_len;
    uint64_t gate_len;
    uint8_t k;

    if (!st->active || tr->muted) {
        return;
    }
    if (!fl_eval_trig_cond(seq, track_idx, tr, st->trig_cond)) {
        tr->last_step_fired = 0u;
        return;
    }
    if (st->probability <= 0.0f) {
        tr->last_step_fired = 0u;
        return;
    }
    {
        float ps = (tr->prob_scale > 0.0f || tr->prob_scale == 0.0f) && isfinite(tr->prob_scale)
            ? tr->prob_scale : 1.0f;
        float eff_prob = st->probability * ps;
        if (eff_prob <= 0.0f) {
            tr->last_step_fired = 0u;
            return;
        }
        if (eff_prob < 1.0f && fl_rng_unit_f(seq) > eff_prob) {
            tr->last_step_fired = 0u;
            return;
        }
    }
    tr->last_step_fired = 1u;

    if ((st->flags & FL_SEQ_STEP_FLAG_PLOCK) != 0u &&
        st->p_lock_param < (uint8_t)FL_PARAM_COUNT &&
        isfinite(st->p_lock_value)) {
        fl_core_set_param(core, (fl_param_id_t)st->p_lock_param, st->p_lock_value);
    }

    note_i = (int)st->note + (int)tr->transpose;
    if (seq->chord_cond.enabled) {
        note_i = fl_apply_harmony_quant(seq, track_idx, note_i);
    }
    if (note_i < 0) { note_i = 0; }
    if (note_i > 127) { note_i = 127; }
    note = (uint8_t)note_i;
    {
        int vel_i = (st->velocity > 0u ? (int)st->velocity : 100) + (int)tr->vel_bias;
        if (vel_i < 1) { vel_i = 1; }
        if (vel_i > 127) { vel_i = 127; }
        vel = (uint8_t)vel_i;
    }
    ratch = (st->ratchet >= 1u && st->ratchet <= FL_SEQ_MAX_RATCHET) ? st->ratchet : 1u;
    {
        float gs = (isfinite(tr->gate_scale) && tr->gate_scale >= 0.25f) ? tr->gate_scale : 1.0f;
        gate_frac = (double)(st->gate_pct >= 1u && st->gate_pct <= 100u ? st->gate_pct : 50u) * 0.01 * (double)gs;
        if (gate_frac > 1.95) { gate_frac = 1.95; }
    }
    sub_len = (uint64_t)(step_samples / (double)ratch);
    if (sub_len < 8u) { sub_len = 8u; }
    gate_len = (uint64_t)((double)sub_len * gate_frac);
    if (gate_len < 4u) { gate_len = 4u; }

    fl_core_note_on_ch(core, tr->midi_channel, note, vel);
    seq->notes_triggered++;
    fl_queue_note_off(seq, tr->midi_channel, note, now_sample + gate_len);

    for (k = 1u; k < ratch; ++k) {
        uint64_t fire_at = now_sample + (uint64_t)k * sub_len;
        fl_queue_ratchet(seq, tr->midi_channel, note, vel, fire_at, fire_at + gate_len);
    }
}

fl_seq_t *fl_seq_create(double sample_rate, uint32_t seed)
{
    fl_seq_t *seq = (fl_seq_t *)calloc(1u, sizeof(*seq));
    if (seq == NULL) {
        return NULL;
    }
    seq->sample_rate = (isfinite(sample_rate) && sample_rate >= 8000.0 && sample_rate <= 384000.0)
        ? sample_rate : 48000.0;
    seq->bpm = 120.0f;
    seq->swing = 0.0f;
    if (fl_seq_v28_alloc(seq, seed) != 0) {
        free(seq);
        return NULL;
    }
    fl_seq_reset(seq, seed);
    return seq;
}

void fl_seq_destroy(fl_seq_t *seq)
{
    if (seq != NULL) {
        fl_seq_v28_free(seq);
    }
    free(seq);
}

void fl_seq_reset(fl_seq_t *seq, uint32_t seed)
{
    uint32_t t;
    if (seq == NULL) {
        return;
    }
    fl_rng_seed(seq, seed);
    fl_canon_lane_reset(&seq->canon);
    fl_ccond_reset(&seq->chord_cond);
    fl_seq_v28_reset(seq, seed);
    seq->sample_pos = 0u;
    seq->notes_triggered = 0u;
    memset(seq->pending_offs, 0, sizeof(seq->pending_offs));
    memset(seq->pending_ratchets, 0, sizeof(seq->pending_ratchets));
    memset(seq->pending_micro, 0, sizeof(seq->pending_micro));
    for (t = 0u; t < FL_SEQ_MAX_TRACKS; ++t) {
        fl_seq_track_t *tr = &seq->tracks[t];
        if (tr->length == 0u || tr->length > FL_SEQ_MAX_STEPS) {
            tr->length = 16u;
        }
        if (tr->clock_mul == 0u || tr->clock_mul > 16u) {
            tr->clock_mul = 1u;
        }
        if (tr->clock_div == 0u || tr->clock_div > 16u) {
            tr->clock_div = 1u;
        }
        tr->midi_channel = (uint8_t)(t & 0x0Fu);
        tr->prob_scale = 1.0f;
        tr->gate_scale = 1.0f;
        tr->ping_rev = 0u;
        tr->cur_step = 0u;
        tr->early_fired_step = -1;
        tr->loop_count = 0u;
        tr->last_step_fired = 0u;
        tr->step_accum_samples = 0.0;
    }
}

void fl_seq_set_bpm(fl_seq_t *seq, float bpm)
{
    if (seq != NULL) {
        seq->bpm = fl_seq_clampf(bpm, 20.0f, 300.0f, 120.0f);
    }
}

float fl_seq_get_bpm(const fl_seq_t *seq) { return (seq != NULL) ? seq->bpm : 120.0f; }

void fl_seq_set_swing(fl_seq_t *seq, float swing_0_45)
{
    if (seq != NULL) {
        seq->swing = fl_seq_clampf(swing_0_45, 0.0f, 0.45f, 0.0f);
    }
}

float fl_seq_get_swing(const fl_seq_t *seq) { return (seq != NULL) ? seq->swing : 0.0f; }

void fl_seq_set_playing(fl_seq_t *seq, int playing, fl_core_t *core)
{
    if (seq == NULL) {
        return;
    }
    if (!playing && seq->playing) {
        fl_flush_pending(seq, core);
        fl_canon_lane_reset_rt(&seq->canon);
        if (core != NULL) {
            fl_core_all_notes_off(core);
        }
    }
    seq->playing = playing ? 1u : 0u;
}

int fl_seq_is_playing(const fl_seq_t *seq) { return (seq != NULL && seq->playing) ? 1 : 0; }

void fl_seq_set_seed(fl_seq_t *seq, uint32_t seed)
{
    if (seq != NULL) {
        fl_rng_seed(seq, seed);
    }
}

void fl_seq_set_fill(fl_seq_t *seq, int active)
{
    if (seq != NULL) {
        seq->fill_active = active ? 1u : 0u;
    }
}

int fl_seq_get_fill(const fl_seq_t *seq)
{
    return (seq != NULL && seq->fill_active != 0u) ? 1 : 0;
}

const char *fl_seq_trig_cond_name(fl_trig_cond_t cond)
{
    static const char *const k_names[FL_TRIG_COND_COUNT] = {
        "ALWAYS", "FILL", "!FILL", "PRE", "!PRE",
        "NEI", "!NEI", "1ST", "!1ST",
        "1:2", "2:2", "1:3", "2:3", "3:3", "1:4", "2:4", "4:4"
    };
    if ((int)cond < 0 || (uint32_t)cond >= (uint32_t)FL_TRIG_COND_COUNT) {
        return "ALWAYS";
    }
    return k_names[(uint32_t)cond];
}

int fl_seq_set_track_length(fl_seq_t *seq, uint32_t track, uint32_t length)
{
    if (seq == NULL || track >= FL_SEQ_MAX_TRACKS || length == 0u || length > FL_SEQ_MAX_STEPS) {
        return 0;
    }
    seq->tracks[track].length = length;
    if (seq->tracks[track].cur_step >= length) {
        seq->tracks[track].cur_step = 0u;
    }
    return 1;
}

int fl_seq_set_track_clock(fl_seq_t *seq, uint32_t track, uint8_t mul, uint8_t div)
{
    if (seq == NULL || track >= FL_SEQ_MAX_TRACKS || mul == 0u || mul > 16u || div == 0u || div > 16u) {
        return 0;
    }
    seq->tracks[track].clock_mul = mul;
    seq->tracks[track].clock_div = div;
    return 1;
}

int fl_seq_set_track_mute(fl_seq_t *seq, uint32_t track, int muted)
{
    if (seq == NULL || track >= FL_SEQ_MAX_TRACKS) {
        return 0;
    }
    seq->tracks[track].muted = muted ? 1u : 0u;
    return 1;
}

int fl_seq_set_track_transpose(fl_seq_t *seq, uint32_t track, int8_t semitones)
{
    if (seq == NULL || track >= FL_SEQ_MAX_TRACKS) {
        return 0;
    }
    if (semitones < -48) { semitones = -48; }
    if (semitones > 48) { semitones = 48; }
    seq->tracks[track].transpose = semitones;
    return 1;
}

int fl_seq_set_step(fl_seq_t *seq, uint32_t track, uint32_t step, const fl_seq_step_t *data)
{
    fl_seq_step_t s;
    if (seq == NULL || data == NULL || track >= FL_SEQ_MAX_TRACKS || step >= FL_SEQ_MAX_STEPS) {
        return 0;
    }
    s = *data;
    s.active = s.active ? 1u : 0u;
    s.note = (uint8_t)(s.note & 0x7Fu);
    s.velocity = (uint8_t)(s.velocity & 0x7Fu);
    if (s.gate_pct < 1u || s.gate_pct > 100u) { s.gate_pct = 50u; }
    if (s.ratchet < 1u || s.ratchet > FL_SEQ_MAX_RATCHET) { s.ratchet = 1u; }
    if (s.micro_ticks < -48) { s.micro_ticks = -48; }
    if (s.micro_ticks > 48) { s.micro_ticks = 48; }
    if (s.trig_cond >= (uint8_t)FL_TRIG_COND_COUNT) { s.trig_cond = (uint8_t)FL_TRIG_ALWAYS; }
    s.probability = fl_seq_clampf(s.probability, 0.0f, 1.0f, 1.0f);
    if (!isfinite(s.p_lock_value)) {
        s.flags &= (uint8_t)(0xFFu ^ FL_SEQ_STEP_FLAG_PLOCK);
        s.p_lock_value = 0.0f;
    }
    seq->tracks[track].steps[step] = s;
    return 1;
}

int fl_seq_get_step(const fl_seq_t *seq, uint32_t track, uint32_t step, fl_seq_step_t *out)
{
    if (seq == NULL || out == NULL || track >= FL_SEQ_MAX_TRACKS || step >= FL_SEQ_MAX_STEPS) {
        return 0;
    }
    *out = seq->tracks[track].steps[step];
    return 1;
}

void fl_seq_clear_track(fl_seq_t *seq, uint32_t track)
{
    if (seq == NULL || track >= FL_SEQ_MAX_TRACKS) {
        return;
    }
    memset(seq->tracks[track].steps, 0, sizeof(seq->tracks[track].steps));
    seq->tracks[track].cur_step = 0u;
    seq->tracks[track].early_fired_step = -1;
    seq->tracks[track].loop_count = 0u;
    seq->tracks[track].last_step_fired = 0u;
    seq->tracks[track].step_accum_samples = 0.0;
}

uint32_t fl_seq_track_step_index(const fl_seq_t *seq, uint32_t track)
{
    if (seq == NULL || track >= FL_SEQ_MAX_TRACKS) {
        return 0u;
    }
    return seq->tracks[track].cur_step;
}

uint64_t fl_seq_notes_triggered(const fl_seq_t *seq)
{
    return (seq != NULL) ? seq->notes_triggered : 0u;
}

void fl_seq_process_block(fl_seq_t *seq, fl_core_t *core, uint32_t frames)
{
    uint32_t i;
    uint32_t t;
    uint64_t block_end;

    if (seq == NULL || core == NULL || frames == 0u || !seq->playing) {
        return;
    }

    block_end = seq->sample_pos + (uint64_t)frames;

    /* 1. Dispatch due pending note-offs. */
    for (i = 0u; i < FL_SEQ_MAX_PENDING_OFFS; ++i) {
        if (seq->pending_offs[i].active && seq->pending_offs[i].off_sample < block_end) {
            fl_core_note_off_ch(core, seq->pending_offs[i].channel,
                                seq->pending_offs[i].note, 0u);
            seq->pending_offs[i].active = 0u;
        }
    }

    /* 2. Dispatch due ratchet sub-hits. */
    for (i = 0u; i < FL_SEQ_MAX_PENDING_RATCH; ++i) {
        if (seq->pending_ratchets[i].active && seq->pending_ratchets[i].fire_sample < block_end) {
            fl_seq_pending_ratchet_t *r = &seq->pending_ratchets[i];
            fl_core_note_on_ch(core, r->channel, r->note, r->velocity);
            seq->notes_triggered++;
            fl_queue_note_off(seq, r->channel, r->note, r->off_sample);
            r->active = 0u;
        }
    }

    /* 2b. Dispatch due positive micro_ticks delayed steps. */
    for (i = 0u; i < FL_SEQ_MAX_PENDING_OFFS; ++i) {
        if (seq->pending_micro[i].active && seq->pending_micro[i].fire_sample < block_end) {
            fl_seq_pending_micro_t *m = &seq->pending_micro[i];
            if (m->track_idx < FL_SEQ_MAX_TRACKS && m->step_idx < FL_SEQ_MAX_STEPS) {
                fl_seq_track_t *mtr = &seq->tracks[m->track_idx];
                fl_fire_step(seq, core, m->track_idx, mtr,
                             &mtr->steps[m->step_idx], m->fire_sample, m->step_samples);
            }
            m->active = 0u;
        }
    }

    /* 3. Advance polymetric tracks with sample-accurate accumulators,
     *    Friberg-Sundstrom (2002) tempo-dependent swing, and micro_ticks. */
    {
        double eff_swing = fl_seq_effective_swing(seq);
        for (t = 0u; t < FL_SEQ_MAX_TRACKS; ++t) {
            fl_seq_track_t *tr = &seq->tracks[t];
            double base_step = fl_track_step_samples(seq, tr);
            uint32_t guard = 0u;
            while (tr->step_accum_samples < (double)frames && guard < 16u) {
                uint64_t fire_sample = seq->sample_pos + (uint64_t)(tr->step_accum_samples + 0.5);
                uint32_t step_idx = tr->cur_step % tr->length;
                const fl_seq_step_t *st = &tr->steps[step_idx];
                double next_dur = (tr->aksak_mode != FL_AKSAK_OFF)
                    ? (double)fl_aksak_step_len_for_mode(tr->aksak_mode, step_idx, (uint32_t)base_step)
                    : base_step;
                if (tr->aksak_mode == FL_AKSAK_OFF) {
                    if ((step_idx & 1u) == 0u) {
                        next_dur += eff_swing * base_step;
                    } else {
                        next_dur -= eff_swing * base_step;
                    }
                }
                if (next_dur < 16.0) { next_dur = 16.0; }

                if (tr->early_fired_step == (int32_t)step_idx) {
                    tr->early_fired_step = -1;
                } else if (st->active && st->micro_ticks > 0) {
                    uint64_t delay = (uint64_t)(base_step * (double)st->micro_ticks / 96.0 + 0.5);
                    uint64_t delayed_at = fire_sample + delay;
                    if (delayed_at < block_end) {
                        fl_fire_step(seq, core, t, tr, st, delayed_at, next_dur);
                    } else {
                        fl_queue_micro(seq, t, step_idx, delayed_at, next_dur);
                    }
                } else {
                    uint8_t live_note = 0u, live_vel = 0u;
                    if (!tr->muted && fl_seq_v28_step_live(seq, t, &live_note, &live_vel)) {
                        uint64_t gate_len = (uint64_t)(next_dur * 0.55);
                        if (seq->chord_cond.enabled) {
                            int qn = fl_apply_harmony_quant(seq, t, (int)live_note + (int)tr->transpose);
                            if (qn < 0) { qn = 0; }
                            if (qn > 127) { qn = 127; }
                            live_note = (uint8_t)qn;
                        }
                        if (gate_len < 4u) { gate_len = 4u; }
                        fl_core_note_on_ch(core, tr->midi_channel, live_note, live_vel);
                        seq->notes_triggered++;
                        fl_queue_note_off(seq, tr->midi_channel, live_note, fire_sample + gate_len);
                    } else {
                        fl_fire_step(seq, core, t, tr, st, fire_sample, next_dur);
                    }
                }

                {
                    int wrapped = 0;
                    uint32_t next_step = fl_seq_live_advance_step(tr, fl_rng_next_u32(seq), &wrapped);
                    if (t == 0u) {
                        seq->bar_step_counter++;
                        if (seq->bar_step_counter >= 16u) {
                            seq->bar_step_counter = 0u;
                            fl_seq_v28_on_bar(seq);
                        }
                    }
                    if (wrapped) {
                        tr->loop_count++;
                        if (t == 0u && seq->chord_cond.enabled) {
                            fl_ccond_eval_bar(&seq->chord_cond, tr->loop_count);
                        }
                    }
                    tr->cur_step = next_step;
                }
                tr->step_accum_samples += next_dur;
                guard++;
            }

            /* Negative micro_ticks lookahead: fire upcoming step early when its
             * shifted timestamp falls inside the current block. */
            if (tr->length > 0u) {
                uint32_t next_idx = tr->cur_step % tr->length;
                const fl_seq_step_t *nst = &tr->steps[next_idx];
                if (nst->active && nst->micro_ticks < 0 &&
                    tr->early_fired_step != (int32_t)next_idx) {
                    double lead = base_step * (double)(-nst->micro_ticks) / 96.0;
                    uint64_t lead_s = (uint64_t)(lead + 0.5);
                    uint64_t grid_at = seq->sample_pos + (uint64_t)(tr->step_accum_samples + 0.5);
                    uint64_t early_at = (grid_at > lead_s) ? (grid_at - lead_s) : seq->sample_pos;
                    if (early_at < seq->sample_pos) { early_at = seq->sample_pos; }
                    if (early_at < block_end) {
                        fl_fire_step(seq, core, t, tr, nst, early_at, base_step);
                        tr->early_fired_step = (int32_t)next_idx;
                    }
                }
            }

            tr->step_accum_samples -= (double)frames;
            if (tr->step_accum_samples < 0.0) {
                tr->step_accum_samples = 0.0;
            }
        }
    }

    seq->sample_pos = block_end;
}
