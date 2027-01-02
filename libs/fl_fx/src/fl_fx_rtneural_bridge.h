/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 (wraps vendored RTNeural BSD-3-Clause, STL backend) */
/* C11/C++17 opaque-handle & zero-heap slab ABI for RTNeural 1->8->1 analog preamp. */

#ifndef FL_FX_RTNEURAL_BRIDGE_H
#define FL_FX_RTNEURAL_BRIDGE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FL_RTNEURAL_PROFILE_COUNT 4u
#define FL_RTNEURAL_WEIGHT_COUNT  25u /* w1[8] + b1[8] + w2[8] + b2[1] */

typedef struct fl_rtneural fl_rtneural_t;

/** Allocate and initialize an RTNeural 1->8->1 stereo preamp instance (Control thread). */
fl_rtneural_t *fl_rtneural_create(void);
/** Destroy an RTNeural preamp instance (`NULL` safe, Control thread). */
void fl_rtneural_destroy(fl_rtneural_t *m);
/** Reset internal layer and filter states without reallocating (RT-safe). */
void fl_rtneural_reset(fl_rtneural_t *m);
/** Select one of 4 deterministic analog preamp weight profiles (0..3, zero-alloc). */
void fl_rtneural_set_profile(fl_rtneural_t *m, uint32_t profile_idx);
/** Load 25 finite floats `[w1[8], b1[8], w2[8], b2[1]]` (returns 1 on success, zero-alloc). */
int  fl_rtneural_load_weights(fl_rtneural_t *m, const float *weights, size_t count);
/** Process stereo audio in-place with drive `[0..1]` and wet mix `[0..1]` (RT-safe, zero-alloc). */
void fl_rtneural_process_block(fl_rtneural_t *m, float *l, float *r,
                               uint32_t frames, float drive, float mix);

/**
 * Zero-heap, zero-global, memset-safe stereo RTNeural ModelT processor operating
 * directly on caller-owned `fl_nn_preamp_st_t` memory (`h[2][8]`, `lp[2]`).
 * Safe even when `fl_fx_rack.c` wipes `studio` via `memset(..., 0, ...)`.
 */
void fl_rtneural_process_slab_f32(float h[2][8], float lp[2],
                                  float *l, float *r, uint32_t frames,
                                  float fs, uint32_t profile_idx,
                                  float drive01, float bias01, float mix01);

#ifdef __cplusplus
}
#endif

#endif /* FL_FX_RTNEURAL_BRIDGE_H */
