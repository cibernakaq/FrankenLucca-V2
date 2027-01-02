/* SPDX-License-Identifier: Apache-2.0 */
/* Clean-room linear Standard MIDI File (SMF Type 0/1) parser, RT player & exporter. */

#ifndef FL_V2_MIDI_PLAYER_H
#define FL_V2_MIDI_PLAYER_H

#include <stddef.h>
#include <stdint.h>

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_seq.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_MIDI_MAX_EVENTS 65536u

typedef enum fl_midi_status {
    FL_MIDI_OK                 = 0,
    FL_MIDI_ERR_NULL           = 1,
    FL_MIDI_ERR_TRUNCATED      = 2,
    FL_MIDI_ERR_BAD_HEADER     = 3,
    FL_MIDI_ERR_UNSUPPORTED_FMT= 4,
    FL_MIDI_ERR_BAD_DIVISION   = 5,
    FL_MIDI_ERR_BAD_TRACK      = 6,
    FL_MIDI_ERR_OOM            = 7,
    FL_MIDI_ERR_TOO_MANY_EVENTS= 8
} fl_midi_status_t;

typedef struct fl_midi_player fl_midi_player_t;

/** Allocate and initialize a new instance via `fl_midi_player_create` (`NULL` on error). [Control thread] */
fl_midi_player_t *fl_midi_player_create(double sample_rate);
void              fl_midi_player_destroy(fl_midi_player_t *player);

/* Control-thread SMF Type 0/1 loader (allocates sorted event list up to 65536). */
fl_midi_status_t  fl_midi_player_load_smf(fl_midi_player_t *player,
                                          const uint8_t *data, size_t len);
void              fl_midi_player_clear(fl_midi_player_t *player);

/** Update configuration or parameter state via `fl_midi_player_set_playing`. [Control/RT] */
void     fl_midi_player_set_playing(fl_midi_player_t *player, int playing, fl_core_t *core);
int      fl_midi_player_is_playing(const fl_midi_player_t *player);
void     fl_midi_player_set_loop(fl_midi_player_t *player, int loop);
void     fl_midi_player_set_loop_range(fl_midi_player_t *player, double start_sec, double end_sec);
void     fl_midi_player_set_channel_mask(fl_midi_player_t *player, uint16_t mask16);
uint16_t fl_midi_player_get_channel_mask(const fl_midi_player_t *player);
/** Update configuration or parameter state via `fl_midi_player_set_tempo_scale`. [Control/RT] */
void     fl_midi_player_set_tempo_scale(fl_midi_player_t *player, float scale_025_40);
void     fl_midi_player_seek_sec(fl_midi_player_t *player, double time_sec, fl_core_t *core);

/** Return item count reported by `fl_midi_player_event_count`. [Thread-safe] */
uint32_t fl_midi_player_event_count(const fl_midi_player_t *player);
double   fl_midi_player_duration_sec(const fl_midi_player_t *player);
double   fl_midi_player_position_sec(const fl_midi_player_t *player);
/** Core API `fl_midi_player_notes_fired` (see header contract & docs/ACADEMIC_REFERENCES.md). */
uint64_t fl_midi_player_notes_fired(const fl_midi_player_t *player);

/* RT-safe block dispatcher (zero malloc, zero locks). */
void     fl_midi_player_process_block(fl_midi_player_t *player, fl_core_t *core, uint32_t frames);

/* Export fl_seq_t as a valid SMF Type 1 .mid file (Track 0 tempo + Tracks 1..4). */
size_t   fl_midi_export_seq(const fl_seq_t *seq, uint8_t *buf, size_t capacity);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_MIDI_PLAYER_H */
