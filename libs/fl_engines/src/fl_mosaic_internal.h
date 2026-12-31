/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 mosaic_kernel.h) */
/* Internal declarations for #68 MOSAIC corpus-based concatenative synthesizer. */
#ifndef FL_V2_MOSAIC_INTERNAL_H
#define FL_V2_MOSAIC_INTERNAL_H

#include "fl_v2/fl_orig_dsp.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_MOSAIC_VOX_GRAINS  4u
#define FL_MOSAIC_BANKS       8u
#define FL_MOSAIC_ATOMS       64u
#define FL_MOSAIC_ATOM_LEN    512u
#define FL_MOSAIC_BANK_LEN    (FL_MOSAIC_ATOMS * FL_MOSAIC_ATOM_LEN)

enum {
    FL_MOSAIC_BANK_VOCAL  = 0u,
    FL_MOSAIC_BANK_GLASS  = 1u,
    FL_MOSAIC_BANK_PLUCK  = 2u,
    FL_MOSAIC_BANK_BRASS  = 3u,
    FL_MOSAIC_BANK_METAL  = 4u,
    FL_MOSAIC_BANK_TAPE   = 5u,
    FL_MOSAIC_BANK_ABYSS  = 6u,
    FL_MOSAIC_BANK_CHITIN = 7u
};

enum {
    FL_MOSAIC_LOCK_FREE = 0u,
    FL_MOSAIC_LOCK_SOFT = 1u,
    FL_MOSAIC_LOCK_HARD = 2u,
    FL_MOSAIC_LOCK_N    = 3u
};

typedef struct fl_mosaic_atom {
    float    cent;
    float    f0_est;
    float    flatness;
    float    rms;
    uint32_t offset;
    uint16_t len;
    uint16_t valid;
} fl_mosaic_atom_t;

typedef struct fl_mosaic_grain {
    float    pos;
    float    inc;
    float    env_ph;
    float    env_inc;
    float    gain;
    float    pan_l;
    float    pan_r;
    uint16_t atom_idx;
    uint8_t  bank_src;
    uint8_t  active;
} fl_mosaic_grain_t;

typedef struct fl_mosaic_voice {
    fl_mosaic_grain_t g[FL_MOSAIC_VOX_GRAINS];
    float             spawn_ph;
    float             cur_x;
    float             cur_y;
    float             walk_ph1;
    float             walk_ph2;
    float             brown_x;
    float             brown_y;
    float             walk_x;
    float             walk_y;
    float             dc_x;
    float             dc_y;
    float             dc_xs;
    float             dc_ys;
    flm_adaa2_t       adaa_l;
    flm_adaa2_t       adaa_s;
    uint32_t          rng;
    uint32_t          rr_k;
    uint8_t           inited;
    uint8_t           last_atom;
    uint8_t           rsv[2];
} fl_mosaic_voice_t;

typedef struct fl_mosaic_shared {
    int16_t          bank_pcm[FL_MOSAIC_BANKS][FL_MOSAIC_BANK_LEN];
    fl_mosaic_atom_t bank_atoms[FL_MOSAIC_BANKS][FL_MOSAIC_ATOMS];
} fl_mosaic_shared_t;

static inline uint32_t fl_mosaic_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x4D4F5341u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline float fl_mosaic_rand01(uint32_t *s)
{
    return (float)(fl_mosaic_rng(s) >> 8) * (1.0f / 16777216.0f);
}

static inline float fl_mosaic_rand_bi(uint32_t *s)
{
    return fl_mosaic_rand01(s) * 2.0f - 1.0f;
}

void     fl_mosaic_analyze_slice(const int16_t *pcm, uint32_t mask, uint32_t offset,
                                 uint16_t len, float fs, fl_mosaic_atom_t *out);
void     fl_mosaic_synth_bank(uint32_t b, int16_t *pcm_out, fl_mosaic_atom_t *atoms_out, float fs);
float    fl_mosaic_read_atom(const int16_t *pcm, uint32_t mask,
                             const fl_mosaic_atom_t *atom, float pos);
uint16_t fl_mosaic_knn_pick(const fl_mosaic_atom_t *atoms, float qx, float qy,
                            float rad01, uint32_t *rng, uint32_t *rr_k, uint8_t prev_atom);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_MOSAIC_INTERNAL_H */
