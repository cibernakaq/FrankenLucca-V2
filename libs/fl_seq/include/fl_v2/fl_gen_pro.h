/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Unified GEN LAB PRO v2.7.0 clean-room expansion:
 *  - 9 live stream generators (< 2 us/step): TURNG, BOUNC, CNSTL, SERIS,
 *    ANSWR, MORPH, AWAKE, QUAD, POLY
 *  - LABYRINTH dual 8/16-bit bit-flipping shift-register sequencer
 *  - 13 classic / math / spatial generators: GRIDS, MARBL, TB3PO, CA 1D,
 *    CNTPT, SIEVE, MESSN, V-LDR, LIFE2, PENDL, BOIDS, RUNGL, GENET
 *  - Total unified GEN LAB PRO algorithms = 31 + 23 = 54
 *  - FL-ARCHITECT 8-track song generator (15 styles, 4 meters, SPEAC+ITPRA,
 *    non-destructive SWAP, per-track CMT 1B..64B & UNDO)
 *  - Read-only fl_gen_vis_snapshot_t for real-time Core & DECK animations. */

#ifndef FL_V2_GEN_PRO_H
#define FL_V2_GEN_PRO_H

#include <stdint.h>

#include "fl_v2/fl_gen_lab_ext.h"
#include "fl_v2/fl_seq.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum fl_gen_pro_algo {
    /* 10 live stream engines (31..40) */
    FL_GEN_PRO_TURNG     = 31,
    FL_GEN_PRO_BOUNC     = 32,
    FL_GEN_PRO_CNSTL     = 33,
    FL_GEN_PRO_SERIS     = 34,
    FL_GEN_PRO_ANSWR     = 35,
    FL_GEN_PRO_MORPH     = 36,
    FL_GEN_PRO_AWAKE     = 37,
    FL_GEN_PRO_QUAD      = 38,
    FL_GEN_PRO_POLY      = 39,
    FL_GEN_PRO_LABYRINTH = 40,
    /* 13 classic / mathematical / spatial engines (41..53) */
    FL_GEN_PRO_GRIDS     = 41,
    FL_GEN_PRO_MARBL     = 42,
    FL_GEN_PRO_TB3PO     = 43,
    FL_GEN_PRO_CA1D      = 44,
    FL_GEN_PRO_CNTPT     = 45,
    FL_GEN_PRO_SIEVE     = 46,
    FL_GEN_PRO_MESSN     = 47,
    FL_GEN_PRO_VLDR      = 48,
    FL_GEN_PRO_LIFE2     = 49,
    FL_GEN_PRO_PENDL     = 50,
    FL_GEN_PRO_BOIDS     = 51,
    FL_GEN_PRO_RUNGL     = 52,
    FL_GEN_PRO_GENET     = 53,
    FL_GEN_PRO_TOTAL     = 54
} fl_gen_pro_algo_t;

typedef enum fl_gen_run_mode {
    FL_GEN_RUN_PRINT  = 0,
    FL_GEN_RUN_LIVE   = 1,
    FL_GEN_RUN_AUTO_S = 2
} fl_gen_run_mode_t;

typedef enum fl_arch_meter {
    FL_ARCH_METER_4_4       = 0,
    FL_ARCH_METER_POLY_3457 = 1,
    FL_ARCH_METER_AKSAK     = 2,
    FL_ARCH_METER_AMB_ENO   = 3
} fl_arch_meter_t;

typedef enum fl_speac_state {
    FL_SPEAC_STMT = 0,
    FL_SPEAC_EXT  = 1,
    FL_SPEAC_ANT  = 2,
    FL_SPEAC_CLMX = 3,
    FL_SPEAC_CONS = 4
} fl_speac_state_t;

typedef struct fl_labyrinth_seq {
    uint16_t reg_a;
    uint16_t reg_b;
    uint8_t  bits_a;      /* 2..16 */
    uint8_t  bits_b;      /* 2..16 */
    uint8_t  chained;     /* 0=parallel, 1=chained 16-step */
    uint8_t  freeze;      /* 0=run, 1=buffer freeze */
    float    corrupt;     /* 0..1 bit-flip probability */
    uint32_t rng;
} fl_labyrinth_seq_t;

typedef struct fl_gen_live_state {
    uint32_t           turing_reg;
    float              bounce_x, bounce_y, bounce_vx, bounce_vy;
    float              constel_ph[4];
    int32_t            series_idx;
    uint8_t            answer_ring[64];
    uint8_t            answer_pos;
    uint8_t            awake_a, awake_b;
    uint8_t            quad_grid[4][4];
    uint8_t            quad_col;
    uint8_t            poly_phase[4];
    uint16_t           life_grid[16];
    float              boids_x[8], boids_y[8], boids_vx[8], boids_vy[8];
    fl_labyrinth_seq_t labyrinth;
    uint32_t           step_counter;
    uint32_t           rng;
} fl_gen_live_state_t;

typedef struct fl_gen_vis_snapshot {
    uint32_t turing_bits;
    float    bounce_x, bounce_y;
    float    constel_ph[4];
    uint8_t  quad_grid[4][4];
    uint8_t  quad_col;
    uint16_t life_rows[16];
    float    boids_x[8], boids_y[8];
    uint16_t lab_reg_a, lab_reg_b;
    uint8_t  lab_bits, lab_freeze;
} fl_gen_vis_snapshot_t;

typedef struct fl_arch_track_cfg {
    uint8_t algo;
    uint8_t run_mode; /* fl_gen_run_mode_t */
    uint8_t density_pct;
    uint8_t length_steps;
    uint8_t mute;
    uint8_t has_undo;
    uint8_t rsv[2];
    uint8_t undo_active[64];
    uint8_t undo_note[64];
} fl_arch_track_cfg_t;

typedef struct fl_architect {
    uint8_t             style_id;    /* 0..14 (AUTUMN..WILD) */
    uint8_t             meter_mode;  /* fl_arch_meter_t */
    uint8_t             duration_bars;
    uint8_t             speac_en;
    uint8_t             speac_state; /* fl_speac_state_t */
    uint8_t             auto_fill;
    uint8_t             has_swap;
    uint8_t             swap_style_id;
    uint8_t             swap_meter_mode;
    uint8_t             swap_duration_bars;
    uint8_t             rsv_arch[3];
    uint32_t            seed;
    uint32_t            swap_seed;
    uint32_t            bar_idx;
    fl_arch_track_cfg_t tracks[8];
    fl_arch_track_cfg_t swap_tracks[8];
} fl_architect_t;

const char *fl_gen_pro_algo_name(uint32_t algo_id);
uint32_t    fl_gen_pro_total_count(void);
void        fl_gen_live_init(fl_gen_live_state_t *ls, uint32_t seed);
int         fl_gen_live_step(fl_gen_live_state_t *ls, uint32_t algo_id,
                             uint8_t root_note, fl_gen_scale_t scale,
                             float chaos_or_corrupt,
                             uint8_t out_notes[4], uint8_t *out_vel);
void        fl_gen_live_snapshot(const fl_gen_live_state_t *ls, fl_gen_vis_snapshot_t *out);

void fl_labyrinth_seq_init(fl_labyrinth_seq_t *lb, uint32_t seed);
void fl_labyrinth_seq_step(fl_labyrinth_seq_t *lb, uint8_t *out_note_a, uint8_t *out_mod_b,
                           uint8_t *out_gate);

int fl_gen_classic_spatial_generate(fl_seq_t *seq, uint32_t track, uint32_t algo_id,
                                    const fl_gen_config_t *cfg);
int fl_gen_pro_generate_track(fl_seq_t *seq, uint32_t track, uint32_t algo_id,
                              const fl_gen_config_t *cfg);

/* FL-ARCHITECT 8-track macro song generator */
const char *fl_architect_style_name(uint32_t style_id);
void        fl_architect_init(fl_architect_t *ar, uint32_t seed);
void        fl_architect_generate(fl_architect_t *ar, uint32_t style_id,
                                  fl_arch_meter_t meter, uint8_t duration_bars,
                                  uint32_t seed, fl_seq_t *seq);
int         fl_architect_swap(fl_architect_t *ar, fl_seq_t *seq);
void        fl_architect_on_bar(fl_architect_t *ar);
int         fl_architect_commit_track(fl_architect_t *ar, fl_seq_t *seq,
                                      uint32_t track, uint32_t bars,
                                      fl_gen_live_state_t *ls);
int         fl_architect_undo_track(fl_architect_t *ar, fl_seq_t *seq, uint32_t track);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_GEN_PRO_H */
