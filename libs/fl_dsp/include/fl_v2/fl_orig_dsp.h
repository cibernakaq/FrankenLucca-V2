/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 fl_orig_dsp.h) */
/* Pure C11 multi-instance synthesis kernel contract for FrankenLucca V2 original DSP. */
#ifndef FL_V2_ORIG_DSP_H
#define FL_V2_ORIG_DSP_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "fl_v2/fl_orig_math.h"
#include "fl_v2/fl_simd.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct fl_orig_voice_in {
    float   sample_rate;
    float   freq_hz;
    float   pitch_mul;
    float   vel;
    float   vel_raw;
    float   aftertouch;
    int32_t mod_cutoff;
    int32_t mod_timbre;
    int32_t env_amp_q15;
    int16_t p[8];
    uint8_t note;
    uint8_t preset_idx;
    uint8_t gate;
    uint8_t pad_;
} fl_orig_voice_in_t;

typedef struct fl_orig_kernel_vtable {
    const char *id;
    size_t      state_bytes;
    void (*init)(void *state, float sample_rate, uint32_t seed);
    void (*note_on)(void *state, const fl_orig_voice_in_t *in);
    void (*render_f32)(void *state, const fl_orig_voice_in_t *in,
                       float *out_l, float *out_r, uint32_t frames);
} fl_orig_kernel_vtable_t;

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_ORIG_DSP_H */
