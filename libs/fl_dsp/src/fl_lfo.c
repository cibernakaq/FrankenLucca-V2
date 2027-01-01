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
    lfo->elapsed_s = 0.0;
    lfo->shape = FL_LFO_SINE;
    lfo->rng_state = (seed != 0u) ? seed : FL_LFO_DEFAULT_SEED;
    lfo->sh_value = fl_rand_bipolar(&lfo->rng_state);
    lfo->sh_smooth = lfo->sh_value;
    lfo->delay_ms = 0.0f;
    lfo->fade_ms = 0.0f;
    lfo->phase_offset = 0.0f;
    lfo->sh_slew_ms = 0.0f;
    lfo->unipolar = 0u;
    lfo->one_shot = 0u;
    lfo->done = 0u;
    lfo->rsv = 0u;
}

static float fl_lfo_clampf(float x, float lo, float hi)
{
    if (!isfinite(x)) { return lo; }
    if (x < lo) { return lo; }
    if (x > hi) { return hi; }
    return x;
}

void fl_lfo_reset(fl_lfo_t *lfo)
{
    double ph;
    if (lfo == NULL) {
        return;
    }
    ph = (double)fl_lfo_clampf(lfo->phase_offset, 0.0f, 1.0f);
    if (ph >= 1.0) {
        ph -= floor(ph);
    }
    lfo->phase = ph;
    lfo->elapsed_s = 0.0;
    lfo->done = 0u;
    lfo->sh_value = fl_rand_bipolar(&lfo->rng_state);
    lfo->sh_smooth = lfo->sh_value;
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

void fl_lfo_set_advanced(fl_lfo_t *lfo, float delay_ms, float fade_ms,
                         float phase_offset, uint8_t one_shot, float sh_slew_ms)
{
    if (lfo == NULL) {
        return;
    }
    lfo->delay_ms = fl_lfo_clampf(delay_ms, 0.0f, 10000.0f);
    lfo->fade_ms = fl_lfo_clampf(fade_ms, 0.0f, 10000.0f);
    lfo->phase_offset = fl_lfo_clampf(phase_offset, 0.0f, 1.0f);
    lfo->one_shot = (one_shot != 0u) ? 1u : 0u;
    lfo->sh_slew_ms = fl_lfo_clampf(sh_slew_ms, 0.0f, 2000.0f);
}

float fl_lfo_next(fl_lfo_t *lfo)
{
    double t;
    double next_t;
    double delay_s;
    float y;

    if (lfo == NULL) {
        return 0.0f;
    }
    if (lfo->one_shot && lfo->done) {
        return 0.0f;
    }

    delay_s = (double)lfo->delay_ms * 0.001;
    if (delay_s > 0.0 && lfo->elapsed_s < delay_s) {
        lfo->elapsed_s += 1.0 / lfo->sample_rate;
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
        if (lfo->sh_slew_ms > 0.0f) {
            float alpha = (float)(1.0 - exp(-1.0 / (lfo->sample_rate * (double)lfo->sh_slew_ms * 0.001)));
            if (!isfinite(alpha) || alpha > 1.0f) { alpha = 1.0f; }
            if (alpha < 0.0f) { alpha = 0.0f; }
            lfo->sh_smooth += alpha * (lfo->sh_value - lfo->sh_smooth);
            y = lfo->sh_smooth;
        } else {
            y = lfo->sh_value;
        }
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

    if (lfo->fade_ms > 0.0f) {
        double fade_s = (double)lfo->fade_ms * 0.001;
        double fade_t = (lfo->elapsed_s - delay_s) / fade_s;
        if (fade_t < 0.0) { fade_t = 0.0; }
        if (fade_t > 1.0) { fade_t = 1.0; }
        y *= (float)fade_t;
    }

    lfo->elapsed_s += 1.0 / lfo->sample_rate;
    next_t = t + lfo->phase_inc;
    if (next_t >= 1.0) {
        if (lfo->one_shot) {
            lfo->phase = 0.0;
            lfo->done = 1u;
        } else {
            next_t -= floor(next_t);
            lfo->phase = next_t;
            lfo->sh_value = fl_rand_bipolar(&lfo->rng_state);
        }
    } else {
        lfo->phase = next_t;
    }

    if (!isfinite(y)) {
        y = 0.0f;
    }
    if (lfo->unipolar) {
        y = 0.5f * (y + 1.0f);
    }
    return y;
}
