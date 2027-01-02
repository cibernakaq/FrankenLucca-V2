/* SPDX-License-Identifier: Apache-2.0 */
/* Clean-room portable 16:10 (960x600) HiDPI 2D Vector Core Display Engine.
 * Zero mutable process globals, zero heap allocations per frame, optional RGBA8888 fallback. */

#ifndef FL_V2_UI_CORE_H
#define FL_V2_UI_CORE_H

#include <stdint.h>

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_live_gen.h"
#include "fl_v2/fl_macro_arranger.h"
#include "fl_v2/fl_seq.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_UI_WIDTH        960u
#define FL_UI_HEIGHT       600u
#define FL_UI_MAX_CMDS     1536u
#define FL_UI_MAX_PTS      3072u
#define FL_UI_STR_POOL_CAP 12288u

/* Canonical v2.8.0 11-Group x 106-Fixed (+6 ctx = 112)-Page Signal-Flow Hierarchy. */
typedef enum fl_ui_group {
    FL_UI_GRP_HOME  = 0,  /* 7 pages: HOME, MIXER, PARTS, PARTS 2, CLOCK, MACROS, PERF */
    FL_UI_GRP_EDIT  = 1,  /* 14 pages: OSC..NOIS/SUB, WSEQ 4L, SLICE 32, LABYRNTH, B3/SUBH */
    FL_UI_GRP_FLT   = 2,  /* 6 pages: ZDF 1, TWIN 2, FLT FM, DRAW-EQ, DRV/SAT, KEYTRK */
    FL_UI_GRP_ENV   = 3,  /* 7 pages: AMP ENV, ENV 3, MSEG-16, SLOPE, MOD ENV, ENV ROUT, VEC ENV */
    FL_UI_GRP_LFO   = 4,  /* 10 pages: LFO 1-2, CHAOS, MOTION, SMAT 40, MONITOR, LFO 3, SMAT VIA, CORDS 32, TIDE 1-3, SWARM 8 */
    FL_UI_GRP_FX    = 5,  /* 11 pages: INS 1-3, SENDS, VOCODER, HOLD FX, DISPR, MASTER, INS 1..3, 914/MBS, RTNEURAL */
    FL_UI_GRP_SCL   = 6,  /* 6 pages: SCALES, TUNING, CHORD, HARMONY, FLAV LCK, KEY/VEL */
    FL_UI_GRP_ARP   = 7,  /* 6 pages: MAIN 30, EUCLID, CHORD, ARP>SEQ, STRUM/HM, ENTROPY */
    FL_UI_GRP_SEQ   = 8,  /* 21 pages: STEP 16..MIDI/AUT (SCENE8x8), GENLAB 3, GENLAB 4, ARCHITCT, LABY SEQ, GEN LIVE */
    FL_UI_GRP_SAVE  = 9,  /* 8 pages: PRESETS, FIND, 72 PHR, PROJECT, MUTATE, WAYPNTS, SNAP Q14, EXPORT */
    FL_UI_GRP_SYS   = 10, /* 10 pages: DISPLAY..DIAG, SYNTHDSL, AUDIO/WT, BENCH QC */
    FL_UI_GRP_COUNT = 11
} fl_ui_group_t;

/* Legacy 9-page alias enum retained for source compatibility. */
typedef enum fl_ui_page {
    FL_UI_PAGE_HOME    = 0,
    FL_UI_PAGE_EDIT    = 1,
    FL_UI_PAGE_FLT     = 2,
    FL_UI_PAGE_ENV     = 3,
    FL_UI_PAGE_MOD     = 4,
    FL_UI_PAGE_FX      = 5,
    FL_UI_PAGE_SEQ     = 6,
    FL_UI_PAGE_PRESETS = 7,
    FL_UI_PAGE_SYS     = 8,
    FL_UI_PAGE_COUNT   = 9
} fl_ui_page_t;

typedef enum fl_ui_palette {
    FL_UI_PAL_FREAK         = 0,
    FL_UI_PAL_LEVIA         = 1,
    FL_UI_PAL_TITAN         = 2,
    FL_UI_PAL_WALNUT        = 3,
    FL_UI_PAL_PROPHET       = 4,
    FL_UI_PAL_BUCHLA        = 5,
    FL_UI_PAL_JUNO          = 6,
    FL_UI_PAL_ELEKTRON      = 7,
    FL_UI_PAL_AMBER_CRT     = 8,
    FL_UI_PAL_HICONTRAST    = 9,
    FL_UI_PAL_DAYLIGHT      = 10,
    FL_UI_PAL_OP_FIELD      = 11,
    FL_UI_PAL_PARCHMENT     = 12,
    FL_UI_PAL_SILVER        = 13,
    FL_UI_PAL_SOFT_SLATE    = 14,
    FL_UI_PAL_WARM_GRAPHITE = 15,
    FL_UI_PAL_NOCTURNE_ASH  = 16,
    FL_UI_PAL_TANGERINE     = 17,
    FL_UI_PAL_MINT_OLED     = 18,
    FL_UI_PAL_LILAC_SYNTH   = 19,
    FL_UI_PAL_CREAM_STUDIO  = 20,
    FL_UI_PAL_ICE_LAB       = 21,
    FL_UI_PAL_NORDIC_MINT   = 22,
    FL_UI_PAL_SOLAR_SAND    = 23,
    FL_UI_PAL_PAPER_INK     = 24,
    FL_UI_PAL_SKY_STUDIO    = 25,
    FL_UI_PAL_SAGE_MONO     = 26,
    /* v2.6.0 Dim / Night Studio palettes (low glare paired with dark chassis) */
    FL_UI_PAL_DUSK_SLATE    = 27,
    FL_UI_PAL_WARM_DUSK     = 28,
    FL_UI_PAL_DIM_PARCHMENT = 29,
    FL_UI_PAL_TWILIGHT_MIST = 30,
    FL_UI_PAL_NIGHT_MOSS    = 31,
    FL_UI_PAL_STUDIO_INDIGO = 32,
    FL_UI_PAL_COUNT         = 33
} fl_ui_palette_t;

typedef enum fl_ui_vis_style {
    FL_UI_VIS_STYLE_MODERN  = 0,
    FL_UI_VIS_STYLE_CLASSIC = 1,
    FL_UI_VIS_STYLE_COUNT   = 2
} fl_ui_vis_style_t;

typedef enum fl_ui_vis_mode {
    FL_UI_VIS_RADIAL    = 0,
    FL_UI_VIS_WATERFALL = 1,
    FL_UI_VIS_SCOPE     = 2,
    FL_UI_VIS_SPECTRUM  = 3,
    FL_UI_VIS_XY        = 4,
    FL_UI_VIS_HYBRID    = 5, /* v2.10.0 default in MODERN PRO (Option A) */
    FL_UI_VIS_SONOGRAM  = 6, /* v2.10.0 scrolling 20x16 thermal spectrogram */
    FL_UI_VIS_HARMONICS = 7, /* v2.10.0 Mid/Side split + spectral centroid */
    FL_UI_VIS_COUNT     = 8
} fl_ui_vis_mode_t;

typedef enum fl_ui_touch_kind {
    FL_UI_TOUCH_DOWN = 0,
    FL_UI_TOUCH_MOVE = 1,
    FL_UI_TOUCH_UP   = 2
} fl_ui_touch_kind_t;

typedef enum fl_ui_cmd_type {
    FL_UI_CMD_RECT         = 0,
    FL_UI_CMD_RECT_OUTLINE = 1,
    FL_UI_CMD_LINE         = 2,
    FL_UI_CMD_ARC          = 3,
    FL_UI_CMD_CIRCLE       = 4,
    FL_UI_CMD_POLYLINE     = 5,
    FL_UI_CMD_TEXT         = 6
} fl_ui_cmd_type_t;

typedef enum fl_ui_align {
    FL_UI_ALIGN_LEFT   = 0,
    FL_UI_ALIGN_CENTER = 1,
    FL_UI_ALIGN_RIGHT  = 2
} fl_ui_align_t;

typedef struct fl_ui_cmd {
    uint8_t  type;
    uint8_t  align;
    uint16_t aux_len;
    uint32_t color; /* 0xRRGGBBAA */
    float    a, b, c, d, e, f;
    uint32_t aux_offset;
} fl_ui_cmd_t;

typedef struct fl_ui_cmd_list {
    uint32_t    cmd_count;
    uint32_t    pt_count;
    uint32_t    str_used;
    fl_ui_cmd_t cmds[FL_UI_MAX_CMDS];
    float       pts_x[FL_UI_MAX_PTS];
    float       pts_y[FL_UI_MAX_PTS];
    char        str_pool[FL_UI_STR_POOL_CAP];
} fl_ui_cmd_list_t;

/** Opaque per-instance Core Display context (zero globals). */
typedef struct fl_ui fl_ui_t;

fl_ui_t         *fl_ui_create(void);
/** Destroy an instance created by `fl_ui_destroy` (`NULL` safe). [Control thread] */
void             fl_ui_destroy(fl_ui_t *ui);

/* v2.8.0 11-Group x 106-Fixed (+6 ctx = 112)-Page navigation API (with repeated-press cycling & per-group memory). */
void             fl_ui_press_group_key(fl_ui_t *ui, fl_ui_group_t grp);
void             fl_ui_set_group_page(fl_ui_t *ui, fl_ui_group_t grp, uint32_t sub);
fl_ui_group_t    fl_ui_get_group(const fl_ui_t *ui);
uint32_t         fl_ui_get_group_page(const fl_ui_t *ui);
uint32_t         fl_ui_group_page_count(fl_ui_group_t grp);
const char      *fl_ui_group_name(fl_ui_group_t grp);
const char      *fl_ui_page_title(fl_ui_group_t grp, uint32_t sub);
void             fl_ui_toggle_nav_map(fl_ui_t *ui);
int              fl_ui_is_nav_map_open(const fl_ui_t *ui);

void             fl_ui_set_page(fl_ui_t *ui, fl_ui_page_t page);
/** Query current state or metadata via `fl_ui_get_page`. [Thread-safe] */
fl_ui_page_t     fl_ui_get_page(const fl_ui_t *ui);

void             fl_ui_set_palette(fl_ui_t *ui, fl_ui_palette_t pal);
/** Query current state or metadata via `fl_ui_get_palette`. [Thread-safe] */
fl_ui_palette_t  fl_ui_get_palette(const fl_ui_t *ui);

void             fl_ui_set_vis_mode(fl_ui_t *ui, fl_ui_vis_mode_t mode);
/** Query current state or metadata via `fl_ui_get_vis_mode`. [Thread-safe] */
fl_ui_vis_mode_t fl_ui_get_vis_mode(const fl_ui_t *ui);

void             fl_ui_set_vis_style(fl_ui_t *ui, fl_ui_vis_style_t style);
/** Query current state or metadata via `fl_ui_get_vis_style`. [Thread-safe] */
fl_ui_vis_style_t fl_ui_get_vis_style(const fl_ui_t *ui);

void             fl_ui_set_show_nav_tabs(fl_ui_t *ui, int show);
/** Query current state or metadata via `fl_ui_get_show_nav_tabs`. [Thread-safe] */
int              fl_ui_get_show_nav_tabs(const fl_ui_t *ui);

void             fl_ui_set_subpage(fl_ui_t *ui, uint32_t sub);
/** Query current state or metadata via `fl_ui_get_subpage`. [Thread-safe] */
uint32_t         fl_ui_get_subpage(const fl_ui_t *ui);
uint32_t         fl_ui_subpage_count(fl_ui_page_t page);
void             fl_ui_step_page(fl_ui_t *ui, int32_t delta);

/** Return static display name string from `fl_ui_palette_name`. [Thread-safe] */
const char      *fl_ui_palette_name(fl_ui_palette_t pal);

void fl_ui_build_frame(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                       fl_ui_cmd_list_t *out_list);

/** Core API `fl_ui_touch` (see header contract & docs/ACADEMIC_REFERENCES.md). */
int  fl_ui_touch(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq,
                 fl_ui_touch_kind_t kind, float x_960, float y_600);

/* enc_idx 0..7 = E1..E8 under-screen encoders; 8..11 = Q1..Q4 Live Quad. */
void fl_ui_encoder(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq,
                   uint32_t enc_idx, int32_t detents, int fine_mode);

/* Optional non-owning pointer to Macro Arranger for PG 6 WORK/FORM sub-view. */
void fl_ui_attach_arranger(fl_ui_t *ui, fl_macro_arranger_t *arr);

/* Optional non-owning pointer to Live Generative engine for PG 6 LIVE sub-view. */
void fl_ui_attach_live_gen(fl_ui_t *ui, fl_live_gen_t *lg);

/* v2.4.0 SAVE > 72 PHR non-destructive preview & Studio Pro CONTEXT encoder tab API. */
int  fl_ui_is_phrase_page(const fl_ui_t *ui);
int  fl_ui_phrase_preview_toggle(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq);
void fl_ui_phrase_preview_stop(fl_ui_t *ui, fl_seq_t *seq);
void fl_ui_phrase_commit_to_seq(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq);
void fl_ui_phrase_restore_if_needed(fl_ui_t *ui, fl_seq_t *seq);
void fl_ui_get_active_knob_info(const fl_ui_t *ui, const fl_core_t *core, uint32_t idx,
                                char *out_lbl, uint32_t lbl_cap,
                                char *out_val, uint32_t val_cap,
                                float *out_norm01, float *out_mod_off);
void fl_ui_set_active_knob(fl_ui_t *ui, fl_core_t *core, uint32_t idx, float norm01);

/* Optional clean-room software RGBA8888 fallback rasterizer (zero malloc). */
void fl_ui_rasterize_rgba8888(const fl_ui_cmd_list_t *list, uint8_t *rgba_out,
                              uint32_t width, uint32_t height);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_UI_CORE_H */
