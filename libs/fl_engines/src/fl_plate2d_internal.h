/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 plate_2d_kernel.h) */
/* Internal per-voice isolated 20x20 Kirchhoff-Love FDTD plate declarations. */
#ifndef FL_V2_PLATE2D_INTERNAL_H
#define FL_V2_PLATE2D_INTERNAL_H

#include "fl_v2/fl_orig_dsp.h"
#include "fl_v2/fl_orig_wdf.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_P2D_NX    20u
#define FL_P2D_NY    20u
#define FL_P2D_MODES 4u
#define FL_P2D_CTL   32u
#define FL_P2D_MAT_N 10u

enum {
    FL_P2D_MAT_STEEL = 0,
    FL_P2D_MAT_BRONZE,
    FL_P2D_MAT_GLASS,
    FL_P2D_MAT_MYLAR,
    FL_P2D_MAT_CALFSKIN,
    FL_P2D_MAT_GONG,
    FL_P2D_MAT_TAKO,
    FL_P2D_MAT_CYMBAL,
    FL_P2D_MAT_WOODBX,
    FL_P2D_MAT_RATTLE
};

typedef struct fl_plate2d_voice {
    float           u[FL_P2D_NX][FL_P2D_NY];
    float           u1[FL_P2D_NX][FL_P2D_NY];
    float           lap1[FL_P2D_NX][FL_P2D_NY];
    float           exc_grid[FL_P2D_NX][FL_P2D_NY];
    float           s1[FL_P2D_MODES];
    float           s2[FL_P2D_MODES];
    float           exc_env;
    float           pitch_drop;
    float           bow_ph;
    float           vel01;
    float           dt;
    float           px;
    float           py;
    float           helm_s1;
    float           helm_s2;
    float           bordon_s1;
    float           bordon_s2;
    float           bordon_env;
    float           rattle_env;
    float           rms_sq;
    float           exc_hp_z;
    fl_tpt_smooth_t sm_stiff;
    fl_tpt_smooth_t sm_damp;
    fl_tpt_smooth_t sm_pos;
    fl_tpt_smooth_t sm_hard;
    fl_tpt_smooth_t sm_inharm;
    fl_tpt_smooth_t sm_pickup;
    fl_tpt_smooth_t sm_wid;
    float           plate_energy;
    float           rms_env;
    float           env_gate;
    float           dc_xl;
    float           dc_yl;
    float           dc_xr;
    float           dc_yr;
    float           pick_lp_l;
    float           pick_lp_r;
    uint32_t        rng;
    uint16_t        scrape_left;
    uint16_t        scrape_cd;
    uint8_t         inited;
    uint8_t         rsv[3];
} fl_plate2d_voice_t;

extern const float FL_P2D_MODE_RATIOS[FL_P2D_MAT_N][FL_P2D_MODES];
extern const FL_ALIGN16 float FL_P2D_MASK[2][FL_P2D_NX][FL_P2D_NY];

static inline float fl_p2d_flushf(float x)
{
    if (!(x >= -32.0f && x <= 32.0f)) {
        return 0.0f;
    }
    return flm_flush(x);
}

static inline float fl_p2d_rng_uni(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x50324432u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return (float)(x & 0xFFFFu) * (1.0f / 32768.0f) - 1.0f;
}

static inline int fl_p2d_is_circular(uint32_t mat)
{
    return (mat == FL_P2D_MAT_MYLAR || mat == FL_P2D_MAT_CALFSKIN ||
            mat == FL_P2D_MAT_GONG  || mat == FL_P2D_MAT_TAKO ||
            mat == FL_P2D_MAT_CYMBAL || mat == FL_P2D_MAT_RATTLE);
}

static inline int fl_p2d_is_free_rim(uint32_t mat)
{
    return (mat == FL_P2D_MAT_GONG || mat == FL_P2D_MAT_CYMBAL || mat == FL_P2D_MAT_STEEL);
}

void fl_p2d_inject_strike(fl_plate2d_voice_t *v, uint32_t mat,
                          float px, float py, float hard01, float amp);
void fl_p2d_step_mesh(fl_plate2d_voice_t *v, uint32_t mat, float lam2, float mu2,
                      float sig0, float sig1, float inharm01,
                      float lx, float ly, float rx, float ry,
                      float *out_l, float *out_r);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_PLATE2D_INTERNAL_H */
