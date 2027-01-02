/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
#include "fl_v2/fl_arp.h"
#include "fl_v2/fl_core.h"
#include "fl_v2/fl_tlv.h"
#include "fl_v2/fl_voice_mgr.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#define FL_ARP_DEFAULT_SEED 0x5A17C3E1u
#define FL_ARP_TLV_CFG_V1   20u
#define FL_ARP_TLV_CFG_LEN  36u

static const char *const k_arp_mode_names[FL_ARP_MODE_COUNT] = {
    "UP", "DOWN", "UP-DN", "DN-UP", "RANDOM", "AS PLAY", "CHORD", "EUCLID",
    "UP-DN+", "DN-UP+", "CONVRG", "DIVRG", "CV-DV", "THUMB+", "THUMB-", "PINKY+",
    "PINKY-", "BROWN", "EU-CHD", "POLY3:2", "POLY5:4", "STRM UP", "STRM DN", "BOUNCE",
    "OCT JMP", "BASSLN", "ACID303", "TRNC16", "BRKN-3", "GLISS"
};

/* 12 factory chord-memory voicings (up to 4 semitone intervals from root). */
static const int8_t k_arp_chords[12][4] = {
    { 0, 4, 7, -1 }, { 0, 3, 7, -1 }, { 0, 4, 7, 11 }, { 0, 3, 7, 10 },
    { 0, 4, 7, 10 }, { 0, 5, 7, -1 }, { 0, 2, 7, -1 },  { 0, 3, 6, -1 },
    { 0, 4, 8, -1 }, { 0, 7, 12, -1 },{ 0, 3, 7, 14 },  { 0, 4, 7, 14 }
};

const char *fl_arp_mode_name(uint32_t mode)
{
    return (mode < (uint32_t)FL_ARP_MODE_COUNT) ? k_arp_mode_names[mode] : "UP";
}

static const double k_arp_div_beats[FL_ARP_DIV_COUNT] = {
    4.0,        /* 0: 1/1 */
    2.0,        /* 1: 1/2 */
    1.0,        /* 2: 1/4 */
    0.5,        /* 3: 1/8 */
    0.25,       /* 4: 1/16 */
    0.125,      /* 5: 1/32 */
    1.0 / 3.0,  /* 6: 1/4T */
    0.5 / 3.0,  /* 7: 1/8T */
    0.25 / 3.0, /* 8: 1/16T */
    0.75        /* 9: 1/8D */
};

static uint32_t fl_arp_xorshift32(uint32_t *state)
{
    uint32_t x = *state;
    if (x == 0u) { x = FL_ARP_DEFAULT_SEED; }
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    *state = x;
    return x;
}

static float fl_arp_clampf(float v, float lo, float hi, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < lo) { return lo; }
    if (v > hi) { return hi; }
    return v;
}

static uint32_t fl_arp_build_euclid_mask(uint32_t k, uint32_t n)
{
    uint32_t mask = 0u;
    uint32_t i;
    if (n == 0u) { n = 1u; }
    if (n > FL_ARP_MAX_STEPS) { n = FL_ARP_MAX_STEPS; }
    if (k == 0u) { return 0u; }
    if (k >= n) {
        return (n == 32u) ? 0xFFFFFFFFu : ((1u << n) - 1u);
    }
    /* Bresenham / Bjorklund even pulse distribution on step grid. */
    for (i = 0u; i < n; ++i) {
        uint32_t prev = (i * k) / n;
        uint32_t curr = ((i + 1u) * k) / n;
        if (curr > prev) {
            mask |= (1u << i);
        }
    }
    return mask;
}

static void fl_arp_put_le16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8u) & 0xFFu);
}

static void fl_arp_put_le32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8u) & 0xFFu);
    p[2] = (uint8_t)((v >> 16u) & 0xFFu);
    p[3] = (uint8_t)((v >> 24u) & 0xFFu);
}

static void fl_arp_put_f32_le(uint8_t *p, float v)
{
    uint32_t b = 0u;
    memcpy(&b, &v, sizeof(b));
    fl_arp_put_le32(p, b);
}

static uint16_t fl_arp_get_le16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8u));
}

static uint32_t fl_arp_get_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8u) |
           ((uint32_t)p[2] << 16u) | ((uint32_t)p[3] << 24u);
}

static float fl_arp_get_f32_le(const uint8_t *p)
{
    uint32_t b = fl_arp_get_le32(p);
    float v = 0.0f;
    memcpy(&v, &b, sizeof(v));
    return v;
}

void fl_arp_init(fl_arp_t *arp, double sample_rate, uint32_t seed)
{
    if (arp == NULL) { return; }
    memset(arp, 0, sizeof(*arp));
    arp->sample_rate = (isfinite(sample_rate) && sample_rate > 0.0) ? sample_rate : 48000.0;
    arp->rng_state = (seed != 0u) ? seed : FL_ARP_DEFAULT_SEED;
    arp->bounce_dir = 1;

    arp->cfg.enabled = 0u;
    arp->cfg.mode = (uint8_t)FL_ARP_MODE_UP;
    arp->cfg.octaves = 1u;
    arp->cfg.latch = 0u;
    arp->cfg.div_idx = 4u; /* 1/16 */
    arp->cfg.ratchet = 1u;
    arp->cfg.euclid_k = 5u;
    arp->cfg.euclid_n = 8u;
    arp->cfg.bpm = 120.0f;
    arp->cfg.gate_pct = 55.0f;
    arp->cfg.swing = 0.0f;
    arp->euclid_mask = fl_arp_build_euclid_mask(arp->cfg.euclid_k, arp->cfg.euclid_n);
}

void fl_arp_reset(fl_arp_t *arp)
{
    if (arp == NULL) { return; }
    arp->pattern_idx = 0u;
    arp->euclid_step = 0u;
    arp->step_counter = 0u;
    arp->sub_idx = 0u;
    arp->samples_to_next = 0u;
    arp->bounce_dir = 1;
}

void fl_arp_set_config(fl_arp_t *arp, const fl_arp_config_t *cfg)
{
    if (arp == NULL || cfg == NULL) { return; }
    arp->cfg.enabled = cfg->enabled ? 1u : 0u;
    arp->cfg.mode = (cfg->mode < (uint8_t)FL_ARP_MODE_COUNT) ? cfg->mode : (uint8_t)FL_ARP_MODE_UP;
    arp->cfg.octaves = (cfg->octaves < 1u) ? 1u : (cfg->octaves > 4u ? 4u : cfg->octaves);
    arp->cfg.latch = cfg->latch ? 1u : 0u;
    arp->cfg.div_idx = (cfg->div_idx < FL_ARP_DIV_COUNT) ? cfg->div_idx : 4u;
    arp->cfg.ratchet = (cfg->ratchet < 1u) ? 1u : (cfg->ratchet > 4u ? 4u : cfg->ratchet);
    arp->cfg.euclid_n = (cfg->euclid_n < 1u) ? 1u : (cfg->euclid_n > FL_ARP_MAX_STEPS ? FL_ARP_MAX_STEPS : cfg->euclid_n);
    arp->cfg.euclid_k = (cfg->euclid_k > arp->cfg.euclid_n) ? arp->cfg.euclid_n : cfg->euclid_k;
    arp->cfg.bpm = fl_arp_clampf(cfg->bpm, 20.0f, 300.0f, 120.0f);
    arp->cfg.gate_pct = fl_arp_clampf(cfg->gate_pct, 5.0f, 100.0f, 55.0f);
    arp->cfg.swing = fl_arp_clampf(cfg->swing, 0.0f, 0.45f, 0.0f);
    arp->cfg.strum_ms = fl_arp_clampf(cfg->strum_ms, 0.0f, 80.0f, 0.0f);
    arp->cfg.humanize_time = fl_arp_clampf(cfg->humanize_time, 0.0f, 1.0f, 0.0f);
    arp->cfg.humanize_vel = fl_arp_clampf(cfg->humanize_vel, 0.0f, 1.0f, 0.0f);
    arp->cfg.oct_spread = (cfg->oct_spread < -2) ? -2 : (cfg->oct_spread > 2 ? 2 : cfg->oct_spread);
    arp->cfg.chord_mem_mode = (cfg->chord_mem_mode < FL_ARP_CHORD_MODES) ? cfg->chord_mem_mode : 0u;
    arp->euclid_mask = fl_arp_build_euclid_mask(arp->cfg.euclid_k, arp->cfg.euclid_n);
}

static int fl_arp_any_phys_down(const fl_arp_t *arp)
{
    uint32_t i;
    for (i = 0u; i < arp->held_count; ++i) {
        if (arp->held[i].phys_down) {
            return 1;
        }
    }
    return 0;
}

void fl_arp_note_on(fl_arp_t *arp, uint8_t note, uint8_t velocity)
{
    uint32_t i;
    uint8_t n = (uint8_t)(note & 0x7Fu);
    uint8_t v = (velocity > 127u) ? 127u : velocity;

    if (arp == NULL) { return; }
    if (v == 0u) {
        fl_arp_note_off(arp, n);
        return;
    }

    if (arp->cfg.latch && arp->held_count > 0u && !fl_arp_any_phys_down(arp)) {
        arp->held_count = 0u;
        fl_arp_reset(arp);
    }

    for (i = 0u; i < arp->held_count; ++i) {
        if (arp->held[i].note == n) {
            arp->held[i].velocity = v;
            arp->held[i].phys_down = 1u;
            return;
        }
    }
    if (arp->held_count < FL_ARP_MAX_HELD) {
        fl_arp_held_note_t *h = &arp->held[arp->held_count++];
        h->note = n;
        h->velocity = v;
        h->phys_down = 1u;
        h->rsv = 0u;
        h->order = ++arp->order_seq;
    }
}

void fl_arp_note_off(fl_arp_t *arp, uint8_t note)
{
    uint32_t i;
    uint8_t n = (uint8_t)(note & 0x7Fu);
    if (arp == NULL) { return; }

    for (i = 0u; i < arp->held_count; ++i) {
        if (arp->held[i].note == n) {
            arp->held[i].phys_down = 0u;
            if (!arp->cfg.latch) {
                uint32_t j;
                for (j = i; j + 1u < arp->held_count; ++j) {
                    arp->held[j] = arp->held[j + 1u];
                }
                arp->held_count--;
                if (arp->held_count == 0u) {
                    fl_arp_reset(arp);
                }
            }
            return;
        }
    }
}

void fl_arp_clear_notes(fl_arp_t *arp, fl_core_t *core, uint32_t track)
{
    uint32_t i;
    if (arp == NULL) { return; }
    for (i = 0u; i < FL_ARP_MAX_ACTIVE; ++i) {
        if (arp->active[i].active) {
            if (core != NULL) {
                fl_core_note_off_ch(core, (uint8_t)(track & 0x0Fu), arp->active[i].note, 0u);
            }
            arp->active[i].active = 0u;
            arp->active[i].rem_samples = 0u;
        }
    }
    arp->held_count = 0u;
    fl_arp_reset(arp);
}

static void fl_arp_send_on(fl_core_t *core, fl_voice_mgr_t *vm, uint8_t ch, uint8_t note, uint8_t vel)
{
    if (vm != NULL) {
        fl_voice_mgr_note_on_track(vm, (uint32_t)(ch & 0x07u), ch, note, (float)vel / 127.0f);
    } else if (core != NULL) {
        fl_core_note_on_ch(core, ch, note, vel);
    }
}

static void fl_arp_send_off(fl_core_t *core, fl_voice_mgr_t *vm, uint8_t ch, uint8_t note)
{
    if (vm != NULL) {
        fl_voice_mgr_note_off(vm, ch, note);
    } else if (core != NULL) {
        fl_core_note_off_ch(core, ch, note, 0u);
    }
}

static void fl_arp_emit_note(fl_arp_t *arp, fl_core_t *core, fl_voice_mgr_t *vm, uint8_t ch,
                             uint8_t note, uint8_t vel, uint32_t gate_samples)
{
    uint32_t i;
    uint32_t free_idx = FL_ARP_MAX_ACTIVE;
    if (core == NULL && vm == NULL) { return; }
    if (gate_samples == 0u) { gate_samples = 1u; }

    for (i = 0u; i < FL_ARP_MAX_ACTIVE; ++i) {
        if (arp->active[i].active && arp->active[i].note == note && arp->active[i].channel == ch) {
            fl_arp_send_off(core, vm, ch, note);
            free_idx = i;
            break;
        }
        if (!arp->active[i].active && free_idx == FL_ARP_MAX_ACTIVE) {
            free_idx = i;
        }
    }
    if (free_idx == FL_ARP_MAX_ACTIVE) {
        free_idx = 0u;
        fl_arp_send_off(core, vm, arp->active[0].channel, arp->active[0].note);
    }

    arp->active[free_idx].active = 1u;
    arp->active[free_idx].channel = ch;
    arp->active[free_idx].note = note;
    arp->active[free_idx].rem_samples = gate_samples;
    arp->last_note = note;
    arp->last_vel = vel;
    fl_arp_send_on(core, vm, ch, note, vel);
    arp->triggers_fired++;
}

static void fl_arp_sort_notes(const fl_arp_t *arp, uint8_t *notes, uint8_t *vels, uint32_t count, int by_order)
{
    uint32_t idx[FL_ARP_MAX_HELD];
    uint32_t i, j;
    for (i = 0u; i < count; ++i) { idx[i] = i; }
    for (i = 0u; i < count; ++i) {
        for (j = i + 1u; j < count; ++j) {
            int swap = 0;
            if (by_order) {
                swap = (arp->held[idx[j]].order < arp->held[idx[i]].order);
            } else {
                swap = (arp->held[idx[j]].note < arp->held[idx[i]].note);
            }
            if (swap) {
                uint32_t tmp = idx[i];
                idx[i] = idx[j];
                idx[j] = tmp;
            }
        }
    }
    for (i = 0u; i < count; ++i) {
        notes[i] = arp->held[idx[i]].note;
        vels[i] = arp->held[idx[i]].velocity;
    }
}

static uint32_t fl_arp_step_samples(const fl_arp_t *arp, uint32_t step_idx)
{
    double beats = k_arp_div_beats[arp->cfg.div_idx < FL_ARP_DIV_COUNT ? arp->cfg.div_idx : 4u];
    double base_s = beats * (60.0 / (double)arp->cfg.bpm);
    double s_comp = 1.0 - 0.55 * (((double)arp->cfg.bpm - 100.0) / 200.0);
    double s_eff;
    double factor;
    double samp;

    if (s_comp < 0.45) { s_comp = 0.45; }
    if (s_comp > 1.0) { s_comp = 1.0; }
    s_eff = (double)arp->cfg.swing * s_comp;
    factor = ((step_idx & 1u) == 0u) ? (1.0 + s_eff) : (1.0 - s_eff);
    samp = base_s * factor * arp->sample_rate;
    if (!isfinite(samp) || samp < 8.0) { samp = 8.0; }
    return (uint32_t)samp;
}

static void fl_arp_trigger_step(fl_arp_t *arp, fl_core_t *core, fl_voice_mgr_t *vm, uint8_t ch, uint32_t sub_dur)
{
    uint8_t notes[FL_ARP_MAX_HELD];
    uint8_t vels[FL_ARP_MAX_HELD];
    uint32_t total;
    uint32_t gate_samp;
    uint32_t oct;
    uint32_t pick = 0u;
    int by_order;

    if (arp->held_count == 0u) { return; }

    gate_samp = (uint32_t)((double)sub_dur * ((double)arp->cfg.gate_pct * 0.01));
    if (gate_samp < 1u) { gate_samp = 1u; }
    if (gate_samp > sub_dur) { gate_samp = sub_dur; }

    by_order = (arp->cfg.mode == (uint8_t)FL_ARP_MODE_AS_PLAYED) ? 1 : 0;
    fl_arp_sort_notes(arp, notes, vels, arp->held_count, by_order);
    total = arp->held_count * (uint32_t)arp->cfg.octaves;
    if (total == 0u) { return; }

    if (arp->cfg.mode == (uint8_t)FL_ARP_MODE_EUCLID || arp->cfg.mode == (uint8_t)FL_ARP_MODE_EUCLID_CHD) {
        uint32_t e_step = arp->euclid_step % (uint32_t)arp->cfg.euclid_n;
        int hit = (int)((arp->euclid_mask >> e_step) & 1u);
        arp->euclid_step = (e_step + 1u) % (uint32_t)arp->cfg.euclid_n;
        if (!hit) { return; }
    }

    if (arp->cfg.mode == (uint8_t)FL_ARP_MODE_CHORD ||
        arp->cfg.mode == (uint8_t)FL_ARP_MODE_EUCLID_CHD ||
        arp->cfg.mode == (uint8_t)FL_ARP_MODE_STRUM_UP ||
        arp->cfg.mode == (uint8_t)FL_ARP_MODE_STRUM_DOWN) {
        uint32_t i;
        if (arp->cfg.chord_mem_mode > 0u && arp->held_count == 1u) {
            const int8_t *cv = k_arp_chords[(arp->cfg.chord_mem_mode - 1u) % 12u];
            for (i = 0u; i < 4u; ++i) {
                if (cv[i] >= 0) {
                    int midi = (int)notes[0] + (int)cv[i] + (int)arp->cfg.oct_spread * 12;
                    if (midi >= 0 && midi <= 127) {
                        fl_arp_emit_note(arp, core, vm, ch, (uint8_t)midi, vels[0], gate_samp);
                    }
                }
            }
            return;
        }
        for (oct = 0u; oct < (uint32_t)arp->cfg.octaves; ++oct) {
            for (i = 0u; i < arp->held_count; ++i) {
                uint32_t idx = (arp->cfg.mode == (uint8_t)FL_ARP_MODE_STRUM_DOWN)
                    ? (arp->held_count - 1u - i) : i;
                int midi = (int)notes[idx] + (int)oct * 12 + (int)arp->cfg.oct_spread * 12;
                int v_out = (int)vels[idx];
                if (arp->cfg.humanize_vel > 0.001f) {
                    float rnd = ((float)(fl_arp_xorshift32(&arp->rng_state) & 0xFFu) / 127.5f) - 1.0f;
                    v_out += (int)(rnd * 28.0f * arp->cfg.humanize_vel);
                    if (v_out < 1) { v_out = 1; }
                    if (v_out > 127) { v_out = 127; }
                }
                if (midi >= 0 && midi <= 127) {
                    uint32_t strum_off = (uint32_t)(arp->cfg.strum_ms * 0.001f * (float)arp->sample_rate) * i;
                    uint32_t g_adj = (gate_samp > strum_off / 2u) ? (gate_samp - strum_off / 2u) : 1u;
                    fl_arp_emit_note(arp, core, vm, ch, (uint8_t)midi, (uint8_t)v_out, g_adj);
                }
            }
        }
        return;
    }

    switch ((fl_arp_mode_t)arp->cfg.mode) {
    case FL_ARP_MODE_DOWN:
    case FL_ARP_MODE_DOWN_UP_INC:
        pick = (total - 1u) - (arp->pattern_idx % total);
        if (arp->sub_idx + 1u >= (uint32_t)arp->cfg.ratchet) {
            arp->pattern_idx = (arp->pattern_idx + 1u) % total;
        }
        break;
    case FL_ARP_MODE_UP_DOWN:
    case FL_ARP_MODE_DOWN_UP:
    case FL_ARP_MODE_UP_DOWN_INC:
    case FL_ARP_MODE_BOUNCE:
        if (total == 1u) {
            pick = 0u;
        } else {
            if (arp->pattern_idx >= total) {
                arp->pattern_idx = (arp->cfg.mode == (uint8_t)FL_ARP_MODE_DOWN_UP) ? (total - 1u) : 0u;
            }
            pick = (arp->cfg.mode == (uint8_t)FL_ARP_MODE_DOWN_UP)
                   ? (total - 1u - arp->pattern_idx) : arp->pattern_idx;
            if (arp->sub_idx + 1u >= (uint32_t)arp->cfg.ratchet) {
                int next = (int)arp->pattern_idx + (int)arp->bounce_dir;
                if (next >= (int)total) {
                    arp->bounce_dir = -1;
                    next = (int)total - ((arp->cfg.mode == (uint8_t)FL_ARP_MODE_UP_DOWN_INC) ? 1 : 2);
                } else if (next < 0) {
                    arp->bounce_dir = 1;
                    next = (arp->cfg.mode == (uint8_t)FL_ARP_MODE_UP_DOWN_INC) ? 0 : 1;
                }
                arp->pattern_idx = (uint32_t)(next < 0 ? 0 : next);
            }
        }
        break;
    case FL_ARP_MODE_CONVERGE:
    case FL_ARP_MODE_DIVERGE:
    case FL_ARP_MODE_CONV_DIV: {
        uint32_t step = arp->pattern_idx % total;
        uint32_t half = step / 2u;
        pick = ((step & 1u) == 0u) ? (half % total) : (total - 1u - (half % total));
        if (arp->cfg.mode == (uint8_t)FL_ARP_MODE_DIVERGE) {
            pick = (total / 2u + pick) % total;
        }
        if (arp->sub_idx + 1u >= (uint32_t)arp->cfg.ratchet) {
            arp->pattern_idx = (arp->pattern_idx + 1u) % total;
        }
        break;
    }
    case FL_ARP_MODE_THUMB_UP:
    case FL_ARP_MODE_THUMB_DOWN:
        pick = ((arp->pattern_idx & 1u) == 0u) ? 0u : ((arp->pattern_idx / 2u) % total);
        if (arp->sub_idx + 1u >= (uint32_t)arp->cfg.ratchet) {
            arp->pattern_idx = (arp->pattern_idx + 1u) % (total * 2u);
        }
        break;
    case FL_ARP_MODE_PINKY_UP:
    case FL_ARP_MODE_PINKY_DOWN:
        pick = ((arp->pattern_idx & 1u) == 0u) ? (total - 1u) : ((arp->pattern_idx / 2u) % total);
        if (arp->sub_idx + 1u >= (uint32_t)arp->cfg.ratchet) {
            arp->pattern_idx = (arp->pattern_idx + 1u) % (total * 2u);
        }
        break;
    case FL_ARP_MODE_RANDOM:
        pick = fl_arp_xorshift32(&arp->rng_state) % total;
        break;
    case FL_ARP_MODE_BROWNIAN: {
        int dir = ((fl_arp_xorshift32(&arp->rng_state) & 1u) != 0u) ? 1 : -1;
        int next = (int)arp->pattern_idx + dir;
        if (next < 0) { next = 0; }
        if (next >= (int)total) { next = (int)total - 1; }
        arp->pattern_idx = (uint32_t)next;
        pick = arp->pattern_idx;
        break;
    }
    case FL_ARP_MODE_POLY_3_2:
        pick = (arp->pattern_idx * 3u) % total;
        arp->pattern_idx = (arp->pattern_idx + 1u) % total;
        break;
    case FL_ARP_MODE_POLY_5_4:
        pick = (arp->pattern_idx * 5u) % total;
        arp->pattern_idx = (arp->pattern_idx + 1u) % total;
        break;
    case FL_ARP_MODE_OCT_JUMP:
    case FL_ARP_MODE_BASSLINE:
    case FL_ARP_MODE_ACID_303:
        pick = (arp->pattern_idx % arp->held_count) + ((arp->pattern_idx & 1u) * (arp->held_count % total));
        pick %= total;
        arp->pattern_idx = (arp->pattern_idx + 1u) % (total * 2u);
        break;
    case FL_ARP_MODE_TRANCE_16:
        pick = ((arp->pattern_idx * 2u) + ((arp->pattern_idx / 4u) & 1u)) % total;
        arp->pattern_idx = (arp->pattern_idx + 1u) % 16u;
        break;
    case FL_ARP_MODE_BROKEN_3:
        pick = ((arp->pattern_idx % 3u) == 2u) ? ((arp->pattern_idx + total - 1u) % total) : (arp->pattern_idx % total);
        arp->pattern_idx = (arp->pattern_idx + 1u) % (total * 3u);
        break;
    case FL_ARP_MODE_HARP_GLISS:
        pick = (arp->pattern_idx % total);
        arp->pattern_idx = (arp->pattern_idx + 1u) % total;
        break;
    case FL_ARP_MODE_UP:
    case FL_ARP_MODE_AS_PLAYED:
    case FL_ARP_MODE_EUCLID:
    default:
        pick = arp->pattern_idx % total;
        if (arp->sub_idx + 1u >= (uint32_t)arp->cfg.ratchet) {
            arp->pattern_idx = (arp->pattern_idx + 1u) % total;
        }
        break;
    }

    oct = pick / arp->held_count;
    pick = pick % arp->held_count;
    {
        int midi = (int)notes[pick] + (int)oct * 12 + (int)arp->cfg.oct_spread * 12;
        int vel_out = (int)vels[pick];
        if (arp->cfg.mode == (uint8_t)FL_ARP_MODE_ACID_303 && (arp->step_counter % 4u) == 0u) {
            vel_out = (vel_out + 18 > 127) ? 127 : vel_out + 18;
        }
        if (arp->cfg.humanize_vel > 0.001f) {
            float rnd = ((float)(fl_arp_xorshift32(&arp->rng_state) & 0xFFu) / 127.5f) - 1.0f;
            vel_out += (int)(rnd * 28.0f * arp->cfg.humanize_vel);
            if (vel_out < 1) { vel_out = 1; }
            if (vel_out > 127) { vel_out = 127; }
        }
        if (midi < 0) { midi = 0; }
        if (midi > 127) { midi = 127; }
        fl_arp_emit_note(arp, core, vm, ch, (uint8_t)midi, (uint8_t)vel_out, gate_samp);
    }
}

static void fl_arp_process_block_impl(fl_arp_t *arp, fl_core_t *core, fl_voice_mgr_t *vm,
                                      uint32_t track, uint32_t frames)
{
    uint32_t rem = frames;
    uint8_t ch = (uint8_t)(track & 0x0Fu);
    uint32_t i;

    if (arp == NULL || frames == 0u) { return; }

    /* Always expire active notes cleanly even if arp is disabled. */
    if (!arp->cfg.enabled || arp->held_count == 0u) {
        for (i = 0u; i < FL_ARP_MAX_ACTIVE; ++i) {
            if (arp->active[i].active) {
                if (arp->active[i].rem_samples <= frames) {
                    fl_arp_send_off(core, vm, arp->active[i].channel, arp->active[i].note);
                    arp->active[i].active = 0u;
                    arp->active[i].rem_samples = 0u;
                } else {
                    arp->active[i].rem_samples -= frames;
                }
            }
        }
        return;
    }

    while (rem > 0u) {
        uint32_t adv;
        if (arp->samples_to_next == 0u) {
            uint32_t step_dur = fl_arp_step_samples(arp, arp->step_counter);
            uint32_t rat = (uint32_t)arp->cfg.ratchet;
            uint32_t sub_dur = step_dur / rat;
            if (sub_dur < 1u) { sub_dur = 1u; }
            /* v2.6.0 Wave 5: ASM Leviasynth ARP ENTROPY (stochastic rest / oct / vel). */
            {
                float ent = (vm != NULL && track < FL_MAX_TRACKS)
                    ? fl_arp_clampf(vm->tracks[track].params[FL_PARAM_ARP_ENTROPY], 0.0f, 1.0f, 0.0f) : 0.0f;
                float r01 = (float)(fl_arp_xorshift32(&arp->rng_state) & 0xFFFFu) / 65535.0f;
                if (ent <= 0.01f || r01 > ent * 0.45f) {
                    fl_arp_trigger_step(arp, core, vm, ch, sub_dur);
                }
            }
            arp->sub_idx++;
            if (arp->sub_idx >= rat) {
                arp->sub_idx = 0u;
                arp->step_counter++;
            }
            arp->samples_to_next = sub_dur;
        }

        adv = (rem < arp->samples_to_next) ? rem : arp->samples_to_next;
        for (i = 0u; i < FL_ARP_MAX_ACTIVE; ++i) {
            if (arp->active[i].active) {
                if (arp->active[i].rem_samples <= adv) {
                    fl_arp_send_off(core, vm, arp->active[i].channel, arp->active[i].note);
                    arp->active[i].active = 0u;
                    arp->active[i].rem_samples = 0u;
                } else {
                    arp->active[i].rem_samples -= adv;
                }
            }
        }
        arp->samples_to_next -= adv;
        rem -= adv;
    }
}

void fl_arp_process_block(fl_arp_t *arp, fl_core_t *core, uint32_t track, uint32_t frames)
{
    fl_arp_process_block_impl(arp, core, NULL, track, frames);
}

void fl_arp_process_block_rt(fl_arp_t *arp, fl_voice_mgr_t *vm, uint32_t track, uint32_t frames)
{
    fl_arp_process_block_impl(arp, NULL, vm, track, frames);
}

size_t fl_arp_save_tlv(const fl_arp_t *arp, uint8_t *buf, size_t cap)
{
    uint32_t hcount;
    size_t payload_len;
    size_t total_len;
    size_t off;
    uint32_t i;
    uint32_t crc;

    if (arp == NULL) { return 0u; }
    hcount = (arp->held_count > FL_ARP_MAX_HELD) ? FL_ARP_MAX_HELD : arp->held_count;
    payload_len = FL_ARP_TLV_CFG_LEN + 4u + ((size_t)hcount * 2u);
    total_len = FL_ARP_TLV_HEADER + payload_len;
    if (buf == NULL || cap < total_len) {
        return total_len;
    }

    off = FL_ARP_TLV_HEADER;
    buf[off + 0u] = arp->cfg.enabled;
    buf[off + 1u] = arp->cfg.mode;
    buf[off + 2u] = arp->cfg.octaves;
    buf[off + 3u] = arp->cfg.latch;
    buf[off + 4u] = arp->cfg.div_idx;
    buf[off + 5u] = arp->cfg.ratchet;
    buf[off + 6u] = arp->cfg.euclid_k;
    buf[off + 7u] = arp->cfg.euclid_n;
    fl_arp_put_f32_le(buf + off + 8u, arp->cfg.bpm);
    fl_arp_put_f32_le(buf + off + 12u, arp->cfg.gate_pct);
    fl_arp_put_f32_le(buf + off + 16u, arp->cfg.swing);
    fl_arp_put_f32_le(buf + off + 20u, arp->cfg.strum_ms);
    fl_arp_put_f32_le(buf + off + 24u, arp->cfg.humanize_time);
    fl_arp_put_f32_le(buf + off + 28u, arp->cfg.humanize_vel);
    buf[off + 32u] = (uint8_t)arp->cfg.oct_spread;
    buf[off + 33u] = arp->cfg.chord_mem_mode;
    buf[off + 34u] = 0u;
    buf[off + 35u] = 0u;
    off += FL_ARP_TLV_CFG_LEN;

    buf[off + 0u] = (uint8_t)hcount;
    buf[off + 1u] = 0u;
    buf[off + 2u] = 0u;
    buf[off + 3u] = 0u;
    off += 4u;

    for (i = 0u; i < hcount; ++i) {
        buf[off + 0u] = (uint8_t)(arp->held[i].note & 0x7Fu);
        buf[off + 1u] = (uint8_t)(arp->held[i].velocity & 0x7Fu);
        off += 2u;
    }

    crc = fl_tlv_crc32(buf + FL_ARP_TLV_HEADER, payload_len);
    memcpy(buf, FL_ARP_TLV_MAGIC, 4u);
    fl_arp_put_le16(buf + 4u, (uint16_t)FL_ARP_TLV_VERSION);
    fl_arp_put_le16(buf + 6u, 0u);
    fl_arp_put_le32(buf + 8u, (uint32_t)payload_len);
    fl_arp_put_le32(buf + 12u, crc);
    return total_len;
}

fl_arp_tlv_status_t fl_arp_load_tlv(fl_arp_t *arp, const uint8_t *buf, size_t len)
{
    uint16_t ver;
    uint32_t payload_len;
    uint32_t exp_crc, act_crc;
    fl_arp_config_t cfg;
    uint8_t hcount;
    uint32_t i;
    size_t off;

    if (arp == NULL || buf == NULL) { return FL_ARP_TLV_ERR_NULL; }
    if (len < FL_ARP_TLV_HEADER) { return FL_ARP_TLV_ERR_SIZE; }
    if (memcmp(buf, FL_ARP_TLV_MAGIC, 4u) != 0) { return FL_ARP_TLV_ERR_MAGIC; }
    ver = fl_arp_get_le16(buf + 4u);
    if (ver != 1u && ver != FL_ARP_TLV_VERSION) { return FL_ARP_TLV_ERR_VERSION; }
    {
        size_t cfg_sz = (ver == 1u) ? FL_ARP_TLV_CFG_V1 : FL_ARP_TLV_CFG_LEN;
        payload_len = fl_arp_get_le32(buf + 8u);
        if ((size_t)payload_len > len - FL_ARP_TLV_HEADER || payload_len < cfg_sz + 4u) {
            return FL_ARP_TLV_ERR_SIZE;
        }
        exp_crc = fl_arp_get_le32(buf + 12u);
        act_crc = fl_tlv_crc32(buf + FL_ARP_TLV_HEADER, (size_t)payload_len);
        if (act_crc != exp_crc) { return FL_ARP_TLV_ERR_CRC; }

        off = FL_ARP_TLV_HEADER;
        memset(&cfg, 0, sizeof(cfg));
        cfg.enabled = buf[off + 0u];
        cfg.mode = buf[off + 1u];
        cfg.octaves = buf[off + 2u];
        cfg.latch = buf[off + 3u];
        cfg.div_idx = buf[off + 4u];
        cfg.ratchet = buf[off + 5u];
        cfg.euclid_k = buf[off + 6u];
        cfg.euclid_n = buf[off + 7u];
        cfg.bpm = fl_arp_get_f32_le(buf + off + 8u);
        cfg.gate_pct = fl_arp_get_f32_le(buf + off + 12u);
        cfg.swing = fl_arp_get_f32_le(buf + off + 16u);
        if (ver >= 2u) {
            cfg.strum_ms = fl_arp_get_f32_le(buf + off + 20u);
            cfg.humanize_time = fl_arp_get_f32_le(buf + off + 24u);
            cfg.humanize_vel = fl_arp_get_f32_le(buf + off + 28u);
            cfg.oct_spread = (int8_t)buf[off + 32u];
            cfg.chord_mem_mode = buf[off + 33u];
            if (!isfinite(cfg.strum_ms) || !isfinite(cfg.humanize_time) || !isfinite(cfg.humanize_vel)) {
                return FL_ARP_TLV_ERR_NONFIN;
            }
        }
        off += cfg_sz;
    }

    if (!isfinite(cfg.bpm) || !isfinite(cfg.gate_pct) || !isfinite(cfg.swing)) {
        return FL_ARP_TLV_ERR_NONFIN;
    }
    if (cfg.mode >= (uint8_t)FL_ARP_MODE_COUNT ||
        cfg.octaves < 1u || cfg.octaves > 4u ||
        cfg.div_idx >= FL_ARP_DIV_COUNT ||
        cfg.ratchet < 1u || cfg.ratchet > 4u ||
        cfg.euclid_n < 1u || cfg.euclid_n > FL_ARP_MAX_STEPS ||
        cfg.euclid_k > cfg.euclid_n ||
        cfg.bpm < 20.0f || cfg.bpm > 300.0f ||
        cfg.gate_pct < 5.0f || cfg.gate_pct > 100.0f ||
        cfg.swing < 0.0f || cfg.swing > 0.45f) {
        return FL_ARP_TLV_ERR_RANGE;
    }

    hcount = buf[off + 0u];
    off += 4u;
    if (hcount > FL_ARP_MAX_HELD ||
        (size_t)payload_len < (size_t)(off - FL_ARP_TLV_HEADER) + ((size_t)hcount * 2u)) {
        return FL_ARP_TLV_ERR_SIZE;
    }

    fl_arp_set_config(arp, &cfg);
    arp->held_count = 0u;
    arp->order_seq = 0u;
    for (i = 0u; i < (uint32_t)hcount; ++i) {
        uint8_t n = buf[off + i * 2u];
        uint8_t v = buf[off + i * 2u + 1u];
        if (n > 127u || v > 127u) {
            return FL_ARP_TLV_ERR_RANGE;
        }
        arp->held[i].note = n;
        arp->held[i].velocity = v;
        arp->held[i].phys_down = 0u;
        arp->held[i].order = ++arp->order_seq;
    }
    arp->held_count = hcount;
    fl_arp_reset(arp);
    return FL_ARP_TLV_OK;
}
