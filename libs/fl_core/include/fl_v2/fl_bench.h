/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Portable deterministic 32-voice Core stress benchmark (RPi 5 / DAW / Android). */

#ifndef FL_V2_BENCH_H
#define FL_V2_BENCH_H

#include <stdint.h>

#include "fl_v2/fl_core.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct fl_bench_result {
    uint32_t voices_tested;
    uint32_t blocks_rendered;
    uint32_t xruns;
    float    p50_us;
    float    p99_us;
    float    rt_margin_pct;
} fl_bench_result_t;

/** Run an isolated off-RT deterministic 32-voice stress benchmark. */
void fl_core_run_stress_bench(uint32_t tier, double sample_rate, fl_bench_result_t *out);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_BENCH_H */
