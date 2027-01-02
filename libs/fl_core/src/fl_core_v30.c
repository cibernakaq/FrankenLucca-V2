/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* v3.0.0 Core API glue: sample rate, true per-note Poly AT, MIDI 2.0 UMP 1.1 RX,
 * Apple LZFSE compressed state ("FLLZ"), 16-ch General MIDI Bus wrappers, and
 * acyclic accessor hooks for fl_engines v3.0.0 bridge. */

#include "fl_core_internal.h"
#include "fl_v2/fl_compress.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

double fl_core_get_sample_rate(const fl_core_t *core)
{
    if (core == NULL || !isfinite(core->sample_rate) || core->sample_rate <= 0.0) {
        return 48000.0;
    }
    return core->sample_rate;
}

void fl_core_poly_pressure(fl_core_t *core, uint8_t ch, uint8_t note, float pressure_01)
{
    uint32_t n;
    float p = pressure_01;
    float max_p = 0.0f;
    uint8_t c = (uint8_t)(ch & 0x0Fu);
    uint8_t k = (uint8_t)(note & 0x7Fu);
    if (core == NULL || !isfinite(p)) { return; }
    if (p < 0.0f) { p = 0.0f; } else if (p > 1.0f) { p = 1.0f; }
    FL_ATOMIC_STORE(&core->poly_at[c][k], fl_f2u(p), FL_MO_RELEASE);
    if (fl_gm_bus_is_enabled(&core->gm_bus)) {
        fl_gm_bus_poly_pressure(&core->gm_bus, c, k, (uint8_t)(p * 127.0f + 0.5f));
    }
    for (n = 0u; n < 128u; ++n) {
        float v = fl_u2f(FL_ATOMIC_LOAD(&core->poly_at[c][n], FL_MO_ACQUIRE));
        if (v > max_p) { max_p = v; }
    }
    fl_core_mpe_pressure(core, c, max_p);
}

float fl_core_get_poly_pressure(const fl_core_t *core, uint8_t ch, uint8_t note)
{
    fl_core_t *m = (fl_core_t *)core;
    if (m == NULL) { return 0.0f; }
    return fl_u2f(FL_ATOMIC_LOAD(&m->poly_at[ch & 0x0Fu][note & 0x7Fu], FL_MO_ACQUIRE));
}

int fl_core_rx_ump(fl_core_t *core, const uint32_t *words, size_t word_count)
{
    fl_ump_event_t ev;
    size_t consumed = 0u;
    int rc;
    if (core == NULL || words == NULL || word_count == 0u) { return 0; }
    rc = fl_ump_decode(words, word_count, &ev, &consumed);
    if (rc <= 0) { return rc; }
    switch (ev.kind) {
    case FL_UMP_EV_NOTE_ON: {
        uint8_t vel = (uint8_t)((ev.velocity16 >> 9u) & 0x7Fu);
        if (vel == 0u) { vel = 1u; }
        fl_core_note_on_ch(core, ev.channel, ev.note, vel);
        if (fl_gm_bus_is_enabled(&core->gm_bus)) {
            fl_gm_bus_note_on(&core->gm_bus, ev.channel, ev.note, vel);
        }
        break;
    }
    case FL_UMP_EV_NOTE_OFF:
        fl_core_note_off_ch(core, ev.channel, ev.note, (uint8_t)((ev.velocity16 >> 9u) & 0x7Fu));
        if (fl_gm_bus_is_enabled(&core->gm_bus)) {
            fl_gm_bus_note_off(&core->gm_bus, ev.channel, ev.note);
        }
        break;
    case FL_UMP_EV_POLY_PRESSURE:
        fl_core_poly_pressure(core, ev.channel, ev.note, ev.value_norm);
        break;
    case FL_UMP_EV_CONTROL_CHANGE: {
        uint8_t cc_val = (uint8_t)((ev.data32 >> 25u) & 0x7Fu);
        if (ev.index == 1u) {
            fl_core_mod_wheel(core, ev.channel, ev.value_norm);
        } else if (ev.index == 74u) {
            fl_core_mpe_slide(core, ev.channel, ev.value_norm);
        } else if (ev.index == 120u || ev.index == 123u) {
            fl_core_all_notes_off(core);
        }
        if (fl_gm_bus_is_enabled(&core->gm_bus)) {
            fl_gm_bus_cc(&core->gm_bus, ev.channel, ev.index, cc_val);
        }
        break;
    }
    case FL_UMP_EV_CHANNEL_PRESSURE:
        fl_core_mpe_pressure(core, ev.channel, ev.value_norm);
        if (fl_gm_bus_is_enabled(&core->gm_bus)) {
            fl_gm_bus_channel_pressure(&core->gm_bus, ev.channel,
                                       (uint8_t)((ev.data32 >> 25u) & 0x7Fu));
        }
        break;
    case FL_UMP_EV_PITCH_BEND:
        fl_core_mpe_pitch_bend(core, ev.channel, ev.value_norm * 2.0f);
        if (fl_gm_bus_is_enabled(&core->gm_bus)) {
            fl_gm_bus_pitch_bend(&core->gm_bus, ev.channel, ev.value_norm * 2.0f);
        }
        break;
    case FL_UMP_EV_PROGRAM_CHANGE:
        if (fl_gm_bus_is_enabled(&core->gm_bus)) {
            if (ev.bank_valid) {
                fl_gm_bus_set_channel_bank(&core->gm_bus, ev.channel, ev.bank_msb, ev.bank_lsb);
            }
            fl_gm_bus_program_change(&core->gm_bus, ev.channel, ev.index);
        }
        break;
    case FL_UMP_EV_PER_NOTE_REG_CTRL:
    case FL_UMP_EV_PER_NOTE_ASSIGN_CTRL:
        if (ev.index == 7u || ev.index == 74u) {
            fl_core_mpe_slide(core, ev.channel, ev.value_norm);
        } else if (ev.index == 3u) {
            fl_core_mpe_pitch_bend(core, ev.channel, (ev.value_norm * 2.0f - 1.0f) * 48.0f);
        }
        break;
    case FL_UMP_EV_SYS_CLOCK:
    case FL_UMP_EV_SYS_START:
    case FL_UMP_EV_SYS_CONTINUE:
    case FL_UMP_EV_SYS_STOP:
    case FL_UMP_EV_SYS_COMMON:
    case FL_UMP_EV_NONE:
    default:
        break;
    }
    return (int)consumed;
}

size_t fl_core_save_state_compressed(const fl_core_t *core, uint8_t *out, size_t capacity)
{
    size_t raw_cap = 262144u;
    size_t raw_len, comp_len;
    uint8_t *raw;
    if (core == NULL || out == NULL || capacity < 32u) { return 0u; }
    raw = (uint8_t *)malloc(raw_cap);
    if (raw == NULL) { return 0u; }
    raw_len = fl_core_save_state(core, raw, raw_cap);
    if (raw_len == 0u) { free(raw); return 0u; }
    comp_len = fl_compress_lzfse(raw, raw_len, out, capacity);
    free(raw);
    return comp_len;
}

int fl_core_load_state_compressed(fl_core_t *core, const uint8_t *data, size_t len)
{
    size_t raw_cap = 262144u;
    size_t raw_len = 0u;
    uint8_t *raw;
    fl_compress_status_t cst;
    fl_tlv_status_t st;
    if (core == NULL || data == NULL || len < 16u) { return -1; }
    raw = (uint8_t *)malloc(raw_cap);
    if (raw == NULL) { return -2; }
    cst = fl_decompress_lzfse(data, len, raw, raw_cap, &raw_len);
    if (cst != FL_CMP_OK || raw_len == 0u) { free(raw); return -3; }
    st = fl_core_load_state(core, raw, raw_len);
    free(raw);
    return (st == FL_TLV_OK) ? 0 : -4;
}

void fl_core_gm_bus_set_enabled(fl_core_t *core, int enabled)
{
    if (core != NULL) { fl_gm_bus_set_enabled(&core->gm_bus, enabled); }
}
int fl_core_gm_bus_is_enabled(const fl_core_t *core)
{
    return (core != NULL) ? fl_gm_bus_is_enabled(&core->gm_bus) : 0;
}
void fl_core_gm_bus_set_master_gain(fl_core_t *core, float gain)
{
    if (core != NULL) { fl_gm_bus_set_master_gain(&core->gm_bus, gain); }
}
void fl_core_gm_bus_set_ch_vol(fl_core_t *core, uint8_t ch, uint8_t vol_127)
{
    if (core != NULL) { fl_gm_bus_set_channel_vol(&core->gm_bus, ch, vol_127); }
}
void fl_core_gm_bus_set_ch_pan(fl_core_t *core, uint8_t ch, uint8_t pan_127)
{
    if (core != NULL) { fl_gm_bus_set_channel_pan(&core->gm_bus, ch, pan_127); }
}
void fl_core_gm_bus_set_ch_mute(fl_core_t *core, uint8_t ch, int mute)
{
    if (core != NULL) { fl_gm_bus_set_channel_mute(&core->gm_bus, ch, mute); }
}
void fl_core_gm_bus_set_ch_solo(fl_core_t *core, uint8_t ch, int solo)
{
    if (core != NULL) { fl_gm_bus_set_channel_solo(&core->gm_bus, ch, solo); }
}
void fl_core_gm_bus_set_ch_transpose(fl_core_t *core, uint8_t ch, int8_t semis)
{
    if (core != NULL) { fl_gm_bus_set_channel_transpose(&core->gm_bus, ch, semis); }
}
void fl_core_gm_bus_program_change(fl_core_t *core, uint8_t ch, uint8_t prog)
{
    if (core != NULL) { fl_gm_bus_program_change(&core->gm_bus, ch, prog); }
}
void fl_core_gm_bus_cc(fl_core_t *core, uint8_t ch, uint8_t cc_num, uint8_t val)
{
    if (core != NULL) { fl_gm_bus_cc(&core->gm_bus, ch, cc_num, val); }
}
void fl_core_gm_bus_note_on(fl_core_t *core, uint8_t ch, uint8_t note, uint8_t vel)
{
    if (core != NULL) { fl_gm_bus_note_on(&core->gm_bus, ch, note, vel); }
}
void fl_core_gm_bus_note_off(fl_core_t *core, uint8_t ch, uint8_t note)
{
    if (core != NULL) { fl_gm_bus_note_off(&core->gm_bus, ch, note); }
}
void fl_core_gm_bus_all_notes_off(fl_core_t *core)
{
    if (core != NULL) { fl_gm_bus_all_notes_off(&core->gm_bus); }
}
void fl_core_gm_bus_all_sound_off(fl_core_t *core)
{
    if (core != NULL) { fl_gm_bus_all_sound_off(&core->gm_bus); }
}
void *fl_core_get_gm_bus_ptr(fl_core_t *core)
{
    return (core != NULL) ? &core->gm_bus : NULL;
}
void *fl_core_get_engine_shared(fl_core_t *core, uint32_t engine_id)
{
    if (core == NULL || engine_id >= core->voice_mgr.engine_count) { return NULL; }
    return core->voice_mgr.engine_shared[engine_id];
}
const void *fl_core_get_rompler_bank_raw(const fl_core_t *core)
{
    return (core != NULL) ? core->rompler_bank_owned : NULL;
}
