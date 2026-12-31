/* SPDX-License-Identifier: Apache-2.0 */
/* Explicit portable C11 Hardware Abstraction Layer (HAL) contract (Law #3).
 * Zero OS-specific headers and zero legacy 800x600 display framebuffer (Law #6). */

#ifndef FL_V2_HAL_H
#define FL_V2_HAL_H

#include <stddef.h>
#include <stdint.h>

#include "fl_v2/fl_mc_posix.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_HAL_ABI_VERSION 2u

typedef enum fl_hal_log_level {
    FL_LOG_INFO  = 0,
    FL_LOG_WARN  = 1,
    FL_LOG_ERROR = 2,
    FL_LOG_DEBUG = 3
} fl_hal_log_level_t;

/* ----------------------------------------------------------- Clock HAL --- */
typedef struct fl_hal_clock {
    void *ctx;
    uint64_t (*monotonic_ns)(void *ctx);
} fl_hal_clock_t;

/* ------------------------------------------------------------- Log HAL --- */
typedef struct fl_hal_log {
    void *ctx;
    void (*log_msg)(void *ctx, int level, const char *msg);
} fl_hal_log_t;

/* ----------------------------------------------------------- Audio HAL --- */
typedef void (*fl_hal_audio_cb_t)(float *out_l, float *out_r, uint32_t frames, void *user);

typedef struct fl_hal_audio_cfg {
    uint32_t sample_rate;
    uint32_t block_frames;
    uint32_t channels;
    uint32_t realtime_prio;
} fl_hal_audio_cfg_t;

typedef struct fl_hal_audio {
    void *ctx;
    int      (*open)(void *ctx, const fl_hal_audio_cfg_t *cfg, fl_hal_audio_cb_t cb, void *user);
    void     (*start)(void *ctx);
    void     (*stop)(void *ctx);
    void     (*close)(void *ctx);
    uint32_t (*xruns)(void *ctx);
} fl_hal_audio_t;

/* ------------------------------------------------------------ MIDI HAL --- */
typedef struct fl_hal_midi_io {
    void *ctx;
    int (*read_pkt)(void *ctx, uint32_t *pkt_out);
    int (*write_pkt)(void *ctx, uint32_t pkt);
} fl_hal_midi_io_t;

/* --------------------------------------------------------- Storage HAL --- */
typedef struct fl_hal_storage {
    void *ctx;
    const char *root_dir;
    int32_t (*request)(void *ctx, int32_t op, const char *path, int32_t flags,
                       int64_t offset, void *buf, int32_t len);
    int32_t (*poll)(void *ctx, int32_t req_id);
    void    (*cancel)(void *ctx, int32_t req_id);
} fl_hal_storage_t;

/* --------------------------------------------------------- Threads HAL --- */
typedef struct fl_hal_threads {
    void *ctx;
    uint32_t (*worker_count)(void *ctx);
    int      (*submit)(void *ctx, fl_mc_job_fn fn, uintptr_t arg);
    void     (*wait_all)(void *ctx);
    void     (*telemetry)(void *ctx, fl_mc_telemetry_t *out);
} fl_hal_threads_t;

/* -------------------------------------------------------- Aggregate Host --- */
typedef struct fl_hal_host {
    uint32_t         abi_version;
    const char      *host_name;
    void            *ctx;
    fl_hal_clock_t   clock;
    fl_hal_log_t     log;
    fl_hal_audio_t   audio;
    fl_hal_midi_io_t midi;
    fl_hal_storage_t storage;
    fl_hal_threads_t threads;
} fl_hal_host_t;

/** Bind a context-bearing fl_mc_pool_t instance to host->threads. */
void fl_hal_bind_mc_pool(fl_hal_host_t *host, fl_mc_pool_t *pool);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_HAL_H */
