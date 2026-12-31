/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed & instance-refactored from V1 fl_mc_posix.c) */
/* Multi-instance POSIX / Linux ARM64 / Android worker pool (futex + sysfs + ADPF).
 * Zero mutable process globals (Law #1); FTZ/DAZ enabled at worker entry (Law #4). */

#ifndef _GNU_SOURCE
#  define _GNU_SOURCE
#endif

#include "fl_v2/fl_mc_posix.h"
#include "fl_v2/fl_simd.h"

#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#if defined(__ANDROID__)
#  include <dlfcn.h>
#endif
#if defined(__linux__) || defined(__ANDROID__)
#  include <linux/futex.h>
#  include <sys/resource.h>
#  include <sys/syscall.h>
#endif

#define FL_MC_DEFAULT_SR    48000u
#define FL_MC_DEFAULT_BLOCK 128u

/* Worker slot state machine (POSIX futex / condvar). */
enum {
    FL_ST_IDLE         = 0u,
    FL_ST_PENDING      = 1u,
    FL_ST_STOP         = 2u,
    FL_ST_PENDING_WAIT = 3u,
    FL_ST_IDLE_SLEEP   = 4u
};

#if defined(__ANDROID__)
typedef struct APerformanceHintManager APerformanceHintManager;
typedef struct APerformanceHintSession APerformanceHintSession;
typedef APerformanceHintManager *(*fl_adpf_get_mgr_t)(void);
typedef APerformanceHintSession *(*fl_adpf_create_t)(APerformanceHintManager *, const int32_t *, size_t, int64_t);
typedef int  (*fl_adpf_report_t)(APerformanceHintSession *, int64_t);
typedef int  (*fl_adpf_update_t)(APerformanceHintSession *, int64_t);
typedef void (*fl_adpf_close_t)(APerformanceHintSession *);

typedef struct fl_adpf_state {
    void                    *lib;
    APerformanceHintSession *session;
    fl_adpf_report_t         report;
    fl_adpf_update_t         update;
    fl_adpf_close_t          close;
    int64_t                  target_ns;
    int                      probed;
} fl_adpf_state_t;
#endif

typedef struct fl_mc_slot {
    _Atomic uint32_t state;
    uint8_t          pad_state[64u - sizeof(_Atomic uint32_t)];
    fl_mc_job_fn     fn;
    uintptr_t        arg;
    _Atomic int32_t  tid;
    _Atomic uint64_t completed;
    uint32_t         index;
    int              pin_big;
    pthread_t        thread;
    fl_mc_pool_t    *pool;
#if !(defined(__linux__) || defined(__ANDROID__))
    pthread_mutex_t  mu;
    pthread_cond_t   cv;
#endif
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
#if defined(__linux__) || defined(__ANDROID__)
    cpu_set_t        big_mask;
    cpu_set_t        all_mask;
    int              has_big_mask;
    int              has_all_mask;
#endif
#if defined(__ANDROID__)
    fl_adpf_state_t  adpf;
#endif
};

static uint32_t fl_clamp_workers(uint32_t detected, uint32_t req_max)
{
    uint32_t limit = FL_MC_MAX_WORKERS;
    if (req_max > 0u && req_max < limit) {
        limit = req_max;
    }
    return detected > limit ? limit : detected;
}

/* ------------------------------------------- Optional Android ADPF --- */
#if defined(__ANDROID__)
static int64_t fl_adpf_calc_target_ns(uint32_t sample_rate, uint32_t block_frames)
{
    uint64_t sr = sample_rate > 0u ? (uint64_t)sample_rate : (uint64_t)FL_MC_DEFAULT_SR;
    uint64_t blk = block_frames > 0u ? (uint64_t)block_frames : (uint64_t)FL_MC_DEFAULT_BLOCK;
    return (int64_t)((blk * 1000000000ull) / sr);
}

static void fl_adpf_init_pool(fl_mc_pool_t *pool)
{
    fl_adpf_get_mgr_t get_mgr = NULL;
    fl_adpf_create_t create_sess = NULL;
    void *sym = NULL;
    APerformanceHintManager *mgr;
    int32_t tids[FL_MC_MAX_WORKERS + 1u];
    size_t ntids = 0u;
    uint32_t i;
    int64_t target;

    if (pool->adpf.probed) {
        return;
    }
    pool->adpf.probed = 1;
    pool->adpf.lib = dlopen("libandroid.so", RTLD_NOW);
    if (pool->adpf.lib == NULL) {
        return;
    }

    sym = dlsym(pool->adpf.lib, "APerformanceHint_getManager");
    memcpy(&get_mgr, &sym, sizeof(get_mgr));
    sym = dlsym(pool->adpf.lib, "APerformanceHint_createSession");
    memcpy(&create_sess, &sym, sizeof(create_sess));
    sym = dlsym(pool->adpf.lib, "APerformanceHint_reportActualWorkDuration");
    memcpy(&pool->adpf.report, &sym, sizeof(pool->adpf.report));
    sym = dlsym(pool->adpf.lib, "APerformanceHint_updateTargetWorkDuration");
    memcpy(&pool->adpf.update, &sym, sizeof(pool->adpf.update));
    sym = dlsym(pool->adpf.lib, "APerformanceHint_closeSession");
    memcpy(&pool->adpf.close, &sym, sizeof(pool->adpf.close));

    if (get_mgr == NULL || create_sess == NULL || pool->adpf.report == NULL) {
        return;
    }
    mgr = get_mgr();
    if (mgr == NULL) {
        return;
    }

    tids[ntids++] = (int32_t)syscall(SYS_gettid);
    for (i = 0u; i < pool->nworkers && ntids < (FL_MC_MAX_WORKERS + 1u); ++i) {
        int32_t wtid = atomic_load_explicit(&pool->slots[i].tid, memory_order_acquire);
        if (wtid > 0) {
            tids[ntids++] = wtid;
        }
    }

    target = fl_adpf_calc_target_ns(pool->sample_rate, pool->block_frames);
    pool->adpf.session = create_sess(mgr, tids, ntids, target);
    if (pool->adpf.session != NULL) {
        pool->adpf.target_ns = target;
    }
}

static void fl_adpf_shutdown_pool(fl_mc_pool_t *pool)
{
    if (pool->adpf.session != NULL && pool->adpf.close != NULL) {
        pool->adpf.close(pool->adpf.session);
        pool->adpf.session = NULL;
    }
    pool->adpf.target_ns = 0;
    pool->adpf.probed = 0;
    if (pool->adpf.lib != NULL) {
        dlclose(pool->adpf.lib);
        pool->adpf.lib = NULL;
    }
}

void fl_mc_pool_adpf_report_ns(fl_mc_pool_t *pool, int64_t elapsed_ns, uint32_t block_frames)
{
    int64_t target;
    if (pool == NULL || pool->adpf.session == NULL || pool->adpf.report == NULL || elapsed_ns <= 0) {
        return;
    }
    target = fl_adpf_calc_target_ns(pool->sample_rate, block_frames > 0u ? block_frames : pool->block_frames);
    if (pool->adpf.update != NULL && target != pool->adpf.target_ns) {
        if (pool->adpf.update(pool->adpf.session, target) == 0) {
            pool->adpf.target_ns = target;
        }
    }
    (void)pool->adpf.report(pool->adpf.session, elapsed_ns);
}

static int32_t fl_adpf_is_active(const fl_mc_pool_t *pool)
{
    return pool->adpf.session != NULL ? 1 : 0;
}
#else
static void fl_adpf_init_pool(fl_mc_pool_t *pool) { (void)pool; }
static void fl_adpf_shutdown_pool(fl_mc_pool_t *pool) { (void)pool; }

void fl_mc_pool_adpf_report_ns(fl_mc_pool_t *pool, int64_t elapsed_ns, uint32_t block_frames)
{
    (void)pool;
    (void)elapsed_ns;
    (void)block_frames;
}

static int32_t fl_adpf_is_active(const fl_mc_pool_t *pool)
{
    (void)pool;
    return 0;
}
#endif

/* ------------------------------------------- Linux / Android futex --- */
#if defined(__linux__) || defined(__ANDROID__)
static void fl_futex_wait(_Atomic uint32_t *addr, uint32_t expected)
{
    (void)syscall(SYS_futex, (void *)addr, FUTEX_WAIT_PRIVATE, (int)expected, NULL, NULL, 0);
}

static void fl_futex_wake(_Atomic uint32_t *addr, int count)
{
    (void)syscall(SYS_futex, (void *)addr, FUTEX_WAKE_PRIVATE, count, NULL, NULL, 0);
}

static uint32_t fl_read_sysfs_u32(const char *path)
{
    FILE *f = fopen(path, "r");
    unsigned long v = 0ul;
    if (f == NULL) {
        return 0u;
    }
    if (fscanf(f, "%lu", &v) != 1) {
        v = 0ul;
    }
    (void)fclose(f);
    return (uint32_t)v;
}

static void fl_probe_cpu_topology(fl_mc_pool_t *pool, uint32_t *out_workers, int32_t *out_big_cores)
{
    cpu_set_t proc_mask;
    int have_proc = (sched_getaffinity(0, sizeof(proc_mask), &proc_mask) == 0);
    uint32_t freq[FL_MC_MAX_CPUS];
    uint8_t online[FL_MC_MAX_CPUS];
    uint32_t max_khz = 0u;
    uint32_t min_khz = 0xFFFFFFFFu;
    uint32_t n_allowed = 0u;
    uint32_t n_big = 0u;
    uint32_t i;
    long nconf;
    uint32_t nscan;

    CPU_ZERO(&pool->big_mask);
    CPU_ZERO(&pool->all_mask);
    pool->has_big_mask = 0;
    pool->has_all_mask = 0;
    memset(freq, 0, sizeof(freq));
    memset(online, 0, sizeof(online));

    nconf = sysconf(_SC_NPROCESSORS_CONF);
    nscan = (nconf > 0 && nconf <= (long)FL_MC_MAX_CPUS) ? (uint32_t)nconf : FL_MC_MAX_CPUS;

    for (i = 0u; i < nscan; ++i) {
        char path[128];
        FILE *fo;
        int is_on = 1;
        if (have_proc && !CPU_ISSET((int)i, &proc_mask)) {
            continue;
        }
        (void)snprintf(path, sizeof(path), "/sys/devices/system/cpu/cpu%u/online", i);
        fo = fopen(path, "r");
        if (fo != NULL) {
            if (fscanf(fo, "%d", &is_on) != 1) {
                is_on = 1;
            }
            (void)fclose(fo);
        } else {
            (void)snprintf(path, sizeof(path),
                           "/sys/devices/system/cpu/cpu%u/cpufreq/cpuinfo_max_freq", i);
            if (i > 0u && fl_read_sysfs_u32(path) == 0u) {
                long nonl = sysconf(_SC_NPROCESSORS_ONLN);
                if (nonl > 0 && i >= (uint32_t)nonl) {
                    is_on = 0;
                }
            }
        }
        if (!is_on) {
            continue;
        }

        online[i] = 1u;
        CPU_SET((int)i, &pool->all_mask);
        n_allowed++;

        (void)snprintf(path, sizeof(path),
                       "/sys/devices/system/cpu/cpu%u/cpufreq/cpuinfo_max_freq", i);
        freq[i] = fl_read_sysfs_u32(path);
        if (freq[i] > max_khz) {
            max_khz = freq[i];
        }
        if (freq[i] > 0u && freq[i] < min_khz) {
            min_khz = freq[i];
        }
    }

    if (n_allowed == 0u) {
        long nonl = sysconf(_SC_NPROCESSORS_ONLN);
        if (nonl < 1) {
            nonl = 1;
        }
        n_allowed = (uint32_t)nonl;
        if (n_allowed > FL_MC_MAX_CPUS) {
            n_allowed = FL_MC_MAX_CPUS;
        }
        for (i = 0u; i < n_allowed; ++i) {
            online[i] = 1u;
            CPU_SET((int)i, &pool->all_mask);
        }
    }
    pool->has_all_mask = (n_allowed > 0u) ? 1 : 0;

    if (max_khz > 0u && min_khz < max_khz) {
        uint32_t thresh = (max_khz * 70u) / 100u;
        for (i = 0u; i < nscan; ++i) {
            if (online[i] && freq[i] >= thresh) {
                CPU_SET((int)i, &pool->big_mask);
                n_big++;
            }
        }
    } else {
        pool->big_mask = pool->all_mask;
        n_big = n_allowed;
    }
    pool->has_big_mask = (n_big > 0u) ? 1 : 0;

    {
        uint32_t w = 0u;
        if (n_allowed >= 2u) {
            if (n_big >= 4u) {
                w = n_big - 1u;
            } else {
                w = n_allowed - 1u;
                if (w > 4u) {
                    w = 4u;
                }
            }
            if (w > FL_MC_MAX_WORKERS) {
                w = FL_MC_MAX_WORKERS;
            }
            if (w == 0u) {
                w = 1u;
            }
        }
        *out_workers = w;
        *out_big_cores = (int32_t)n_big;
    }
}
#endif

static void *fl_mc_worker_posix(void *arg_ptr)
{
    fl_mc_slot_t *s = (fl_mc_slot_t *)arg_ptr;
    fl_mc_pool_t *pool = s->pool;
    fl_audio_ftz_state_t ftz = fl_audio_ftz_enter();

#if defined(__linux__) || defined(__ANDROID__)
    {
        char tname[16];
        struct sched_param sp;
        (void)snprintf(tname, sizeof(tname), "fl_mc_%u", s->index);
        (void)pthread_setname_np(pthread_self(), tname);
        atomic_store_explicit(&s->tid, (int32_t)syscall(SYS_gettid), memory_order_release);

        if (s->pin_big && pool->has_big_mask) {
            (void)sched_setaffinity(0, sizeof(pool->big_mask), &pool->big_mask);
        } else if (pool->has_all_mask) {
            (void)sched_setaffinity(0, sizeof(pool->all_mask), &pool->all_mask);
        }

        memset(&sp, 0, sizeof(sp));
        sp.sched_priority = 2;
        if (pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp) != 0) {
            (void)setpriority(PRIO_PROCESS, (id_t)syscall(SYS_gettid), -19);
        }
    }
#else
    (void)pool;
#endif

    for (;;) {
        uint32_t st = atomic_load_explicit(&s->state, memory_order_acquire);
        uint32_t spin = 0u;
        while (st == FL_ST_IDLE) {
            if (spin < 64u) {
                spin++;
#if defined(__aarch64__)
                __asm__ __volatile__("yield" ::: "memory");
#endif
                st = atomic_load_explicit(&s->state, memory_order_acquire);
            } else {
                uint32_t exp = FL_ST_IDLE;
                if (atomic_compare_exchange_strong_explicit(
                        &s->state, &exp, FL_ST_IDLE_SLEEP,
                        memory_order_acq_rel, memory_order_acquire)) {
#if defined(__linux__) || defined(__ANDROID__)
                    do {
                        fl_futex_wait(&s->state, FL_ST_IDLE_SLEEP);
                        st = atomic_load_explicit(&s->state, memory_order_acquire);
                    } while (st == FL_ST_IDLE_SLEEP);
#else
                    pthread_mutex_lock(&s->mu);
                    st = atomic_load_explicit(&s->state, memory_order_acquire);
                    while (st == FL_ST_IDLE_SLEEP) {
                        pthread_cond_wait(&s->cv, &s->mu);
                        st = atomic_load_explicit(&s->state, memory_order_acquire);
                    }
                    pthread_mutex_unlock(&s->mu);
#endif
                } else {
                    st = exp;
                }
            }
        }
        if (st == FL_ST_STOP) {
            break;
        }

        if (s->fn != NULL) {
            s->fn(s->arg);
        }
        atomic_fetch_add_explicit(&s->completed, 1u, memory_order_relaxed);

        {
            uint32_t prev = atomic_exchange_explicit(&s->state, FL_ST_IDLE, memory_order_acq_rel);
#if defined(__linux__) || defined(__ANDROID__)
            if (prev == FL_ST_PENDING_WAIT) {
                fl_futex_wake(&s->state, 1);
            }
#else
            if (prev == FL_ST_PENDING_WAIT) {
                pthread_mutex_lock(&s->mu);
                pthread_cond_broadcast(&s->cv);
                pthread_mutex_unlock(&s->mu);
            }
#endif
        }
    }

    fl_audio_ftz_leave(ftz);
    return NULL;
}

fl_mc_pool_t *fl_mc_pool_create(const fl_mc_config_t *config)
{
    fl_mc_config_t cfg = (config != NULL) ? *config : fl_mc_default_config();
    fl_mc_pool_t *pool;
    uint32_t detected = 0u;
    uint32_t nw;
    uint32_t i;
    int32_t n_big = 1;

    pool = (fl_mc_pool_t *)calloc(1u, sizeof(*pool));
    if (pool == NULL) {
        return NULL;
    }

    pool->sample_rate = cfg.sample_rate > 0u ? cfg.sample_rate : FL_MC_DEFAULT_SR;
    pool->block_frames = cfg.block_frames > 0u ? cfg.block_frames : FL_MC_DEFAULT_BLOCK;
    atomic_init(&pool->online, 0u);
    atomic_init(&pool->jobs_submitted, 0u);
    atomic_init(&pool->wait_calls, 0u);

#if defined(__linux__) || defined(__ANDROID__)
    fl_probe_cpu_topology(pool, &detected, &n_big);
#else
    {
        long ncpu = sysconf(_SC_NPROCESSORS_ONLN);
        if (ncpu >= 2) {
            detected = (uint32_t)(ncpu - 1);
            n_big = (int32_t)ncpu;
        }
    }
#endif

    nw = fl_clamp_workers(detected, cfg.max_workers);
    pool->big_cores_count = n_big;

    for (i = 0u; i < nw; ++i) {
        fl_mc_slot_t *s = &pool->slots[i];
        atomic_init(&s->state, FL_ST_IDLE);
        atomic_init(&s->tid, 0);
        atomic_init(&s->completed, 0u);
        s->fn = NULL;
        s->arg = 0u;
        s->index = i;
        s->pin_big = (n_big >= 2 && (int32_t)i < n_big) ? 1 : 0;
        s->pool = pool;
#if !(defined(__linux__) || defined(__ANDROID__))
        pthread_mutex_init(&s->mu, NULL);
        pthread_cond_init(&s->cv, NULL);
#endif
        if (pthread_create(&s->thread, NULL, fl_mc_worker_posix, s) != 0) {
#if !(defined(__linux__) || defined(__ANDROID__))
            pthread_cond_destroy(&s->cv);
            pthread_mutex_destroy(&s->mu);
#endif
            break;
        }
        if (s->pin_big) {
            pool->big_pinned_workers++;
        }
        pool->nworkers++;
    }

    pool->started = (pool->nworkers > 0u) ? 1 : 0;
    atomic_store_explicit(&pool->online, pool->started ? 1u : 0u, memory_order_release);

    if (cfg.enable_adpf && pool->started) {
        fl_adpf_init_pool(pool);
    }

    return pool;
}

void fl_mc_pool_destroy(fl_mc_pool_t *pool)
{
    uint32_t i;
    if (pool == NULL) {
        return;
    }
    fl_adpf_shutdown_pool(pool);
    atomic_store_explicit(&pool->online, 0u, memory_order_release);

    if (pool->started) {
        for (i = 0u; i < pool->nworkers; ++i) {
            fl_mc_slot_t *s = &pool->slots[i];
            uint32_t prev = atomic_exchange_explicit(&s->state, FL_ST_STOP, memory_order_acq_rel);
#if defined(__linux__) || defined(__ANDROID__)
            if (prev == FL_ST_IDLE_SLEEP) {
                fl_futex_wake(&s->state, 1);
            }
#else
            if (prev == FL_ST_IDLE_SLEEP) {
                pthread_mutex_lock(&s->mu);
                pthread_cond_broadcast(&s->cv);
                pthread_mutex_unlock(&s->mu);
            }
#endif
        }
        for (i = 0u; i < pool->nworkers; ++i) {
            (void)pthread_join(pool->slots[i].thread, NULL);
#if !(defined(__linux__) || defined(__ANDROID__))
            pthread_cond_destroy(&pool->slots[i].cv);
            pthread_mutex_destroy(&pool->slots[i].mu);
#endif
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
        uint32_t cur;
        uint32_t prev;
        if ((pool->dispatched_mask & (1u << i)) != 0u) {
            continue;
        }
        s = &pool->slots[i];
        cur = atomic_load_explicit(&s->state, memory_order_acquire);
        if (cur != FL_ST_IDLE && cur != FL_ST_IDLE_SLEEP) {
            continue;
        }
        s->fn = fn;
        s->arg = arg;
        pool->dispatched_mask |= (1u << i);
        atomic_fetch_add_explicit(&pool->jobs_submitted, 1u, memory_order_relaxed);
        prev = atomic_exchange_explicit(&s->state, FL_ST_PENDING, memory_order_acq_rel);
#if defined(__linux__) || defined(__ANDROID__)
        if (prev == FL_ST_IDLE_SLEEP) {
            fl_futex_wake(&s->state, 1);
        }
#else
        if (prev == FL_ST_IDLE_SLEEP) {
            pthread_mutex_lock(&s->mu);
            pthread_cond_signal(&s->cv);
            pthread_mutex_unlock(&s->mu);
        }
#endif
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
        uint32_t spin = 0u;
        if ((mask & (1u << i)) == 0u) {
            continue;
        }
        s = &pool->slots[i];
        for (;;) {
            uint32_t st = atomic_load_explicit(&s->state, memory_order_acquire);
            if (st == FL_ST_IDLE || st == FL_ST_IDLE_SLEEP) {
                break;
            }
            if (spin < 32u) {
                spin++;
#if defined(__aarch64__)
                __asm__ __volatile__("yield" ::: "memory");
#endif
                continue;
            }
            if (st == FL_ST_PENDING) {
                uint32_t exp = FL_ST_PENDING;
                if (!atomic_compare_exchange_strong_explicit(
                        &s->state, &exp, FL_ST_PENDING_WAIT,
                        memory_order_acq_rel, memory_order_acquire)) {
                    continue;
                }
                st = FL_ST_PENDING_WAIT;
            }
            if (st == FL_ST_PENDING_WAIT) {
#if defined(__linux__) || defined(__ANDROID__)
                fl_futex_wait(&s->state, FL_ST_PENDING_WAIT);
#else
                pthread_mutex_lock(&s->mu);
                while (atomic_load_explicit(&s->state, memory_order_acquire) == FL_ST_PENDING_WAIT) {
                    pthread_cond_wait(&s->cv, &s->mu);
                }
                pthread_mutex_unlock(&s->mu);
#endif
            }
        }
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
    out->adpf_active = fl_adpf_is_active(pool);
    out->jobs_submitted = atomic_load_explicit(&((fl_mc_pool_t *)pool)->jobs_submitted, memory_order_relaxed);
    out->jobs_completed = done;
    out->wait_calls = atomic_load_explicit(&((fl_mc_pool_t *)pool)->wait_calls, memory_order_relaxed);
}
