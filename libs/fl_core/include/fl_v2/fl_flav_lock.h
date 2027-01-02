/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Sparse per-MIDI-note parameter lock table (FLAV_LOCK, zero RT malloc). */

#ifndef FL_V2_FLAV_LOCK_H
#define FL_V2_FLAV_LOCK_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct fl_flav_lock_entry {
    float   cutoff_off_oct; /* [-2..+2] octaves */
    float   detune_cents;   /* [-100..+100] cents */
    float   macro0_off;     /* [-0.5..+0.5] */
    float   pan_off;        /* [-1..+1] */
    float   gain_db;        /* [-12..+12] */
    uint8_t active;
    uint8_t rsv[3];
} fl_flav_lock_entry_t;

typedef struct fl_flav_lock_table {
    fl_flav_lock_entry_t entries[128];
} fl_flav_lock_table_t;

void fl_flav_lock_init(fl_flav_lock_table_t *tbl);
void fl_flav_lock_set(fl_flav_lock_table_t *tbl, uint8_t midi_note,
                      const fl_flav_lock_entry_t *entry);
void fl_flav_lock_clear(fl_flav_lock_table_t *tbl, uint8_t midi_note);
int  fl_flav_lock_get(const fl_flav_lock_table_t *tbl, uint8_t midi_note,
                      fl_flav_lock_entry_t *out);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_FLAV_LOCK_H */
