/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Dedicated 16-Channel General MIDI Backing Bus (leaves T1..T8 free!). */

#ifndef FL_V2_GM_BUS_H
#define FL_V2_GM_BUS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FL_GM_CHANNELS 16u
#define FL_GM_VOICES   24u

typedef struct fl_gm_voice {
    uint8_t active;
    uint8_t ch;
    uint8_t note;
    uint8_t vel;
    float   phase;
    float   freq_hz;
    float   env;
    float   rel_coeff;
} fl_gm_voice_t;

typedef struct fl_gm_bus {
    double        sample_rate;
    float         master_gain;
    uint8_t       enabled;
    uint8_t       program[FL_GM_CHANNELS];
    float         vol[FL_GM_CHANNELS];
    float         pan[FL_GM_CHANNELS];
    uint32_t      rng;
    fl_gm_voice_t voices[FL_GM_VOICES];
} fl_gm_bus_t;

void fl_gm_bus_init(fl_gm_bus_t *bus, double sample_rate);
void fl_gm_bus_set_enabled(fl_gm_bus_t *bus, int enabled);
void fl_gm_bus_program_change(fl_gm_bus_t *bus, uint8_t ch, uint8_t prog);
void fl_gm_bus_note_on(fl_gm_bus_t *bus, uint8_t ch, uint8_t note, uint8_t vel);
void fl_gm_bus_note_off(fl_gm_bus_t *bus, uint8_t ch, uint8_t note);
void fl_gm_bus_all_notes_off(fl_gm_bus_t *bus);
void fl_gm_bus_process_add(fl_gm_bus_t *bus, float *out_l, float *out_r, uint32_t frames);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_GM_BUS_H */
