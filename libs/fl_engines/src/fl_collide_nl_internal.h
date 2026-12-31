/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 collide_nl_kernel.h) */
#ifndef FL_V2_COLLIDE_NL_INTERNAL_H
#define FL_V2_COLLIDE_NL_INTERNAL_H

#include "fl_v2/fl_orig_dsp.h"
#include "fl_v2/fl_orig_wdf.h"

#define FL_COLLIDE_BODY_A 6u
#define FL_COLLIDE_BODY_B 4u
#define FL_COLLIDE_TOPOS  7u

enum {
    FL_COLLIDE_TOPO_PLT_BAR = 0,
    FL_COLLIDE_TOPO_TWN_PLT,
    FL_COLLIDE_TOPO_RAT_STR,
    FL_COLLIDE_TOPO_ABY_HUL,
    FL_COLLIDE_TOPO_TEC_BEM,
    FL_COLLIDE_TOPO_CHN_SPR,
    FL_COLLIDE_TOPO_STK_SLP
};

typedef struct fl_collide_topo_spec {
    float ratioA[FL_COLLIDE_BODY_A];
    float ratioB[FL_COLLIDE_BODY_B];
    float wA[FL_COLLIDE_BODY_A];
    float wB[FL_COLLIDE_BODY_B];
    float ampA[FL_COLLIDE_BODY_A];
    float ampB[FL_COLLIDE_BODY_B];
    float damp_scale;
    float gap_scale;
    float stiff_stretch;
} fl_collide_topo_spec_t;

typedef struct fl_collide_nl_vst {
    float           uA[FL_COLLIDE_BODY_A];
    float           vA[FL_COLLIDE_BODY_A];
    float           uB[FL_COLLIDE_BODY_B];
    float           vB[FL_COLLIDE_BODY_B];
    float           psi;
    float           psi_self;
    float           exc_phase;
    float           exc_inc;
    float           exc_amp;
    float           bow_ph;
    float           lugre_z;
    float           lugre_ph;
    float           vel01;
    float           dt;
    float           dc_xl, dc_yl;
    float           dc_xr, dc_yr;
    float           n_lp;
    float           adaa_l_x1, adaa_l_F1;
    float           adaa_r_x1, adaa_r_F1;
    float           fade_l, fade_r;
    float           last_l, last_r;
    float           poly_gain_prev;
    float           bow_env;
    float           stks_env;
    fl_tpt_smooth_t sm_mass;
    fl_tpt_smooth_t sm_stiff;
    fl_tpt_smooth_t sm_nl;
    fl_tpt_smooth_t sm_col;
    fl_tpt_smooth_t sm_damp;
    fl_tpt_smooth_t sm_sc;
    fl_tpt_smooth_t sm_wid;
    uint32_t        rng;
    uint16_t        fade_rem;
    uint8_t         inited;
    uint8_t         rsv;
} fl_collide_nl_vst_t;

extern const fl_collide_topo_spec_t FL_COLLIDE_TOPO[FL_COLLIDE_TOPOS];

#endif /* FL_V2_COLLIDE_NL_INTERNAL_H */
