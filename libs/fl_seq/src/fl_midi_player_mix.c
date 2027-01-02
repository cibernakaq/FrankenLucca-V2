/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* 16-channel mixer state, GM bus adapter, and RT-safe event sink dispatcher
 * offloaded from fl_midi_player.c (zero globals, zero RT malloc/locks). */

#include "fl_v2/fl_midi_player.h"

#include <string.h>

static uint8_t mix_clamp_u7(uint8_t v)
{
    return (uint8_t)(v & 0x7Fu);
}

static int8_t mix_clamp_transpose(int8_t semis)
{
    if (semis < -24) { return -24; }
    if (semis > 24) { return 24; }
    return semis;
}

static uint8_t mix_transpose_note(uint8_t ch, uint8_t note, int8_t semis)
{
    int n;
    if (ch == 9u) { return (uint8_t)(note & 0x7Fu); } /* preserve GM drum map */
    n = (int)(note & 0x7Fu) + (int)semis;
    if (n < 0) { return 0u; }
    if (n > 127) { return 127u; }
    return (uint8_t)n;
}

static int mix_is_ch_audible(const fl_midi_player_mix_t *mix, uint16_t mask, uint8_t ch)
{
    uint32_t c;
    int any_solo = 0;
    if (((mask >> ch) & 1u) == 0u) { return 0; }
    if (mix->ch[ch].mute != 0u) { return 0; }
    for (c = 0u; c < FL_MIDI_CHANNELS; ++c) {
        if (mix->ch[c].solo != 0u) { any_solo = 1; break; }
    }
    return (!any_solo || mix->ch[ch].solo != 0u) ? 1 : 0;
}

/* Internal helpers called by fl_midi_player.c */
void fl_midi_mix_init(fl_midi_player_mix_t *mix)
{
    uint32_t c;
    if (mix == NULL) { return; }
    memset(mix, 0, sizeof(*mix));
    mix->prev_ch_mask = 0xFFFFu;
    for (c = 0u; c < FL_MIDI_CHANNELS; ++c) {
        mix->ch[c].vol = (c == 9u) ? 108u : 100u;
        mix->ch[c].pan = 64u;
        mix->ch[c].expr = 127u;
        mix->ch[c].cc_bright = 64u;
    }
}

void fl_midi_mix_clear_notes(fl_midi_player_mix_t *mix)
{
    if (mix == NULL) { return; }
    memset(mix->notes_lo, 0, sizeof(mix->notes_lo));
    memset(mix->notes_hi, 0, sizeof(mix->notes_hi));
}

void fl_midi_mix_note_set(fl_midi_player_mix_t *mix, uint8_t ch, uint8_t note)
{
    uint32_t c = (uint32_t)(ch & 0x0Fu), n = (uint32_t)(note & 0x7Fu);
    if (n < 64u) { mix->notes_lo[c] |= ((uint64_t)1u << n); }
    else { mix->notes_hi[c] |= ((uint64_t)1u << (n - 64u)); }
}

void fl_midi_mix_note_clr(fl_midi_player_mix_t *mix, uint8_t ch, uint8_t note)
{
    uint32_t c = (uint32_t)(ch & 0x0Fu), n = (uint32_t)(note & 0x7Fu);
    if (n < 64u) { mix->notes_lo[c] &= ~((uint64_t)1u << n); }
    else { mix->notes_hi[c] &= ~((uint64_t)1u << (n - 64u)); }
}

void fl_midi_mix_flush_channel(fl_midi_player_mix_t *mix, fl_core_t *core,
                               fl_gm_bus_t *gm, uint8_t ch)
{
    uint32_t c = (uint32_t)(ch & 0x0Fu), n;
    uint64_t lo = mix->notes_lo[c], hi = mix->notes_hi[c];
    int use_gm = (mix->route_to_gm_bus != 0u && gm != NULL) ? 1 : 0;
    for (n = 0u; lo != 0u && n < 64u; ++n) {
        if (((lo >> n) & (uint64_t)1u) != 0u) {
            if (use_gm) { fl_gm_bus_note_off(gm, (uint8_t)c, (uint8_t)n); }
            else if (core != NULL) { fl_core_note_off_ch(core, (uint8_t)c, (uint8_t)n, 0u); }
        }
    }
    for (n = 0u; hi != 0u && n < 64u; ++n) {
        if (((hi >> n) & (uint64_t)1u) != 0u) {
            uint8_t note = (uint8_t)(n + 64u);
            if (use_gm) { fl_gm_bus_note_off(gm, (uint8_t)c, note); }
            else if (core != NULL) { fl_core_note_off_ch(core, (uint8_t)c, note, 0u); }
        }
    }
    mix->notes_lo[c] = 0u;
    mix->notes_hi[c] = 0u;
}

void fl_midi_mix_all_notes_off(fl_midi_player_mix_t *mix, fl_core_t *core, fl_gm_bus_t *gm)
{
    if (mix != NULL && mix->route_to_gm_bus != 0u && gm != NULL) {
        fl_gm_bus_all_notes_off(gm);
    } else if (core != NULL) {
        fl_core_all_notes_off(core);
    }
    fl_midi_mix_clear_notes(mix);
}

int fl_midi_mix_is_tracked_cc(uint8_t cc_num)
{
    switch (cc_num & 0x7Fu) {
    case 0u:
    case 1u:
    case 7u:
    case 10u:
    case 11u:
    case 32u:
    case 64u:
    case 74u:
    case 91u:
    case 93u:
    case 120u:
    case 123u:
        return 1;
    default:
        return 0;
    }
}

void fl_midi_mix_dispatch_event(fl_midi_player_mix_t *mix, fl_core_t *core,
                                fl_gm_bus_t *gm_override,
                                uint8_t kind, uint8_t ch, uint8_t d1, uint8_t d2,
                                uint16_t mask, uint64_t *notes_fired)
{
    fl_gm_bus_t *gm = (gm_override != NULL) ? gm_override : mix->gm_bus;
    uint8_t ci = (uint8_t)(ch & 0x0Fu);
    int use_gm = (mix->route_to_gm_bus != 0u && gm != NULL) ? 1 : 0;
    fl_midi_ch_mix_t *cm = &mix->ch[ci];

    /* Update tracked mixer shadow state for non-note control events. */
    if (kind == FL_MEV_PROGRAM) {
        cm->prog = mix_clamp_u7(d1);
    } else if (kind == FL_MEV_PRESSURE) {
        cm->ch_pressure = mix_clamp_u7(d1);
    } else if (kind == FL_MEV_CC) {
        uint8_t v = mix_clamp_u7(d2);
        switch (d1 & 0x7Fu) {
        case 0u:  cm->bank_msb = v; break;
        case 1u:  cm->cc_mod = v; break;
        case 7u:  cm->vol = v; break;
        case 10u: cm->pan = v; break;
        case 11u: cm->expr = v; break;
        case 32u: cm->bank_lsb = v; break;
        case 64u: cm->cc_sustain = v; break;
        case 74u: cm->cc_bright = v; break;
        case 91u: cm->cc_reverb = v; break;
        case 93u: cm->cc_chorus = v; break;
        default:  break;
        }
    }

    /* Optional external event sink hook (zero heap allocs). */
    if (mix->sink_fn != NULL) {
        fl_midi_sink_event_t sev;
        sev.kind = kind;
        sev.ch = ci;
        sev.d1 = d1;
        sev.d2 = d2;
        mix->sink_fn(mix->sink_ctx, &sev);
    }

    switch (kind) {
    case FL_MEV_NOTE_ON:
        if (mix_is_ch_audible(mix, mask, ci)) {
            if (use_gm) {
                fl_gm_bus_note_on(gm, ci, d1, d2);
                fl_midi_mix_note_set(mix, ci, d1);
            } else if (core != NULL) {
                uint8_t sn = mix_transpose_note(ci, d1, cm->transpose);
                fl_core_note_on_ch(core, ci, sn, d2);
                fl_midi_mix_note_set(mix, ci, sn);
            }
            if (notes_fired != NULL) { (*notes_fired)++; }
        }
        break;
    case FL_MEV_NOTE_OFF:
        if (use_gm) {
            fl_gm_bus_note_off(gm, ci, d1);
            fl_midi_mix_note_clr(mix, ci, d1);
        } else if (core != NULL) {
            uint8_t sn = mix_transpose_note(ci, d1, cm->transpose);
            fl_core_note_off_ch(core, ci, sn, 0u);
            fl_midi_mix_note_clr(mix, ci, sn);
        }
        break;
    case FL_MEV_PROGRAM:
        if (use_gm) { fl_gm_bus_program_change(gm, ci, d1); }
        break;
    case FL_MEV_POLY_AT:
        if (use_gm) {
            fl_gm_bus_poly_pressure(gm, ci, d1, d2);
        } else if (core != NULL) {
            fl_core_mpe_pressure(core, ci, (float)d2 * (1.0f / 127.0f));
        }
        break;
    case FL_MEV_CC:
        if (use_gm) {
            fl_gm_bus_cc(gm, ci, d1, d2);
            if (d1 == 120u || d1 == 123u) {
                mix->notes_lo[ci] = 0u;
                mix->notes_hi[ci] = 0u;
            }
        } else if (core != NULL) {
            if (d1 == 1u) {
                fl_core_mod_wheel(core, ci, (float)d2 * (1.0f / 127.0f));
            } else if (d1 == 74u) {
                fl_core_mpe_slide(core, ci, (float)d2 * (1.0f / 127.0f));
            } else if (d1 == 120u || d1 == 123u) {
                fl_core_all_notes_off(core);
                fl_midi_mix_clear_notes(mix);
            }
        }
        break;
    case FL_MEV_PITCH: {
        int pb14 = (int)(((uint32_t)d2 << 7u) | (uint32_t)d1) - 8192;
        float semi = ((float)pb14 / 8192.0f) * 2.0f;
        if (use_gm) { fl_gm_bus_pitch_bend(gm, ci, semi); }
        else if (core != NULL) { fl_core_mpe_pitch_bend(core, ci, semi); }
        break;
    }
    case FL_MEV_PRESSURE:
        if (use_gm) { fl_gm_bus_channel_pressure(gm, ci, d1); }
        else if (core != NULL) { fl_core_mpe_pressure(core, ci, (float)d1 * (1.0f / 127.0f)); }
        break;
    default:
        break;
    }
}

void fl_midi_mix_apply_masks(fl_midi_player_mix_t *mix, fl_core_t *core,
                             fl_gm_bus_t *gm_override, uint16_t mask)
{
    fl_gm_bus_t *gm = (gm_override != NULL) ? gm_override : mix->gm_bus;
    uint16_t flush = (uint16_t)((mix->prev_ch_mask & (uint16_t)~mask) | mix->pending_flush_mask);
    mix->prev_ch_mask = mask;
    mix->pending_flush_mask = 0u;
    if (flush != 0u) {
        uint8_t ch;
        for (ch = 0u; ch < FL_MIDI_CHANNELS; ++ch) {
            if (((flush >> ch) & 1u) != 0u) {
                fl_midi_mix_flush_channel(mix, core, gm, ch);
            }
        }
    }
}

/* Accessor provided by fl_midi_player.c (keeps struct fl_midi_player opaque). */
extern fl_midi_player_mix_t *fl_midi_player_mix_ptr(fl_midi_player_t *player);
extern const fl_midi_player_mix_t *fl_midi_player_mix_cptr(const fl_midi_player_t *player);

void fl_midi_player_set_route_to_gm_bus(fl_midi_player_t *player, int enable)
{
    fl_midi_player_mix_t *m = fl_midi_player_mix_ptr(player);
    if (m != NULL) { m->route_to_gm_bus = enable ? 1u : 0u; }
}

int fl_midi_player_get_route_to_gm_bus(const fl_midi_player_t *player)
{
    const fl_midi_player_mix_t *m = fl_midi_player_mix_cptr(player);
    return (m != NULL && m->route_to_gm_bus != 0u) ? 1 : 0;
}

void fl_midi_player_set_gm_bus(fl_midi_player_t *player, fl_gm_bus_t *bus)
{
    fl_midi_player_mix_t *m = fl_midi_player_mix_ptr(player);
    if (m != NULL) { m->gm_bus = bus; }
}

void fl_midi_player_set_event_sink(fl_midi_player_t *player,
                                   fl_midi_event_sink_fn fn, void *user_ctx)
{
    fl_midi_player_mix_t *m = fl_midi_player_mix_ptr(player);
    if (m == NULL) { return; }
    m->sink_fn = fn;
    m->sink_ctx = user_ctx;
}

void fl_midi_player_set_ch_vol(fl_midi_player_t *player, uint8_t ch, uint8_t vol_127)
{
    fl_midi_player_mix_t *m = fl_midi_player_mix_ptr(player);
    uint8_t ci = (uint8_t)(ch & 15u), v = mix_clamp_u7(vol_127);
    if (m == NULL) { return; }
    m->ch[ci].vol = v;
    if (m->gm_bus != NULL) { fl_gm_bus_set_channel_vol(m->gm_bus, ci, v); }
}

void fl_midi_player_set_ch_pan(fl_midi_player_t *player, uint8_t ch, uint8_t pan_127)
{
    fl_midi_player_mix_t *m = fl_midi_player_mix_ptr(player);
    uint8_t ci = (uint8_t)(ch & 15u), v = mix_clamp_u7(pan_127);
    if (m == NULL) { return; }
    m->ch[ci].pan = v;
    if (m->gm_bus != NULL) { fl_gm_bus_set_channel_pan(m->gm_bus, ci, v); }
}

void fl_midi_player_set_ch_mute(fl_midi_player_t *player, uint8_t ch, int mute)
{
    fl_midi_player_mix_t *m = fl_midi_player_mix_ptr(player);
    uint8_t ci = (uint8_t)(ch & 15u);
    if (m == NULL) { return; }
    m->ch[ci].mute = mute ? 1u : 0u;
    if (mute) { m->pending_flush_mask |= (uint16_t)(1u << ci); }
    if (m->gm_bus != NULL) { fl_gm_bus_set_channel_mute(m->gm_bus, ci, mute); }
}

void fl_midi_player_set_ch_solo(fl_midi_player_t *player, uint8_t ch, int solo)
{
    fl_midi_player_mix_t *m = fl_midi_player_mix_ptr(player);
    uint8_t ci = (uint8_t)(ch & 15u);
    if (m == NULL) { return; }
    m->ch[ci].solo = solo ? 1u : 0u;
    if (m->gm_bus != NULL) { fl_gm_bus_set_channel_solo(m->gm_bus, ci, solo); }
}

void fl_midi_player_set_ch_transpose(fl_midi_player_t *player, uint8_t ch, int8_t semis_m24_p24)
{
    fl_midi_player_mix_t *m = fl_midi_player_mix_ptr(player);
    uint8_t ci = (uint8_t)(ch & 15u);
    int8_t t = mix_clamp_transpose(semis_m24_p24);
    if (m == NULL) { return; }
    if (m->ch[ci].transpose != t) {
        m->ch[ci].transpose = t;
        m->pending_flush_mask |= (uint16_t)(1u << ci);
    }
    if (m->gm_bus != NULL) { fl_gm_bus_set_channel_transpose(m->gm_bus, ci, t); }
}

void fl_midi_player_set_ch_program(fl_midi_player_t *player, uint8_t ch, uint8_t prog_127)
{
    fl_midi_player_mix_t *m = fl_midi_player_mix_ptr(player);
    uint8_t ci = (uint8_t)(ch & 15u), p = mix_clamp_u7(prog_127);
    if (m == NULL) { return; }
    m->ch[ci].prog = p;
    if (m->gm_bus != NULL) { fl_gm_bus_program_change(m->gm_bus, ci, p); }
}

void fl_midi_player_get_ch_mix(const fl_midi_player_t *player, uint8_t ch, fl_midi_ch_mix_t *out)
{
    const fl_midi_player_mix_t *m = fl_midi_player_mix_cptr(player);
    if (out == NULL) { return; }
    if (m == NULL) {
        memset(out, 0, sizeof(*out));
        return;
    }
    *out = m->ch[ch & 15u];
}
