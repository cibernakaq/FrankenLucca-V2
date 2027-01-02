/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Expressive String & Percussion Playing Techniques (zero globals, zero RT malloc).
 * Covers 14 plucked/bowed string articulations, opt-in C1-C#2 keyswitches,
 * AT->Palm Mute, MW->Pinch Harmonic, Note Repeat, 2 ms Flam, HH Choke groups,
 * 16-Levels ladder flag & mallet/pick Strike Position. */

#ifndef FL_V2_PLAY_ARTIC_H
#define FL_V2_PLAY_ARTIC_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FL_PLAY_ARTIC_STR_COUNT 14u
#define FL_PLAY_ARTIC_NR_DIVS   8u
#define FL_PLAY_ARTIC_KS_LO     24u /* C1 */
#define FL_PLAY_ARTIC_KS_HI     37u /* C#2 */
#define FL_MIDI_HH_CLOSED       42u
#define FL_MIDI_HH_PEDAL        44u
#define FL_MIDI_HH_OPEN         46u

typedef enum fl_note_repeat_div {
    FL_NR_OFF   = 0,
    FL_NR_1_4   = 1,
    FL_NR_1_8   = 2,
    FL_NR_1_8T  = 3,
    FL_NR_1_16  = 4,
    FL_NR_1_16T = 5,
    FL_NR_1_32  = 6,
    FL_NR_1_64  = 7
} fl_note_repeat_div_t;

typedef struct fl_play_artic_cfg {
    uint8_t string_art;       /* 0..13 (fl_guitar_art_t) */
    uint8_t keyswitch_en;     /* 0/1: C1..C#2 select articulation without sounding */
    uint8_t at_palm_mute;     /* 0/1: Aftertouch dampens tail / excites muted pluck */
    uint8_t mw_pinch_hrm;     /* 0/1: Mod Wheel shifts toward pinch harmonic (+12 st) */
    uint8_t note_repeat_div;  /* 0..7 (fl_note_repeat_div_t) */
    uint8_t flam_en;          /* 0/1: 2 ms grace note @ 55% vel */
    uint8_t hh_choke_en;      /* 0/1: MIDI 42/44 chokes active MIDI 46 open HH */
    uint8_t pad_16lvl_en;     /* 0/1: 16-Levels pad ladder indicator */
    uint8_t choke_group;      /* 0..3 per-track choke group */
    uint8_t rsv[3];
    float   strike_pos;       /* [0.05..0.95] mallet / pick position */
} fl_play_artic_cfg_t;

typedef struct fl_play_artic_rt {
    uint8_t  nr_held;
    uint8_t  nr_channel;
    uint8_t  nr_note;
    uint8_t  flam_pending;
    uint8_t  flam_channel;
    uint8_t  flam_note;
    uint8_t  rsv[2];
    float    nr_vel;
    float    flam_vel;
    uint32_t nr_countdown;
    uint32_t flam_countdown;
} fl_play_artic_rt_t;

/** Initialize default neutral configuration (FL_GTR_NORMAL, hh_choke_en=1, strike=0.35). */
void fl_play_artic_default(fl_play_artic_cfg_t *cfg);
/** Reset RT playback timers (Note Repeat & pending Flam). [RT-safe] */
void fl_play_artic_rt_reset(fl_play_artic_rt_t *rt);
/** Sanitize bounds on a playing-technique configuration. [Control/RT] */
void fl_play_artic_sanitize(fl_play_artic_cfg_t *cfg);
/** Suggest engine-appropriate defaults without altering neutral timbres unexpectedly. */
void fl_play_artic_auto_for_engine(uint32_t engine_id, fl_play_artic_cfg_t *out);
/** Return short display label for articulation index `0..13`. [Thread-safe] */
const char *fl_play_artic_name(uint32_t art_idx);
/** Return label for Note Repeat division `0..7`. [Thread-safe] */
const char *fl_note_repeat_name(uint32_t div_idx);
/** Compute samples per Note Repeat tick for `div_idx` at `bpm` and `sample_rate`. */
uint32_t fl_note_repeat_period_samples(uint32_t div_idx, float bpm, double sample_rate);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_PLAY_ARTIC_H */
