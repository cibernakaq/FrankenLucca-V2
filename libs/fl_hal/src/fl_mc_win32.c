/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed & instance-refactored from V1 fl_mc_posix.c) */
/* Multi-instance Win32 worker pool.
 * Zero mutable process globals (Law #1); FTZ/DAZ enabled at worker entry (Law #4). */

#include "fl_v2/fl_mc_posix.h"
#include "fl_v2/fl_simd.h"

#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

#define FL_MC_DEFAULT_SR    48000u
#define FL_MC_DEFAULT_BLOCK 128u

enum {
    FL_ST_IDLE    = 0u,
    FL_ST_PENDING = 1u,
    FL_ST_STOP    = 2u
};

typedef struct fl_mc_slot {
    CRITICAL_SECTION   cs;
    CONDITION_VARIABLE cv_worker;
    CONDITION_VARIABLE cv_done;
    uint32_t           state;
    fl_mc_job_fn       fn;
    uintptr_t          arg;
    uint32_t           index;
    int                pin_big;
    _Atomic uint64_t   completed;
    HANDLE             thread;
} fl_mc_slot_t;

struct fl_mc_pool {
    fl_mc_slot_t     slots[FL_MC_MAX_WORKERS];
    uint32_t         nworkers;
    uint32_t         dispatched_mask;
    uint32_t         sample_rate;
    uint32_t         block_frames;
    int              started;
    _Atomic uint32_t online;
    int32_t          big_cores_count;
    int32_t          big_pinned_workers;
    _Atomic uint64_t jobs_submitted;
    _Atomic uint64_t wait_calls;
};

static uint32_t fl_clamp_workers(uint32_t detected, uint32_t req_max)
{
    uint32_t limit = FL_MC_MAX_WORKERS;
    if (req_max > 0u && req_max < limit) {
        limit = req_max;
    }
    return detected > limit ? limit : detected;
}

static DWORD WINAPI fl_mc_worker_win32(LPVOID arg_ptr)
{
    fl_mc_slot_t *s = (fl_mc_slot_t *)arg_ptr;
    fl_audio_ftz_state_t ftz = fl_audio_ftz_enter();

    for (;;) {
        fl_mc_job_fn fn;
        uintptr_t arg;

        EnterCriticalSection(&s->cs);
        while (s->state == FL_ST_IDLE) {
            SleepConditionVariableCS(&s->cv_worker, &s->cs, INFINITE);
        }
        if (s->state == FL_ST_STOP) {
            LeaveCriticalSection(&s->cs);
            break;
        }
        fn = s->fn;
        arg = s->arg;
        LeaveCriticalSection(&s->cs);

        if (fn != NULL) {
            fn(arg);
        }

        atomic_fetch_add_explicit(&s->completed, 1u, memory_order_release);

        EnterCriticalSection(&s->cs);
        s->state = FL_ST_IDLE;
        WakeAllConditionVariable(&s->cv_done);
        LeaveCriticalSection(&s->cs);
    }

    fl_audio_ftz_leave(ftz);
    return 0;
}

fl_mc_pool_t *fl_mc_pool_create(const fl_mc_config_t *config)
{
    fl_mc_config_t cfg = (config != NULL) ? *config : fl_mc_default_config();
    fl_mc_pool_t *pool;
    SYSTEM_INFO si;
    DWORD ncpu;
    uint32_t nw = 0u;
    uint32_t i;

    pool = (fl_mc_pool_t *)calloc(1u, sizeof(*pool));
    if (pool == NULL) {
        return NULL;
    }

    pool->sample_rate = cfg.sample_rate > 0u ? cfg.sample_rate : FL_MC_DEFAULT_SR;
    pool->block_frames = cfg.block_frames > 0u ? cfg.block_frames : FL_MC_DEFAULT_BLOCK;
    atomic_init(&pool->online, 0u);
    atomic_init(&pool->jobs_submitted, 0u);
    atomic_init(&pool->wait_calls, 0u);

    GetSystemInfo(&si);
    ncpu = si.dwNumberOfProcessors;
    if (ncpu >= 2u) {
        nw = fl_clamp_workers((uint32_t)(ncpu - 1u), cfg.max_workers);
    }

    pool->big_cores_count = (int32_t)(ncpu > 0u ? ncpu : 1u);

    for (i = 0u; i < nw; ++i) {
        fl_mc_slot_t *s = &pool->slots[i];
        InitializeCriticalSection(&s->cs);
        InitializeConditionVariable(&s->cv_worker);
        InitializeConditionVariable(&s->cv_done);
        s->state = FL_ST_IDLE;
        s->index = i;
        s->pin_big = (pool->big_cores_count >= 2 && (int32_t)i < pool->big_cores_count) ? 1 : 0;
        atomic_init(&s->completed, 0u);
        s->thread = CreateThread(NULL, 0u, fl_mc_worker_win32, s, 0u, NULL);
        if (s->thread == NULL) {
            DeleteCriticalSection(&s->cs);
            break;
        }
        SetThreadPriority(s->thread, THREAD_PRIORITY_HIGHEST);
        if (s->pin_big) {
            pool->big_pinned_workers++;
        }
        pool->nworkers++;
    }

    pool->started = (pool->nworkers > 0u) ? 1 : 0;
    atomic_store_explicit(&pool->online, pool->started ? 1u : 0u, memory_order_release);
    return pool;
}

void fl_mc_pool_destroy(fl_mc_pool_t *pool)
{
    uint32_t i;
    if (pool == NULL) {
        return;
    }
    atomic_store_explicit(&pool->online, 0u, memory_order_release);

    if (pool->started) {
        for (i = 0u; i < pool->nworkers; ++i) {
            fl_mc_slot_t *s = &pool->slots[i];
            EnterCriticalSection(&s->cs);
            s->state = FL_ST_STOP;
            WakeConditionVariable(&s->cv_worker);
            LeaveCriticalSection(&s->cs);
        }
        for (i = 0u; i < pool->nworkers; ++i) {
            fl_mc_slot_t *s = &pool->slots[i];
            if (s->thread != NULL) {
                (void)WaitForSingleObject(s->thread, INFINITE);
                (void)CloseHandle(s->thread);
                s->thread = NULL;
            }
            DeleteCriticalSection(&s->cs);
        }
    }
    free(pool);
}

int fl_mc_pool_is_online(const fl_mc_pool_t *pool)
{
    if (pool == NULL) {
        return 0;
    }
    return atomic_load_explicit(&((fl_mc_pool_t *)pool)->online, memory_order_acquire) != 0u ? 1 : 0;
}

uint32_t fl_mc_pool_workers(const fl_mc_pool_t *pool)
{
    if (pool == NULL || !fl_mc_pool_is_online(pool)) {
        return 0u;
    }
    return pool->nworkers;
}

int fl_mc_pool_submit(fl_mc_pool_t *pool, fl_mc_job_fn fn, uintptr_t arg)
{
    uint32_t i;
    if (pool == NULL || fn == NULL || atomic_load_explicit(&pool->online, memory_order_acquire) == 0u) {
        return 0;
    }
    for (i = 0u; i < pool->nworkers; ++i) {
        fl_mc_slot_t *s;
        if ((pool->dispatched_mask & (1u << i)) != 0u) {
            continue;
        }
        s = &pool->slots[i];
        EnterCriticalSection(&s->cs);
        if (s->state != FL_ST_IDLE) {
            LeaveCriticalSection(&s->cs);
            continue;
        }
        s->fn = fn;
        s->arg = arg;
        s->state = FL_ST_PENDING;
        pool->dispatched_mask |= (1u << i);
        atomic_fetch_add_explicit(&pool->jobs_submitted, 1u, memory_order_relaxed);
        WakeConditionVariable(&s->cv_worker);
        LeaveCriticalSection(&s->cs);
        return 1;
    }
    return 0;
}

void fl_mc_pool_wait_all(fl_mc_pool_t *pool)
{
    uint32_t i;
    uint32_t mask;
    if (pool == NULL || pool->dispatched_mask == 0u) {
        return;
    }
    mask = pool->dispatched_mask;
    atomic_fetch_add_explicit(&pool->wait_calls, 1u, memory_order_relaxed);
    for (i = 0u; i < pool->nworkers; ++i) {
        fl_mc_slot_t *s;
        if ((mask & (1u << i)) == 0u) {
            continue;
        }
        s = &pool->slots[i];
        EnterCriticalSection(&s->cs);
        while (s->state != FL_ST_IDLE) {
            SleepConditionVariableCS(&s->cv_done, &s->cs, INFINITE);
        }
        LeaveCriticalSection(&s->cs);
    }
    pool->dispatched_mask = 0u;
}

void fl_mc_pool_get_telemetry(const fl_mc_pool_t *pool, fl_mc_telemetry_t *out)
{
    uint32_t i;
    uint64_t done = 0u;
    int is_online;

    if (out == NULL) {
        return;
    }
    memset(out, 0, sizeof(*out));
    if (pool == NULL) {
        out->cores = 1;
        out->big_cores = 1;
        return;
    }

    for (i = 0u; i < pool->nworkers; ++i) {
        done += atomic_load_explicit(&((fl_mc_pool_t *)pool)->slots[i].completed, memory_order_acquire);
    }

    is_online = fl_mc_pool_is_online(pool);
    out->online = is_online ? 1u : 0u;
    out->workers = is_online ? pool->nworkers : 0u;
    out->cores = is_online ? (1 + (int32_t)pool->nworkers) : 1;
    out->big_cores = pool->big_cores_count > 0 ? pool->big_cores_count : 1;
    out->big_pinned = is_online ? pool->big_pinned_workers : 0;
    out->adpf_active = 0;
    out->jobs_submitted = atomic_load_explicit(&((fl_mc_pool_t *)pool)->jobs_submitted, memory_order_relaxed);
    out->jobs_completed = done;
    out->wait_calls = atomic_load_explicit(&((fl_mc_pool_t *)pool)->wait_calls, memory_order_relaxed);
}

void fl_mc_pool_adpf_report_ns(fl_mc_pool_t *pool, int64_t elapsed_ns, uint32_t block_frames)
{
    (void)pool;
    (void)elapsed_ns;
    (void)block_frames;
}
