/* SPDX-License-Identifier: Apache-2.0 */
/* G3:GEN LAB — deterministic clean-room generative & editing engine for fl_seq_t. */

#ifndef FL_V2_GEN_LAB_H
#define FL_V2_GEN_LAB_H

#include <stddef.h>
#include <stdint.h>

#include "fl_v2/fl_seq.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum fl_gen_scale {
    FL_GEN_SCALE_CHROMATIC        = 0,
    FL_GEN_SCALE_MAJOR            = 1,
    FL_GEN_SCALE_MINOR_NATURAL    = 2,
    FL_GEN_SCALE_DORIAN           = 3,
    FL_GEN_SCALE_PHRYGIAN         = 4,
    FL_GEN_SCALE_LYDIAN           = 5,
    FL_GEN_SCALE_MIXOLYDIAN       = 6,
    FL_GEN_SCALE_HARMONIC_MINOR   = 7,
    FL_GEN_SCALE_PENTATONIC_MINOR = 8,
    FL_GEN_SCALE_HEXATONIC_AUG    = 9,
    FL_GEN_SCALE_OCTATONIC_HW     = 10,
    FL_GEN_SCALE_COUNT
} fl_gen_scale_t;

typedef enum fl_gen_algo {
    FL_GEN_ALGO_AKSAK           = 0,
    FL_GEN_ALGO_FL_PAT_V2       = 1,
    FL_GEN_ALGO_SYMBOLIC_GROOVE = 2,
    FL_GEN_ALGO_POLYRHYTHM      = 3,
    FL_GEN_ALGO_CANON           = 4,
    FL_GEN_ALGO_CHORD_COND      = 5,
    FL_GEN_ALGO_TONNETZ_MACRO   = 6,
    FL_GEN_ALGO_ACAD_MARKOV     = 7,
    FL_GEN_ALGO_ACAD_LSYSTEM    = 8,
    FL_GEN_ALGO_FRONTIER_CHAOS  = 9,
    FL_GEN_ALGO_ORACL           = 10, /* Factor Oracle recombination */
    FL_GEN_ALGO_WITEK           = 11, /* Witek syncopation curve */
    FL_GEN_ALGO_XRONO           = 12, /* Xronomorph / 64-bit Aksak */
    FL_GEN_ALGO_SERIS           = 13, /* 12-tone Serial P/I/R/RI */
    FL_GEN_ALGO_MORPH           = 14, /* 1D Optimal Transport rhythm morph */
    FL_GEN_ALGO_VITER           = 15, /* HMM Viterbi harmonic decoding */
    FL_GEN_ALGO_PCFG            = 16, /* Rohrmeier (2011) PCFG tonal syntax */
    FL_GEN_ALGO_SCHIL           = 17, /* Schillinger interference resultants */
    FL_GEN_ALGO_HAWKS           = 18, /* Hawkes self-exciting point process */
    FL_GEN_ALGO_XENAK           = 19, /* Xenakis Weibull IOI + Cauchy cloud */
    FL_GEN_ALGO_VOSS1F          = 20, /* Voss-McCartney 1/f melodic contour */
    FL_GEN_ALGO_MAPEL           = 21, /* MAP-Elites 6x6 quality-diversity */
    FL_GEN_ALGO_CHIMR           = 22, /* Kuramoto Chimera + Izhikevich SNN */
    FL_GEN_ALGO_HILBR           = 23, /* Hilbert curve d2xy Tonnetz walk */
    FL_GEN_ALGO_PETRI           = 24, /* Concurrent 12-place Petri Net */
    FL_GEN_ALGO_COUNT
} fl_gen_algo_t;

typedef enum fl_triad_quality {
    FL_TRIAD_MAJOR = 0,
    FL_TRIAD_MINOR = 1
} fl_triad_quality_t;

typedef enum fl_nr_op {
    FL_NR_OP_P = 0,
    FL_NR_OP_L = 1,
    FL_NR_OP_R = 2
} fl_nr_op_t;

typedef struct fl_triad {
    uint8_t            root_pc; /* [0..11] */
    fl_triad_quality_t quality;
} fl_triad_t;

#define FL_GEN_CANON_INVERT     (1u << 0)
#define FL_GEN_CANON_RETROGRADE (1u << 1)

typedef struct fl_gen_config {
    fl_gen_algo_t  algo;
    uint32_t       seed;
    uint32_t       length;          /* [1..1024] */
    uint8_t        root_note;       /* MIDI [0..127] */
    fl_gen_scale_t scale;
    uint32_t       pulses;          /* [0..length], 0 = derive from density */
    int32_t        rotation;        /* cyclic shift (or canon delay) */
    float          density;         /* [0.0..1.0] */
    float          accent;          /* [0.0..1.0] */
    float          groove_amount;   /* [0.0..1.0] */
    float          ratchet_prob;    /* [0.0..1.0] */
    float          step_prob;       /* [0.0..1.0] */
    float          chaos_r;         /* logistic r [3.57..3.999] or Markov temp [0.25..2.5] */
    uint8_t        poly_m;          /* [1..16] */
    uint8_t        poly_n;          /* [1..16] */
    uint8_t        src_track;       /* [0..3] for Canon */
    uint8_t        canon_flags;     /* FL_GEN_CANON_* */
    int8_t         canon_transpose; /* [-48..+48] */
    uint8_t        chord_rate;      /* steps per chord [1..64] */
    uint8_t        tonnetz_mode;    /* 0=PLR walk, 1=hexatonic PL, 2=octatonic PR */
    uint8_t        markov_order;    /* 1 or 2 */
    uint8_t        lsys_depth;      /* [1..6] */
    uint8_t        enable_plocks;   /* 0 or 1 */
    uint8_t        p_lock_param;    /* fl_param_id_t index */
    uint8_t        rsv;
} fl_gen_config_t;

typedef enum fl_gen_edit_op {
    FL_GEN_EDIT_ROTATE         = 0,
    FL_GEN_EDIT_INVERT         = 1,
    FL_GEN_EDIT_RETROGRADE     = 2,
    FL_GEN_EDIT_DENSITY        = 3,
    FL_GEN_EDIT_HUMANIZE       = 4,
    FL_GEN_EDIT_MUTATE         = 5,
    FL_GEN_EDIT_QUANTIZE_SCALE = 6,
    FL_GEN_EDIT_COUNT
} fl_gen_edit_op_t;

typedef struct fl_gen_edit_params {
    fl_gen_edit_op_t op;
    uint32_t         seed;
    int32_t          shift_steps; /* ROTATE */
    uint8_t          axis_note;   /* INVERT (0 = auto mean active pitch) */
    uint8_t          root_note;   /* QUANTIZE_SCALE */
    fl_gen_scale_t   scale;       /* QUANTIZE_SCALE */
    float            amount;      /* DENSITY [-1..1], HUMANIZE/MUTATE [0..1] */
} fl_gen_edit_params_t;

/* Default parameter initialization. */
void fl_gen_config_default(fl_gen_config_t *cfg, fl_gen_algo_t algo);

/* Euclidean Bjorklund rhythm generator. Returns exact onset count. */
uint32_t fl_gen_bjorklund(uint32_t pulses, uint32_t steps, int32_t rotation,
                          uint8_t *out_mask);

/* Scale quantizer returning nearest MIDI pitch in [0..127]. */
uint8_t fl_gen_quantize_note(int32_t raw_note, uint8_t root_note, fl_gen_scale_t scale);

/* Neo-Riemannian P/L/R involutions and triad realization. */
fl_triad_t fl_gen_nr_apply(fl_triad_t triad, fl_nr_op_t op);
void       fl_gen_triad_pitches(fl_triad_t triad, uint8_t base_octave_midi,
                                uint8_t out_notes[3]);

/* Table-driven track generation, 4/8-track ensemble harmony, and non-destructive editing. */
int fl_gen_generate_track(fl_seq_t *seq, uint32_t track, const fl_gen_config_t *cfg);
int fl_gen_generate_ensemble(fl_seq_t *seq, const fl_gen_config_t *cfg);
int fl_gen_edit_track(fl_seq_t *seq, uint32_t track, const fl_gen_edit_params_t *params);

/* Wave 5 priority generators: 64-bit Aksak mask, FL-PAT v2 parser, 8-track macro composer. */
uint64_t fl_gen_aksak64_mask(const uint8_t *group_lens, uint32_t group_count, uint32_t steps);
int      fl_gen_parse_fl_pat_v2(const char *pat, fl_seq_t *seq, uint32_t track,
                                uint8_t root_note, fl_gen_scale_t scale);
/** Core API `fl_gen_generate_priority` (see header contract & docs/ACADEMIC_REFERENCES.md). */
int      fl_gen_generate_priority(fl_seq_t *seq, uint32_t track, const fl_gen_config_t *cfg);
int      fl_gen_macro_compose(fl_seq_t *seq, uint32_t seed, uint8_t root_note,
                              fl_gen_scale_t scale, uint32_t bar_steps);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_GEN_LAB_H */
