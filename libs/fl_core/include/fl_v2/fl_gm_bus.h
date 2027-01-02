/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Dedicated 16-Channel General MIDI Mixer & Backing Bus (32-voice cap).
 * Zero mutable globals, zero heap/locks/IO in RT callbacks, FTZ/DAZ guarded. */

#ifndef FL_V2_GM_BUS_H
#define FL_V2_GM_BUS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FL_GM_CHANNELS 16u
#define FL_GM_VOICES   32u

typedef struct fl_gm_channel {
    uint8_t prog;            /* Program 0..127 */
    uint8_t bank_msb;        /* CC 0   (0..127) */
    uint8_t bank_lsb;        /* CC 32  (0..127) */
    uint8_t vol;             /* CC 7   (0..127, default 100) */
    uint8_t pan;             /* CC 10  (0..127, default 64 center) */
    uint8_t expr;            /* CC 11  (0..127, default 127) */
    uint8_t mod_wheel;       /* CC 1   (0..127, default 0) */
    uint8_t sustain;         /* CC 64  (0..127, >= 64 held) */
    uint8_t brightness;      /* CC 74  (0..127, default 64) */
    uint8_t reverb_send;     /* CC 91  (0..127, default 0) */
    uint8_t chorus_send;     /* CC 93  (0..127, default 0) */
    uint8_t mute;            /* 0 or 1 */
    uint8_t solo;            /* 0 or 1 */
    int8_t  transpose;       /* -24..+24 semitones */
    uint8_t ch_pressure;     /* Channel aftertouch 0..127 */
    uint8_t rsv;
    float   pitch_bend_semi; /* Pitch bend offset in semitones */
    uint8_t poly_at[128];    /* Per-note polyphonic aftertouch 0..127 */
    float   peak_l;          /* Telemetry peak L */
    float   peak_r;          /* Telemetry peak R */
} fl_gm_channel_t;

typedef struct fl_gm_voice {
    uint8_t  active;
    uint8_t  released;
    uint8_t  held_by_sustain;
    uint8_t  ch;
    uint8_t  note;
    uint8_t  sounded_note;
    uint8_t  vel;
    uint8_t  rsv;
    float    phase;
    float    sub_phase;
    float    vib_phase;
    float    freq_hz;
    float    env;
    float    rel_coeff;
    float    lp_state;
    uint32_t age;
} fl_gm_voice_t;

typedef struct fl_gm_bus {
    double          sample_rate;
    float           master_gain;
    uint8_t         enabled;
    uint8_t         rsv[3];
    uint32_t        rng;
    uint32_t        voice_age;
    uint32_t        active_voices;
    float           out_peak_l;
    float           out_peak_r;
    fl_gm_channel_t ch[FL_GM_CHANNELS];
    fl_gm_voice_t   voices[FL_GM_VOICES];
} fl_gm_bus_t;

typedef struct fl_gm_bus_snapshot {
    uint8_t  enabled;
    uint8_t  any_solo;
    uint8_t  rsv[2];
    uint32_t active_voices;
    float    master_gain;
    float    out_peak_l;
    float    out_peak_r;
    uint8_t  ch_prog[FL_GM_CHANNELS];
    uint8_t  ch_bank_msb[FL_GM_CHANNELS];
    uint8_t  ch_bank_lsb[FL_GM_CHANNELS];
    uint8_t  ch_vol[FL_GM_CHANNELS];
    uint8_t  ch_pan[FL_GM_CHANNELS];
    uint8_t  ch_expr[FL_GM_CHANNELS];
    uint8_t  ch_mute[FL_GM_CHANNELS];
    uint8_t  ch_solo[FL_GM_CHANNELS];
    int8_t   ch_transpose[FL_GM_CHANNELS];
    uint8_t  ch_voices[FL_GM_CHANNELS];
    float    ch_peak_l[FL_GM_CHANNELS];
    float    ch_peak_r[FL_GM_CHANNELS];
} fl_gm_bus_snapshot_t;

/* Lifecycle & configuration */
void fl_gm_bus_init(fl_gm_bus_t *bus, double sample_rate);
void fl_gm_bus_set_sample_rate(fl_gm_bus_t *bus, double sample_rate);
void fl_gm_bus_set_enabled(fl_gm_bus_t *bus, int enabled);
int  fl_gm_bus_is_enabled(const fl_gm_bus_t *bus);
void fl_gm_bus_set_master_gain(fl_gm_bus_t *bus, float gain);
float fl_gm_bus_get_master_gain(const fl_gm_bus_t *bus);

/* Per-channel mixer controls */
void    fl_gm_bus_set_channel_vol(fl_gm_bus_t *bus, uint8_t ch, uint8_t vol_127);
uint8_t fl_gm_bus_get_channel_vol(const fl_gm_bus_t *bus, uint8_t ch);
void    fl_gm_bus_set_channel_pan(fl_gm_bus_t *bus, uint8_t ch, uint8_t pan_127);
uint8_t fl_gm_bus_get_channel_pan(const fl_gm_bus_t *bus, uint8_t ch);
void    fl_gm_bus_set_channel_mute(fl_gm_bus_t *bus, uint8_t ch, int mute);
int     fl_gm_bus_get_channel_mute(const fl_gm_bus_t *bus, uint8_t ch);
void    fl_gm_bus_set_channel_solo(fl_gm_bus_t *bus, uint8_t ch, int solo);
int     fl_gm_bus_get_channel_solo(const fl_gm_bus_t *bus, uint8_t ch);
void    fl_gm_bus_set_channel_transpose(fl_gm_bus_t *bus, uint8_t ch, int8_t semis_m24_p24);
int8_t  fl_gm_bus_get_channel_transpose(const fl_gm_bus_t *bus, uint8_t ch);
void    fl_gm_bus_set_channel_bank(fl_gm_bus_t *bus, uint8_t ch, uint8_t msb, uint8_t lsb);
void    fl_gm_bus_get_channel_bank(const fl_gm_bus_t *bus, uint8_t ch, uint8_t *out_msb, uint8_t *out_lsb);
uint8_t fl_gm_bus_get_channel_program(const fl_gm_bus_t *bus, uint8_t ch);
uint8_t fl_gm_bus_get_channel_cc(const fl_gm_bus_t *bus, uint8_t ch, uint8_t cc_num);
uint8_t fl_gm_bus_get_poly_pressure(const fl_gm_bus_t *bus, uint8_t ch, uint8_t note);

/* MIDI event handlers (RT-safe, zero heap/locks) */
void fl_gm_bus_program_change(fl_gm_bus_t *bus, uint8_t ch, uint8_t prog);
void fl_gm_bus_cc(fl_gm_bus_t *bus, uint8_t ch, uint8_t cc_num, uint8_t val);
void fl_gm_bus_pitch_bend(fl_gm_bus_t *bus, uint8_t ch, float semitones);
void fl_gm_bus_channel_pressure(fl_gm_bus_t *bus, uint8_t ch, uint8_t pressure);
void fl_gm_bus_poly_pressure(fl_gm_bus_t *bus, uint8_t ch, uint8_t note, uint8_t pressure);
void fl_gm_bus_note_on(fl_gm_bus_t *bus, uint8_t ch, uint8_t note, uint8_t vel);
void fl_gm_bus_note_off(fl_gm_bus_t *bus, uint8_t ch, uint8_t note);
void fl_gm_bus_all_notes_off_ch(fl_gm_bus_t *bus, uint8_t ch);
void fl_gm_bus_all_sound_off_ch(fl_gm_bus_t *bus, uint8_t ch);
void fl_gm_bus_all_notes_off(fl_gm_bus_t *bus);
void fl_gm_bus_all_sound_off(fl_gm_bus_t *bus);
void fl_gm_bus_reset_controllers(fl_gm_bus_t *bus, uint8_t ch);

/* RT-safe audio rendering (accumulates into out_l/out_r, FTZ/DAZ guarded) */
void fl_gm_bus_process_add(fl_gm_bus_t *bus, float *out_l, float *out_r, uint32_t frames);

/* Telemetry snapshot */
uint32_t fl_gm_bus_active_voices(const fl_gm_bus_t *bus);
void     fl_gm_bus_snapshot(const fl_gm_bus_t *bus, fl_gm_bus_snapshot_t *out);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_GM_BUS_H */
