/* SPDX-License-Identifier: Apache-2.0 */
#include "fl_v2/fl_polyblep.h"

#include <math.h>
#include <stddef.h>

#define FL_POLYBLEP_TAU    6.28318530717958647692
#define FL_POLYBLEP_PW_MIN 0.05f
#define FL_POLYBLEP_PW_MAX 0.95f

static double fl_clamp_d(double x, double lo, double hi)
{
    if (!isfinite(x)) {
        return lo;
    }
    if (x < lo) {
        return lo;
    }
    if (x > hi) {
        return hi;
    }
    return x;
}

static float fl_clamp_pw(float pw)
{
    if (!isfinite(pw)) {
        return 0.5f;
    }
    if (pw < FL_POLYBLEP_PW_MIN) {
        return FL_POLYBLEP_PW_MIN;
    }
    if (pw > FL_POLYBLEP_PW_MAX) {
        return FL_POLYBLEP_PW_MAX;
    }
    return pw;
}

static double fl_wrap01_d(double x)
{
    double y = x - floor(x);
    if (y < 0.0) {
        y += 1.0;
    } else if (y >= 1.0) {
        y -= floor(y);
    }
    return y;
}

/* 2-point quadratic PolyBLEP residual p(t, dt) (Valimaki & Huovilainen, 2007). */
static double fl_polyblep_residual(double t, double dt)
{
    if (dt <= 0.0) {
        return 0.0;
    }
    if (t < dt) {
        double x = t / dt;
        return x + x - x * x - 1.0;
    }
    if (t > 1.0 - dt) {
        double x = (t - 1.0) / dt;
        return x * x + x + x + 1.0;
    }
    return 0.0;
}

void fl_polyblep_init(fl_polyblep_osc_t *osc, double sample_rate)
{
    if (osc == NULL) {
        return;
    }
    osc->sample_rate = (isfinite(sample_rate) && sample_rate > 0.0) ? sample_rate : 48000.0;
    osc->phase = 0.0;
    osc->phase_inc = 0.0;
    osc->pulse_width = 0.5f;
    osc->wave = FL_POLYBLEP_SINE;
}

void fl_polyblep_reset(fl_polyblep_osc_t *osc)
{
    if (osc == NULL) {
        return;
    }
    osc->phase = 0.0;
}

void fl_polyblep_set_freq(fl_polyblep_osc_t *osc, double freq_hz)
{
    if (osc == NULL) {
        return;
    }
    if (!isfinite(freq_hz) || freq_hz <= 0.0) {
        osc->phase_inc = 0.0;
        return;
    }
    osc->phase_inc = fl_clamp_d(freq_hz / osc->sample_rate, 0.0, 0.5);
}

void fl_polyblep_set_wave(fl_polyblep_osc_t *osc, fl_polyblep_wave_t wave)
{
    if (osc == NULL) {
        return;
    }
    if (wave == FL_POLYBLEP_SAW || wave == FL_POLYBLEP_PULSE) {
        osc->wave = wave;
    } else {
        osc->wave = FL_POLYBLEP_SINE;
    }
}

void fl_polyblep_set_pulse_width(fl_polyblep_osc_t *osc, float pw)
{
    if (osc == NULL) {
        return;
    }
    osc->pulse_width = fl_clamp_pw(pw);
}

float fl_polyblep_next(fl_polyblep_osc_t *osc)
{
    double t;
    double dt;
    double y;

    if (osc == NULL) {
        return 0.0f;
    }

    t = osc->phase;
    dt = osc->phase_inc;

    switch (osc->wave) {
    case FL_POLYBLEP_SAW:
        y = (2.0 * t - 1.0) - fl_polyblep_residual(t, dt);
        break;
    case FL_POLYBLEP_PULSE: {
        double w = (double)osc->pulse_width;
        double t2 = fl_wrap01_d(t - w);
        double naive = (t < w) ? 1.0 : -1.0;
        double dc_offset = 2.0 * w - 1.0;
        y = naive + fl_polyblep_residual(t, dt) - fl_polyblep_residual(t2, dt) - dc_offset;
        break;
    }
    case FL_POLYBLEP_SINE:
    default:
        y = sin(t * FL_POLYBLEP_TAU);
        break;
    }

    osc->phase = fl_wrap01_d(t + dt);

    if (!isfinite(y)) {
        return 0.0f;
    }
    return (float)y;
}
