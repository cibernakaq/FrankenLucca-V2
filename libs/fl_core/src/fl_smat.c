/* SPDX-License-Identifier: Apache-2.0 */
#include "fl_v2/fl_smat.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

static float fl_smat_clampf(float x, float lo, float hi)
{
    if (!isfinite(x)) {
        return 0.0f;
    }
    if (x < lo) {
        return lo;
    }
    if (x > hi) {
        return hi;
    }
    return x;
}

static float fl_smat_apply_polarity(float x, uint8_t polarity)
{
    switch ((fl_mod_polarity_t)polarity) {
    case FL_MOD_POL_UNI:
        return fl_smat_clampf(0.5f * (x + 1.0f), 0.0f, 1.0f);
    case FL_MOD_POL_ABS:
        return fabsf(fl_smat_clampf(x, -1.0f, 1.0f));
    case FL_MOD_POL_GATE:
        return (x > 0.05f) ? 1.0f : 0.0f;
    case FL_MOD_POL_BI:
    default:
        return fl_smat_clampf(x, -1.0f, 1.0f);
    }
}

static float fl_smat_apply_curve(float x, uint8_t curve)
{
    float xc = fl_smat_clampf(x, -1.0f, 1.0f);
    switch ((fl_mod_curve_t)curve) {
    case FL_MOD_CURVE_EXP:
        return (xc >= 0.0f) ? (xc * xc) : -(xc * xc);
    case FL_MOD_CURVE_LOG:
        return (xc >= 0.0f) ? sqrtf(xc) : -sqrtf(-xc);
    case FL_MOD_CURVE_SCRV:
        return xc * (1.5f - 0.5f * xc * xc);
    case FL_MOD_CURVE_STEP:
        return floorf(xc * 4.0f + 0.5f) * 0.25f;
    case FL_MOD_CURVE_LIN:
    default:
        return xc;
    }
}

void fl_smat_init(fl_smat_t *smat)
{
    if (smat == NULL) {
        return;
    }
    memset(smat, 0, sizeof(*smat));
}

int fl_smat_set_slot_ex(fl_smat_t *smat, uint32_t slot,
                        fl_mod_src_t src, fl_mod_dst_t dst,
                        fl_mod_src_t via_src, float amount,
                        fl_mod_curve_t curve, fl_mod_polarity_t polarity,
                        uint8_t bypass)
{
    float clamped;
    if (smat == NULL || slot >= FL_SMAT_MAX_SLOTS) {
        return 0;
    }
    if ((int)src < 0 || src >= FL_MOD_SRC_COUNT) {
        return 0;
    }
    if ((int)dst < 0 || dst >= FL_MOD_DST_COUNT) {
        return 0;
    }
    if ((int)via_src < 0 || via_src >= FL_MOD_SRC_COUNT) {
        return 0;
    }
    if ((int)curve < 0 || curve >= FL_MOD_CURVE_COUNT) {
        return 0;
    }
    if ((int)polarity < 0 || polarity >= FL_MOD_POL_COUNT) {
        return 0;
    }
    if (!isfinite(amount)) {
        return 0;
    }

    clamped = fl_smat_clampf(amount, -1.0f, 1.0f);
    smat->slots[slot].src = (uint8_t)src;
    smat->slots[slot].dst = (uint8_t)dst;
    smat->slots[slot].via_src = (uint8_t)via_src;
    smat->slots[slot].curve = (uint8_t)curve;
    smat->slots[slot].polarity = (uint8_t)polarity;
    smat->slots[slot].bypass = bypass ? 1u : 0u;
    smat->slots[slot].rsv = 0u;
    smat->slots[slot].amount = clamped;
    smat->slots[slot].enabled = (src != FL_MOD_SRC_NONE && dst != FL_MOD_DST_NONE && clamped != 0.0f) ? 1u : 0u;
    return 1;
}

int fl_smat_set_slot(fl_smat_t *smat, uint32_t slot,
                     fl_mod_src_t src, fl_mod_dst_t dst,
                     fl_mod_src_t via_src, float amount)
{
    return fl_smat_set_slot_ex(smat, slot, src, dst, via_src, amount,
                               FL_MOD_CURVE_LIN, FL_MOD_POL_BI, 0u);
}

int fl_smat_set_slot_slew(fl_smat_t *smat, uint32_t slot,
                          float rise_ms, float fall_ms)
{
    if (smat == NULL || slot >= FL_SMAT_MAX_SLOTS) {
        return 0;
    }
    if (!isfinite(rise_ms) || !isfinite(fall_ms)) {
        return 0;
    }
    smat->slots[slot].slew_rise_ms = fl_smat_clampf(rise_ms, 0.0f, 5000.0f);
    smat->slots[slot].slew_fall_ms = fl_smat_clampf(fall_ms, 0.0f, 5000.0f);
    return 1;
}

void fl_smat_eval(const fl_smat_t *smat,
                  const float srcs[FL_MOD_SRC_COUNT],
                  float dsts[FL_MOD_DST_COUNT])
{
    uint32_t i;
    if (dsts == NULL) {
        return;
    }
    for (i = 0u; i < (uint32_t)FL_MOD_DST_COUNT; ++i) {
        dsts[i] = 0.0f;
    }
    if (smat == NULL || srcs == NULL) {
        return;
    }

    for (i = 0u; i < FL_SMAT_MAX_SLOTS; ++i) {
        const fl_smat_slot_t *sl = &smat->slots[i];
        float s_val;
        float via_val;
        float contrib;
        if (!sl->enabled || sl->bypass) {
            continue;
        }
        if (sl->src >= (uint8_t)FL_MOD_SRC_COUNT || sl->dst >= (uint8_t)FL_MOD_DST_COUNT) {
            continue;
        }
        s_val = fl_smat_apply_polarity(srcs[sl->src], sl->polarity);
        s_val = fl_smat_apply_curve(s_val, sl->curve);
        if (sl->via_src != (uint8_t)FL_MOD_SRC_NONE && sl->via_src < (uint8_t)FL_MOD_SRC_COUNT) {
            via_val = srcs[sl->via_src];
        } else {
            via_val = 1.0f;
        }
        contrib = s_val * via_val * sl->amount;
        if (isfinite(contrib)) {
            dsts[sl->dst] += contrib;
        }
    }
}

void fl_smat_eval_rt(fl_smat_t *smat,
                     const float srcs[FL_MOD_SRC_COUNT],
                     float dsts[FL_MOD_DST_COUNT],
                     double dt_sec)
{
    uint32_t i;
    int valid_dt;
    if (dsts == NULL) {
        return;
    }
    for (i = 0u; i < (uint32_t)FL_MOD_DST_COUNT; ++i) {
        dsts[i] = 0.0f;
    }
    if (smat == NULL || srcs == NULL) {
        return;
    }
    valid_dt = (isfinite(dt_sec) && dt_sec > 0.0) ? 1 : 0;

    for (i = 0u; i < FL_SMAT_MAX_SLOTS; ++i) {
        fl_smat_slot_t *sl = &smat->slots[i];
        float s_val;
        float via_val;
        float target;
        float out_val;
        if (!sl->enabled || sl->bypass) {
            continue;
        }
        if (sl->src >= (uint8_t)FL_MOD_SRC_COUNT || sl->dst >= (uint8_t)FL_MOD_DST_COUNT) {
            continue;
        }
        s_val = fl_smat_apply_polarity(srcs[sl->src], sl->polarity);
        s_val = fl_smat_apply_curve(s_val, sl->curve);
        if (sl->via_src != (uint8_t)FL_MOD_SRC_NONE && sl->via_src < (uint8_t)FL_MOD_SRC_COUNT) {
            via_val = srcs[sl->via_src];
        } else {
            via_val = 1.0f;
        }
        target = s_val * via_val * sl->amount;
        if (!isfinite(target)) {
            target = 0.0f;
        }

        if (valid_dt && (sl->slew_rise_ms > 0.0f || sl->slew_fall_ms > 0.0f)) {
            float tc_ms = (target >= sl->slew_state) ? sl->slew_rise_ms : sl->slew_fall_ms;
            if (tc_ms <= 0.01f) {
                sl->slew_state = target;
            } else {
                double tc_s = (double)tc_ms * 0.001;
                float alpha = (float)(1.0 - exp(-dt_sec / tc_s));
                if (!isfinite(alpha) || alpha > 1.0f) { alpha = 1.0f; }
                if (alpha < 0.0f) { alpha = 0.0f; }
                sl->slew_state += alpha * (target - sl->slew_state);
                if (!isfinite(sl->slew_state)) { sl->slew_state = target; }
            }
            out_val = sl->slew_state;
        } else {
            sl->slew_state = target;
            out_val = target;
        }
        dsts[sl->dst] += out_val;
    }
}
