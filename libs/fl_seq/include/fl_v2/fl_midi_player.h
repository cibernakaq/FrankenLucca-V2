/* SPDX-License-Identifier: Apache-2.0 */
/* Clean-room linear Standard MIDI File (SMF Type 0/1) parser, RT player,
 * 16-channel mixer/router & exporter. Zero globals, zero RT malloc/locks. */

#ifndef FL_V2_MIDI_PLAYER_H
#define FL_V2_MIDI_PLAYER_H

#include <stddef.h>
#include <stdint.h>

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_gm_bus.h"
#include "fl_v2/fl_seq.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_MIDI_MAX_EVENTS 65536u
#define FL_MIDI_CHANNELS   16u

typedef enum fl_midi_status {
    FL_MIDI_OK                  = 0,
    FL_MIDI_ERR_NULL            = 1,
    FL_MIDI_ERR_TRUNCATED       = 2,
    FL_MIDI_ERR_BAD_HEADER      = 3,
    FL_MIDI_ERR_UNSUPPORTED_FMT = 4,
    FL_MIDI_ERR_BAD_DIVISION    = 5,
    FL_MIDI_ERR_BAD_TRACK       = 6,
    FL_MIDI_ERR_OOM             = 7,
    FL_MIDI_ERR_TOO_MANY_EVENTS = 8
} fl_midi_status_t;

typedef enum fl_midi_ev_kind {
    FL_MEV_NOTE_OFF = 0,
    FL_MEV_NOTE_ON  = 1,
    FL_MEV_CC       = 2,
    FL_MEV_PITCH    = 3,
    FL_MEV_PRESSURE = 4,
    FL_MEV_PROGRAM  = 5,
    FL_MEV_POLY_AT  = 6
} fl_midi_ev_kind_t;

typedef struct fl_midi_sink_event {
    uint8_t kind; /* fl_midi_ev_kind_t */
    uint8_t ch;   /* 0..15 */
    uint8_t d1;   /* note / CC# / program / ch pressure / pitch LSB */
    uint8_t d2;   /* vel / CC val / poly AT / pitch MSB */
} fl_midi_sink_event_t;

typedef void (*fl_midi_event_sink_fn)(void *user_ctx, const fl_midi_sink_event_t *ev);

typedef struct fl_midi_ch_mix {
    uint8_t vol;         /* CC 7   (0..127, default 100) */
    uint8_t pan;         /* CC 10  (0..127, default 64 center) */
    uint8_t expr;        /* CC 11  (0..127, default 127) */
    uint8_t prog;        /* 0xC0   (0..127) */
    uint8_t bank_msb;    /* CC 0   (0..127) */
    uint8_t bank_lsb;    /* CC 32  (0..127) */
    uint8_t mute;        /* 0 or 1 */
    uint8_t solo;        /* 0 or 1 */
    int8_t  transpose;   /* -24..+24 semitones */
    uint8_t cc_mod;      /* CC 1   (0..127) */
    uint8_t cc_sustain;  /* CC 64  (0..127) */
    uint8_t cc_bright;   /* CC 74  (0..127, default 64) */
    uint8_t cc_reverb;   /* CC 91  (0..127) */
    uint8_t cc_chorus;   /* CC 93  (0..127) */
    uint8_t ch_pressure; /* 0xD0   (0..127) */
    uint8_t rsv;
} fl_midi_ch_mix_t;

typedef struct fl_midi_player_mix {
    uint8_t               route_to_gm_bus;
    uint8_t               rsv[3];
    uint16_t              prev_ch_mask;
    uint16_t              pending_flush_mask;
    fl_midi_ch_mix_t      ch[FL_MIDI_CHANNELS];
    fl_gm_bus_t          *gm_bus;
    fl_midi_event_sink_fn sink_fn;
    void                 *sink_ctx;
    uint64_t              notes_lo[FL_MIDI_CHANNELS];
    uint64_t              notes_hi[FL_MIDI_CHANNELS];
} fl_midi_player_mix_t;

typedef struct fl_midi_player fl_midi_player_t;

/** Allocate and initialize a new instance via `fl_midi_player_create` (`NULL` on error). [Control thread] */
fl_midi_player_t *fl_midi_player_create(double sample_rate);
void              fl_midi_player_destroy(fl_midi_player_t *player);

/* Control-thread SMF Type 0/1 loader (allocates sorted event list up to 65536). */
fl_midi_status_t  fl_midi_player_load_smf(fl_midi_player_t *player,
                                          const uint8_t *data, size_t len);
void              fl_midi_player_clear(fl_midi_player_t *player);

/** Transport & loop configuration. [Control/RT] */
void     fl_midi_player_set_playing(fl_midi_player_t *player, int playing, fl_core_t *core);
int      fl_midi_player_is_playing(const fl_midi_player_t *player);
void     fl_midi_player_set_loop(fl_midi_player_t *player, int loop);
void     fl_midi_player_set_loop_range(fl_midi_player_t *player, double start_sec, double end_sec);
void     fl_midi_player_set_channel_mask(fl_midi_player_t *player, uint16_t mask16);
uint16_t fl_midi_player_get_channel_mask(const fl_midi_player_t *player);
void     fl_midi_player_set_tempo_scale(fl_midi_player_t *player, float scale_025_40);
float    fl_midi_player_get_tempo_scale(const fl_midi_player_t *player);
void     fl_midi_player_seek_sec(fl_midi_player_t *player, double time_sec, fl_core_t *core);

/* Routing, sink hook & 16-channel mixer API (fl_midi_player_mix.c). */
void     fl_midi_player_set_route_to_gm_bus(fl_midi_player_t *player, int enable);
int      fl_midi_player_get_route_to_gm_bus(const fl_midi_player_t *player);
void     fl_midi_player_set_gm_bus(fl_midi_player_t *player, fl_gm_bus_t *bus);
void     fl_midi_player_set_event_sink(fl_midi_player_t *player,
                                       fl_midi_event_sink_fn fn, void *user_ctx);
void     fl_midi_player_set_ch_vol(fl_midi_player_t *player, uint8_t ch, uint8_t vol_127);
void     fl_midi_player_set_ch_pan(fl_midi_player_t *player, uint8_t ch, uint8_t pan_127);
void     fl_midi_player_set_ch_mute(fl_midi_player_t *player, uint8_t ch, int mute);
void     fl_midi_player_set_ch_solo(fl_midi_player_t *player, uint8_t ch, int solo);
void     fl_midi_player_set_ch_transpose(fl_midi_player_t *player, uint8_t ch, int8_t semis_m24_p24);
void     fl_midi_player_set_ch_program(fl_midi_player_t *player, uint8_t ch, uint8_t prog_127);
void     fl_midi_player_get_ch_mix(const fl_midi_player_t *player, uint8_t ch,
                                   fl_midi_ch_mix_t *out);

/** Telemetry queries. [Thread-safe / owning thread] */
uint32_t fl_midi_player_event_count(const fl_midi_player_t *player);
double   fl_midi_player_duration_sec(const fl_midi_player_t *player);
double   fl_midi_player_position_sec(const fl_midi_player_t *player);
uint64_t fl_midi_player_notes_fired(const fl_midi_player_t *player);

/* RT-safe block dispatchers (zero malloc, zero locks). */
void     fl_midi_player_process_block(fl_midi_player_t *player, fl_core_t *core, uint32_t frames);
void     fl_midi_player_process_block_mix(fl_midi_player_t *player, fl_core_t *core,
                                          fl_gm_bus_t *gm_bus, uint32_t frames);

/* Export fl_seq_t as a valid SMF Type 1 .mid file (Track 0 tempo + Tracks 1..8). */
size_t   fl_midi_export_seq(const fl_seq_t *seq, uint8_t *buf, size_t capacity);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_MIDI_PLAYER_H */
