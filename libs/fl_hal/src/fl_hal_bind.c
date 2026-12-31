/* SPDX-License-Identifier: Apache-2.0 */
/* Platform-independent HAL thread binding and default worker-pool configuration. */

#include "fl_v2/fl_hal.h"
#include "fl_v2/fl_mc_posix.h"

#include <stddef.h>

#define FL_MC_DEFAULT_SR    48000u
#define FL_MC_DEFAULT_BLOCK 128u

fl_mc_config_t fl_mc_default_config(void)
{
    fl_mc_config_t cfg;
    cfg.max_workers = 0u;
    cfg.sample_rate = FL_MC_DEFAULT_SR;
    cfg.block_frames = FL_MC_DEFAULT_BLOCK;
    cfg.enable_adpf = 0;
    return cfg;
}

static uint32_t fl_hal_mc_worker_count(void *ctx)
{
    return fl_mc_pool_workers((const fl_mc_pool_t *)ctx);
}

static int fl_hal_mc_submit(void *ctx, fl_mc_job_fn fn, uintptr_t arg)
{
    return fl_mc_pool_submit((fl_mc_pool_t *)ctx, fn, arg);
}

static void fl_hal_mc_wait_all(void *ctx)
{
    fl_mc_pool_wait_all((fl_mc_pool_t *)ctx);
}

static void fl_hal_mc_telemetry(void *ctx, fl_mc_telemetry_t *out)
{
    fl_mc_pool_get_telemetry((const fl_mc_pool_t *)ctx, out);
}

void fl_hal_bind_mc_pool(fl_hal_host_t *host, fl_mc_pool_t *pool)
{
    if (host == NULL) {
        return;
    }
    host->abi_version = FL_HAL_ABI_VERSION;
    host->threads.ctx = pool;
    host->threads.worker_count = (pool != NULL) ? fl_hal_mc_worker_count : NULL;
    host->threads.submit = (pool != NULL) ? fl_hal_mc_submit : NULL;
    host->threads.wait_all = (pool != NULL) ? fl_hal_mc_wait_all : NULL;
    host->threads.telemetry = (pool != NULL) ? fl_hal_mc_telemetry : NULL;
}
