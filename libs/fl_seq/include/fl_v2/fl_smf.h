/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Pure C11 Standard MIDI File (SMF Type 0/1) codec & Extract-to-Step helper. */

#ifndef FL_V2_SMF_H
#define FL_V2_SMF_H

#include <stddef.h>
#include <stdint.h>

#include "fl_v2/fl_seq.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_SMF_MAX_EVENTS 1024u

typedef struct fl_smf_note {
    uint32_t tick;
    uint32_t dur_ticks;
    uint8_t  channel;
    uint8_t  note;
    uint8_t  velocity;
    uint8_t  track_idx;
} fl_smf_note_t;

typedef struct fl_smf_info {
    uint16_t format;
    uint16_t num_tracks;
    uint16_t ppq;
    float    bpm;
    uint32_t note_count;
} fl_smf_info_t;

/** Inspect an SMF Type 0/1 buffer and extract note events. Returns 1 on success. */
int fl_smf_parse_notes(const uint8_t *data, size_t len,
                       fl_smf_note_t *out_notes, uint32_t max_notes,
                       fl_smf_info_t *out_info);

/** Quantize and extract a parsed SMF note range onto `seq` track (steps 0..1023). */
uint32_t fl_smf_extract_to_seq(fl_seq_t *seq, uint32_t track_idx,
                               const fl_smf_note_t *notes, uint32_t note_count,
                               uint16_t ppq, uint32_t start_tick, uint32_t end_tick);

/** Export an `fl_seq_t` track as a minimal SMF Type 0 binary buffer. Returns byte count. */
size_t fl_smf_export_track(const fl_seq_t *seq, uint32_t track_idx,
                           uint8_t *out_buf, size_t capacity);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_SMF_H */
