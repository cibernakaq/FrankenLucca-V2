/* SPDX-License-Identifier: Apache-2.0 */
/* 32-voice polyphonic voice manager with pre-allocated multi-engine slabs,
 * MPE, portamento, SMAT, equal-power panning, and click-free steal tail. */

#ifndef FL_V2_VOICE_MGR_H
#define FL_V2_VOICE_MGR_H

#include <stddef.h>
#include <stdint.h>

#include "fl_v2/fl_engine.h"
#include "fl_v2/fl_env.h"
#include "fl_v2/fl_lfo.h"
#include "fl_v2/fl_params.h"
#include "fl_v2/fl_smat.h"
#include "fl_v2/fl_tuning.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_MAX_VOICES     32u
#define FL_MAX_ENGINES    64u
#define FL_MPE_CHANNELS   16u
#define FL_VOICE_SUBBLOCK 64u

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

typedef struct fl_voice {
    fl_env_dadsr_t   env_amp;
    fl_env_dadsr_t   env_mod;
    fl_env_mseg_t    mseg;
    fl_lfo_t         lfo1;
    fl_lfo_t         lfo2;
    float            velocity;
    float            bend_semitones;
    float            pressure;
    float            slide;
    float            mod_wheel;
    float            current_midi;
    float            target_midi;
    float            pan;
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
    size_t                    voice_stride;
    fl_voice_t                voices[FL_MAX_VOICES];
    fl_mpe_channel_t          channels[FL_MPE_CHANNELS];
    fl_smat_t                 smat;
    fl_tuning_table_t         tuning;
    fl_mseg_node_t            mseg_template[FL_MSEG_MAX_NODES];
    uint32_t                  mseg_node_count;
    float                     params[FL_PARAM_COUNT];
    float                     last_note_midi;
    uint8_t                   has_last_note;
    uint64_t                  note_counter;
    uint32_t                  active_count;
} fl_voice_mgr_t;

int      fl_voice_mgr_init(fl_voice_mgr_t *mgr, double sample_rate,
                           const fl_engine_vtable_t *const *engines,
                           uint32_t engine_count);
void     fl_voice_mgr_destroy(fl_voice_mgr_t *mgr);
void     fl_voice_mgr_set_param(fl_voice_mgr_t *mgr, fl_param_id_t id, float value);
void     fl_voice_mgr_set_smat_slot(fl_voice_mgr_t *mgr, uint32_t slot,
                                    fl_mod_src_t src, fl_mod_dst_t dst,
                                    fl_mod_src_t via_src, float amount);
void     fl_voice_mgr_set_mseg_node(fl_voice_mgr_t *mgr, uint32_t idx, const fl_mseg_node_t *node);
void     fl_voice_mgr_note_on(fl_voice_mgr_t *mgr, uint8_t channel, uint8_t note, float velocity_01);
void     fl_voice_mgr_note_off(fl_voice_mgr_t *mgr, uint8_t channel, uint8_t note);
void     fl_voice_mgr_all_notes_off(fl_voice_mgr_t *mgr);
void     fl_voice_mgr_mpe_pitch(fl_voice_mgr_t *mgr, uint8_t channel, float semitones);
void     fl_voice_mgr_mpe_pressure(fl_voice_mgr_t *mgr, uint8_t channel, float pressure_01);
void     fl_voice_mgr_mpe_slide(fl_voice_mgr_t *mgr, uint8_t channel, float slide_01);
void     fl_voice_mgr_mod_wheel(fl_voice_mgr_t *mgr, uint8_t channel, float mod_01);
uint32_t fl_voice_mgr_active_count(const fl_voice_mgr_t *mgr);
void     fl_voice_mgr_render(fl_voice_mgr_t *mgr, float *out_l, float *out_r, uint32_t frames);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_VOICE_MGR_H */
