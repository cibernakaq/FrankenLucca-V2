/* SPDX-License-Identifier: Apache-2.0 */
/* Pluggable synthesis engine vtable contract (fl_engine_vtable_t).
 * Allows Fase 1 engines to mount cleanly behind the 32-voice manager. */

#ifndef FL_V2_ENGINE_H
#define FL_V2_ENGINE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FL_ENGINE_ABI_VERSION     1u
#define FL_ENGINE_VOICE_STATE_MAX 256u

typedef struct fl_engine_render_ctx {
    float  freq_hz;
    float  detune_cents;
    float  waveform;
    float  pulse_width;
    float  mod_timbre;
    float  velocity;
    double sample_rate;
} fl_engine_render_ctx_t;

typedef struct fl_engine_vtable {
    uint32_t    abi_version;
    const char *id;
    const char *name;
    size_t      voice_state_size;
    void (*voice_init)(void *state, double sample_rate);
    void (*voice_note_on)(void *state, float freq_hz, float velocity, uint32_t seed);
    void (*voice_render)(void *state, const fl_engine_render_ctx_t *ctx,
                         float *out_l, float *out_r, uint32_t frames);
} fl_engine_vtable_t;

const fl_engine_vtable_t *fl_engine_polyblep_vtable(void);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_ENGINE_H */
