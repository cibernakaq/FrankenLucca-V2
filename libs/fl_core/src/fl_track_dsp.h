/* SPDX-License-Identifier: Apache-2.0 */
/* Internal per-track Dual ZDF filter + 3-slot stereo FX insert processor. */

#ifndef FL_V2_TRACK_DSP_H
#define FL_V2_TRACK_DSP_H

#include <stdint.h>

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_fx.h"
#include "fl_v2/fl_params.h"
#include "fl_v2/fl_smat.h"
#include "fl_v2/fl_zdf_filter.h"

#define FL_TRACK_INSERT_SLOTS 3u

typedef struct fl_track_dsp {
    fl_zdf_filter_t zdf1_l;
    fl_zdf_filter_t zdf1_r;
    fl_zdf_filter_t zdf2_l;
    fl_zdf_filter_t zdf2_r;
    uint8_t         zdf1_was_enabled;
    uint8_t         zdf2_was_enabled;
    uint8_t         rsv[2];
    uint32_t        tail_rem;
    fl_fx_insert_t  ins[FL_TRACK_INSERT_SLOTS];
} fl_track_dsp_t;

void fl_track_dsp_init(fl_track_dsp_t *dsp, double sample_rate);
void fl_track_dsp_reset(fl_track_dsp_t *dsp);
void fl_track_dsp_process(fl_track_dsp_t *dsp,
                          const float params[FL_PARAM_COUNT],
                          const float mod_dsts[FL_MOD_DST_COUNT],
                          uint8_t preset_fx_mode,
                          float *io_l, float *io_r, uint32_t frames);

void fl_mutate_apply_params(fl_core_t *core, uint32_t track_idx,
                            const fl_mutate_config_t *cfg, uint32_t *rng_state);

#endif /* FL_V2_TRACK_DSP_H */
