/* SPDX-License-Identifier: Apache-2.0 */
/* Internal shared struct & helpers for fl_core.c / fl_mutate.c. */

#ifndef FL_V2_CORE_INTERNAL_H
#define FL_V2_CORE_INTERNAL_H

#include "fl_v2/fl_core.h"
#include "fl_v2/fl_core_mod_sync.h"
#include "fl_v2/fl_flav_lock.h"
#include "fl_v2/fl_gm_bus.h"
#include "fl_v2/fl_play_artic.h"
#include "fl_v2/fl_synth_dsl.h"
#include "fl_v2/fl_tuning_micro77.h"
#include "fl_v2/fl_ump.h"
#define FL_CORE_HAS_MOD_SYNC 1
#include "fl_track_dsp.h"
#include "fl_v2/fl_fx.h"
#include "fl_v2/fl_simd.h"
#include "fl_v2/fl_spsc.h"
#include "fl_v2/fl_voice_mgr.h"
#include "fl_v2/fl_wasm.h"

#include <string.h>

#define FL_WAYPNT_CORNERS 4u

typedef struct fl_waypnt_corner {
    float   macros[FL_ENGINE_MACRO_COUNT];
    float   cutoff_hz;
    float   reso;
    float   fx_mix;
    uint8_t valid;
    uint8_t rsv[3];
} fl_waypnt_corner_t;

typedef struct fl_perf_state {
    uint8_t              parts_mode;
    uint8_t              split_note;
    uint8_t              parts_layer_mask;
    uint8_t              parts_rsv;
    uint8_t              part_split_zone[FL_MAX_TRACKS];
    uint8_t              part_enabled[FL_MAX_TRACKS];
    uint8_t              part_midi_ch[FL_MAX_TRACKS];
    int8_t               part_transpose[FL_MAX_TRACKS];
    uint8_t              part_key_lo[FL_MAX_TRACKS];
    uint8_t              part_key_hi[FL_MAX_TRACKS];
    uint8_t              has_baseline[FL_MAX_TRACKS];
    uint8_t              has_rst_undo[FL_MAX_TRACKS];
    uint32_t             active_preset_id[FL_MAX_TRACKS];
    uint32_t             baseline_preset_id[FL_MAX_TRACKS];
    uint32_t             rst_undo_preset_id[FL_MAX_TRACKS];
    float                baseline[FL_MAX_TRACKS][FL_PARAM_COUNT];
    float                rst_undo[FL_MAX_TRACKS][FL_PARAM_COUNT];
    fl_smat_t            baseline_smat[FL_MAX_TRACKS];
    fl_smat_t            rst_undo_smat[FL_MAX_TRACKS];
    float                baseline_send[FL_MAX_TRACKS][FL_SEND_BUS_COUNT];
    float                rst_undo_send[FL_MAX_TRACKS][FL_SEND_BUS_COUNT];
    fl_waypnt_corner_t   corners[FL_MAX_TRACKS][FL_WAYPNT_CORNERS];
    float                wp_x;
    float                wp_y;
    float                orbit_rate_hz;
    float                orbit_depth;
    double               orbit_phase;
    FL_ATOMIC(uint32_t)  punch_mask;
    float                punch_mix;
    float                punch_phase;
    float                stutter_buf[2][8192];
    uint32_t             stutter_wp;
    uint32_t             stutter_rp;
    uint8_t              stutter_captured;
    uint8_t              rsv[3];
    float                punch_lp[2];
    float                punch_hp[2];

    /* v2.3.0 Core-First UX state (active mutate cfg, scale lock, 16-band Draw-EQ, favorites). */
    fl_mutate_config_t   active_mutate_cfg;
    uint8_t              scale_lock_en;
    uint8_t              scale_lock_root;
    uint8_t              scale_lock_id;
    uint8_t              draweq_enabled[FL_MAX_TRACKS];
    float                draweq_db[FL_MAX_TRACKS][FL_DRAWEQ_BANDS];
    float                draweq_q[FL_MAX_TRACKS];
    FL_ATOMIC(uint32_t)  draweq_dirty[FL_MAX_TRACKS];
    float                draweq_b0[FL_DRAWEQ_BANDS];
    float                draweq_b1[FL_DRAWEQ_BANDS];
    float                draweq_b2[FL_DRAWEQ_BANDS];
    float                draweq_a1[FL_DRAWEQ_BANDS];
    float                draweq_a2[FL_DRAWEQ_BANDS];
    float                draweq_z1[FL_DRAWEQ_BANDS][2];
    float                draweq_z2[FL_DRAWEQ_BANDS][2];
    uint8_t              draweq_rt_active;
    uint8_t              draweq_rsv[3];
    uint32_t             fav_bits[FL_FAV_WORDS];
    fl_flav_lock_table_t flav_lock;
    uint8_t              ctrl_all_valid;
    uint8_t              ctrl_all_rsv[3];
    float                ctrl_all_snap[FL_MAX_TRACKS][FL_PARAM_COUNT];
} fl_perf_state_t;

typedef struct fl_user_wasm_slot {
    fl_wasm_dsp_t       *dsp;
    FL_ATOMIC(uint32_t)  active;
    FL_ATOMIC(uint32_t)  in_use;
} fl_user_wasm_slot_t;

typedef struct fl_track_undo_slot {
    float     params[FL_PARAM_COUNT];
    fl_smat_t smat;
} fl_track_undo_slot_t;

typedef struct fl_track_shadow {
    FL_ATOMIC(uint32_t)  params[FL_PARAM_COUNT];
    FL_ATOMIC(uint32_t)  active_voices;
    FL_ATOMIC(uint32_t)  peak_l;
    FL_ATOMIC(uint32_t)  peak_r;
    FL_ATOMIC(uint32_t)  mod_dsts[FL_MOD_DST_COUNT];
    FL_ATOMIC(uint32_t)  mod_vis_bits[12];
    FL_ATOMIC(uint32_t)  mod_vis_flags;
    FL_ATOMIC(uint32_t)  enabled;
    FL_ATOMIC(uint32_t)  muted;
    FL_ATOMIC(uint32_t)  solo;
    uint8_t              compare_is_b;
    uint8_t              has_compare_a;
    uint8_t              undo_count;
    uint8_t              undo_head;
    uint8_t              rsv;
    uint32_t             mutate_rng;
    fl_smat_t            smat;
    fl_track_undo_slot_t undo[FL_MUTATE_UNDO_MAX];
    fl_track_undo_slot_t cmp_a;
    fl_track_undo_slot_t cmp_b;
} fl_track_shadow_t;

struct fl_core {
    double                sample_rate;
    uint32_t              max_block_frames;
    fl_hal_host_t         hal;
    fl_spsc_event_queue_t event_q;

    FL_ATOMIC(uint32_t)   active_track_mirror;
    FL_ATOMIC(uint32_t)   active_voices_mirror;
    fl_track_shadow_t     trk_shadow[FL_MAX_TRACKS];
    fl_mseg_node_t        shadow_mseg[FL_MSEG_MAX_NODES];
    uint32_t              shadow_mseg_count;

    FL_ATOMIC(uint32_t)   tuning_seq;
    fl_tuning_table_t     shadow_tuning;
    uint32_t              audio_tuning_seq;

    fl_voice_mgr_t        voice_mgr;
    fl_track_dsp_t        track_dsp[FL_MAX_TRACKS];
    fl_tp_limiter_t       master_limiter;
    fl_fx_rack_t          fx_rack;

    FL_ATOMIC(uint32_t)   track_send[FL_MAX_TRACKS][FL_SEND_BUS_COUNT];
    FL_ATOMIC(uint32_t)   send_bus_type[FL_SEND_BUS_COUNT];
    FL_ATOMIC(uint32_t)   send_bus_gain[FL_SEND_BUS_COUNT];
    FL_ATOMIC(uint32_t)   send_bus_p0[FL_SEND_BUS_COUNT];
    FL_ATOMIC(uint32_t)   send_bus_p1[FL_SEND_BUS_COUNT];
    FL_ATOMIC(uint32_t)   send_bus_p2[FL_SEND_BUS_COUNT];
    fl_fx_insert_t        send_fx[FL_SEND_BUS_COUNT];
    uint32_t              send_tail_rem[FL_SEND_BUS_COUNT];

    FL_ATOMIC(uint32_t)   tel_m_lufs;
    FL_ATOMIC(uint32_t)   tel_s_lufs;
    FL_ATOMIC(uint32_t)   tel_i_lufs;
    FL_ATOMIC(uint32_t)   tel_tp_db;
    FL_ATOMIC(uint32_t)   tel_tp_hold_db;
    FL_ATOMIC(uint32_t)   tel_lim_gr_db;
    FL_ATOMIC(uint32_t)   tel_dyneq_gr[FL_DYNEQ_BANDS];
    FL_ATOMIC(uint32_t)   tel_dyneq_mask;
    FL_ATOMIC(uint32_t)   tel_dispr_fc;
    FL_ATOMIC(uint32_t)   tel_dispr_r;
    FL_ATOMIC(uint32_t)   tel_dispr_stages;

    FL_ATOMIC(uint32_t)   scope_l[FL_SCOPE_RING_SIZE];
    FL_ATOMIC(uint32_t)   scope_r[FL_SCOPE_RING_SIZE];
    FL_ATOMIC(uint32_t)   scope_wpos;

    FL_ATOMIC(uint32_t)   npu_seq;
    FL_ATOMIC(uint32_t)   npu_lx;
    FL_ATOMIC(uint32_t)   npu_ly;
    FL_ATOMIC(uint32_t)   npu_conf;

    /* INT-2: Per-track real-time Arpeggiators & live asset/WASM slots */
    fl_arp_t              arp[FL_MAX_TRACKS];
    fl_arp_config_t       arp_shadow[FL_MAX_TRACKS];
    FL_ATOMIC(uint32_t)   arp_dirty[FL_MAX_TRACKS];
    FL_ATOMIC(uint32_t)   arp_tel[FL_MAX_TRACKS][6];
    /* v2.6.0 Wave 3: Per-track String & Percussion Playing Techniques */
    fl_play_artic_cfg_t   play_artic_cfg[FL_MAX_TRACKS];
    fl_play_artic_rt_t    play_artic_rt[FL_MAX_TRACKS];
    FL_ATOMIC(uint32_t)   play_artic_dirty[FL_MAX_TRACKS];
    fl_play_artic_cfg_t   play_artic_shadow[FL_MAX_TRACKS];
    FL_ATOMIC(uint32_t)   rompler_zone_count;
    void                 *rompler_bank_owned;
    fl_user_wasm_slot_t   user_wasm[FL_MAX_TRACKS];
    float                 custom_conv_ir[FL_CONV_IR_TAPS];
    uint32_t              custom_conv_ir_len;
    FL_ATOMIC(uint32_t)   custom_conv_ir_dirty;

    /* INT-5: Performance layer (PARTS, RST+Undo, WAYPNTS, HOLD=FX 16) */
    fl_perf_state_t       perf;

    /* v2.8.0: Deep Engine Parity, Organic Mod (TIDE/SWARM), Labyrinth UI cfg, SYNTH-DSL VM */
    fl_deep_parity_state_t deep_parity_shadow[FL_MAX_TRACKS];
    FL_ATOMIC(uint32_t)    deep_parity_dirty[FL_MAX_TRACKS];
    float                  organic_rates_shadow[FL_MAX_TRACKS][FL_TIDE_COUNT];
    FL_ATOMIC(uint32_t)    organic_rates_dirty[FL_MAX_TRACKS];
    fl_organic_mod_t       organic_mod_tel[FL_MAX_TRACKS];
    FL_ATOMIC(uint32_t)    organic_tel_seq[FL_MAX_TRACKS];
    fl_dsl_vm_t            dsl_vm[FL_MAX_TRACKS];
    char                   dsl_last_script[FL_MAX_TRACKS][256];
    FL_ATOMIC(uint32_t)    dsl_node_count[FL_MAX_TRACKS];
    uint16_t               lab_reg_a[FL_MAX_TRACKS];
    uint16_t               lab_reg_b[FL_MAX_TRACKS];
    uint8_t                lab_bits_a[FL_MAX_TRACKS];
    uint8_t                lab_bits_b[FL_MAX_TRACKS];
    uint8_t                lab_chained[FL_MAX_TRACKS];
    uint8_t                lab_freeze[FL_MAX_TRACKS];
    float                  lab_corrupt[FL_MAX_TRACKS];

    /* v3.0.0: Lock-free UI->RT mod staging, 16ch GM Bus, per-note Poly AT & active mask. */
    fl_mod_sync_t          mod_sync;
    fl_gm_bus_t            gm_bus;
    FL_ATOMIC(uint32_t)    poly_at[16][128];
};

static inline uint32_t fl_f2u(float v) { uint32_t b = 0u; memcpy(&b, &v, sizeof(b)); return b; }
static inline float    fl_u2f(uint32_t b) { float v = 0.0f; memcpy(&v, &b, sizeof(v)); return v; }

void fl_core_drain_events(fl_core_t *core);
void fl_send_bus_init(fl_core_t *core, double sample_rate);
void fl_send_bus_process(fl_core_t *core,
                         float send_l[FL_SEND_BUS_COUNT][FL_VOICE_SUBBLOCK],
                         float send_r[FL_SEND_BUS_COUNT][FL_VOICE_SUBBLOCK],
                         float *out_l, float *out_r, uint32_t frames);

void fl_core_ext_init(fl_core_t *core, double sample_rate);
void fl_core_ext_destroy(fl_core_t *core);
void fl_core_ext_sync_pre_render(fl_core_t *core);
void fl_core_ext_rt_tick(fl_core_t *core, float *out_l, float *out_r, uint32_t frames);
void fl_arp_process_block_rt(fl_arp_t *arp, fl_voice_mgr_t *vm, uint32_t track, uint32_t frames);

void fl_perf_init(fl_core_t *core);
void fl_perf_rt_process(fl_core_t *core, float *out_l, float *out_r, uint32_t frames);

void fl_core_v28_init(fl_core_t *core, double sample_rate);
void fl_core_v28_sync_pre_render(fl_core_t *core);
void fl_core_v28_publish_tel(fl_core_t *core);

#endif /* FL_V2_CORE_INTERNAL_H */
