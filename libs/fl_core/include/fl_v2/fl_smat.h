/* SPDX-License-Identifier: Apache-2.0 */
/* Per-instance Modulation Matrix (SMAT) for FrankenLucca V2. */

#ifndef FL_V2_SMAT_H
#define FL_V2_SMAT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FL_SMAT_MAX_SLOTS 16u

typedef enum fl_mod_src {
    FL_MOD_SRC_NONE         = 0,
    FL_MOD_SRC_ENV_AMP      = 1,
    FL_MOD_SRC_ENV_MOD      = 2,
    FL_MOD_SRC_MSEG         = 3,
    FL_MOD_SRC_LFO1         = 4,
    FL_MOD_SRC_LFO2         = 5,
    FL_MOD_SRC_VELOCITY     = 6,
    FL_MOD_SRC_MPE_PRESSURE = 7,
    FL_MOD_SRC_MPE_SLIDE    = 8,
    FL_MOD_SRC_MPE_PITCH    = 9,
    FL_MOD_SRC_KEYTRACK     = 10,
    FL_MOD_SRC_MOD_WHEEL    = 11,
    FL_MOD_SRC_COUNT
} fl_mod_src_t;

typedef enum fl_mod_dst {
    FL_MOD_DST_NONE            = 0,
    FL_MOD_DST_PITCH_SEMITONES = 1,
    FL_MOD_DST_DETUNE_CENTS    = 2,
    FL_MOD_DST_PULSE_WIDTH     = 3,
    FL_MOD_DST_AMP_GAIN        = 4,
    FL_MOD_DST_PAN             = 5,
    FL_MOD_DST_LFO1_RATE       = 6,
    FL_MOD_DST_COUNT
} fl_mod_dst_t;

typedef struct fl_smat_slot {
    uint8_t src;
    uint8_t dst;
    uint8_t via_src;
    uint8_t enabled;
    float   amount;
} fl_smat_slot_t;

typedef struct fl_smat {
    fl_smat_slot_t slots[FL_SMAT_MAX_SLOTS];
} fl_smat_t;

void fl_smat_init(fl_smat_t *smat);
int  fl_smat_set_slot(fl_smat_t *smat, uint32_t slot,
                      fl_mod_src_t src, fl_mod_dst_t dst,
                      fl_mod_src_t via_src, float amount);
void fl_smat_eval(const fl_smat_t *smat,
                  const float srcs[FL_MOD_SRC_COUNT],
                  float dsts[FL_MOD_DST_COUNT]);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_SMAT_H */
