/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 (dispatches to RTNeural BSD-3-Clause STL bridge) */
/* Real-time zero-heap stereo NN-PREAMP FX backed by RTNeural::ModelT (1->8->1 tanh MLP)
 * across 4 deterministic analog preamp profiles:
 *   0: Warm Triode   [0.00, 0.25)
 *   1: British Crunch[0.25, 0.50)
 *   2: Tape Sat      [0.50, 0.75)
 *   3: Modern HiGain [0.75, 1.00]
 * Zero mutable globals, zero heap allocations, memset-safe slab state. */

#include "fl_v2/fl_fx.h"
#include "fl_fx_rtneural_bridge.h"

#include <math.h>
#include <stddef.h>

void fl_nn_preamp_process_f32(fl_nn_preamp_st_t *st, float *io_l, float *io_r,
                              uint32_t frames, float fs,
                              float model01, float drive01, float bias01, float wet_mix)
{
    uint32_t profile_idx;
    if (st == NULL || io_l == NULL || io_r == NULL || frames == 0u) {
        return;
    }
    if (!isfinite(model01) || model01 < 0.25f) {
        profile_idx = 0u; /* Warm Triode */
    } else if (model01 < 0.50f) {
        profile_idx = 1u; /* British Crunch */
    } else if (model01 < 0.75f) {
        profile_idx = 2u; /* Tape Sat */
    } else {
        profile_idx = 3u; /* Modern HiGain */
    }

    fl_rtneural_process_slab_f32(st->h, st->lp, io_l, io_r, frames, fs,
                                 profile_idx, drive01, bias01, wet_mix);
}
