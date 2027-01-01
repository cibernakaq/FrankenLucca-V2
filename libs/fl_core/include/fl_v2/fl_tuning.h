/* SPDX-License-Identifier: Apache-2.0 */
/* Per-instance microtuning table with built-in temperaments & Scala .scl parser. */

#ifndef FL_V2_TUNING_H
#define FL_V2_TUNING_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FL_TUNING_NAME_MAX 48u

typedef enum fl_tuning_preset {
    FL_TUNING_12TET         = 0,
    FL_TUNING_JUST_5LIMIT   = 1,
    FL_TUNING_PYTHAGOREAN   = 2,
    FL_TUNING_19TET         = 3,
    FL_TUNING_24TET         = 4,
    FL_TUNING_31TET         = 5,
    FL_TUNING_BOHLEN_PIERCE = 6,
    FL_TUNING_CUSTOM        = 7,
    FL_TUNING_PRESET_COUNT
} fl_tuning_preset_t;

typedef struct fl_tuning_table {
    fl_tuning_preset_t preset;
    float              ref_a4_hz;
    uint8_t            root_note;
    uint8_t            rsv[3];
    float              freq_hz[128];
    char               name[FL_TUNING_NAME_MAX];
} fl_tuning_table_t;

/** Populate `table` with standard 12-TET equal temperament around `ref_a4_hz`. [Control thread] */
void        fl_tuning_init_12tet(fl_tuning_table_t *table, float ref_a4_hz);
/** Load a built-in temperament preset rooted at `root_note`. [Control thread] */
void        fl_tuning_load_preset(fl_tuning_table_t *table, fl_tuning_preset_t preset,
                                  uint8_t root_note, float ref_a4_hz);
/** Parse a Scala `.scl` text buffer into `table` (`1` on success). [Control thread] */
int         fl_tuning_parse_scl(fl_tuning_table_t *table, const char *scl_text, size_t len,
                                uint8_t root_note, float ref_a4_hz);
/** Convert fractional MIDI note number to frequency in Hz via linear interpolation. [RT-safe] */
float       fl_tuning_midi_to_hz(const fl_tuning_table_t *table, float midi_note);
/** Return human-readable label for a tuning preset enum. [Thread-safe] */
const char *fl_tuning_preset_name(fl_tuning_preset_t preset);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_TUNING_H */
