/* SPDX-License-Identifier: Apache-2.0 */
#include "fl_v2/fl_env.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#define FL_ENV_OVERSHOOT_EPS   0.001
#define FL_ENV_LN_INV_EPS      6.9087547793152202 /* ln(1 + 1/0.001) */
#define FL_ENV_SETTLE_TOL      1.0e-5f
#define FL_ENV_STEAL_FADE_MS   3.0f

static float fl_env_clampf(float x, float lo, float hi)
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

static float fl_env_rc_coeff(double sample_rate, float time_ms)
{
    double t_sec = (double)fl_env_clampf(time_ms, 0.1f, 30000.0f) * 0.001;
    double samples = t_sec * sample_rate;
    if (samples <= 1.0) {
        return 1.0f;
    }
    return (float)(1.0 - exp(-FL_ENV_LN_INV_EPS / samples));
}

void fl_env_dadsr_init(fl_env_dadsr_t *env, double sample_rate)
{
    fl_env_dadsr_params_t def;
    if (env == NULL) {
        return;
    }
    memset(env, 0, sizeof(*env));
    env->sample_rate = (isfinite(sample_rate) && sample_rate > 0.0) ? sample_rate : 48000.0;
    env->stage = FL_ENV_IDLE;
    env->level = 0.0f;

    def.delay_ms = 0.0f;
    def.attack_ms = 2.0f;
    def.decay_ms = 150.0f;
    def.sustain = 1.0f;
    def.release_ms = 15.0f;
    fl_env_dadsr_set_params(env, &def);
}

void fl_env_dadsr_set_params(fl_env_dadsr_t *env, const fl_env_dadsr_params_t *params)
{
    if (env == NULL || params == NULL) {
        return;
    }
    env->params.delay_ms = fl_env_clampf(params->delay_ms, 0.0f, 5000.0f);
    env->params.attack_ms = fl_env_clampf(params->attack_ms, 0.5f, 10000.0f);
    env->params.decay_ms = fl_env_clampf(params->decay_ms, 1.0f, 10000.0f);
    env->params.sustain = fl_env_clampf(params->sustain, 0.0f, 1.0f);
    env->params.release_ms = fl_env_clampf(params->release_ms, 1.0f, 10000.0f);

    env->attack_coeff = fl_env_rc_coeff(env->sample_rate, env->params.attack_ms);
    env->decay_coeff = fl_env_rc_coeff(env->sample_rate, env->params.decay_ms);
    env->release_coeff = fl_env_rc_coeff(env->sample_rate, env->params.release_ms);
}

void fl_env_dadsr_set_hold_and_curves(fl_env_dadsr_t *env, float hold_ms,
                                       float atk_curve, float dec_curve, float rel_curve)
{
    if (env == NULL) {
        return;
    }
    env->hold_ms = fl_env_clampf(hold_ms, 0.0f, 5000.0f);
    env->attack_curve = fl_env_clampf(atk_curve, -1.0f, 1.0f);
    env->decay_curve = fl_env_clampf(dec_curve, -1.0f, 1.0f);
    env->release_curve = fl_env_clampf(rel_curve, -1.0f, 1.0f);
}

static float fl_env_curve_scale(float level, float curve)
{
    /* curve == 0.0f returns exact 1.0f (bit-identical legacy RC behavior). */
    float s;
    if (curve == 0.0f) {
        return 1.0f;
    }
    s = 1.0f + curve * (level - 0.5f);
    if (s < 0.25f) { s = 0.25f; }
    if (s > 2.5f) { s = 2.5f; }
    return s;
}

void fl_env_dadsr_gate_on(fl_env_dadsr_t *env)
{
    if (env == NULL) {
        return;
    }
    if (env->params.delay_ms > 0.0f) {
        env->delay_remaining = (uint32_t)((double)env->params.delay_ms * 0.001 * env->sample_rate);
        if (env->delay_remaining > 0u) {
            env->stage = FL_ENV_DELAY;
            return;
        }
    }
    env->delay_remaining = 0u;
    env->stage = FL_ENV_ATTACK;
}

void fl_env_dadsr_gate_off(fl_env_dadsr_t *env)
{
    if (env == NULL) {
        return;
    }
    if (env->stage != FL_ENV_IDLE && env->stage != FL_ENV_STEAL) {
        env->stage = FL_ENV_RELEASE;
    }
}

void fl_env_dadsr_steal(fl_env_dadsr_t *env)
{
    float fade_samples;
    if (env == NULL || env->stage == FL_ENV_IDLE) {
        return;
    }
    fade_samples = (float)(env->sample_rate * ((double)FL_ENV_STEAL_FADE_MS * 0.001));
    if (fade_samples < 1.0f) {
        fade_samples = 1.0f;
    }
    env->steal_step = env->level / fade_samples;
    if (env->steal_step <= 0.0f || !isfinite(env->steal_step)) {
        env->level = 0.0f;
        env->stage = FL_ENV_IDLE;
        return;
    }
    env->stage = FL_ENV_STEAL;
}

float fl_env_dadsr_next(fl_env_dadsr_t *env)
{
    if (env == NULL) {
        return 0.0f;
    }

    switch (env->stage) {
    case FL_ENV_DELAY:
        if (env->delay_remaining > 0u) {
            env->delay_remaining--;
        }
        if (env->delay_remaining == 0u) {
            env->stage = FL_ENV_ATTACK;
        }
        break;
    case FL_ENV_ATTACK: {
        const float target = (float)(1.0 + FL_ENV_OVERSHOOT_EPS);
        float c = env->attack_coeff * fl_env_curve_scale(env->level, env->attack_curve);
        if (c > 1.0f) { c = 1.0f; }
        env->level += (target - env->level) * c;
        if (env->level >= 1.0f) {
            env->level = 1.0f;
            if (env->hold_ms > 0.0f) {
                env->hold_remaining = (uint32_t)((double)env->hold_ms * 0.001 * env->sample_rate);
                env->stage = (env->hold_remaining > 0u) ? FL_ENV_HOLD : FL_ENV_DECAY;
            } else {
                env->stage = FL_ENV_DECAY;
            }
        }
        break;
    }
    case FL_ENV_HOLD:
        env->level = 1.0f;
        if (env->hold_remaining > 0u) {
            env->hold_remaining--;
        }
        if (env->hold_remaining == 0u) {
            env->stage = FL_ENV_DECAY;
        }
        break;
    case FL_ENV_DECAY: {
        float target = env->params.sustain - (float)FL_ENV_OVERSHOOT_EPS;
        float c = env->decay_coeff * fl_env_curve_scale(env->level, env->decay_curve);
        if (c > 1.0f) { c = 1.0f; }
        env->level += (target - env->level) * c;
        if (env->level <= env->params.sustain + FL_ENV_SETTLE_TOL) {
            env->level = env->params.sustain;
            env->stage = FL_ENV_SUSTAIN;
        }
        break;
    }
    case FL_ENV_SUSTAIN:
        env->level = env->params.sustain;
        break;
    case FL_ENV_RELEASE: {
        const float target = (float)(-FL_ENV_OVERSHOOT_EPS);
        float c = env->release_coeff * fl_env_curve_scale(env->level, env->release_curve);
        if (c > 1.0f) { c = 1.0f; }
        env->level += (target - env->level) * c;
        if (env->level <= FL_ENV_SETTLE_TOL) {
            env->level = 0.0f;
            env->stage = FL_ENV_IDLE;
        }
        break;
    }
    case FL_ENV_STEAL:
        env->level -= env->steal_step;
        if (env->level <= 0.0f) {
            env->level = 0.0f;
            env->stage = FL_ENV_IDLE;
        }
        break;
    case FL_ENV_IDLE:
    default:
        env->level = 0.0f;
        break;
    }

    if (!isfinite(env->level)) {
        env->level = 0.0f;
        env->stage = FL_ENV_IDLE;
    }
    return env->level;
}

int fl_env_dadsr_is_active(const fl_env_dadsr_t *env)
{
    if (env == NULL) {
        return 0;
    }
    return (env->stage != FL_ENV_IDLE) ? 1 : 0;
}

/* ------------------------------------------- Multi-Segment Envelope (MSEG) --- */
void fl_env_mseg_init(fl_env_mseg_t *mseg, double sample_rate)
{
    if (mseg == NULL) {
        return;
    }
    memset(mseg, 0, sizeof(*mseg));
    mseg->sample_rate = (isfinite(sample_rate) && sample_rate > 0.0) ? sample_rate : 48000.0;
    mseg->node_count = 3u;

    mseg->nodes[0].time_s = 0.01f;
    mseg->nodes[0].level = 1.0f;
    mseg->nodes[0].curve = 0.0f;
    mseg->nodes[0].flags = (uint8_t)FL_MSEG_FLAG_NONE;

    mseg->nodes[1].time_s = 0.20f;
    mseg->nodes[1].level = 0.5f;
    mseg->nodes[1].curve = 0.0f;
    mseg->nodes[1].flags = (uint8_t)FL_MSEG_FLAG_SUSTAIN;

    mseg->nodes[2].time_s = 0.15f;
    mseg->nodes[2].level = 0.0f;
    mseg->nodes[2].curve = 0.0f;
    mseg->nodes[2].flags = (uint8_t)FL_MSEG_FLAG_NONE;
}

void fl_env_mseg_set_node(fl_env_mseg_t *mseg, uint32_t idx, const fl_mseg_node_t *node)
{
    if (mseg == NULL || node == NULL || idx >= FL_MSEG_MAX_NODES) {
        return;
    }
    mseg->nodes[idx].time_s = fl_env_clampf(node->time_s, 0.001f, 30.0f);
    mseg->nodes[idx].level = fl_env_clampf(node->level, 0.0f, 1.0f);
    mseg->nodes[idx].curve = fl_env_clampf(node->curve, -4.0f, 4.0f);
    mseg->nodes[idx].flags = (uint8_t)(node->flags & 0x07u);
}

void fl_env_mseg_set_count(fl_env_mseg_t *mseg, uint32_t count)
{
    if (mseg == NULL) {
        return;
    }
    if (count < 2u) {
        count = 2u;
    } else if (count > FL_MSEG_MAX_NODES) {
        count = FL_MSEG_MAX_NODES;
    }
    mseg->node_count = count;
    if (mseg->seg_idx >= count) {
        mseg->seg_idx = 0u;
        mseg->seg_pos = 0.0f;
    }
}

void fl_env_mseg_set_bpm_sync(fl_env_mseg_t *mseg, double bpm, double beats_per_cycle)
{
    double safe_bpm;
    double safe_beats;
    double target_total_s;
    double cur_total_s = 0.0;
    double scale;
    uint32_t i;

    if (mseg == NULL || mseg->node_count == 0u) {
        return;
    }
    safe_bpm = (isfinite(bpm) && bpm >= 20.0 && bpm <= 300.0) ? bpm : 120.0;
    safe_beats = (isfinite(beats_per_cycle) && beats_per_cycle >= 0.0625 && beats_per_cycle <= 64.0)
                 ? beats_per_cycle : 1.0;
    target_total_s = safe_beats * (60.0 / safe_bpm);

    for (i = 0u; i < mseg->node_count; ++i) {
        cur_total_s += (double)fl_env_clampf(mseg->nodes[i].time_s, 0.001f, 30.0f);
    }
    if (cur_total_s <= 1.0e-6) {
        float each = fl_env_clampf((float)(target_total_s / (double)mseg->node_count), 0.001f, 30.0f);
        for (i = 0u; i < mseg->node_count; ++i) {
            mseg->nodes[i].time_s = each;
        }
        return;
    }
    scale = target_total_s / cur_total_s;
    for (i = 0u; i < mseg->node_count; ++i) {
        double scaled = (double)mseg->nodes[i].time_s * scale;
        mseg->nodes[i].time_s = fl_env_clampf((float)scaled, 0.001f, 30.0f);
    }
}

void fl_env_mseg_gate_on(fl_env_mseg_t *mseg)
{
    if (mseg == NULL) {
        return;
    }
    mseg->seg_idx = 0u;
    mseg->seg_pos = 0.0f;
    mseg->active = 1u;
    mseg->gate = 1u;
    mseg->holding_sustain = 0u;
}

void fl_env_mseg_gate_off(fl_env_mseg_t *mseg)
{
    if (mseg == NULL) {
        return;
    }
    mseg->gate = 0u;
    mseg->holding_sustain = 0u;
}

static uint32_t fl_mseg_find_loop_start(const fl_env_mseg_t *mseg, uint32_t end_idx)
{
    uint32_t i;
    for (i = 0u; i <= end_idx && i < mseg->node_count; ++i) {
        if ((mseg->nodes[i].flags & FL_MSEG_FLAG_LOOP_START) != 0u) {
            return i;
        }
    }
    return 0u;
}

float fl_env_mseg_next(fl_env_mseg_t *mseg)
{
    const fl_mseg_node_t *cur;
    float y0;
    float y1;
    float dur_s;
    float u;
    float gamma;
    float curved;

    if (mseg == NULL || !mseg->active || mseg->node_count == 0u) {
        return 0.0f;
    }
    if (mseg->holding_sustain) {
        return mseg->level;
    }

    cur = &mseg->nodes[mseg->seg_idx];
    y0 = (mseg->seg_idx == 0u) ? 0.0f : mseg->nodes[mseg->seg_idx - 1u].level;
    y1 = cur->level;
    dur_s = fl_env_clampf(cur->time_s, 0.001f, 30.0f);

    u = fl_env_clampf(mseg->seg_pos, 0.0f, 1.0f);
    gamma = powf(2.0f, fl_env_clampf(cur->curve, -4.0f, 4.0f));
    if (u <= 0.0f) {
        curved = 0.0f;
    } else if (u >= 1.0f) {
        curved = 1.0f;
    } else {
        curved = powf(u, gamma);
    }

    mseg->level = y0 + (y1 - y0) * curved;
    mseg->seg_pos += (float)(1.0 / ((double)dur_s * mseg->sample_rate));

    if (mseg->seg_pos >= 1.0f) {
        mseg->level = y1;
        mseg->seg_pos = 0.0f;

        if (mseg->gate && (cur->flags & FL_MSEG_FLAG_SUSTAIN) != 0u) {
            mseg->holding_sustain = 1u;
            if (mseg->seg_idx + 1u < mseg->node_count) {
                mseg->seg_idx++;
            }
        } else if (mseg->gate && (cur->flags & FL_MSEG_FLAG_LOOP_END) != 0u) {
            mseg->seg_idx = fl_mseg_find_loop_start(mseg, mseg->seg_idx);
        } else if (mseg->seg_idx + 1u < mseg->node_count) {
            mseg->seg_idx++;
        } else {
            mseg->active = 0u;
        }
    }

    if (!isfinite(mseg->level)) {
        mseg->level = 0.0f;
        mseg->active = 0u;
    }
    return mseg->level;
}
