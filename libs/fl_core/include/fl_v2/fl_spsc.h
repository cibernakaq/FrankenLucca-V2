/* SPDX-License-Identifier: Apache-2.0 */
/* Lock-free Single-Producer Single-Consumer (SPSC) event queue (Laws #4 & #5).
 * Uses formal C11 _Atomic / C++17 std::atomic with acquire/release ordering.
 * Cache-line separation uses explicit padding arrays (zero C4324 under /W4 /WX). */

#ifndef FL_V2_SPSC_H
#define FL_V2_SPSC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
#  include <atomic>
#  define FL_ATOMIC(T)                 std::atomic<T>
#  define FL_MO_RELAXED                std::memory_order_relaxed
#  define FL_MO_ACQUIRE                std::memory_order_acquire
#  define FL_MO_RELEASE                std::memory_order_release
#  define FL_ATOMIC_INIT(ptr, val)     std::atomic_init((ptr), (val))
#  define FL_ATOMIC_LOAD(ptr, mo)      std::atomic_load_explicit((ptr), (mo))
#  define FL_ATOMIC_STORE(ptr, val, mo) std::atomic_store_explicit((ptr), (val), (mo))
#  define FL_ATOMIC_FETCH_ADD(ptr, val, mo) std::atomic_fetch_add_explicit((ptr), (val), (mo))
#  define FL_STATIC_ASSERT(cond, msg)  static_assert((cond), msg)
extern "C" {
#else
#  include <stdatomic.h>
#  define FL_ATOMIC(T)                 _Atomic(T)
#  define FL_MO_RELAXED                memory_order_relaxed
#  define FL_MO_ACQUIRE                memory_order_acquire
#  define FL_MO_RELEASE                memory_order_release
#  define FL_ATOMIC_INIT(ptr, val)     atomic_init((ptr), (val))
#  define FL_ATOMIC_LOAD(ptr, mo)      atomic_load_explicit((ptr), (mo))
#  define FL_ATOMIC_STORE(ptr, val, mo) atomic_store_explicit((ptr), (val), (mo))
#  define FL_ATOMIC_FETCH_ADD(ptr, val, mo) atomic_fetch_add_explicit((ptr), (val), (mo))
#  define FL_STATIC_ASSERT(cond, msg)  _Static_assert((cond), msg)
#endif

#define FL_RT_EVENT_QUEUE_CAP  1024u
#define FL_RT_EVENT_QUEUE_MASK (FL_RT_EVENT_QUEUE_CAP - 1u)
#define FL_SPSC_CACHELINE      64u

typedef enum fl_rt_event_type {
    FL_RT_EVENT_NONE          = 0,
    FL_RT_EVENT_PARAM         = 1,
    FL_RT_EVENT_NOTE_ON       = 2,
    FL_RT_EVENT_NOTE_OFF      = 3,
    FL_RT_EVENT_ALL_NOTES_OFF = 4,
    FL_RT_EVENT_MPE_PITCH     = 5,
    FL_RT_EVENT_MPE_PRESSURE  = 6,
    FL_RT_EVENT_MPE_SLIDE     = 7,
    FL_RT_EVENT_MOD_WHEEL     = 8,
    FL_RT_EVENT_SMAT_SLOT     = 9,
    FL_RT_EVENT_TRACK_SELECT  = 10,
    FL_RT_EVENT_TRACK_ENABLE  = 11,
    FL_RT_EVENT_TRACK_MIX     = 12,
    FL_RT_EVENT_TRACK_PART    = 13,
    FL_RT_EVENT_ROUTE_FOLLOW  = 14,
    FL_RT_EVENT_SMAT_SLOT_EX  = 15,
    FL_RT_EVENT_TRACK_PARAM   = 16
} fl_rt_event_type_t;

typedef struct fl_rt_event {
    uint32_t type;
    uint32_t sample_offset;
    uint32_t id;
    float    value;
    uint32_t aux;
} fl_rt_event_t;

typedef struct fl_spsc_event_queue {
    FL_ATOMIC(uint32_t) head;
    uint8_t             pad_head[FL_SPSC_CACHELINE - sizeof(FL_ATOMIC(uint32_t))];
    FL_ATOMIC(uint32_t) tail;
    uint8_t             pad_tail[FL_SPSC_CACHELINE - sizeof(FL_ATOMIC(uint32_t))];
    FL_ATOMIC(uint64_t) dropped;
    uint8_t             pad_drop[FL_SPSC_CACHELINE - sizeof(FL_ATOMIC(uint64_t))];
    fl_rt_event_t       slots[FL_RT_EVENT_QUEUE_CAP];
} fl_spsc_event_queue_t;

FL_STATIC_ASSERT((FL_RT_EVENT_QUEUE_CAP & FL_RT_EVENT_QUEUE_MASK) == 0u,
                 "FL_RT_EVENT_QUEUE_CAP must be a power of two");
FL_STATIC_ASSERT(sizeof(fl_rt_event_t) == 20u,
                 "fl_rt_event_t must remain a compact 20-byte POD struct");
FL_STATIC_ASSERT(offsetof(fl_spsc_event_queue_t, tail) - offsetof(fl_spsc_event_queue_t, head) >= FL_SPSC_CACHELINE,
                 "SPSC head and tail must be separated by at least one cache line");
FL_STATIC_ASSERT(offsetof(fl_spsc_event_queue_t, dropped) - offsetof(fl_spsc_event_queue_t, tail) >= FL_SPSC_CACHELINE,
                 "SPSC tail and dropped must be separated by at least one cache line");

static inline void fl_spsc_init(fl_spsc_event_queue_t *q)
{
    uint32_t i;
    if (q == NULL) {
        return;
    }
    FL_ATOMIC_INIT(&q->head, 0u);
    FL_ATOMIC_INIT(&q->tail, 0u);
    FL_ATOMIC_INIT(&q->dropped, 0u);
    for (i = 0u; i < FL_RT_EVENT_QUEUE_CAP; ++i) {
        q->slots[i].type = (uint32_t)FL_RT_EVENT_NONE;
        q->slots[i].sample_offset = 0u;
        q->slots[i].id = 0u;
        q->slots[i].value = 0.0f;
        q->slots[i].aux = 0u;
    }
}

/** Producer-only lock-free push. Returns false and increments dropped counter when full. */
static inline bool fl_spsc_push(fl_spsc_event_queue_t *q, const fl_rt_event_t *ev)
{
    uint32_t h;
    uint32_t t;
    if (q == NULL || ev == NULL) {
        return false;
    }
    h = FL_ATOMIC_LOAD(&q->head, FL_MO_RELAXED);
    t = FL_ATOMIC_LOAD(&q->tail, FL_MO_ACQUIRE);
    if ((uint32_t)(h - t) >= FL_RT_EVENT_QUEUE_CAP) {
        (void)FL_ATOMIC_FETCH_ADD(&q->dropped, (uint64_t)1u, FL_MO_RELAXED);
        return false;
    }
    q->slots[h & FL_RT_EVENT_QUEUE_MASK] = *ev;
    FL_ATOMIC_STORE(&q->head, (uint32_t)(h + 1u), FL_MO_RELEASE);
    return true;
}

/** Consumer-only lock-free pop. Returns false when empty. */
static inline bool fl_spsc_pop(fl_spsc_event_queue_t *q, fl_rt_event_t *out_ev)
{
    uint32_t t;
    uint32_t h;
    if (q == NULL || out_ev == NULL) {
        return false;
    }
    t = FL_ATOMIC_LOAD(&q->tail, FL_MO_RELAXED);
    h = FL_ATOMIC_LOAD(&q->head, FL_MO_ACQUIRE);
    if (t == h) {
        return false;
    }
    *out_ev = q->slots[t & FL_RT_EVENT_QUEUE_MASK];
    FL_ATOMIC_STORE(&q->tail, (uint32_t)(t + 1u), FL_MO_RELEASE);
    return true;
}

static inline uint32_t fl_spsc_approx_size(fl_spsc_event_queue_t *q)
{
    uint32_t h;
    uint32_t t;
    if (q == NULL) {
        return 0u;
    }
    h = FL_ATOMIC_LOAD(&q->head, FL_MO_ACQUIRE);
    t = FL_ATOMIC_LOAD(&q->tail, FL_MO_ACQUIRE);
    return (uint32_t)(h - t);
}

static inline uint64_t fl_spsc_dropped_count(fl_spsc_event_queue_t *q)
{
    if (q == NULL) {
        return 0u;
    }
    return FL_ATOMIC_LOAD(&q->dropped, FL_MO_RELAXED);
}

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_SPSC_H */
