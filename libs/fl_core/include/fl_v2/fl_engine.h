/* SPDX-License-Identifier: Apache-2.0 */
/* Pluggable synthesis engine vtable contract (fl_engine_vtable_t ABI v2).
 * Supports arbitrary pre-allocated per-voice slab states and immutable shared tables. */

#ifndef FL_V2_ENGINE_H
#define FL_V2_ENGINE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FL_ENGINE_ABI_VERSION 2u
#define FL_ENGINE_MACRO_COUNT 8u

struct fl_deep_parity_state;

typedef struct fl_engine_render_ctx {
    float    freq_hz;
    float    detune_cents;
    float    waveform;
    float    pulse_width;
    float    mod_cutoff;
    float    mod_timbre;
    float    aftertouch;
    float    velocity;
    float    macro[FL_ENGINE_MACRO_COUNT];
    double       sample_rate;
    uint32_t     voice_index;
    uint32_t     active_voices;
    uint8_t      note;
    uint8_t      gate;
    const float *track_params;      /* optional FL_PARAM_COUNT array */
    uint32_t     track_param_count;
    const float *audio_in_l;        /* optional sidechain/external audio L */
    const float *audio_in_r;        /* optional sidechain/external audio R */
    const struct fl_deep_parity_state *deep_parity; /* optional per-track deep parity cfg */
} fl_engine_render_ctx_t;

typedef struct fl_engine_vtable {
    uint32_t    abi_version;
    const char *id;
    const char *name;
    size_t      shared_state_size;
    size_t      voice_state_size;
    void (*shared_init)(void *shared, double sample_rate);
    void (*voice_init)(void *state, const void *shared, double sample_rate);
    void (*voice_note_on)(void *state, const void *shared,
                          const fl_engine_render_ctx_t *ctx, uint32_t seed);
    void (*voice_render)(void *state, const void *shared,
                         const fl_engine_render_ctx_t *ctx,
                         float *out_l, float *out_r, uint32_t frames);
    void (*shared_destroy)(void *shared);
} fl_engine_vtable_t;

extern const fl_engine_vtable_t fl_vtable_polyblep;
const fl_engine_vtable_t *fl_engine_polyblep_vtable(void);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_ENGINE_H */
