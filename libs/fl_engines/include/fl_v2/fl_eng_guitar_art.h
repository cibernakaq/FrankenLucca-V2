/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* 10 expressive guitar & plucked-string articulations for PHYS 2 / WGUIDE-K. */

#ifndef FL_V2_ENG_GUITAR_ART_H
#define FL_V2_ENG_GUITAR_ART_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum fl_guitar_art {
    FL_GTR_NORMAL    = 0,
    FL_GTR_PALM_MUTE = 1,
    FL_GTR_HARMONIC  = 2,
    FL_GTR_SLIDE_UP  = 3,
    FL_GTR_SLIDE_DN  = 4,
    FL_GTR_HAMMER_ON = 5,
    FL_GTR_PULL_OFF  = 6,
    FL_GTR_BEND      = 7,
    FL_GTR_VIBRATO   = 8,
    FL_GTR_DEAD_NOTE = 9,
    FL_GTR_STRUM_DN  = 10,
    FL_GTR_STRUM_UP  = 11,
    FL_GTR_RASGUEO   = 12,
    FL_GTR_REPIQUE   = 13,
    FL_GTR_ART_COUNT = 14
} fl_guitar_art_t;

typedef struct fl_guitar_art_params {
    float       damping;        /* [0.85..0.999] loop loss */
    float       bright_pos;     /* [0.05..0.95] pick position */
    float       excite_gain;    /* [0.1..1.5] */
    float       pitch_offset;   /* semitones */
    float       glide_ms;       /* ms */
    float       vib_depth_ct;   /* cents */
    float       vib_rate_hz;    /* Hz */
    const char *label;
} fl_guitar_art_params_t;

const fl_guitar_art_params_t *fl_guitar_art_get(fl_guitar_art_t art);
const char                   *fl_guitar_art_name(fl_guitar_art_t art);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_ENG_GUITAR_ART_H */
