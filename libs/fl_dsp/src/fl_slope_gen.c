/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
#include "fl_v2/fl_slope_gen.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

static float fl_sg_clampf(float x, float lo, float hi)
{
    if (!isfinite(x)) { return lo; }
    if (x < lo) { return lo; }
    if (x > hi) { return hi; }
    return x;
}

static float fl_sg_eval_contour(double u, float rise_frac, float gamma)
{
    double y;
    double r = (double)rise_frac;
    if (u <= 0.0 || u >= 1.0) {
        return 0.0f;
    }
    if (u < r) {
        double x = u / r;
        y = pow(x, (double)gamma);
    } else {
        double x = (1.0 - u) / (1.0 - r);
        y = pow(x, (double)gamma);
    }
    if (!isfinite(y)) { return 0.0f; }
    if (y < 0.0) { return 0.0f; }
    if (y > 1.0) { return 1.0f; }
    return (float)y;
}

void fl_slope_gen_init(fl_slope_gen_t *gen, double sample_rate)
{
    if (gen == NULL) {
        return;
    }
    memset(gen, 0, sizeof(*gen));
    gen->sample_rate = (isfinite(sample_rate) && sample_rate > 0.0) ? sample_rate : 48000.0;
    gen->mode = FL_SLOPE_MODE_LOOPING_LFO;
    fl_slope_gen_set_params(gen, 1.0f, 0.5f, 0.0f, 0.0f, 1.0f);
    gen->active = 1u;
}

void fl_slope_gen_set_mode(fl_slope_gen_t *gen, fl_slope_mode_t mode)
{
    if (gen == NULL) {
        return;
    }
    if ((int)mode >= 0 && mode < FL_SLOPE_MODE_COUNT) {
        gen->mode = mode;
    } else {
        gen->mode = FL_SLOPE_MODE_LOOPING_LFO;
    }
    gen->holding_peak = 0u;
    if (gen->mode == FL_SLOPE_MODE_LOOPING_LFO) {
        gen->active = 1u;
    }
}

void fl_slope_gen_set_params(fl_slope_gen_t *gen, float rate_hz,
                             float shape, float slope,
                             float smooth, float shift)
{
    double inc;
    if (gen == NULL) {
        return;
    }
    gen->rate_hz = fl_sg_clampf(rate_hz, 0.01f, 500.0f);
    gen->shape = fl_sg_clampf(shape, 0.0f, 1.0f);
    gen->slope = fl_sg_clampf(slope, -1.0f, 1.0f);
    gen->smooth = fl_sg_clampf(smooth, 0.0f, 1.0f);
    gen->shift = fl_sg_clampf(shift, 0.0f, 1.0f);

    inc = (double)gen->rate_hz / gen->sample_rate;
    if (inc > 0.45) { inc = 0.45; }
    gen->phase_inc = inc;
}

void fl_slope_gen_gate_on(fl_slope_gen_t *gen)
{
    if (gen == NULL) {
        return;
    }
    gen->phase = 0.0;
    gen->active = 1u;
    gen->gate = 1u;
    gen->holding_peak = 0u;
}

void fl_slope_gen_gate_off(fl_slope_gen_t *gen)
{
    if (gen == NULL) {
        return;
    }
    gen->gate = 0u;
    gen->holding_peak = 0u;
}

void fl_slope_gen_process(fl_slope_gen_t *gen, float out4[FL_SLOPE_GEN_OUTS])
{
    uint32_t k;
    float rise_frac;
    float gamma;
    float stagger;
    float lp_alpha = 1.0f;

    if (out4 == NULL) {
        return;
    }
    if (gen == NULL) {
        for (k = 0u; k < FL_SLOPE_GEN_OUTS; ++k) {
            out4[k] = 0.0f;
        }
        return;
    }

    rise_frac = fl_sg_clampf(0.02f + 0.96f * gen->shape, 0.02f, 0.98f);
    gamma = powf(2.0f, -2.0f * gen->slope);
    stagger = 0.25f * gen->shift;

    if (gen->smooth > 0.0f) {
        double tau_s = 0.0005 + (double)gen->smooth * 0.050;
        lp_alpha = (float)(1.0 - exp(-1.0 / (gen->sample_rate * tau_s)));
        if (!isfinite(lp_alpha) || lp_alpha > 1.0f) { lp_alpha = 1.0f; }
        if (lp_alpha < 0.0f) { lp_alpha = 0.0f; }
    }

    for (k = 0u; k < FL_SLOPE_GEN_OUTS; ++k) {
        float target = 0.0f;
        if (gen->active) {
            double u = gen->phase + (double)k * (double)stagger;
            if (gen->mode != FL_SLOPE_MODE_LOOPING_LFO) {
                /* Offset one-shot channels strictly inside [0, 1] without wrapping back up. */
                u = gen->phase - (double)k * (double)stagger * 0.25;
                if (u < 0.0 || u > 1.0) {
                    target = 0.0f;
                } else {
                    target = fl_sg_eval_contour(u, rise_frac, gamma);
                }
            } else {
                u -= floor(u);
                target = fl_sg_eval_contour(u, rise_frac, gamma);
            }
        }
        if (gen->smooth > 0.0f) {
            gen->lp_state[k] += lp_alpha * (target - gen->lp_state[k]);
            if (!isfinite(gen->lp_state[k])) { gen->lp_state[k] = 0.0f; }
            out4[k] = fl_sg_clampf(gen->lp_state[k], 0.0f, 1.0f);
        } else {
            gen->lp_state[k] = target;
            out4[k] = target;
        }
    }

    if (!gen->active) {
        return;
    }

    if (gen->mode == FL_SLOPE_MODE_AR_SUSTAIN) {
        if (gen->holding_peak) {
            if (!gen->gate) {
                gen->holding_peak = 0u;
            }
            return;
        }
        gen->phase += gen->phase_inc;
        if (gen->gate && gen->phase >= (double)rise_frac) {
            gen->phase = (double)rise_frac;
            gen->holding_peak = 1u;
        } else if (gen->phase >= 1.0) {
            gen->phase = 1.0;
            gen->active = 0u;
        }
    } else if (gen->mode == FL_SLOPE_MODE_AD_ONESHOT) {
        gen->phase += gen->phase_inc;
        if (gen->phase >= 1.0 + (double)stagger * 0.75) {
            gen->phase = 0.0;
            gen->active = 0u;
        }
    } else {
        gen->phase += gen->phase_inc;
        if (gen->phase >= 1.0) {
            gen->phase -= floor(gen->phase);
        }
    }
}
