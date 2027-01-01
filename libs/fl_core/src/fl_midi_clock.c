/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* 24-PPQN MIDI Clock Sync (0xF8 / 0xFA / 0xFB / 0xFC) PLL In/Out. */

#include "fl_v2/fl_midi_clock.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

static float clk_clamp_bpm(float bpm)
{
    if (!isfinite(bpm)) { return 120.0f; }
    if (bpm < 20.0f) { return 20.0f; }
    if (bpm > 300.0f) { return 300.0f; }
    return bpm;
}

void fl_midi_clock_init(fl_midi_clock_t *clk, double sample_rate, float bpm)
{
    if (clk == NULL) { return; }
    memset(clk, 0, sizeof(*clk));
    clk->sample_rate = (isfinite(sample_rate) && sample_rate >= 8000.0) ? sample_rate : 48000.0;
    clk->internal_bpm = clk_clamp_bpm(bpm);
    clk->external_bpm = clk->internal_bpm;
    clk->ema_interval_smp = (clk->sample_rate * 60.0) / ((double)clk->internal_bpm * (double)FL_MIDI_PPQN);
}

void fl_midi_clock_reset(fl_midi_clock_t *clk)
{
    double sr;
    float bpm;
    if (clk == NULL) { return; }
    sr = clk->sample_rate;
    bpm = clk->internal_bpm;
    fl_midi_clock_init(clk, sr, bpm);
}

void fl_midi_clock_set_mode(fl_midi_clock_t *clk, fl_midi_clock_mode_t mode)
{
    if (clk == NULL) { return; }
    clk->mode = (uint8_t)((mode == FL_MIDI_CLK_EXTERNAL) ? FL_MIDI_CLK_EXTERNAL : FL_MIDI_CLK_INTERNAL);
    if (clk->mode == FL_MIDI_CLK_INTERNAL) {
        clk->locked = 0u;
    }
}

void fl_midi_clock_set_bpm(fl_midi_clock_t *clk, float bpm)
{
    if (clk == NULL) { return; }
    clk->internal_bpm = clk_clamp_bpm(bpm);
}

float fl_midi_clock_get_bpm(const fl_midi_clock_t *clk)
{
    if (clk == NULL) { return 120.0f; }
    if (clk->mode == FL_MIDI_CLK_EXTERNAL && clk->locked) {
        return clk->external_bpm;
    }
    return clk->internal_bpm;
}

int fl_midi_clock_rx_byte(fl_midi_clock_t *clk, uint8_t status_byte)
{
    if (clk == NULL) { return 0; }
    switch (status_byte) {
    case FL_MIDI_RT_START:
        clk->running = 1u;
        clk->phase_pulses = 0.0;
        clk->rx_pulse_count = 0u;
        return 1;
    case FL_MIDI_RT_CONTINUE:
        clk->running = 1u;
        return 1;
    case FL_MIDI_RT_STOP:
        clk->running = 0u;
        return 1;
    case FL_MIDI_RT_CLOCK: {
        uint64_t now = clk->sample_cursor;
        if (clk->rx_pulse_count > 0u && now > clk->last_rx_sample) {
            double dt = (double)(now - clk->last_rx_sample);
            double min_dt = (clk->sample_rate * 60.0) / (300.0 * (double)FL_MIDI_PPQN);
            double max_dt = (clk->sample_rate * 60.0) / (20.0 * (double)FL_MIDI_PPQN);
            if (dt >= min_dt && dt <= max_dt) {
                double alpha = (clk->rx_pulse_count < 6u) ? 0.45 : 0.18;
                double est_bpm;
                clk->ema_interval_smp += alpha * (dt - clk->ema_interval_smp);
                est_bpm = (clk->sample_rate * 60.0) / (clk->ema_interval_smp * (double)FL_MIDI_PPQN);
                clk->external_bpm = clk_clamp_bpm((float)est_bpm);
                if (clk->rx_pulse_count >= 4u) {
                    clk->locked = 1u;
                }
            }
        }
        clk->last_rx_sample = now;
        clk->rx_pulse_count++;
        return 1;
    }
    default:
        return 0;
    }
}

uint32_t fl_midi_clock_process(fl_midi_clock_t *clk, uint32_t frames,
                               uint8_t *out_bytes, uint32_t max_events)
{
    uint32_t emitted = 0u;
    if (clk == NULL || frames == 0u) { return 0u; }
    clk->sample_cursor += (uint64_t)frames;

    if (clk->mode == FL_MIDI_CLK_INTERNAL && clk->running) {
        double pulses_per_smp = ((double)clk->internal_bpm * (double)FL_MIDI_PPQN) / (clk->sample_rate * 60.0);
        clk->phase_pulses += (double)frames * pulses_per_smp;
        while (clk->phase_pulses >= 1.0) {
            clk->phase_pulses -= 1.0;
            clk->tx_pulse_count++;
            if (out_bytes != NULL && emitted < max_events) {
                out_bytes[emitted] = (uint8_t)FL_MIDI_RT_CLOCK;
                emitted++;
            }
        }
    }
    return emitted;
}
