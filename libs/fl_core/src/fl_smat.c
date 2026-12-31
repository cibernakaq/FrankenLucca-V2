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

void fl_smat_init(fl_smat_t *smat)
{
    if (smat == NULL) {
        return;
    }
    memset(smat, 0, sizeof(*smat));
}

int fl_smat_set_slot(fl_smat_t *smat, uint32_t slot,
                     fl_mod_src_t src, fl_mod_dst_t dst,
                     fl_mod_src_t via_src, float amount)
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
    if (!isfinite(amount)) {
        return 0;
    }

    clamped = fl_smat_clampf(amount, -1.0f, 1.0f);
    smat->slots[slot].src = (uint8_t)src;
    smat->slots[slot].dst = (uint8_t)dst;
    smat->slots[slot].via_src = (uint8_t)via_src;
    smat->slots[slot].amount = clamped;
    smat->slots[slot].enabled = (src != FL_MOD_SRC_NONE && dst != FL_MOD_DST_NONE && clamped != 0.0f) ? 1u : 0u;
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
        if (!sl->enabled) {
            continue;
        }
        if (sl->src >= (uint8_t)FL_MOD_SRC_COUNT || sl->dst >= (uint8_t)FL_MOD_DST_COUNT) {
            continue;
        }
        s_val = srcs[sl->src];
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
