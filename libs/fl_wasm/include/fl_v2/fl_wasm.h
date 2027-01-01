/* SPDX-License-Identifier: Apache-2.0 */
/* Fuel-metered, memory-capped multi-instance UserDspWasm sandbox (Law #7). */
#ifndef FL_V2_WASM_H
#define FL_V2_WASM_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum fl_wasm_status {
    FL_WASM_OK                 = 0,
    FL_WASM_ERR_NULL           = 1,
    FL_WASM_ERR_PARSE          = 2,
    FL_WASM_ERR_LOAD           = 3,
    FL_WASM_ERR_LINK           = 4,
    FL_WASM_ERR_MISSING_EXPORT = 5,
    FL_WASM_ERR_MEMORY_LIMIT   = 6,
    FL_WASM_ERR_OUT_OF_FUEL    = 7,
    FL_WASM_ERR_TRAP           = 8,
    FL_WASM_ERR_BOUNDS         = 9
} fl_wasm_status_t;

typedef struct fl_wasm_config {
    double   sample_rate;
    uint32_t max_block_frames;
    uint32_t stack_bytes;
    uint32_t max_memory_pages; /* 64 KiB/page; clamped to [1, 64] */
    uint64_t fuel_per_block;
    uint64_t fuel_per_control;
} fl_wasm_config_t;

typedef struct fl_wasm_telemetry {
    uint64_t         last_block_fuel_used;
    uint64_t         total_traps;
    uint32_t         memory_bytes;
    fl_wasm_status_t last_status;
} fl_wasm_telemetry_t;

typedef struct fl_wasm_dsp fl_wasm_dsp_t;

/** Core API `fl_wasm_default_config` (see header contract & docs/ACADEMIC_REFERENCES.md). */
fl_wasm_config_t fl_wasm_default_config(double sample_rate, uint32_t max_block_frames);

fl_wasm_dsp_t   *fl_wasm_create(const fl_wasm_config_t *cfg);
/** Destroy an instance created by `fl_wasm_destroy` (`NULL` safe). [Control thread] */
void             fl_wasm_destroy(fl_wasm_dsp_t *dsp);

fl_wasm_status_t fl_wasm_load(fl_wasm_dsp_t *dsp, const uint8_t *wasm_bytes, size_t wasm_len);
/** Schema-validated serializer/parser `fl_wasm_unload`. [Control thread] */
void             fl_wasm_unload(fl_wasm_dsp_t *dsp);
int              fl_wasm_is_loaded(const fl_wasm_dsp_t *dsp);

/** Core API `fl_wasm_note_on` (see header contract & docs/ACADEMIC_REFERENCES.md). */
fl_wasm_status_t fl_wasm_note_on(fl_wasm_dsp_t *dsp, uint8_t note, float velocity_01);
fl_wasm_status_t fl_wasm_set_param(fl_wasm_dsp_t *dsp, uint32_t index, float value);
fl_wasm_status_t fl_wasm_process(fl_wasm_dsp_t *dsp, float *out_l, float *out_r, uint32_t frames);

/** Query current state or metadata via `fl_wasm_get_telemetry`. [Thread-safe] */
void             fl_wasm_get_telemetry(const fl_wasm_dsp_t *dsp, fl_wasm_telemetry_t *out);
const char      *fl_wasm_last_error(const fl_wasm_dsp_t *dsp);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_WASM_H */
