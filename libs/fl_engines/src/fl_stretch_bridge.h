/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 (wraps vendored signalsmith-stretch & signalsmith-linear MIT) */
/* C11/C++17 opaque-handle ABI for real-time phase-vocoder time-stretch & pitch-shift. */

#ifndef FL_STRETCH_BRIDGE_H
#define FL_STRETCH_BRIDGE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct fl_stretch fl_stretch_t;

/**
 * Allocate and pre-configure a SignalsmithStretch processor (Control thread ONLY).
 * `channels`: 1 (mono) or 2 (stereo).
 * `sample_rate`: Hz in [8000, 384000].
 * `cheaper`: non-zero selects `presetCheaper(..., splitComputation=true)`.
 */
fl_stretch_t *fl_stretch_create(int channels, float sample_rate, int cheaper);
/** Destroy a SignalsmithStretch processor (`NULL` safe, Control thread). */
void fl_stretch_destroy(fl_stretch_t *s);
/** Reset internal STFT and phase-vocoder history without reallocating (RT-safe). */
void fl_stretch_reset(fl_stretch_t *s);
/** Set pitch transposition in semitones; `tonality_limit` as fraction of SR (0 = default). */
void fl_stretch_set_transpose_semitones(fl_stretch_t *s, float semitones, float tonality_limit);
/** Set formant shift in semitones; `compensate_pitch` non-zero compensates pitch shift. */
void fl_stretch_set_formant_semitones(fl_stretch_t *s, float semitones, int compensate_pitch);
/** Query analysis latency in samples. */
int  fl_stretch_input_latency(const fl_stretch_t *s);
/** Query synthesis latency in samples. */
int  fl_stretch_output_latency(const fl_stretch_t *s);
/**
 * Provide pre-roll audio for glitch-free seeking (RT-safe, zero-alloc).
 * `in_r` may be NULL for mono processors.
 */
void fl_stretch_seek_f32(fl_stretch_t *s, const float *in_l, const float *in_r,
                         int in_frames, double playback_rate);
/**
 * Process audio through SignalsmithStretch (RT-safe, zero heap allocations).
 * `in_r` / `out_r` may be NULL for mono. Finite/clamp guard applied to all outputs.
 */
void fl_stretch_process_f32(fl_stretch_t *s,
                            const float *in_l, const float *in_r, int in_frames,
                            float *out_l, float *out_r, int out_frames);

/** Pure zero-alloc helper: Hann window value for phase in [0..1]. */
float fl_stretch_hann_win(float phase01);
/** Pure zero-alloc helper: frequency multiplier for semitone offset. */
float fl_stretch_pitch_ratio(float semitones);

#ifdef __cplusplus
}
#endif

#endif /* FL_STRETCH_BRIDGE_H */
