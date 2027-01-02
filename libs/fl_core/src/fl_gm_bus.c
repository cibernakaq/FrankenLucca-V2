/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Clean-room 16-Channel GM Backing Bus (zero globals, zero RT malloc). */

#include "fl_v2/fl_gm_bus.h"

#include <math.h>
#include <string.h>

#define FL_GM_TAU 6.28318530717958647692f

void fl_gm_bus_init(fl_gm_bus_t *bus, double sample_rate)
{
    uint32_t ch;
    if (bus == NULL) { return; }
    memset(bus, 0, sizeof(*bus));
    bus->sample_rate = (isfinite(sample_rate) && sample_rate >= 8000.0) ? sample_rate : 48000.0;
    bus->master_gain = 0.25f;
    bus->enabled = 1u;
    bus->rng = 0x9E3779B9u;
    for (ch = 0u; ch < FL_GM_CHANNELS; ++ch) {
        bus->vol[ch] = 0.8f;
        bus->pan[ch] = 0.0f;
    }
}

void fl_gm_bus_set_enabled(fl_gm_bus_t *bus, int enabled)
{
    if (bus != NULL) { bus->enabled = enabled ? 1u : 0u; }
}

void fl_gm_bus_program_change(fl_gm_bus_t *bus, uint8_t ch, uint8_t prog)
{
    if (bus != NULL) { bus->program[ch & 15u] = (uint8_t)(prog & 127u); }
}

void fl_gm_bus_note_on(fl_gm_bus_t *bus, uint8_t ch, uint8_t note, uint8_t vel)
{
    uint32_t i, slot = 0u;
    float min_env = 10.0f;
    fl_gm_voice_t *v;
    if (bus == NULL || !bus->enabled) { return; }
    if (vel == 0u) { fl_gm_bus_note_off(bus, ch, note); return; }
    for (i = 0u; i < FL_GM_VOICES; ++i) {
        if (!bus->voices[i].active) { slot = i; break; }
        if (bus->voices[i].env < min_env) { min_env = bus->voices[i].env; slot = i; }
    }
    v = &bus->voices[slot];
    v->active = 1u;
    v->ch = (uint8_t)(ch & 15u);
    v->note = (uint8_t)(note & 127u);
    v->vel = (uint8_t)(vel & 127u);
    v->phase = 0.0f;
    v->freq_hz = 440.0f * powf(2.0f, ((float)v->note - 69.0f) / 12.0f);
    v->env = (float)v->vel / 127.0f;
    v->rel_coeff = (float)exp(-1.0 / (bus->sample_rate * ((v->ch == 9u) ? 0.09 : 0.35)));
}

void fl_gm_bus_note_off(fl_gm_bus_t *bus, uint8_t ch, uint8_t note)
{
    uint32_t i;
    if (bus == NULL) { return; }
    for (i = 0u; i < FL_GM_VOICES; ++i) {
        if (bus->voices[i].active && bus->voices[i].ch == (ch & 15u) && bus->voices[i].note == (note & 127u)) {
            bus->voices[i].rel_coeff = (float)exp(-1.0 / (bus->sample_rate * 0.08));
        }
    }
}

void fl_gm_bus_all_notes_off(fl_gm_bus_t *bus)
{
    uint32_t i;
    if (bus == NULL) { return; }
    for (i = 0u; i < FL_GM_VOICES; ++i) { bus->voices[i].active = 0u; }
}

void fl_gm_bus_process_add(fl_gm_bus_t *bus, float *out_l, float *out_r, uint32_t frames)
{
    uint32_t i, s;
    float fs;
    if (bus == NULL || !bus->enabled || out_l == NULL || out_r == NULL || frames == 0u) { return; }
    fs = (float)bus->sample_rate;
    for (i = 0u; i < FL_GM_VOICES; ++i) {
        fl_gm_voice_t *v = &bus->voices[i];
        float p, gl, gr;
        if (!v->active) { continue; }
        p = bus->pan[v->ch];
        gl = bus->master_gain * bus->vol[v->ch] * (0.5f * (1.0f - p) + 0.5f);
        gr = bus->master_gain * bus->vol[v->ch] * (0.5f * (1.0f + p) + 0.5f);
        for (s = 0u; s < frames; ++s) {
            float sample;
            if (v->ch == 9u) {
                /* GM Drum channel: kick sine drop or filtered noise burst */
                if (v->note == 35u || v->note == 36u) {
                    float f = v->freq_hz * (0.6f + 1.8f * v->env);
                    v->phase += f / fs;
                    v->phase -= floorf(v->phase);
                    sample = sinf(FL_GM_TAU * v->phase);
                } else {
                    bus->rng ^= bus->rng << 13; bus->rng ^= bus->rng >> 17; bus->rng ^= bus->rng << 5;
                    sample = ((float)(bus->rng & 0xFFFFu) / 32767.5f) - 1.0f;
                }
            } else {
                uint8_t fam = (uint8_t)(bus->program[v->ch] >> 3u);
                v->phase += v->freq_hz / fs;
                v->phase -= floorf(v->phase);
                if (fam < 2u || fam > 10u) {
                    sample = sinf(FL_GM_TAU * v->phase) + 0.35f * sinf(2.0f * FL_GM_TAU * v->phase);
                } else {
                    sample = 0.65f * (2.0f * v->phase - 1.0f) + 0.35f * sinf(FL_GM_TAU * v->phase);
                }
            }
            sample *= v->env;
            out_l[s] += sample * gl;
            out_r[s] += sample * gr;
            v->env *= v->rel_coeff;
            if (v->env < 1e-4f) { v->active = 0u; break; }
        }
    }
}
