/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq) */
/* Clean-room C11 ports of solo-authored sequencing kernels:
 *  - Aksak non-isochronous additive meters & Friberg-Sundstrom (2002) swing
 *  - Exact Bresenham M:N rational polyrhythm clock
 *  - Nancarrow / Reich 4-head RT temporal canon lane
 *  - Global harmonic Chord Conductor (18 qualities, 8 presets, voice-leading)
 *  - Symbolic Groove humanization (5 styles) & bit-exact masked FGG inpainting */

#ifndef FL_V2_SEQ_KERNELS_H
#define FL_V2_SEQ_KERNELS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* --- 1. Aksak Additive Meters & FS2002 Swing --- */
enum fl_aksak_mode {
    FL_AKSAK_OFF   = 0,
    FL_AKSAK_223   = 1, /* 7/8  Rachenitsa / Balkan 2+2+3 */
    FL_AKSAK_322   = 2, /* 7/8  Kalamatianos 3+2+2 */
    FL_AKSAK_232   = 3, /* 7/8  2+3+2 */
    FL_AKSAK_2223  = 4, /* 9/8  Karsilamas 2+2+2+3 */
    FL_AKSAK_3222  = 5, /* 9/8  3+2+2+2 */
    FL_AKSAK_332   = 6, /* 8/8  Tresillo / Bulgarian 3+3+2 */
    FL_AKSAK_22322 = 7, /* 11/8 Kopanitsa 2+2+3+2+2 */
    FL_AKSAK_COUNT = 8
};

/** Return static display name string from `fl_aksak_mode_name`. [Thread-safe] */
const char *fl_aksak_mode_name(uint8_t mode);
uint32_t    fl_aksak_step_len_for_mode(uint8_t mode, uint32_t idx, uint32_t base_len);
int32_t     fl_fs2002_swing_delta(int32_t bpm, int32_t sw_pct, uint32_t base_period);

/* --- 2. M:N Rational Polyrhythm Clock --- */
typedef struct fl_poly_clk {
    uint8_t  num;
    uint8_t  den;
    uint32_t acc;
} fl_poly_clk_t;

/** Reset `fl_poly_clk_reset` internal states without reallocating. [RT-safe] */
void     fl_poly_clk_reset(fl_poly_clk_t *p);
void     fl_poly_clk_set(fl_poly_clk_t *p, uint8_t num, uint8_t den);
uint32_t fl_poly_clk_scale(fl_poly_clk_t *p, uint32_t n);

/* --- 3. 4-Head RT Temporal Canon (Nancarrow ratios & Reich phase drift) --- */
#define FL_CANON_HEADS 4u

enum fl_canon_dir {
    FL_CANON_FWD  = 0,
    FL_CANON_REV  = 1,
    FL_CANON_PING = 2
};

typedef struct fl_canon_head {
    uint8_t  enabled;
    uint8_t  speed_idx;    /* [0..9]: 1/4x, 1/2x, 3/4x, 1x, 1.5x, 2x, 4:5, 5:4, sqrt(2), phi */
    uint8_t  dir;          /* FL_CANON_FWD/REV/PING */
    int8_t   transpose;    /* semitones */
    uint16_t offset;       /* step offset */
    uint8_t  vel_scale;    /* percentage [0..200] */
    int8_t   drift_pct;    /* continuous Reich drift [-100..+100] */
    uint32_t acc_q8;
    uint16_t cur_step;
    uint8_t  rev_flag;
    uint8_t  last_note;
    uint8_t  last_notes[4];
} fl_canon_head_t;

typedef struct fl_canon_lane {
    uint8_t         master_on;
    fl_canon_head_t head[FL_CANON_HEADS];
} fl_canon_lane_t;

/** Reset `fl_canon_lane_reset` internal states without reallocating. [RT-safe] */
void     fl_canon_lane_reset(fl_canon_lane_t *ct);
void     fl_canon_lane_reset_rt(fl_canon_lane_t *ct);
uint32_t fl_canon_speed_q16(const fl_canon_head_t *hd);
/** Core API `fl_canon_step_next` (see header contract & docs/ACADEMIC_REFERENCES.md). */
uint16_t fl_canon_step_next(fl_canon_head_t *hd, uint32_t slen);
int      fl_canon_lane_advance_samples(fl_canon_lane_t *ct, uint32_t hi, uint32_t n,
                                       uint32_t period_samp, uint32_t slen, uint16_t *step_out);
/** Core API `fl_canon_lane_advance_head` (see header contract & docs/ACADEMIC_REFERENCES.md). */
int      fl_canon_lane_advance_head(fl_canon_lane_t *ct, uint32_t hi, uint32_t slen,
                                    uint16_t *step_out);

/* --- 4. Global Harmonic Chord Conductor --- */
#define FL_CCOND_MAX_SLOTS 16u
#define FL_CCOND_QUAL_N    18u
#define FL_CCOND_PRESET_N  8u

enum fl_ccond_vl {
    FL_CCOND_VL_STRICT  = 0,
    FL_CCOND_VL_NEAREST = 1,
    FL_CCOND_VL_BASS    = 2
};

typedef struct fl_ccond_slot {
    uint8_t root;      /* [0..11] */
    uint8_t quality;   /* [0..17] */
    uint8_t inversion; /* [0..3] */
    uint8_t bars;      /* [1..16] */
} fl_ccond_slot_t;

typedef struct fl_chord_cond {
    uint8_t         enabled;
    uint8_t         follow_mask; /* 8-bit track mask */
    uint8_t         voice_lead;  /* FL_CCOND_VL_* */
    uint8_t         count;
    uint8_t         cur_slot;
    uint8_t         preset_idx;
    uint8_t         rsv[2];
    fl_ccond_slot_t slots[FL_CCOND_MAX_SLOTS];
} fl_chord_cond_t;

/** Return static display name string from `fl_ccond_qual_name`. [Thread-safe] */
const char *fl_ccond_qual_name(uint32_t quality);
const char *fl_ccond_preset_name(uint32_t preset_idx);
uint16_t    fl_ccond_qual_mask(uint32_t quality);
/** Reset `fl_ccond_reset` internal states without reallocating. [RT-safe] */
void        fl_ccond_reset(fl_chord_cond_t *cc);
void        fl_ccond_load_preset(fl_chord_cond_t *cc, uint32_t idx);
void        fl_ccond_eval_bar(fl_chord_cond_t *cc, uint32_t bar_idx);
/** Core API `fl_ccond_apply` (see header contract & docs/ACADEMIC_REFERENCES.md). */
int32_t     fl_ccond_apply(const fl_chord_cond_t *cc, uint32_t lane, int32_t note);

/* --- 5. Symbolic Groove & Masked FGG Inpainting --- */
uint32_t fl_sg_extract_scale(uint16_t mask, uint8_t pcs[12]);
uint8_t  fl_sg_snap_mask(int32_t note, uint8_t root, uint16_t mask);
void     fl_sg_humanize_groove(uint8_t style, uint8_t strength_pct,
                               const uint8_t in_vel[16],
                               int8_t out_nudge64[16], uint8_t out_vel[16]);
/** Core API `fl_sg_inpaint` (see header contract & docs/ACADEMIC_REFERENCES.md). */
uint32_t fl_sg_inpaint(uint32_t slen, uint32_t mask_start, uint32_t mask_end,
                       uint8_t density_pct, uint8_t root, uint16_t scale_mask,
                       uint32_t seed, uint8_t *notes_io, uint8_t *vels_io);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_SEQ_KERNELS_H */
