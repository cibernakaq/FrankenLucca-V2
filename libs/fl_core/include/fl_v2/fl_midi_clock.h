/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* 24-PPQN MIDI Clock Sync (0xF8 / 0xFA / 0xFB / 0xFC) PLL In/Out.
 * Zero mutable globals, zero RT allocation, strictly finite & FS-invariant. */

#ifndef FL_V2_MIDI_CLOCK_H
#define FL_V2_MIDI_CLOCK_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FL_MIDI_RT_CLOCK    0xF8u
#define FL_MIDI_RT_START    0xFAu
#define FL_MIDI_RT_CONTINUE 0xFBu
#define FL_MIDI_RT_STOP     0xFCu
#define FL_MIDI_PPQN        24u

typedef enum fl_midi_clock_mode {
    FL_MIDI_CLK_INTERNAL = 0,
    FL_MIDI_CLK_EXTERNAL = 1
} fl_midi_clock_mode_t;

typedef struct fl_midi_clock {
    double   sample_rate;
    uint8_t  mode;             /* fl_midi_clock_mode_t */
    uint8_t  running;
    uint8_t  locked;
    uint8_t  rsv;
    float    internal_bpm;     /* [20..300] */
    float    external_bpm;     /* PLL-estimated BPM */
    double   phase_pulses;     /* Internal output pulse accumulator */
    uint64_t sample_cursor;    /* Total samples processed */
    uint64_t last_rx_sample;   /* Timestamp of last external 0xF8 */
    uint32_t rx_pulse_count;
    uint32_t tx_pulse_count;
    double   ema_interval_smp; /* Smoothed samples per 0xF8 pulse */
} fl_midi_clock_t;

void  fl_midi_clock_init(fl_midi_clock_t *clk, double sample_rate, float bpm);
void  fl_midi_clock_reset(fl_midi_clock_t *clk);
void  fl_midi_clock_set_mode(fl_midi_clock_t *clk, fl_midi_clock_mode_t mode);
void  fl_midi_clock_set_bpm(fl_midi_clock_t *clk, float bpm);
float fl_midi_clock_get_bpm(const fl_midi_clock_t *clk);

/* Handle incoming MIDI system real-time status byte (0xF8/0xFA/0xFB/0xFC).
 * Returns 1 if state changed (transport or lock), 0 otherwise. */
int   fl_midi_clock_rx_byte(fl_midi_clock_t *clk, uint8_t status_byte);

/* Advance clock by `frames` audio samples. Emits up to `max_events` outgoing
 * MIDI real-time bytes (0xF8 pulses when internal & running). */
uint32_t fl_midi_clock_process(fl_midi_clock_t *clk, uint32_t frames,
                               uint8_t *out_bytes, uint32_t max_events);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_MIDI_CLOCK_H */
