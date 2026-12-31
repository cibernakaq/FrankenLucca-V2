/* SPDX-License-Identifier: Apache-2.0 */
#ifndef FL_V2_HAL_H
#define FL_V2_HAL_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Context-bearing host Hardware Abstraction Layer (Law #3).
 * Zero OS-specific headers are allowed inside include/fl_v2/ or src/fl_core/.
 */
typedef struct fl_hal_host {
    void *ctx;
    uint64_t (*monotonic_ns)(void *ctx);
    void (*log_msg)(void *ctx, int level, const char *msg);
} fl_hal_host_t;

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_HAL_H */
