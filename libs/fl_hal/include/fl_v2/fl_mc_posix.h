/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed & instance-refactored from V1 fl_mc_posix.h) */
/* Reusable multi-instance POSIX / Linux ARM64 / Android / Win32 worker pool.
 *
 * Strictly zero mutable process globals (Law #1).
 * Strictly free of OS-specific headers in this public header (Law #3). */

#ifndef FL_V2_MC_POSIX_H
#define FL_V2_MC_POSIX_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FL_MC_MAX_WORKERS 6u
#define FL_MC_MAX_CPUS    64u

/** Opaque multi-instance worker pool handle. */
typedef struct fl_mc_pool fl_mc_pool_t;

typedef void (*fl_mc_job_fn)(uintptr_t arg);

typedef struct fl_mc_config {
    uint32_t max_workers;  /* 0 = auto-detect up to FL_MC_MAX_WORKERS */
    uint32_t sample_rate;  /* 0 = default 48000 Hz (used for Android ADPF budget) */
    uint32_t block_frames; /* 0 = default 128 frames (used for Android ADPF budget) */
    int      enable_adpf;  /* 1 = enable optional Android APerformanceHint session */
} fl_mc_config_t;

typedef struct fl_mc_telemetry {
    uint32_t online;
    uint32_t workers;
    int32_t  cores;
    int32_t  big_cores;
    int32_t  big_pinned;
    int32_t  adpf_active;
    uint64_t jobs_submitted;
    uint64_t jobs_completed;
    uint64_t wait_calls;
} fl_mc_telemetry_t;

/** Core API `fl_mc_default_config` (see header contract & docs/ACADEMIC_REFERENCES.md). */
fl_mc_config_t fl_mc_default_config(void);
fl_mc_pool_t  *fl_mc_pool_create(const fl_mc_config_t *config);
void           fl_mc_pool_destroy(fl_mc_pool_t *pool);

/** Core API `fl_mc_pool_workers` (see header contract & docs/ACADEMIC_REFERENCES.md). */
uint32_t fl_mc_pool_workers(const fl_mc_pool_t *pool);
int      fl_mc_pool_is_online(const fl_mc_pool_t *pool);
int      fl_mc_pool_submit(fl_mc_pool_t *pool, fl_mc_job_fn fn, uintptr_t arg);
/** Core API `fl_mc_pool_wait_all` (see header contract & docs/ACADEMIC_REFERENCES.md). */
void     fl_mc_pool_wait_all(fl_mc_pool_t *pool);
void     fl_mc_pool_get_telemetry(const fl_mc_pool_t *pool, fl_mc_telemetry_t *out);

/** Core API `fl_mc_pool_adpf_report_ns` (see header contract & docs/ACADEMIC_REFERENCES.md). */
void fl_mc_pool_adpf_report_ns(fl_mc_pool_t *pool, int64_t elapsed_ns, uint32_t block_frames);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_MC_POSIX_H */
