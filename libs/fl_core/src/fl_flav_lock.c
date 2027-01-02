/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Sparse per-MIDI-note parameter locks (FLAV_LOCK). */

#include "fl_v2/fl_flav_lock.h"

#include <math.h>
#include <string.h>

static float clampf_fl(float v, float lo, float hi)
{
    if (!isfinite(v)) { return 0.0f; }
    if (v < lo) { return lo; }
    if (v > hi) { return hi; }
    return v;
}

void fl_flav_lock_init(fl_flav_lock_table_t *tbl)
{
    if (tbl != NULL) { memset(tbl, 0, sizeof(*tbl)); }
}

void fl_flav_lock_set(fl_flav_lock_table_t *tbl, uint8_t midi_note,
                      const fl_flav_lock_entry_t *entry)
{
    fl_flav_lock_entry_t *dst;
    if (tbl == NULL || entry == NULL) { return; }
    dst = &tbl->entries[midi_note & 0x7Fu];
    dst->cutoff_off_oct = clampf_fl(entry->cutoff_off_oct, -2.0f, 2.0f);
    dst->detune_cents = clampf_fl(entry->detune_cents, -100.0f, 100.0f);
    dst->macro0_off = clampf_fl(entry->macro0_off, -0.5f, 0.5f);
    dst->pan_off = clampf_fl(entry->pan_off, -1.0f, 1.0f);
    dst->gain_db = clampf_fl(entry->gain_db, -12.0f, 12.0f);
    dst->active = 1u;
}

void fl_flav_lock_clear(fl_flav_lock_table_t *tbl, uint8_t midi_note)
{
    if (tbl == NULL) { return; }
    memset(&tbl->entries[midi_note & 0x7Fu], 0, sizeof(fl_flav_lock_entry_t));
}

int fl_flav_lock_get(const fl_flav_lock_table_t *tbl, uint8_t midi_note,
                     fl_flav_lock_entry_t *out)
{
    const fl_flav_lock_entry_t *e;
    if (tbl == NULL || out == NULL) { return 0; }
    e = &tbl->entries[midi_note & 0x7Fu];
    if (!e->active) { return 0; }
    *out = *e;
    return 1;
}
