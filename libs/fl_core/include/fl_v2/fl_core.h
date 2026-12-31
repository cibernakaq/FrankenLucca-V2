/* SPDX-License-Identifier: Apache-2.0 */
#ifndef FL_V2_CORE_H
#define FL_V2_CORE_H

#include <stdint.h>

#include "fl_v2/fl_hal.h"
#include "fl_v2/fl_params.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Opaque multi-instance synthesizer engine context (Law #1: zero mutable globals). */
typedef struct fl_core fl_core_t;

typedef struct fl_core_config {
    double        sample_rate;
    uint32_t      max_block_frames;
    fl_hal_host_t hal;
} fl_core_config_t;

const char      *fl_core_version_string(void);
fl_core_config_t fl_core_default_config(double sample_rate, uint32_t max_block_frames);

fl_core_t *fl_core_create(const fl_core_config_t *config);
void       fl_core_destroy(fl_core_t *core);

/* Control-thread API (wait-free / lock-free SPSC into RT audio thread). */
void     fl_core_set_param(fl_core_t *core, fl_param_id_t id, float value);
float    fl_core_get_param(const fl_core_t *core, fl_param_id_t id);

void     fl_core_note_on(fl_core_t *core, uint8_t note, uint8_t velocity);
void     fl_core_note_off(fl_core_t *core, uint8_t note);
void     fl_core_all_notes_off(fl_core_t *core);

uint64_t fl_core_get_dropped_events(const fl_core_t *core);

/**
 * Real-time audio callback (Law #4): zero malloc, zero locks, zero I/O.
 * Outputs stereo float buffers of length `frames`.
 */
void fl_core_process(fl_core_t *core, float *out_l, float *out_r, uint32_t frames);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_CORE_H */
