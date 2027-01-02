/* SPDX-License-Identifier: Apache-2.0 */
/* Internal helpers, hit-testing & color palettes for libs/fl_ui_core. */

#ifndef FL_V2_UI_INTERNAL_H
#define FL_V2_UI_INTERNAL_H

#include "fl_v2/fl_ui_core.h"

#define FL_UI_MAX_HITS 192u

typedef struct fl_ui_colors {
    uint32_t bg;
    uint32_t panel;
    uint32_t card;
    uint32_t card_alt;
    uint32_t border;
    uint32_t accent;
    uint32_t accent2;
    uint32_t warn;
    uint32_t danger;
    uint32_t text;
    uint32_t text_dim;
    uint32_t grid;
} fl_ui_colors_t;

typedef enum fl_ui_hit_kind {
    FL_HIT_NONE        = 0,
    FL_HIT_TAB         = 1,
    FL_HIT_TRACK       = 2,
    FL_HIT_VIS_CYCLE   = 3,
    FL_HIT_BODE_XY     = 4,
    FL_HIT_FLT_TOGGLE  = 5,
    FL_HIT_FLT_ROUTE   = 6,
    FL_HIT_MOD_PAGE    = 7,
    FL_HIT_MOD_BYPASS  = 8,
    FL_HIT_FX_SLOT     = 9,
    FL_HIT_FX_MODE     = 10,
    FL_HIT_LIM_TOGGLE  = 11,
    FL_HIT_SEQ_STEP    = 12,
    FL_HIT_SEQ_PLAY    = 13,
    FL_HIT_GEN_ALGO    = 14,
    FL_HIT_GEN_RUN     = 15,
    FL_HIT_PRST_FAMILY = 16,
    FL_HIT_PRST_ITEM   = 17,
    FL_HIT_MUTATE      = 18,
    FL_HIT_COMPARE_AB  = 19,
    FL_HIT_SYS_PAL     = 20,
    FL_HIT_SYS_TUNING  = 21,
    FL_HIT_SYS_FOLLOW  = 22,
    FL_HIT_KNOB_CARD   = 23,
    FL_HIT_SEQ_SUBVIEW = 24,
    FL_HIT_ARR_FORM    = 25,
    FL_HIT_ARR_PLAY    = 26,
    FL_HIT_ARR_TO1024  = 27,
    FL_HIT_ARR_SEC     = 28,
    FL_HIT_SYS_NAVTABS = 29,
    FL_HIT_SUBPAGE     = 30,
    FL_HIT_ARP_CTL     = 31,
    FL_HIT_ARP_MODE    = 32,
    FL_HIT_ARP_CHORD   = 33,
    FL_HIT_LG_SCENE    = 34,
    FL_HIT_LG_CTL      = 35,
    FL_HIT_SEND_STEP   = 36,
    FL_HIT_LFO_STEP    = 37,
    FL_HIT_MSEG_PT     = 38,
    FL_HIT_NAV_TOGGLE  = 39,
    FL_HIT_NAV_JUMP    = 40,
    FL_HIT_DRAWEQ_BAND = 41,
    FL_HIT_DRAWEQ_PRE  = 42,
    FL_HIT_PARTS_MODE  = 43,
    FL_HIT_PARTS_SPLIT = 44,
    FL_HIT_ENG_STEP    = 45,
    FL_HIT_ENGB_STEP   = 46,
    FL_HIT_FLT_MODEL   = 47,
    FL_HIT_SLOPE_CTL   = 48,
    FL_HIT_MOT_STEP    = 49,
    FL_HIT_SMAT_CELL   = 50,
    FL_HIT_PUNCH_PAD   = 51,
    FL_HIT_FX_TYPE_SET = 52,
    FL_HIT_SCALE_CTL   = 53,
    FL_HIT_SEQ_DETAIL  = 54,
    FL_HIT_AUTO_PT     = 55,
    FL_HIT_PHRASE_SEL  = 56,
    FL_HIT_MUT_GRP     = 57,
    FL_HIT_MUT_GUARD   = 58,
    FL_HIT_MUT_INT     = 59,
    FL_HIT_MUT_ACT     = 60,
    FL_HIT_WP_CORNER   = 61,
    FL_HIT_WP_XY       = 62,
    FL_HIT_PRST_TAG    = 63,
    FL_HIT_PRST_FAV    = 64,
    FL_HIT_META_LOAD   = 65,
    FL_HIT_SYS_BENCH   = 66,
    FL_HIT_WASM_UNLOAD = 67,
    FL_HIT_CLOCK_CTL   = 68,
    FL_HIT_SEND_BUS_FX = 69,
    FL_HIT_ARP_SEQ_CP  = 70,
    FL_HIT_SEQ_PAGE    = 71,
    FL_HIT_GEN_CAT     = 72,
    FL_HIT_GEN_GO      = 73,
    FL_HIT_LFO_CTL     = 74,
    FL_HIT_FX_PG       = 75,
    FL_HIT_PARTS_NUDGE = 76,
    FL_HIT_PARTS_TZONE = 77,
    FL_HIT_PARTS2_EN   = 78,
    FL_HIT_PARTS2_CH   = 79,
    FL_HIT_PARTS2_OCT  = 80,
    FL_HIT_PARTS2_RNG  = 81,
    FL_HIT_PHRASE_ACT  = 82,
    FL_HIT_SYS_VIS_STYLE = 83,
    FL_HIT_PROLL_CELL  = 84,
    FL_HIT_PROLL_OCT   = 85,
    FL_HIT_ARTIC_STR   = 86,
    FL_HIT_ARTIC_FLAG  = 87,
    FL_HIT_SEQPRO_ACT  = 88,
    FL_HIT_SCENE_CELL  = 89,
    FL_HIT_PARITY_ACT  = 90,
    FL_HIT_V28_ACT     = 91,
    FL_HIT_SCENE_ROW   = 92,
    FL_HIT_MIDI_ACT    = 93,
    FL_HIT_DRAWEQ_BANK = 94
} fl_ui_hit_kind_t;

typedef struct fl_ui_hit {
    float    x, y, w, h;
    uint16_t kind;
    uint16_t arg0;
    uint16_t arg1;
    uint16_t rsv;
} fl_ui_hit_t;

struct fl_ui {
    fl_ui_group_t    active_group;
    fl_ui_palette_t   palette;
    fl_ui_vis_mode_t  vis_mode;
    fl_ui_vis_style_t vis_style;
    uint8_t          nav_map_open;
    uint8_t          smat_page;
    uint8_t          fx_slot_sel;
    uint8_t          fx_browser_page;
    uint8_t          seq_page;
    uint8_t          seq_sel_step;
    uint8_t          pr_base_note;
    uint8_t          scene_sel;
    uint8_t          help_tab;
    uint8_t          ui_rsv0;
    /* v2.8.0 deep parity / architect / labyrinth / synthdsl per-instance UI cursors */
    uint8_t          v28_wseq_slot;
    uint8_t          v28_wseq_lane;
    uint8_t          v28_slice_sel;
    uint8_t          v28_vec_stage;
    uint8_t          v28_arch_style;
    uint8_t          v28_arch_meter;
    uint8_t          v28_arch_bars;
    uint8_t          v28_arch_speac;
    uint8_t          v28_dsl_preset;
    uint8_t          v28_gen_mode;
    uint8_t          v28_lab_bits;
    uint8_t          v28_lab_chain;
    uint8_t          v28_lab_freeze;
    uint8_t          v28_scene_sel_row;
    uint8_t          v28_scene_sel_col;
    uint8_t          v28_rsv1;
    uint16_t         v28_lab_reg_a;
    uint16_t         v28_lab_reg_b;
    uint32_t         v28_arch_seed;
    float            v28_lab_corrupt;
    float            v28_gen_chaos;
    float            v28_tide_rates[3];
    char             v28_dsl_err[64];
    /* v3.0.0 per-instance MIDI / GM Bus / CC Learn / CTRL ALL / Parity UI state */
    uint8_t          eq_enc_bank;        /* 0 = bands 1..8, 1 = bands 9..16 */
    uint8_t          midi_view_mode;     /* 0 = SYS>MIDI cfg, 1 = MIDI LIB, 2 = MIDI MIX */
    uint8_t          midi_clk_mode;      /* 0 = INT, 1 = EXT 0xF8, 2 = INT+OUT */
    uint8_t          midi_ch_mode;       /* 0 = OMNI, 1..16 = CH1..CH16 */
    uint8_t          midi_gm_route;      /* 0/1 route SMF player to GM Bus */
    uint8_t          midi_profile;       /* 0..7 fl_midi_profile_id_t */
    uint8_t          midi_lib_slot;      /* 0..7 SMF library slot */
    uint8_t          midi_lib_playing;   /* 0/1 local preview transport */
    uint8_t          midi_lib_loop;      /* 0/1 loop enable */
    uint8_t          midi_ctrl_all_en;   /* 0/1 macro broadcast enable */
    uint8_t          midi_cc_sel;        /* 0..7 selected CC Learn slot */
    uint8_t          midi_cc_dirty;      /* 0/1 unsaved CC changes */
    uint8_t          midi_gm_mute[16];   /* per-channel GM mute */
    uint8_t          midi_gm_solo[16];   /* per-channel GM solo */
    uint8_t          midi_gm_vol[16];    /* per-channel GM fader 0..127 */
    int8_t           midi_gm_pan[16];    /* per-channel GM pan -64..+63 */
    uint8_t          midi_cc_active[8];  /* CC Learn default slot active flags */
    float            midi_lib_tempo_scale; /* 0.5..2.0 */
    float            midi_lib_loop_a;    /* 0..1 */
    float            midi_lib_loop_b;    /* 0..1 */
    float            midi_ctrl_all_delta;/* -1..+1 broadcast offset */
    uint8_t          flav_lock_mask[2];  /* 12-bit mask for C3..B3 FLAV_LOCK UI state */
    uint8_t          scl_harmony_mode;   /* 0..5 harmony brain mode */
    uint8_t          scl_vel_curve;      /* 0..3 key/velocity curve */
    uint8_t          snap_q14_mask;      /* bits 0..3 Q14 quick snapshots */
    uint8_t          snap_q14_sel;       /* 0..3 selected quick snapshot */
    uint32_t         export_count;       /* SAVE>EXPORT counter */
    char             export_status[48];  /* last snapshot/export status */
    uint8_t          gen_algo;
    uint8_t          gen_cat;
    uint8_t          prst_family;
    uint8_t          prst_tag;
    uint8_t          phrase_genre;
    int16_t          selected_phrase;
    uint8_t          phrase_preview_active;
    uint8_t          phrase_backup_valid;
    uint8_t          phrase_backup_trk_idx;
    uint8_t          phrase_prev_playing;
    fl_seq_track_t  *phrase_backup_trk;
    uint8_t          tuning_preset;
    uint8_t          route_follow;
    uint8_t          seq_subview;     /* legacy compat */
    uint8_t          arr_form_idx;
    uint8_t          show_nav_tabs;   /* default 0 (OFF on hosts w/ hardware buttons) */
    uint8_t          punch_latch;
    uint8_t          punch_latch_mask_lo;
    uint8_t          punch_latch_mask_hi;
    uint8_t          mot_lane_sel;
    uint8_t          mseg_sel_node;
    uint8_t          arp_copy_mult;
    uint8_t          wf_head;
    uint8_t          sono_head;
    uint8_t          hist_head;
    uint8_t          subpage[FL_UI_GRP_COUNT];
    uint8_t          bench_valid;
    float            bench_p50_us;
    float            bench_p99_us;
    float            bench_margin_pct;
    float            ring_env[40];
    float            ring_peak[40];
    float            spec_env[24];
    float            spec_peak[24];
    float            waterfall[12][24];
    float            sonogram[20][16];
    float            mix_peak_l[8];
    float            mix_peak_r[8];
    float            lufs_hist[48];
    float            gr_hist[48];
    uint8_t          arp_walk[32];
    uint8_t          arp_walk_head;
    uint32_t         arp_last_trig;
    fl_macro_arranger_t *arr;
    fl_live_gen_t    *lg;
    char             lg_seed_text[48];
    uint32_t         lg_seed_rng;
    uint32_t         prst_scroll;
    uint32_t         active_preset_id;
    uint16_t         active_drag_kind;
    uint16_t         active_drag_arg0;
    uint16_t         active_drag_arg1;
    float            drag_start_y;
    float            drag_start_val;
    uint32_t         hit_count;
    fl_ui_hit_t      hits[FL_UI_MAX_HITS];
};

const fl_ui_colors_t *fl_ui_get_colors(fl_ui_palette_t pal);
uint32_t              fl_ui_track_color(fl_ui_palette_t pal, uint32_t track);
float                 fl_ui_clampf(float v, float lo, float hi);

void fl_ui_add_hit(fl_ui_t *ui, float x, float y, float w, float h,
                   fl_ui_hit_kind_t kind, uint16_t arg0, uint16_t arg1);

void fl_ui_emit_rect(fl_ui_cmd_list_t *l, float x, float y, float w, float h,
                     float r, uint32_t color);
void fl_ui_emit_outline(fl_ui_cmd_list_t *l, float x, float y, float w, float h,
                        float r, float stroke, uint32_t color);
void fl_ui_emit_line(fl_ui_cmd_list_t *l, float x0, float y0, float x1, float y1,
                     float stroke, uint32_t color);
void fl_ui_emit_arc(fl_ui_cmd_list_t *l, float cx, float cy, float r,
                    float start_deg, float sweep_deg, float stroke, uint32_t color);
void fl_ui_emit_circle(fl_ui_cmd_list_t *l, float cx, float cy, float r, uint32_t color);
void fl_ui_emit_poly(fl_ui_cmd_list_t *l, const float *px, const float *py,
                     uint32_t count, float stroke, uint32_t color);
void fl_ui_emit_text(fl_ui_cmd_list_t *l, float x, float y, float font_px,
                     fl_ui_align_t align, uint32_t color, const char *str);

float fl_ui_zdf_mag_approx(float freq_hz, float cutoff_hz, float reso_01, int mode);

/* Clean-room FFT 256-pt & 1024-pt Hann analyzers & scope helpers (fl_ui_fft.c) */
void     fl_ui_fft256_log_bands(const float *sl, const float *sr, uint32_t n,
                                float *out_bands, uint32_t n_bands);
void     fl_ui_fft256_log_bands_mono(const float *sig, uint32_t n,
                                     float *out_bands, uint32_t n_bands);
void     fl_ui_fft1024_log_bands(const float *sl, const float *sr, uint32_t n,
                                 float *out_bands, uint32_t n_bands);
void     fl_ui_fft1024_log_bands_mono(const float *sig, uint32_t n,
                                      float *out_bands, uint32_t n_bands);
uint32_t fl_ui_find_zero_crossing(const float *buf, uint32_t n);
float    fl_ui_stereo_correlation(const float *sl, const float *sr, uint32_t n);

/* Clean-room isometric 3D radial ring & waterfall visualizers (fl_ui_vis3d.c) */
void fl_ui_draw_vis3d_ring(fl_ui_t *ui, fl_ui_cmd_list_t *l, const fl_ui_colors_t *c,
                           const float *scope_l, const float *scope_r, uint32_t n_samples,
                           float x, float y, float w, float h);
void fl_ui_draw_vis3d_waterfall(fl_ui_t *ui, fl_ui_cmd_list_t *l, const fl_ui_colors_t *c,
                                const float *scope_l, const float *scope_r, uint32_t n_samples,
                                float x, float y, float w, float h);

/* v2.6.0 / v2.10.0 Modern Pro visualizer suite (fl_ui_vis_modern.c) & animated ARP vis */
void fl_ui_vis_draw_modern_scope(fl_ui_cmd_list_t *l, const fl_ui_colors_t *c,
                                 const float *sl, const float *sr, uint32_t n,
                                 float x, float y, float w, float h);
void fl_ui_vis_draw_modern_rta(fl_ui_t *ui, fl_ui_cmd_list_t *l, const fl_ui_colors_t *c,
                               const float *sl, const float *sr, uint32_t n,
                               float x, float y, float w, float h);
void fl_ui_vis_draw_modern_xy(fl_ui_cmd_list_t *l, const fl_ui_colors_t *c,
                              const float *sl, const float *sr, uint32_t n,
                              float x, float y, float w, float h);
void fl_ui_vis_draw_modern_hybrid(fl_ui_t *ui, fl_ui_cmd_list_t *l, const fl_ui_colors_t *c,
                                  const float *sl, const float *sr, uint32_t n,
                                  float x, float y, float w, float h);
void fl_ui_vis_draw_modern_sonogram(fl_ui_t *ui, fl_ui_cmd_list_t *l, const fl_ui_colors_t *c,
                                    const float *sl, const float *sr, uint32_t n,
                                    float x, float y, float w, float h);
void fl_ui_vis_draw_modern_harmonics(fl_ui_t *ui, fl_ui_cmd_list_t *l, const fl_ui_colors_t *c,
                                     const float *sl, const float *sr, uint32_t n,
                                     float x, float y, float w, float h);
void fl_ui_arp_draw_vis(fl_ui_t *ui, const fl_core_t *core, uint32_t track,
                        const fl_arp_config_t *cfg, const fl_ui_colors_t *c,
                        fl_ui_cmd_list_t *l, float cx, float cy, float rad);

/* v2.10.0 Contextual Engine (79), FX (62), MASTER LUFS/GR & Generative visualizers */
struct fl_gen_vis_snapshot;
void fl_ui_vis_draw_engine_canvas(const fl_ui_t *ui, const fl_core_t *core,
                                  const fl_ui_colors_t *c, fl_ui_cmd_list_t *l,
                                  uint32_t engine_id, float x, float y, float w, float h);
void fl_ui_vis_draw_engine_ext(const fl_core_t *core, const fl_ui_colors_t *c,
                               fl_ui_cmd_list_t *l, uint32_t engine_id,
                               const float m[8], float x, float y, float w, float h);
void fl_ui_vis_draw_fx_canvas(const fl_ui_t *ui, const fl_core_t *core,
                              const fl_ui_colors_t *c, fl_ui_cmd_list_t *l,
                              uint32_t fx_type, float x, float y, float w, float h);
void fl_ui_vis_draw_master_bus(fl_ui_t *ui, const fl_core_t *core,
                               const fl_ui_colors_t *c, fl_ui_cmd_list_t *l);
void fl_ui_vis_draw_microloop_ring(const fl_ui_colors_t *c, fl_ui_cmd_list_t *l,
                                   float cx, float cy, float r, float phase01, float dub01);
void fl_ui_vis_draw_gen_canvas(const struct fl_gen_vis_snapshot *snap, uint32_t algo_id,
                               const fl_ui_colors_t *c, fl_ui_cmd_list_t *l,
                               float x, float y, float w, float h);

/* Page renderers */
void fl_ui_render_home(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                       const fl_ui_colors_t *c, fl_ui_cmd_list_t *l);
void fl_ui_render_edit(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                       const fl_ui_colors_t *c, fl_ui_cmd_list_t *l);
void fl_ui_render_flt(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                      const fl_ui_colors_t *c, fl_ui_cmd_list_t *l);
void fl_ui_render_env(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                      const fl_ui_colors_t *c, fl_ui_cmd_list_t *l);
void fl_ui_render_mod(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                      const fl_ui_colors_t *c, fl_ui_cmd_list_t *l);
void fl_ui_render_fx(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                     const fl_ui_colors_t *c, fl_ui_cmd_list_t *l);
void fl_ui_render_seq(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                      const fl_ui_colors_t *c, fl_ui_cmd_list_t *l);
void fl_ui_render_arranger(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                           const fl_ui_colors_t *c, fl_ui_cmd_list_t *l);
void fl_ui_render_arp(fl_ui_t *ui, const fl_core_t *core,
                      const fl_ui_colors_t *c, fl_ui_cmd_list_t *l);
int  fl_ui_arp_handle_hit(fl_core_t *core, const fl_ui_hit_t *h);
int  fl_ui_arp_handle_encoder(fl_core_t *core, uint32_t enc_idx, int32_t detents, int fine);
void fl_ui_render_livegen(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                          const fl_ui_colors_t *c, fl_ui_cmd_list_t *l);
int  fl_ui_livegen_handle_hit(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq, const fl_ui_hit_t *h);
int  fl_ui_livegen_handle_encoder(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq,
                                  uint32_t enc_idx, int32_t detents, int fine);
void fl_ui_render_presets(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                          const fl_ui_colors_t *c, fl_ui_cmd_list_t *l);
void fl_ui_render_sys(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                      const fl_ui_colors_t *c, fl_ui_cmd_list_t *l);
void fl_ui_draw_subpage_pills(fl_ui_t *ui, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l);
int  fl_ui_render_ext_subpage(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                              const fl_ui_colors_t *c, fl_ui_cmd_list_t *l);

/* Shared helper to draw a clean 936x384 card frame below the telemetry strip. */
void fl_ui_draw_card(const fl_ui_colors_t *c, fl_ui_cmd_list_t *l,
                     const char *title, const char *badge);

/* v2.3.0 Dynamic 8-encoder context mapping (fl_ui_encoders.c) */
void fl_ui_get_knob_info(const fl_ui_t *ui, const fl_core_t *core, uint32_t idx,
                         char *out_lbl, size_t lbl_cap,
                         char *out_val, size_t val_cap,
                         float *out_norm01, float *out_mod_off);
void fl_ui_encoder_apply(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq,
                         uint32_t enc_idx, int32_t detents, int fine_mode);
void fl_ui_knob_drag(fl_ui_t *ui, fl_core_t *core, uint32_t idx, float norm01);

/* v2.3.0 Modular 11-Group x 52-Page renderers & hit dispatchers */
void fl_ui_grp_home_render(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                           const fl_ui_colors_t *c, fl_ui_cmd_list_t *l);
void fl_ui_grp_edit_render(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                           const fl_ui_colors_t *c, fl_ui_cmd_list_t *l);
int  fl_ui_grp_home_edit_hit(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq,
                             const fl_ui_hit_t *h, float x, float y);

void fl_ui_grp_flt_render(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                          const fl_ui_colors_t *c, fl_ui_cmd_list_t *l);
int  fl_ui_grp_flt_hit(fl_ui_t *ui, fl_core_t *core, const fl_ui_hit_t *h, float x, float y);

void fl_ui_grp_env_render(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                          const fl_ui_colors_t *c, fl_ui_cmd_list_t *l);
void fl_ui_grp_lfo_render(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                          const fl_ui_colors_t *c, fl_ui_cmd_list_t *l);
int  fl_ui_grp_env_lfo_hit(fl_ui_t *ui, fl_core_t *core, const fl_ui_hit_t *h, float x, float y);

void fl_ui_grp_fx_render(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                         const fl_ui_colors_t *c, fl_ui_cmd_list_t *l);
int  fl_ui_grp_fx_hit(fl_ui_t *ui, fl_core_t *core, const fl_ui_hit_t *h, float x, float y);

void fl_ui_grp_scl_render(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                          const fl_ui_colors_t *c, fl_ui_cmd_list_t *l);
void fl_ui_grp_arp_render(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                          const fl_ui_colors_t *c, fl_ui_cmd_list_t *l);
int  fl_ui_grp_scl_arp_hit(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq, const fl_ui_hit_t *h);

void fl_ui_grp_seq_render(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                          const fl_ui_colors_t *c, fl_ui_cmd_list_t *l);
int  fl_ui_grp_seq_hit(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq,
                       const fl_ui_hit_t *h, float x, float y);

void fl_ui_grp_save_render(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                           const fl_ui_colors_t *c, fl_ui_cmd_list_t *l);
int  fl_ui_grp_save_hit(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq,
                        const fl_ui_hit_t *h, float x, float y);

void fl_ui_grp_sys_render(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                          const fl_ui_colors_t *c, fl_ui_cmd_list_t *l);
int  fl_ui_grp_sys_hit(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq, const fl_ui_hit_t *h);

/* v2.6.0 Wave 4: Core LCD Piano Roll, 16-page SEQ Pro & 90+6 Parity Extension Pages */
void fl_ui_seq_pianoroll_render(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                                const fl_ui_colors_t *c, fl_ui_cmd_list_t *l);
int  fl_ui_seq_pianoroll_hit(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq, const fl_ui_hit_t *h);
void fl_ui_seq_pro_render(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                          uint32_t sub, const fl_ui_colors_t *c, fl_ui_cmd_list_t *l);
int  fl_ui_seq_pro_hit(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq, const fl_ui_hit_t *h);
void fl_ui_parity_ext_render(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                             fl_ui_group_t grp, uint32_t sub,
                             const fl_ui_colors_t *c, fl_ui_cmd_list_t *l);
int  fl_ui_parity_ext_hit(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq, const fl_ui_hit_t *h);

/* v2.8.0 Deep Parity, Organic Mod, Architect, Labyrinth, SynthDSL & 112-page NAV map */
int  fl_ui_v28_try_render(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                          const fl_ui_colors_t *c, fl_ui_cmd_list_t *l);
int  fl_ui_v28_hit(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq,
                   const fl_ui_hit_t *h, float x, float y);
void fl_ui_v28_render_nav_map(fl_ui_t *ui, const fl_core_t *core,
                              const fl_ui_colors_t *c, fl_ui_cmd_list_t *l);
int  fl_ui_v28_knob_info(const fl_ui_t *ui, const fl_core_t *core, uint32_t idx,
                         char *out_lbl, size_t lbl_cap, char *out_val, size_t val_cap,
                         float *out_norm01, float *out_mod_off);
int  fl_ui_v28_knob_set(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq,
                        uint32_t idx, float norm01);

/* v3.0.0 MIDI LIB, 16-ch MIDI MIX, SYS>MIDI, SYS>CC LRN, SYS>CTRL ALL (fl_ui_midi_pages.c) */
int  fl_ui_midi_try_render(fl_ui_t *ui, const fl_core_t *core, const fl_seq_t *seq,
                           const fl_ui_colors_t *c, fl_ui_cmd_list_t *l);
void fl_ui_midi_render_lib(fl_ui_t *ui, const fl_core_t *core,
                           const fl_ui_colors_t *c, fl_ui_cmd_list_t *l);
void fl_ui_midi_render_mix(fl_ui_t *ui, const fl_core_t *core,
                           const fl_ui_colors_t *c, fl_ui_cmd_list_t *l);
void fl_ui_midi_render_ctrl_all(fl_ui_t *ui, const fl_core_t *core,
                                const fl_ui_colors_t *c, fl_ui_cmd_list_t *l);
int  fl_ui_midi_hit(fl_ui_t *ui, fl_core_t *core, fl_seq_t *seq,
                    const fl_ui_hit_t *h, float x, float y);

#endif /* FL_V2_UI_INTERNAL_H */
