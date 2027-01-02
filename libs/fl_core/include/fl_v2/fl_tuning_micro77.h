/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* MICRO 77 curated microtonal scale catalog & Scala .kbm keyboard mapping parser. */

#ifndef FL_V2_TUNING_MICRO77_H
#define FL_V2_TUNING_MICRO77_H

#include <stddef.h>
#include <stdint.h>

#include "fl_v2/fl_tuning.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_MICRO77_COUNT 77u

typedef struct fl_kbm_map {
    uint8_t  map_size;         /* 0..127 repeating pattern size */
    uint8_t  first_note;       /* lowest mapped MIDI note */
    uint8_t  last_note;        /* highest mapped MIDI note */
    uint8_t  middle_note;      /* reference MIDI note (degree 0) */
    uint8_t  ref_note;         /* MIDI note locked to ref_freq_hz */
    uint8_t  octave_degree;    /* scale degree equivalent to formal octave */
    uint8_t  rsv[2];
    float    ref_freq_hz;      /* typically 440.0 */
    int16_t  mapping[128];     /* degree index or -1 for unmapped */
} fl_kbm_map_t;

uint32_t    fl_micro77_count(void);
const char *fl_micro77_name(uint32_t index);
const char *fl_micro77_family(uint32_t index);
int         fl_micro77_load(fl_tuning_table_t *table, uint32_t index,
                            uint8_t root_note, float ref_a4_hz);

void fl_kbm_init_default(fl_kbm_map_t *kbm);
int  fl_kbm_parse(fl_kbm_map_t *out, const char *kbm_text, size_t len);
void fl_tuning_apply_kbm(fl_tuning_table_t *table, const fl_kbm_map_t *kbm);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_TUNING_MICRO77_H */
