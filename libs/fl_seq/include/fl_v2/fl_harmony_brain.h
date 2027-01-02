/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Clean-room global Harmony Brain chord/transposer director (OP-XY inspired; zero globals). */

#ifndef FL_V2_HARMONY_BRAIN_H
#define FL_V2_HARMONY_BRAIN_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum fl_hb_quality {
    FL_HB_MAJ    = 0,
    FL_HB_MIN    = 1,
    FL_HB_MAJ7   = 2,
    FL_HB_MIN7   = 3,
    FL_HB_DOM7   = 4,
    FL_HB_SUS2   = 5,
    FL_HB_SUS4   = 6,
    FL_HB_DIM    = 7,
    FL_HB_AUG    = 8,
    FL_HB_ADD9   = 9,
    FL_HB_MIN9   = 10,
    FL_HB_POWER5 = 11,
    FL_HB_QUALITY_COUNT = 12
} fl_hb_quality_t;

typedef struct fl_harmony_brain {
    uint8_t enabled;
    uint8_t root_pc;       /* 0..11 (C..B) */
    uint8_t quality;       /* fl_hb_quality_t (0..11) */
    uint8_t track_mask;    /* 8-bit T1..T8 follow mask */
} fl_harmony_brain_t;

void        fl_harmony_brain_init(fl_harmony_brain_t *hb);
void        fl_harmony_brain_set_chord(fl_harmony_brain_t *hb, uint8_t root_pc, fl_hb_quality_t quality);
void        fl_harmony_brain_set_track_mask(fl_harmony_brain_t *hb, uint8_t mask);
uint8_t     fl_harmony_brain_quantize_note(const fl_harmony_brain_t *hb, uint32_t track_idx, uint8_t midi_note);
const char *fl_harmony_brain_quality_name(fl_hb_quality_t quality);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_HARMONY_BRAIN_H */
