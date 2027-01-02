/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Clean-room 16-Channel GM Mixer & Backing Bus (32 voices, zero globals,
 * zero heap/locks/IO in RT, FTZ/DAZ guarded). */

#include "fl_v2/fl_gm_bus.h"
#include "fl_v2/fl_simd.h"

#include <math.h>
#include <string.h>

#define FL_GM_TAU     6.28318530717958647692f
#define FL_GM_HALF_PI 1.57079632679489661923f

static float gm_clampf(float v, float lo, float hi, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < lo) { return lo; }
    if (v > hi) { return hi; }
    return v;
}

static float gm_note_to_hz(float midi_note)
{
    return 440.0f * powf(2.0f, (midi_note - 69.0f) * (1.0f / 12.0f));
}

static float gm_release_coeff(double sample_rate, double sec)
{
    if (sec < 0.002) { sec = 0.002; }
    return (float)exp(-1.0 / (sample_rate * sec));
}

static uint8_t gm_clamp_u7(uint8_t v)
{
    return (uint8_t)(v & 0x7Fu);
}

static int8_t gm_clamp_transpose(int8_t semis)
{
    if (semis < -24) { return -24; }
    if (semis > 24) { return 24; }
    return semis;
}

static void gm_reset_ch_defaults(fl_gm_channel_t *c, uint8_t ch_idx)
{
    memset(c, 0, sizeof(*c));
    c->vol = (ch_idx == 9u) ? 108u : 100u;
    c->pan = 64u;
    c->expr = 127u;
    c->brightness = 64u;
}

static void gm_release_sustain_ch(fl_gm_bus_t *bus, uint8_t ch_idx)
{
    uint32_t i;
    double rev_tail = 0.08 + (double)bus->ch[ch_idx].reverb_send * (0.28 / 127.0);
    float coeff = gm_release_coeff(bus->sample_rate, rev_tail);
    for (i = 0u; i < FL_GM_VOICES; ++i) {
        fl_gm_voice_t *v = &bus->voices[i];
        if (v->active && v->ch == ch_idx && v->held_by_sustain) {
            v->held_by_sustain = 0u;
            v->released = 1u;
            v->rel_coeff = coeff;
        }
    }
}

static float gm_next_noise(fl_gm_bus_t *bus)
{
    uint32_t r = bus->rng;
    if (r == 0u) { r = 0x9E3779B9u; }
    r ^= r << 13u;
    r ^= r >> 17u;
    r ^= r << 5u;
    bus->rng = r;
    return ((float)(r & 0xFFFFu) * (1.0f / 32767.5f)) - 1.0f;
}

static void gm_recount_voices(fl_gm_bus_t *bus)
{
    uint32_t i, cnt = 0u;
    for (i = 0u; i < FL_GM_VOICES; ++i) {
        if (bus->voices[i].active) { cnt++; }
    }
    bus->active_voices = cnt;
}

static int gm_any_solo(const fl_gm_bus_t *bus)
{
    uint32_t c;
    for (c = 0u; c < FL_GM_CHANNELS; ++c) {
        if (bus->ch[c].solo != 0u) { return 1; }
    }
    return 0;
}

void fl_gm_bus_init(fl_gm_bus_t *bus, double sample_rate)
{
    uint32_t c;
    if (bus == NULL) { return; }
    memset(bus, 0, sizeof(*bus));
    bus->sample_rate = (isfinite(sample_rate) && sample_rate >= 8000.0 && sample_rate <= 384000.0)
        ? sample_rate : 48000.0;
    bus->master_gain = 0.28f;
    bus->enabled = 1u;
    bus->rng = 0x9E3779B9u;
    for (c = 0u; c < FL_GM_CHANNELS; ++c) {
        gm_reset_ch_defaults(&bus->ch[c], (uint8_t)c);
    }
}

void fl_gm_bus_set_sample_rate(fl_gm_bus_t *bus, double sample_rate)
{
    if (bus == NULL || !isfinite(sample_rate)) { return; }
    if (sample_rate < 8000.0) { sample_rate = 8000.0; }
    if (sample_rate > 384000.0) { sample_rate = 384000.0; }
    bus->sample_rate = sample_rate;
}

void fl_gm_bus_set_enabled(fl_gm_bus_t *bus, int enabled)
{
    if (bus != NULL) { bus->enabled = enabled ? 1u : 0u; }
}

int fl_gm_bus_is_enabled(const fl_gm_bus_t *bus)
{
    return (bus != NULL && bus->enabled != 0u) ? 1 : 0;
}

void fl_gm_bus_set_master_gain(fl_gm_bus_t *bus, float gain)
{
    if (bus != NULL) { bus->master_gain = gm_clampf(gain, 0.0f, 2.0f, 0.28f); }
}

float fl_gm_bus_get_master_gain(const fl_gm_bus_t *bus)
{
    return (bus != NULL) ? bus->master_gain : 0.0f;
}

void fl_gm_bus_set_channel_vol(fl_gm_bus_t *bus, uint8_t ch, uint8_t vol_127)
{
    if (bus != NULL) { bus->ch[ch & 15u].vol = gm_clamp_u7(vol_127); }
}

uint8_t fl_gm_bus_get_channel_vol(const fl_gm_bus_t *bus, uint8_t ch)
{
    return (bus != NULL) ? bus->ch[ch & 15u].vol : 0u;
}

void fl_gm_bus_set_channel_pan(fl_gm_bus_t *bus, uint8_t ch, uint8_t pan_127)
{
    if (bus != NULL) { bus->ch[ch & 15u].pan = gm_clamp_u7(pan_127); }
}

uint8_t fl_gm_bus_get_channel_pan(const fl_gm_bus_t *bus, uint8_t ch)
{
    return (bus != NULL) ? bus->ch[ch & 15u].pan : 64u;
}

void fl_gm_bus_set_channel_mute(fl_gm_bus_t *bus, uint8_t ch, int mute)
{
    if (bus == NULL) { return; }
    bus->ch[ch & 15u].mute = mute ? 1u : 0u;
}

int fl_gm_bus_get_channel_mute(const fl_gm_bus_t *bus, uint8_t ch)
{
    return (bus != NULL && bus->ch[ch & 15u].mute != 0u) ? 1 : 0;
}

void fl_gm_bus_set_channel_solo(fl_gm_bus_t *bus, uint8_t ch, int solo)
{
    if (bus == NULL) { return; }
    bus->ch[ch & 15u].solo = solo ? 1u : 0u;
}

int fl_gm_bus_get_channel_solo(const fl_gm_bus_t *bus, uint8_t ch)
{
    return (bus != NULL && bus->ch[ch & 15u].solo != 0u) ? 1 : 0;
}

void fl_gm_bus_set_channel_transpose(fl_gm_bus_t *bus, uint8_t ch, int8_t semis_m24_p24)
{
    if (bus != NULL) { bus->ch[ch & 15u].transpose = gm_clamp_transpose(semis_m24_p24); }
}

int8_t fl_gm_bus_get_channel_transpose(const fl_gm_bus_t *bus, uint8_t ch)
{
    return (bus != NULL) ? bus->ch[ch & 15u].transpose : 0;
}

void fl_gm_bus_set_channel_bank(fl_gm_bus_t *bus, uint8_t ch, uint8_t msb, uint8_t lsb)
{
    if (bus == NULL) { return; }
    bus->ch[ch & 15u].bank_msb = gm_clamp_u7(msb);
    bus->ch[ch & 15u].bank_lsb = gm_clamp_u7(lsb);
}

void fl_gm_bus_get_channel_bank(const fl_gm_bus_t *bus, uint8_t ch,
                                uint8_t *out_msb, uint8_t *out_lsb)
{
    if (bus == NULL) { return; }
    if (out_msb != NULL) { *out_msb = bus->ch[ch & 15u].bank_msb; }
    if (out_lsb != NULL) { *out_lsb = bus->ch[ch & 15u].bank_lsb; }
}

uint8_t fl_gm_bus_get_channel_program(const fl_gm_bus_t *bus, uint8_t ch)
{
    return (bus != NULL) ? bus->ch[ch & 15u].prog : 0u;
}

uint8_t fl_gm_bus_get_channel_cc(const fl_gm_bus_t *bus, uint8_t ch, uint8_t cc_num)
{
    const fl_gm_channel_t *c;
    if (bus == NULL) { return 0u; }
    c = &bus->ch[ch & 15u];
    switch (cc_num & 0x7Fu) {
    case 0u:  return c->bank_msb;
    case 1u:  return c->mod_wheel;
    case 7u:  return c->vol;
    case 10u: return c->pan;
    case 11u: return c->expr;
    case 32u: return c->bank_lsb;
    case 64u: return c->sustain;
    case 74u: return c->brightness;
    case 91u: return c->reverb_send;
    case 93u: return c->chorus_send;
    default:  return 0u;
    }
}

uint8_t fl_gm_bus_get_poly_pressure(const fl_gm_bus_t *bus, uint8_t ch, uint8_t note)
{
    if (bus == NULL) { return 0u; }
    return bus->ch[ch & 15u].poly_at[note & 0x7Fu];
}

void fl_gm_bus_program_change(fl_gm_bus_t *bus, uint8_t ch, uint8_t prog)
{
    if (bus != NULL) { bus->ch[ch & 15u].prog = gm_clamp_u7(prog); }
}

void fl_gm_bus_cc(fl_gm_bus_t *bus, uint8_t ch, uint8_t cc_num, uint8_t val)
{
    uint8_t ci, v;
    fl_gm_channel_t *c;
    if (bus == NULL) { return; }
    ci = (uint8_t)(ch & 15u);
    v = gm_clamp_u7(val);
    c = &bus->ch[ci];
    switch (cc_num & 0x7Fu) {
    case 0u:   c->bank_msb = v; break;
    case 1u:   c->mod_wheel = v; break;
    case 7u:   c->vol = v; break;
    case 10u:  c->pan = v; break;
    case 11u:  c->expr = v; break;
    case 32u:  c->bank_lsb = v; break;
    case 64u:
        c->sustain = v;
        if (v < 64u) { gm_release_sustain_ch(bus, ci); }
        break;
    case 74u:  c->brightness = v; break;
    case 91u:  c->reverb_send = v; break;
    case 93u:  c->chorus_send = v; break;
    case 120u: fl_gm_bus_all_sound_off_ch(bus, ci); break;
    case 121u: fl_gm_bus_reset_controllers(bus, ci); break;
    case 123u: fl_gm_bus_all_notes_off_ch(bus, ci); break;
    default:   break;
    }
}

void fl_gm_bus_pitch_bend(fl_gm_bus_t *bus, uint8_t ch, float semitones)
{
    if (bus == NULL) { return; }
    bus->ch[ch & 15u].pitch_bend_semi = gm_clampf(semitones, -24.0f, 24.0f, 0.0f);
}

void fl_gm_bus_channel_pressure(fl_gm_bus_t *bus, uint8_t ch, uint8_t pressure)
{
    if (bus != NULL) { bus->ch[ch & 15u].ch_pressure = gm_clamp_u7(pressure); }
}

void fl_gm_bus_poly_pressure(fl_gm_bus_t *bus, uint8_t ch, uint8_t note, uint8_t pressure)
{
    if (bus != NULL) { bus->ch[ch & 15u].poly_at[note & 0x7Fu] = gm_clamp_u7(pressure); }
}

void fl_gm_bus_reset_controllers(fl_gm_bus_t *bus, uint8_t ch)
{
    fl_gm_channel_t *c;
    uint8_t ci;
    if (bus == NULL) { return; }
    ci = (uint8_t)(ch & 15u);
    c = &bus->ch[ci];
    c->mod_wheel = 0u;
    c->expr = 127u;
    c->sustain = 0u;
    c->brightness = 64u;
    c->ch_pressure = 0u;
    c->pitch_bend_semi = 0.0f;
    memset(c->poly_at, 0, sizeof(c->poly_at));
    gm_release_sustain_ch(bus, ci);
}

void fl_gm_bus_note_on(fl_gm_bus_t *bus, uint8_t ch, uint8_t note, uint8_t vel)
{
    uint32_t i, slot = 0u;
    uint32_t oldest_age = 0xFFFFFFFFu;
    float min_env = 10.0f;
    uint8_t ci, n;
    int sn;
    double decay_sec;
    fl_gm_voice_t *v;
    if (bus == NULL || !bus->enabled) { return; }
    if (vel == 0u) { fl_gm_bus_note_off(bus, ch, note); return; }
    ci = (uint8_t)(ch & 15u);
    n = (uint8_t)(note & 0x7Fu);

    /* Prefer free slot; otherwise steal quietest released voice, then lowest env/oldest. */
    for (i = 0u; i < FL_GM_VOICES; ++i) {
        if (!bus->voices[i].active) { slot = i; break; }
        if (bus->voices[i].env < min_env ||
            (bus->voices[i].env == min_env && bus->voices[i].age < oldest_age)) {
            min_env = bus->voices[i].env;
            oldest_age = bus->voices[i].age;
            slot = i;
        }
    }

    sn = (ci == 9u) ? (int)n : ((int)n + (int)bus->ch[ci].transpose);
    if (sn < 0) { sn = 0; }
    if (sn > 127) { sn = 127; }

    v = &bus->voices[slot];
    v->active = 1u;
    v->released = 0u;
    v->held_by_sustain = 0u;
    v->ch = ci;
    v->note = n;
    v->sounded_note = (uint8_t)sn;
    v->vel = gm_clamp_u7(vel);
    v->phase = 0.0f;
    v->sub_phase = 0.25f;
    v->vib_phase = 0.0f;
    v->freq_hz = gm_note_to_hz((float)sn);
    v->env = (float)v->vel * (1.0f / 127.0f);
    v->lp_state = 0.0f;
    v->age = ++bus->voice_age;

    if (ci == 9u) {
        /* Differentiated drum decay lengths */
        if (n == 42u || n == 44u) { decay_sec = 0.045; }
        else if (n == 46u) { decay_sec = 0.22; }
        else if (n == 49u || n == 51u || n == 57u) { decay_sec = 0.42; }
        else if (n == 35u || n == 36u) { decay_sec = 0.14; }
        else { decay_sec = 0.11; }
    } else {
        uint8_t fam = (uint8_t)(bus->ch[ci].prog >> 3u);
        double rev_ext = (double)bus->ch[ci].reverb_send * (0.45 / 127.0);
        if (fam == 6u || fam == 11u || fam == 12u) { decay_sec = 0.85 + rev_ext; } /* strings/pads */
        else if (fam == 4u) { decay_sec = 0.45 + rev_ext; } /* bass */
        else { decay_sec = 0.38 + rev_ext; }
    }
    v->rel_coeff = gm_release_coeff(bus->sample_rate, decay_sec);
    gm_recount_voices(bus);
}

void fl_gm_bus_note_off(fl_gm_bus_t *bus, uint8_t ch, uint8_t note)
{
    uint32_t i;
    uint8_t ci, n;
    int sustain_down;
    double rev_tail;
    float rel_c;
    if (bus == NULL) { return; }
    ci = (uint8_t)(ch & 15u);
    n = (uint8_t)(note & 0x7Fu);
    sustain_down = (bus->ch[ci].sustain >= 64u) ? 1 : 0;
    rev_tail = 0.075 + (double)bus->ch[ci].reverb_send * (0.28 / 127.0);
    rel_c = gm_release_coeff(bus->sample_rate, rev_tail);
    bus->ch[ci].poly_at[n] = 0u;
    for (i = 0u; i < FL_GM_VOICES; ++i) {
        fl_gm_voice_t *v = &bus->voices[i];
        if (v->active && v->ch == ci && v->note == n) {
            if (sustain_down && ci != 9u) {
                v->held_by_sustain = 1u;
            } else {
                v->released = 1u;
                v->held_by_sustain = 0u;
                v->rel_coeff = rel_c;
            }
        }
    }
}

void fl_gm_bus_all_notes_off_ch(fl_gm_bus_t *bus, uint8_t ch)
{
    uint32_t i;
    uint8_t ci;
    float rel_c;
    if (bus == NULL) { return; }
    ci = (uint8_t)(ch & 15u);
    bus->ch[ci].sustain = 0u;
    memset(bus->ch[ci].poly_at, 0, sizeof(bus->ch[ci].poly_at));
    rel_c = gm_release_coeff(bus->sample_rate, 0.04);
    for (i = 0u; i < FL_GM_VOICES; ++i) {
        fl_gm_voice_t *v = &bus->voices[i];
        if (v->active && v->ch == ci) {
            v->held_by_sustain = 0u;
            v->released = 1u;
            v->rel_coeff = rel_c;
        }
    }
}

void fl_gm_bus_all_sound_off_ch(fl_gm_bus_t *bus, uint8_t ch)
{
    uint32_t i;
    uint8_t ci;
    if (bus == NULL) { return; }
    ci = (uint8_t)(ch & 15u);
    bus->ch[ci].sustain = 0u;
    memset(bus->ch[ci].poly_at, 0, sizeof(bus->ch[ci].poly_at));
    for (i = 0u; i < FL_GM_VOICES; ++i) {
        if (bus->voices[i].active && bus->voices[i].ch == ci) {
            bus->voices[i].active = 0u;
        }
    }
    gm_recount_voices(bus);
}

void fl_gm_bus_all_notes_off(fl_gm_bus_t *bus)
{
    uint32_t i;
    if (bus == NULL) { return; }
    for (i = 0u; i < FL_GM_CHANNELS; ++i) {
        bus->ch[i].sustain = 0u;
        memset(bus->ch[i].poly_at, 0, sizeof(bus->ch[i].poly_at));
    }
    for (i = 0u; i < FL_GM_VOICES; ++i) {
        bus->voices[i].active = 0u;
    }
    bus->active_voices = 0u;
}

void fl_gm_bus_all_sound_off(fl_gm_bus_t *bus)
{
    fl_gm_bus_all_notes_off(bus);
    if (bus != NULL) {
        uint32_t i;
        bus->out_peak_l = 0.0f;
        bus->out_peak_r = 0.0f;
        for (i = 0u; i < FL_GM_CHANNELS; ++i) {
            bus->ch[i].peak_l = 0.0f;
            bus->ch[i].peak_r = 0.0f;
        }
    }
}

void fl_gm_bus_process_add(fl_gm_bus_t *bus, float *out_l, float *out_r, uint32_t frames)
{
    fl_audio_ftz_state_t ftz;
    uint32_t i, s;
    float fs, inv_fs;
    int any_solo;
    float block_pk_l = 0.0f, block_pk_r = 0.0f;
    uint32_t active_cnt = 0u;

    if (bus == NULL || !bus->enabled || out_l == NULL || out_r == NULL || frames == 0u) {
        return;
    }

    ftz = fl_audio_ftz_enter();
    fs = (float)bus->sample_rate;
    inv_fs = 1.0f / fs;
    any_solo = gm_any_solo(bus);

    /* Gentle meter decay per block */
    for (i = 0u; i < FL_GM_CHANNELS; ++i) {
        bus->ch[i].peak_l *= 0.85f;
        bus->ch[i].peak_r *= 0.85f;
    }

    for (i = 0u; i < FL_GM_VOICES; ++i) {
        fl_gm_voice_t *v = &bus->voices[i];
        fl_gm_channel_t *c;
        float vol_norm, expr_norm, pan_ang, gl, gr;
        float mod_depth, chorus_detune, lp_coeff;
        float pb_ratio, at_boost;
        float ch_pk_l = 0.0f, ch_pk_r = 0.0f;
        int audible;
        uint8_t fam;

        if (!v->active) { continue; }
        c = &bus->ch[v->ch];
        audible = (!c->mute) && (!any_solo || c->solo);

        vol_norm = (float)c->vol * (1.0f / 127.0f);
        expr_norm = (float)c->expr * (1.0f / 127.0f);
        pan_ang = ((float)c->pan * (1.0f / 127.0f)) * FL_GM_HALF_PI;
        gl = bus->master_gain * vol_norm * expr_norm * cosf(pan_ang);
        gr = bus->master_gain * vol_norm * expr_norm * sinf(pan_ang);

        mod_depth = ((float)c->mod_wheel * (1.0f / 127.0f)) * 0.015f;
        chorus_detune = 1.0f + ((float)c->chorus_send * (1.0f / 127.0f)) * 0.0045f;
        lp_coeff = 0.08f + ((float)c->brightness * (1.0f / 127.0f)) * 0.82f;
        if (lp_coeff > 0.95f) { lp_coeff = 0.95f; }
        pb_ratio = (c->pitch_bend_semi != 0.0f)
            ? powf(2.0f, c->pitch_bend_semi * (1.0f / 12.0f)) : 1.0f;
        {
            uint8_t pat = c->poly_at[v->note];
            uint8_t eff_at = (pat > c->ch_pressure) ? pat : c->ch_pressure;
            at_boost = 1.0f + ((float)eff_at * (1.0f / 127.0f)) * 0.35f;
        }
        fam = (uint8_t)(c->prog >> 3u);

        for (s = 0u; s < frames; ++s) {
            float sample;
            if (v->ch == 9u) {
                if (v->note == 35u || v->note == 36u) {
                    /* Kick: pitch-dropped sine */
                    float f = v->freq_hz * (0.55f + 1.9f * v->env);
                    v->phase += f * inv_fs;
                    v->phase -= floorf(v->phase);
                    sample = sinf(FL_GM_TAU * v->phase);
                } else if (v->note == 38u || v->note == 40u) {
                    /* Snare: body sine + noise snap */
                    float n = gm_next_noise(bus);
                    v->phase += 190.0f * inv_fs;
                    v->phase -= floorf(v->phase);
                    sample = 0.45f * sinf(FL_GM_TAU * v->phase) + 0.55f * n;
                } else if (v->note == 41u || v->note == 43u || v->note == 45u ||
                           v->note == 47u || v->note == 48u || v->note == 50u) {
                    /* Toms: pitched sine sweep */
                    float f = v->freq_hz * (0.75f + 0.6f * v->env);
                    v->phase += f * inv_fs;
                    v->phase -= floorf(v->phase);
                    sample = sinf(FL_GM_TAU * v->phase);
                } else {
                    /* Hi-hat / clap / cymbals: high-passed noise */
                    float n = gm_next_noise(bus);
                    float hp = n - v->lp_state;
                    v->lp_state += 0.35f * hp;
                    sample = hp * 0.7f;
                }
            } else {
                float vib = 1.0f;
                float inc;
                if (mod_depth > 0.0f) {
                    v->vib_phase += 5.5f * inv_fs;
                    if (v->vib_phase >= 1.0f) { v->vib_phase -= 1.0f; }
                    vib = 1.0f + mod_depth * sinf(FL_GM_TAU * v->vib_phase);
                }
                inc = (v->freq_hz * pb_ratio * vib) * inv_fs;
                v->phase += inc;
                if (v->phase >= 1.0f) { v->phase -= floorf(v->phase); }
                v->sub_phase += inc * chorus_detune;
                if (v->sub_phase >= 1.0f) { v->sub_phase -= floorf(v->sub_phase); }

                if (fam < 2u) {
                    /* Piano / Chromatic: fundamental + 2nd/3rd harmonic decay */
                    float s1 = sinf(FL_GM_TAU * v->phase);
                    float s2 = sinf(2.0f * FL_GM_TAU * v->phase);
                    sample = s1 + 0.32f * s2 * v->env;
                } else if (fam < 5u) {
                    /* Organ / Guitar / Bass: warm blend */
                    float saw = 2.0f * v->phase - 1.0f;
                    sample = 0.55f * saw + 0.45f * sinf(FL_GM_TAU * v->phase);
                } else if (fam < 10u) {
                    /* Strings / Ensemble / Brass / Reed: detuned dual saw */
                    float saw1 = 2.0f * v->phase - 1.0f;
                    float saw2 = 2.0f * v->sub_phase - 1.0f;
                    sample = 0.45f * (saw1 + saw2);
                } else {
                    /* Synth Lead / Pad / FX: sine + detuned saw */
                    sample = 0.55f * sinf(FL_GM_TAU * v->phase) +
                             0.45f * (2.0f * v->sub_phase - 1.0f);
                }
                /* 1-pole brightness LP filter (CC 74) */
                v->lp_state += lp_coeff * (sample - v->lp_state);
                sample = v->lp_state;
            }

            sample *= v->env * at_boost;
            if (audible) {
                float sl = sample * gl;
                float sr = sample * gr;
                float al = fabsf(sl);
                float ar = fabsf(sr);
                out_l[s] += sl;
                out_r[s] += sr;
                if (al > ch_pk_l) { ch_pk_l = al; }
                if (ar > ch_pk_r) { ch_pk_r = ar; }
            }

            v->env *= v->rel_coeff;
            if (v->env < 1e-4f) {
                v->active = 0u;
                break;
            }
        }

        if (v->active) { active_cnt++; }
        if (ch_pk_l > c->peak_l) { c->peak_l = ch_pk_l; }
        if (ch_pk_r > c->peak_r) { c->peak_r = ch_pk_r; }
        if (ch_pk_l > block_pk_l) { block_pk_l = ch_pk_l; }
        if (ch_pk_r > block_pk_r) { block_pk_r = ch_pk_r; }
    }

    bus->active_voices = active_cnt;
    bus->out_peak_l = (block_pk_l > bus->out_peak_l * 0.85f) ? block_pk_l : (bus->out_peak_l * 0.85f);
    bus->out_peak_r = (block_pk_r > bus->out_peak_r * 0.85f) ? block_pk_r : (bus->out_peak_r * 0.85f);
    fl_audio_ftz_leave(ftz);
}

uint32_t fl_gm_bus_active_voices(const fl_gm_bus_t *bus)
{
    return (bus != NULL) ? bus->active_voices : 0u;
}

void fl_gm_bus_snapshot(const fl_gm_bus_t *bus, fl_gm_bus_snapshot_t *out)
{
    uint32_t i;
    if (bus == NULL || out == NULL) { return; }
    memset(out, 0, sizeof(*out));
    out->enabled = bus->enabled;
    out->any_solo = (uint8_t)(gm_any_solo(bus) ? 1u : 0u);
    out->active_voices = bus->active_voices;
    out->master_gain = bus->master_gain;
    out->out_peak_l = bus->out_peak_l;
    out->out_peak_r = bus->out_peak_r;
    for (i = 0u; i < FL_GM_CHANNELS; ++i) {
        out->ch_prog[i] = bus->ch[i].prog;
        out->ch_bank_msb[i] = bus->ch[i].bank_msb;
        out->ch_bank_lsb[i] = bus->ch[i].bank_lsb;
        out->ch_vol[i] = bus->ch[i].vol;
        out->ch_pan[i] = bus->ch[i].pan;
        out->ch_expr[i] = bus->ch[i].expr;
        out->ch_mute[i] = bus->ch[i].mute;
        out->ch_solo[i] = bus->ch[i].solo;
        out->ch_transpose[i] = bus->ch[i].transpose;
        out->ch_peak_l[i] = bus->ch[i].peak_l;
        out->ch_peak_r[i] = bus->ch[i].peak_r;
    }
    for (i = 0u; i < FL_GM_VOICES; ++i) {
        if (bus->voices[i].active) {
            out->ch_voices[bus->voices[i].ch & 15u]++;
        }
    }
}
