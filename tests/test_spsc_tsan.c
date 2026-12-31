/* SPDX-License-Identifier: Apache-2.0 */
#include "fl_v2/fl_core.h"
#include "fl_v2/fl_hal.h"
#include "fl_v2/fl_mc_posix.h"
#include "fl_v2/fl_spsc.h"

#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
typedef HANDLE fl_test_thread_t;
typedef DWORD (WINAPI *fl_test_thread_fn)(LPVOID);
static int fl_test_thread_start(fl_test_thread_t *t, fl_test_thread_fn fn, void *arg)
{
    *t = CreateThread(NULL, 0u, fn, arg, 0u, NULL);
    return (*t != NULL) ? 1 : 0;
}
static void fl_test_thread_join(fl_test_thread_t t)
{
    (void)WaitForSingleObject(t, INFINITE);
    (void)CloseHandle(t);
}
static void fl_test_yield(void) { SwitchToThread(); }
#  define FL_TEST_THREAD_RET DWORD WINAPI
#  define FL_TEST_THREAD_ARG LPVOID
#else
#  include <pthread.h>
#  include <sched.h>
typedef pthread_t fl_test_thread_t;
typedef void *(*fl_test_thread_fn)(void *);
static int fl_test_thread_start(fl_test_thread_t *t, fl_test_thread_fn fn, void *arg)
{
    return (pthread_create(t, NULL, fn, arg) == 0) ? 1 : 0;
}
static void fl_test_thread_join(fl_test_thread_t t)
{
    (void)pthread_join(t, NULL);
}
static void fl_test_yield(void) { (void)sched_yield(); }
#  define FL_TEST_THREAD_RET void *
#  define FL_TEST_THREAD_ARG void *
#endif

#define SPSC_STRESS_COUNT 1000000u
#define CORE_STRESS_ITERS 20000u
#define CORE_BLOCK_FRAMES 128u

static int test_spsc_single_thread_bounds(void)
{
    fl_spsc_event_queue_t *q = (fl_spsc_event_queue_t *)calloc(1u, sizeof(*q));
    fl_rt_event_t ev;
    fl_rt_event_t out;
    uint32_t i;

    if (q == NULL) {
        fprintf(stderr, "FAIL: calloc failed\n");
        return 0;
    }

    fl_spsc_init(q);
    if (fl_spsc_pop(q, &out) || fl_spsc_approx_size(q) != 0u) {
        fprintf(stderr, "FAIL: empty queue should not pop\n");
        free(q);
        return 0;
    }

    for (i = 0u; i < FL_RT_EVENT_QUEUE_CAP; ++i) {
        ev.type = (uint32_t)FL_RT_EVENT_PARAM;
        ev.sample_offset = i & 0xFFu;
        ev.id = i;
        ev.value = (float)i * 0.25f;
        if (!fl_spsc_push(q, &ev)) {
            fprintf(stderr, "FAIL: push failed before capacity at i=%u\n", i);
            free(q);
            return 0;
        }
    }

    /* Next push must overflow cleanly and increment dropped counter. */
    ev.type = (uint32_t)FL_RT_EVENT_PARAM;
    ev.id = 99999u;
    ev.value = 1.0f;
    if (fl_spsc_push(q, &ev) || fl_spsc_dropped_count(q) != 1u) {
        fprintf(stderr, "FAIL: overflow guard / dropped count failed\n");
        free(q);
        return 0;
    }

    for (i = 0u; i < FL_RT_EVENT_QUEUE_CAP; ++i) {
        if (!fl_spsc_pop(q, &out)) {
            fprintf(stderr, "FAIL: pop failed at i=%u\n", i);
            free(q);
            return 0;
        }
        if (out.id != i || out.sample_offset != (i & 0xFFu) || out.value != (float)i * 0.25f) {
            fprintf(stderr, "FAIL: FIFO integrity mismatch at i=%u\n", i);
            free(q);
            return 0;
        }
    }

    if (fl_spsc_pop(q, &out) || fl_spsc_approx_size(q) != 0u) {
        fprintf(stderr, "FAIL: drained queue should be empty\n");
        free(q);
        return 0;
    }

    free(q);
    return 1;
}

typedef struct spsc_stress_ctx {
    fl_spsc_event_queue_t *q;
    uint32_t               count;
    _Atomic int            error_flag;
} spsc_stress_ctx_t;

static FL_TEST_THREAD_RET spsc_producer(FL_TEST_THREAD_ARG raw)
{
    spsc_stress_ctx_t *ctx = (spsc_stress_ctx_t *)raw;
    uint32_t i;
    for (i = 0u; i < ctx->count; ++i) {
        fl_rt_event_t ev;
        ev.type = (uint32_t)FL_RT_EVENT_PARAM;
        ev.sample_offset = i & 0x7Fu;
        ev.id = i;
        ev.value = (float)(i & 0xFFFFu) * 0.5f;
        while (!fl_spsc_push(ctx->q, &ev)) {
            fl_test_yield();
        }
    }
    return 0;
}

static FL_TEST_THREAD_RET spsc_consumer(FL_TEST_THREAD_ARG raw)
{
    spsc_stress_ctx_t *ctx = (spsc_stress_ctx_t *)raw;
    uint32_t expected = 0u;
    while (expected < ctx->count) {
        fl_rt_event_t out;
        if (fl_spsc_pop(ctx->q, &out)) {
            float expected_val = (float)(expected & 0xFFFFu) * 0.5f;
            if (out.type != (uint32_t)FL_RT_EVENT_PARAM ||
                out.id != expected ||
                out.sample_offset != (expected & 0x7Fu) ||
                out.value != expected_val) {
                atomic_store_explicit(&ctx->error_flag, 1, memory_order_release);
                break;
            }
            expected++;
        } else {
            fl_test_yield();
        }
    }
    return 0;
}

static int test_spsc_multithread_stress(void)
{
    spsc_stress_ctx_t ctx;
    fl_test_thread_t prod;
    fl_test_thread_t cons;

    ctx.q = (fl_spsc_event_queue_t *)calloc(1u, sizeof(*ctx.q));
    if (ctx.q == NULL) {
        fprintf(stderr, "FAIL: calloc failed for stress queue\n");
        return 0;
    }
    fl_spsc_init(ctx.q);
    ctx.count = SPSC_STRESS_COUNT;
    atomic_init(&ctx.error_flag, 0);

    if (!fl_test_thread_start(&prod, spsc_producer, &ctx)) {
        fprintf(stderr, "FAIL: producer thread start failed\n");
        free(ctx.q);
        return 0;
    }
    if (!fl_test_thread_start(&cons, spsc_consumer, &ctx)) {
        fprintf(stderr, "FAIL: consumer thread start failed\n");
        fl_test_thread_join(prod);
        free(ctx.q);
        return 0;
    }

    fl_test_thread_join(prod);
    fl_test_thread_join(cons);

    if (atomic_load_explicit(&ctx.error_flag, memory_order_acquire) != 0) {
        fprintf(stderr, "FAIL: SPSC multithread FIFO corruption detected\n");
        free(ctx.q);
        return 0;
    }
    if (fl_spsc_approx_size(ctx.q) != 0u) {
        fprintf(stderr, "FAIL: SPSC queue not empty after stress\n");
        free(ctx.q);
        return 0;
    }

    free(ctx.q);
    return 1;
}

typedef struct core_stress_ctx {
    fl_core_t   *core;
    _Atomic int  done;
    _Atomic int  audio_error;
} core_stress_ctx_t;

static FL_TEST_THREAD_RET core_control_thread(FL_TEST_THREAD_ARG raw)
{
    core_stress_ctx_t *ctx = (core_stress_ctx_t *)raw;
    uint32_t i;
    for (i = 0u; i < CORE_STRESS_ITERS; ++i) {
        float gain = (float)(i % 100u) / 100.0f;
        float detune = (float)((int)(i % 240u) - 120);
        float wave = (float)(i % 3u);
        float pw = 0.15f + (float)(i % 70u) * 0.01f;

        fl_core_set_param(ctx->core, FL_PARAM_MASTER_GAIN, gain);
        fl_core_set_param(ctx->core, FL_PARAM_OSC_DETUNE_CENTS, detune);
        fl_core_set_param(ctx->core, FL_PARAM_OSC_WAVEFORM, wave);
        fl_core_set_param(ctx->core, FL_PARAM_OSC_PULSE_WIDTH, pw);
        if ((i & 15u) == 0u) {
            uint8_t ch = (uint8_t)(i & 0x0Fu);
            fl_core_mpe_pitch_bend(ctx->core, ch, (float)((int)(i % 12u) - 6));
            fl_core_mpe_pressure(ctx->core, ch, (float)(i % 10u) * 0.1f);
            fl_core_mpe_slide(ctx->core, ch, (float)(i % 8u) * 0.125f);
            (void)fl_core_set_smat_slot(ctx->core, i % FL_SMAT_MAX_SLOTS,
                                        FL_MOD_SRC_LFO1, FL_MOD_DST_PITCH_SEMITONES,
                                        FL_MOD_SRC_NONE, 0.05f);
        }
        if ((i & 7u) == 0u) {
            fl_core_note_on_ch(ctx->core, (uint8_t)(i & 0x0Fu), (uint8_t)(48u + (i % 24u)), 100u);
        } else if ((i & 7u) == 5u) {
            fl_core_note_off_ch(ctx->core, (uint8_t)((i - 5u) & 0x0Fu), (uint8_t)(48u + ((i - 5u) % 24u)), 0u);
        }
    }
    atomic_store_explicit(&ctx->done, 1, memory_order_release);
    return 0;
}

static FL_TEST_THREAD_RET core_audio_thread(FL_TEST_THREAD_ARG raw)
{
    core_stress_ctx_t *ctx = (core_stress_ctx_t *)raw;
    float out_l[CORE_BLOCK_FRAMES];
    float out_r[CORE_BLOCK_FRAMES];

    while (atomic_load_explicit(&ctx->done, memory_order_acquire) == 0) {
        uint32_t i;
        fl_core_process(ctx->core, out_l, out_r, CORE_BLOCK_FRAMES);
        for (i = 0u; i < CORE_BLOCK_FRAMES; ++i) {
            if (!isfinite(out_l[i]) || !isfinite(out_r[i])) {
                atomic_store_explicit(&ctx->audio_error, 1, memory_order_release);
                return 0;
            }
        }
    }
    /* One final drain pass. */
    fl_core_process(ctx->core, out_l, out_r, CORE_BLOCK_FRAMES);
    return 0;
}

static int test_core_concurrent_stress(void)
{
    fl_core_config_t cfg = fl_core_default_config(48000.0, CORE_BLOCK_FRAMES);
    core_stress_ctx_t ctx;
    fl_test_thread_t ctrl;
    fl_test_thread_t audio;

    ctx.core = fl_core_create(&cfg);
    if (ctx.core == NULL) {
        fprintf(stderr, "FAIL: fl_core_create failed in stress test\n");
        return 0;
    }
    atomic_init(&ctx.done, 0);
    atomic_init(&ctx.audio_error, 0);

    if (!fl_test_thread_start(&audio, core_audio_thread, &ctx) ||
        !fl_test_thread_start(&ctrl, core_control_thread, &ctx)) {
        fprintf(stderr, "FAIL: core stress thread creation failed\n");
        atomic_store_explicit(&ctx.done, 1, memory_order_release);
        fl_core_destroy(ctx.core);
        return 0;
    }

    fl_test_thread_join(ctrl);
    fl_test_thread_join(audio);

    if (atomic_load_explicit(&ctx.audio_error, memory_order_acquire) != 0) {
        fprintf(stderr, "FAIL: non-finite output detected during concurrent core stress\n");
        fl_core_destroy(ctx.core);
        return 0;
    }

    fl_core_destroy(ctx.core);
    return 1;
}

static void mc_inc_job(uintptr_t arg)
{
    _Atomic uint64_t *counter = (_Atomic uint64_t *)arg;
    atomic_fetch_add_explicit(counter, 1u, memory_order_relaxed);
}

static int test_mc_pool_multi_instance(void)
{
    fl_mc_config_t cfg = fl_mc_default_config();
    fl_mc_pool_t *pool_a;
    fl_mc_pool_t *pool_b;
    fl_hal_host_t host_a;
    fl_hal_host_t host_b;
    _Atomic uint64_t count_a;
    _Atomic uint64_t count_b;
    fl_mc_telemetry_t tel_a;
    fl_mc_telemetry_t tel_b;
    uint64_t expected_a = 0u;
    uint64_t expected_b = 0u;
    uint32_t wa;
    uint32_t wb;
    uint32_t round;

    cfg.max_workers = 2u;
    pool_a = fl_mc_pool_create(&cfg);
    pool_b = fl_mc_pool_create(&cfg);
    if (pool_a == NULL || pool_b == NULL) {
        fprintf(stderr, "FAIL: fl_mc_pool_create returned NULL\n");
        fl_mc_pool_destroy(pool_a);
        fl_mc_pool_destroy(pool_b);
        return 0;
    }

    memset(&host_a, 0, sizeof(host_a));
    memset(&host_b, 0, sizeof(host_b));
    fl_hal_bind_mc_pool(&host_a, pool_a);
    fl_hal_bind_mc_pool(&host_b, pool_b);

    atomic_init(&count_a, 0u);
    atomic_init(&count_b, 0u);

    wa = host_a.threads.worker_count(host_a.threads.ctx);
    wb = host_b.threads.worker_count(host_b.threads.ctx);

    for (round = 0u; round < 32u; ++round) {
        uint32_t j;
        for (j = 0u; j < wa; ++j) {
            if (host_a.threads.submit(host_a.threads.ctx, mc_inc_job, (uintptr_t)&count_a)) {
                expected_a++;
            }
        }
        for (j = 0u; j < wb; ++j) {
            if (host_b.threads.submit(host_b.threads.ctx, mc_inc_job, (uintptr_t)&count_b)) {
                expected_b++;
            }
        }
        host_a.threads.wait_all(host_a.threads.ctx);
        host_b.threads.wait_all(host_b.threads.ctx);
    }

    host_a.threads.telemetry(host_a.threads.ctx, &tel_a);
    host_b.threads.telemetry(host_b.threads.ctx, &tel_b);

    if (atomic_load_explicit(&count_a, memory_order_relaxed) != expected_a ||
        atomic_load_explicit(&count_b, memory_order_relaxed) != expected_b ||
        tel_a.jobs_completed != expected_a ||
        tel_b.jobs_completed != expected_b ||
        tel_a.jobs_submitted != expected_a ||
        tel_b.jobs_submitted != expected_b) {
        fprintf(stderr, "FAIL: multi-instance pool job count mismatch\n");
        fl_mc_pool_destroy(pool_a);
        fl_mc_pool_destroy(pool_b);
        return 0;
    }

    fl_mc_pool_destroy(pool_a);
    fl_mc_pool_destroy(pool_b);
    return 1;
}

int main(void)
{
    if (!test_spsc_single_thread_bounds()) {
        return 1;
    }
    if (!test_spsc_multithread_stress()) {
        return 1;
    }
    if (!test_core_concurrent_stress()) {
        return 1;
    }
    if (!test_mc_pool_multi_instance()) {
        return 1;
    }

    printf("PASS: test_spsc_tsan (stress=%u events, core=%u iters, dual fl_mc_pool_t)\n",
           (unsigned)SPSC_STRESS_COUNT, (unsigned)CORE_STRESS_ITERS);
    return 0;
}
