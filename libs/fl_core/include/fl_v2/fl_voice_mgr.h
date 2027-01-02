/* SPDX-License-Identifier: Apache-2.0 */
/* 8-track multitimbral, 32-voice polyphonic voice manager with pre-allocated
 * dual-engine slabs, Seamless Sound Switching (SSS), Voice FLAVOUR,
 * MPE, portamento, SMAT 40, equal-power panning, and click-free steal tail. */

#ifndef FL_V2_VOICE_MGR_H
#define FL_V2_VOICE_MGR_H

#include <stddef.h>
#include <stdint.h>

#include "fl_v2/fl_auto_lane.h"
#include "fl_v2/fl_deep_parity.h"
#include "fl_v2/fl_engine.h"
#include "fl_v2/fl_env.h"
#include "fl_v2/fl_flav_lock.h"
#include "fl_v2/fl_lfo.h"
#include "fl_v2/fl_organic_mod.h"
#include "fl_v2/fl_params.h"
#include "fl_v2/fl_play_artic.h"
#include "fl_v2/fl_slope_gen.h"
#include "fl_v2/fl_smat.h"
#include "fl_v2/fl_spsc.h"
#include "fl_v2/fl_tuning.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_MAX_VOICES     32u
#define FL_MAX_ENGINES    128u
#define FL_MAX_TRACKS     8u
#define FL_MPE_CHANNELS   16u
#define FL_VOICE_SUBBLOCK 64u

#define FL_PART_NORMAL      0u
#define FL_PART_LAYER       1u
#define FL_PART_SPLIT       2u
#define FL_PART_ROUND_ROBIN 3u
#define FL_PART_RND_ROBIN   4u
#define FL_PART_XFADE       5u
#define FL_PART_DUEL        6u

#define FL_SPLIT_ZONE_OFF   0u
#define FL_SPLIT_ZONE_LOW   1u
#define FL_SPLIT_ZONE_HI    2u
#define FL_SPLIT_ZONE_FULL  3u

#define FL_CH_MODE_FOLW     0u
#define FL_CH_MODE_OMNI     17u

typedef enum fl_voice_state {
    FL_VOICE_IDLE      = 0,
    FL_VOICE_ACTIVE    = 1,
    FL_VOICE_RELEASING = 2
} fl_voice_state_t;

typedef struct fl_mpe_channel {
    float bend_semitones;
    float pressure;
    float slide;
    float mod_wheel;
} fl_mpe_channel_t;

#define FL_MOTION_STEPS 16u
#define FL_MOTION_LANE_COUNT 4u

typedef struct fl_motion_lane {
    uint8_t enabled;
    uint8_t length;   /* [1..16] */
    uint8_t rsv[2];
    float   div_beats;
    float   smooth;   /* [0..1] */
    float   steps[FL_MOTION_STEPS]; /* [-1..+1] */
    float   cur_val;
    double  phase;
} fl_motion_lane_t;

typedef struct fl_track_cfg {
    uint8_t  enabled;
    uint8_t  muted;
    uint8_t  solo;
    uint8_t  midi_channel;
    uint8_t  key_lo;
    uint8_t  key_hi;
    uint8_t  part_mode;
    uint8_t  has_last_note;
    uint8_t  split_zone;
    uint8_t  ch_mode;
    int8_t   transpose;
    uint8_t  layer_member;
    float    volume;
    float    pan;
    uint32_t active_engine_idx;
    uint32_t engine_b_idx;
    float    last_note_midi;
    float    params[FL_PARAM_COUNT];
    fl_smat_t smat;
    float    last_mod_dsts[FL_MOD_DST_COUNT];
    /* Extended modulation parameters (INT-2) */
    uint8_t  lfo_sync[2];
    float    lfo_delay_ms[2];
    float    lfo_fade_ms[2];
    float    lfo_phase_off[2];
    float    lfo_sh_slew_ms[2];
    uint8_t  lfo_one_shot[2];
    uint8_t  slope_mode;
    float    slope_rate_hz;
    float    slope_shape;
    float    slope_curve;
    float    slope_smooth;
    float    slope_shift;
    uint8_t  mseg_bpm_sync;
    float    mseg_div_beats;
    fl_motion_lane_t motion[FL_MOTION_LANE_COUNT];
    fl_auto_lane_t   auto_lane;
    float    lfo3_rate_hz;
    uint8_t  lfo3_shape;
    uint8_t  rsv_m[3];
    fl_play_artic_cfg_t play_artic;
    fl_flav_lock_table_t flav_lock;
    fl_deep_parity_state_t deep_parity;
    fl_organic_mod_t       organic_mod;
    FL_ATOMIC(uint32_t) preset_trim_bits;
} fl_track_cfg_t;

typedef struct fl_voice {
    fl_env_dadsr_t   env_amp;
    fl_env_dadsr_t   env_mod;
    fl_env_dadsr_t   env_aux;
    fl_env_mseg_t    mseg;
    fl_lfo_t         lfo1;
    fl_lfo_t         lfo2;
    fl_lfo_t         lfo3;
    fl_slope_gen_t   slope_gen;
    float            velocity;
    float            bend_semitones;
    float            pressure;
    float            slide;
    float            mod_wheel;
    float            current_midi;
    float            target_midi;
    float            pan;
    float            flavour_seed;
    float            rand_seed;
    float            last_out_l;
    float            last_out_r;
    float            steal_tail_l;
    float            steal_tail_r;
    float            steal_decay_l;
    float            steal_decay_r;
    uint32_t         steal_rem;
    uint64_t         age;
    uint8_t          channel;
    uint8_t          note;
    uint8_t          track_idx;
    uint8_t          engine_idx;
    uint8_t          engine_b_idx;
    uint8_t          dual_active;
    uint8_t          rsv[2];
    fl_voice_state_t state;
} fl_voice_t;

typedef struct fl_voice_mgr {
    double                    sample_rate;
    const fl_engine_vtable_t *engines[FL_MAX_ENGINES];
    void                     *engine_shared[FL_MAX_ENGINES];
    uint32_t                  engine_count;
    uint32_t                  active_engine_idx;
    const fl_engine_vtable_t *engine;
    uint8_t                  *voice_slab_raw;
    uint8_t                  *voice_slab;
    uint8_t                  *voice_slab_b_raw;
    uint8_t                  *voice_slab_b;
    size_t                    voice_stride;
    fl_voice_t                voices[FL_MAX_VOICES];
    fl_mpe_channel_t          channels[FL_MPE_CHANNELS];
    fl_track_cfg_t            tracks[FL_MAX_TRACKS];
    uint32_t                  active_track;
    uint8_t                   route_follow;
    uint8_t                   rsv[3];
    fl_smat_t                 smat;
    fl_tuning_table_t         tuning;
    fl_mseg_node_t            mseg_template[FL_MSEG_MAX_NODES];
    uint32_t                  mseg_node_count;
    float                     params[FL_PARAM_COUNT];
    float                     last_note_midi;
    uint8_t                   has_last_note;
    uint64_t                  note_counter;
    uint32_t                  active_count;
    const float              *ext_in_l;
    const float              *ext_in_r;
    uint32_t                  ext_in_offset;
    float                     npu_x;
    float                     npu_y;
    uint32_t                  rr_cursor;
} fl_voice_mgr_t;

/** Initialize `fl_voice_mgr_init` state for the given sample rate. [Control thread] */
int      fl_voice_mgr_init(fl_voice_mgr_t *mgr, double sample_rate,
                           const fl_engine_vtable_t *const *engines,
                           uint32_t engine_count);
/** Destroy an instance created by `fl_voice_mgr_destroy` (`NULL` safe). [Control thread] */
void     fl_voice_mgr_destroy(fl_voice_mgr_t *mgr);
void     fl_voice_mgr_set_active_track(fl_voice_mgr_t *mgr, uint32_t track_idx);
void     fl_voice_mgr_set_track_enabled(fl_voice_mgr_t *mgr, uint32_t track_idx, uint8_t enabled);
/** Update configuration or parameter state via `fl_voice_mgr_set_track_mix`. [Control/RT] */
void     fl_voice_mgr_set_track_mix(fl_voice_mgr_t *mgr, uint32_t track_idx,
                                    uint32_t field, float value);
void     fl_voice_mgr_set_track_part(fl_voice_mgr_t *mgr, uint32_t track_idx,
                                     uint8_t part_mode, uint8_t midi_ch,
                                     uint8_t key_lo, uint8_t key_hi);
/** Update configuration or parameter state via `fl_voice_mgr_set_route_follow`. [Control/RT] */
void     fl_voice_mgr_set_route_follow(fl_voice_mgr_t *mgr, uint8_t enabled);
void     fl_voice_mgr_set_param(fl_voice_mgr_t *mgr, fl_param_id_t id, float value);
void     fl_voice_mgr_set_track_param(fl_voice_mgr_t *mgr, uint32_t track_idx,
                                      fl_param_id_t id, float value);
/** Update configuration or parameter state via `fl_voice_mgr_set_smat_slot`. [Control/RT] */
void     fl_voice_mgr_set_smat_slot(fl_voice_mgr_t *mgr, uint32_t slot,
                                    fl_mod_src_t src, fl_mod_dst_t dst,
                                    fl_mod_src_t via_src, float amount);
/** Update configuration or parameter state via `fl_voice_mgr_set_track_smat_slot_ex`. [Control/RT] */
void     fl_voice_mgr_set_track_smat_slot_ex(fl_voice_mgr_t *mgr, uint32_t track_idx,
                                             uint32_t slot, fl_mod_src_t src,
                                             fl_mod_dst_t dst, fl_mod_src_t via_src,
                                             float amount, fl_mod_curve_t curve,
                                             fl_mod_polarity_t polarity, uint8_t bypass);
/** Update configuration or parameter state via `fl_voice_mgr_set_mseg_node`. [Control/RT] */
void     fl_voice_mgr_set_mseg_node(fl_voice_mgr_t *mgr, uint32_t idx, const fl_mseg_node_t *node);
void     fl_voice_mgr_note_on(fl_voice_mgr_t *mgr, uint8_t channel, uint8_t note, float velocity_01);
void     fl_voice_mgr_note_on_track(fl_voice_mgr_t *mgr, uint32_t track_idx,
                                    uint8_t channel, uint8_t note, float velocity_01);
/** Core API `fl_voice_mgr_note_off` (see header contract & docs/ACADEMIC_REFERENCES.md). */
void     fl_voice_mgr_note_off(fl_voice_mgr_t *mgr, uint8_t channel, uint8_t note);
void     fl_voice_mgr_all_notes_off(fl_voice_mgr_t *mgr);
void     fl_voice_mgr_mpe_pitch(fl_voice_mgr_t *mgr, uint8_t channel, float semitones);
/** Core API `fl_voice_mgr_mpe_pressure` (see header contract & docs/ACADEMIC_REFERENCES.md). */
void     fl_voice_mgr_mpe_pressure(fl_voice_mgr_t *mgr, uint8_t channel, float pressure_01);
void     fl_voice_mgr_mpe_slide(fl_voice_mgr_t *mgr, uint8_t channel, float slide_01);
void     fl_voice_mgr_mod_wheel(fl_voice_mgr_t *mgr, uint8_t channel, float mod_01);
/** Return item count reported by `fl_voice_mgr_active_count`. [Thread-safe] */
uint32_t fl_voice_mgr_active_count(const fl_voice_mgr_t *mgr);
void     fl_voice_mgr_render_tracks(fl_voice_mgr_t *mgr,
                                    float *trk_l[FL_MAX_TRACKS],
                                    float *trk_r[FL_MAX_TRACKS],
                                    uint8_t trk_active[FL_MAX_TRACKS],
                                    uint32_t trk_voices[FL_MAX_TRACKS],
                                    uint32_t frames);
/** Core API `fl_voice_mgr_render` (see header contract & docs/ACADEMIC_REFERENCES.md). */
void     fl_voice_mgr_render(fl_voice_mgr_t *mgr, float *out_l, float *out_r, uint32_t frames);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_VOICE_MGR_H */
