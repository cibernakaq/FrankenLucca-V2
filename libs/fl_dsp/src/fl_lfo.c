/* SPDX-License-Identifier: Apache-2.0 */
#include "fl_v2/fl_lfo.h"

#include <math.h>
#include <stddef.h>

#define FL_LFO_TAU          6.28318530717958647692
#define FL_LFO_DEFAULT_SEED 0x9E3779B9u

static uint32_t fl_xorshift32(uint32_t *state)
{
    uint32_t x = *state;
    if (x == 0u) {
        x = FL_LFO_DEFAULT_SEED;
    }
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    *state = x;
    return x;
}

static float fl_rand_bipolar(uint32_t *state)
{
    uint32_t r = fl_xorshift32(state);
    /* Map upper 24 bits cleanly to [-1.0, 1.0) without signed shift UB. */
    return ((float)(r >> 8u) * (1.0f / 8388608.0f)) - 1.0f;
}

void fl_lfo_init(fl_lfo_t *lfo, double sample_rate, uint32_t seed)
{
    if (lfo == NULL) {
        return;
    }
    lfo->sample_rate = (isfinite(sample_rate) && sample_rate > 0.0) ? sample_rate : 48000.0;
    lfo->phase = 0.0;
    lfo->phase_inc = 2.0 / lfo->sample_rate;
    lfo->shape = FL_LFO_SINE;
    lfo->rng_state = (seed != 0u) ? seed : FL_LFO_DEFAULT_SEED;
    lfo->sh_value = fl_rand_bipolar(&lfo->rng_state);
    lfo->unipolar = 0u;
}

void fl_lfo_reset(fl_lfo_t *lfo)
{
    if (lfo == NULL) {
        return;
    }
    lfo->phase = 0.0;
    lfo->sh_value = fl_rand_bipolar(&lfo->rng_state);
}

void fl_lfo_set_rate(fl_lfo_t *lfo, double rate_hz)
{
    double inc;
    if (lfo == NULL) {
        return;
    }
    if (!isfinite(rate_hz) || rate_hz <= 0.0) {
        lfo->phase_inc = 0.0;
        return;
    }
    inc = rate_hz / lfo->sample_rate;
    if (inc > 0.5) {
        inc = 0.5;
    }
    lfo->phase_inc = inc;
}

void fl_lfo_set_bpm_sync(fl_lfo_t *lfo, double bpm, double div_beats)
{
    double safe_bpm = (isfinite(bpm) && bpm >= 20.0 && bpm <= 300.0) ? bpm : 120.0;
    double safe_div = (isfinite(div_beats) && div_beats > 0.015625 && div_beats <= 32.0) ? div_beats : 1.0;
    double rate_hz = (safe_bpm / 60.0) / safe_div;
    fl_lfo_set_rate(lfo, rate_hz);
}

void fl_lfo_set_shape(fl_lfo_t *lfo, fl_lfo_shape_t shape)
{
    if (lfo == NULL) {
        return;
    }
    if ((int)shape >= (int)FL_LFO_SINE && (int)shape <= (int)FL_LFO_TIDE) {
        lfo->shape = shape;
    } else {
        lfo->shape = FL_LFO_SINE;
    }
}

void fl_lfo_set_unipolar(fl_lfo_t *lfo, uint8_t unipolar)
{
    if (lfo == NULL) {
        return;
    }
    lfo->unipolar = (unipolar != 0u) ? 1u : 0u;
}

float fl_lfo_next(fl_lfo_t *lfo)
{
    double t;
    double next_t;
    float y;

    if (lfo == NULL) {
        return 0.0f;
    }

    t = lfo->phase;

    switch (lfo->shape) {
    case FL_LFO_TRI:
        if (t < 0.25) {
            y = (float)(4.0 * t);
        } else if (t < 0.75) {
            y = (float)(2.0 - 4.0 * t);
        } else {
            y = (float)(4.0 * t - 4.0);
        }
        break;
    case FL_LFO_SAW_UP:
        y = (float)(2.0 * t - 1.0);
        break;
    case FL_LFO_SAW_DOWN:
        y = (float)(1.0 - 2.0 * t);
        break;
    case FL_LFO_SQUARE:
        y = (t < 0.5) ? 1.0f : -1.0f;
        break;
    case FL_LFO_SH:
        y = lfo->sh_value;
        break;
    case FL_LFO_SWARM: {
        double a = sin(t * FL_LFO_TAU);
        double b = sin(t * FL_LFO_TAU * 1.41421356 + 1.1);
        double c = sin(t * FL_LFO_TAU * 2.23606798 + 2.4);
        y = (float)(0.50 * a + 0.30 * b + 0.20 * c);
        break;
    }
    case FL_LFO_TIDE: {
        double w = (t < 0.72) ? (t / 0.72) : ((1.0 - t) / 0.28);
        y = (float)(sin(w * 3.14159265358979323846 - 1.57079632679489661923));
        break;
    }
    case FL_LFO_SINE:
    default:
        y = (float)sin(t * FL_LFO_TAU);
        break;
    }

    next_t = t + lfo->phase_inc;
    if (next_t >= 1.0) {
        next_t -= floor(next_t);
        lfo->sh_value = fl_rand_bipolar(&lfo->rng_state);
    }
    lfo->phase = next_t;

    if (!isfinite(y)) {
        y = 0.0f;
    }
    if (lfo->unipolar) {
        y = 0.5f * (y + 1.0f);
    }
    return y;
}
