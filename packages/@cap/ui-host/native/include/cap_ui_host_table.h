// Origin: Derived from _ref/blood/pkg/ui/ui_host_table.h (MIT, anomalyco/blood, commit 302a713fa5f2)
// Shared 16-slot generation-tagged, borrow-counted window handle table for ABA-safe window handles.
#ifndef CAP_UI_HOST_TABLE_H
#define CAP_UI_HOST_TABLE_H

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <pthread.h>
#endif
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#ifndef UI_MAX_WINDOWS
#define UI_MAX_WINDOWS 16u
#endif

typedef void (*CapHostCloseFn)(void *ptr);

typedef struct CapHostTable {
#ifdef _WIN32
    SRWLOCK            mu;
    CONDITION_VARIABLE cv;
#else
    pthread_mutex_t    mu;
    pthread_cond_t     cv;
#endif
    void              *slots[UI_MAX_WINDOWS];
    uint64_t           handles[UI_MAX_WINDOWS];
    uint32_t           in_flight[UI_MAX_WINDOWS];
    bool               closing[UI_MAX_WINDOWS];
    uint32_t           next_gen;
} CapHostTable;

#ifdef _WIN32
#define CAP_HOST_TABLE_INIT { SRWLOCK_INIT, CONDITION_VARIABLE_INIT, {0}, {0}, {0}, {0}, 1u }
#else
#define CAP_HOST_TABLE_INIT { PTHREAD_MUTEX_INITIALIZER, PTHREAD_COND_INITIALIZER, {0}, {0}, {0}, {0}, 1u }
#endif

static inline void cap_host_table_lock(CapHostTable *t) {
#ifdef _WIN32
    AcquireSRWLockExclusive(&t->mu);
#else
    pthread_mutex_lock(&t->mu);
#endif
}

static inline void cap_host_table_unlock(CapHostTable *t) {
#ifdef _WIN32
    ReleaseSRWLockExclusive(&t->mu);
#else
    pthread_mutex_unlock(&t->mu);
#endif
}

static inline void cap_host_table_wait(CapHostTable *t) {
#ifdef _WIN32
    (void)SleepConditionVariableSRW(&t->cv, &t->mu, INFINITE, 0);
#else
    pthread_cond_wait(&t->cv, &t->mu);
#endif
}

static inline void cap_host_table_wake_all(CapHostTable *t) {
#ifdef _WIN32
    WakeAllConditionVariable(&t->cv);
#else
    pthread_cond_broadcast(&t->cv);
#endif
}

static inline bool cap_host_table_decode(uint64_t handle, uint32_t *slot_out) {
    uint32_t gen = (uint32_t)(handle >> 32);
    uint32_t low = (uint32_t)(handle & 0xFFFFFFFFuLL);
    if (gen == 0u || low == 0u || low > UI_MAX_WINDOWS) return false;
    if (slot_out) *slot_out = low - 1u;
    return true;
}

static inline uint64_t cap_host_table_alloc(CapHostTable *t, void *ptr) {
    if (!t || !ptr) return 0uLL;
    uint64_t handle = 0uLL;
    cap_host_table_lock(t);
    for (uint32_t i = 0u; i < UI_MAX_WINDOWS; i++) {
        if (!t->slots[i] && !t->closing[i] && t->in_flight[i] == 0u) {
            uint32_t gen = t->next_gen++;
            if (gen == 0u) gen = t->next_gen++;
            handle = ((uint64_t)gen << 32) | (uint64_t)(i + 1u);
            t->slots[i] = ptr;
            t->handles[i] = handle;
            t->in_flight[i] = 0u;
            t->closing[i] = false;
            break;
        }
    }
    cap_host_table_unlock(t);
    return handle;
}

static inline void *cap_host_table_borrow(CapHostTable *t, uint64_t handle) {
    uint32_t slot = 0u;
    if (!t || !cap_host_table_decode(handle, &slot)) return NULL;
    cap_host_table_lock(t);
    void *ptr = NULL;
    if (t->slots[slot] && t->handles[slot] == handle && !t->closing[slot]) {
        t->in_flight[slot]++;
        ptr = t->slots[slot];
    }
    cap_host_table_unlock(t);
    return ptr;
}

static inline void cap_host_table_end_borrow(CapHostTable *t, uint64_t handle) {
    uint32_t slot = 0u;
    if (!t || !cap_host_table_decode(handle, &slot)) return;
    cap_host_table_lock(t);
    if (t->handles[slot] == handle && t->in_flight[slot] > 0u) {
        t->in_flight[slot]--;
        if (t->in_flight[slot] == 0u && t->closing[slot]) {
            cap_host_table_wake_all(t);
        }
    }
    cap_host_table_unlock(t);
}

static inline bool cap_host_table_close(CapHostTable *t, uint64_t handle, CapHostCloseFn close_fn) {
    uint32_t slot = 0u;
    if (!t || !cap_host_table_decode(handle, &slot)) return false;
    cap_host_table_lock(t);
    void *ptr = t->slots[slot];
    if (!ptr || t->handles[slot] != handle || t->closing[slot]) {
        cap_host_table_unlock(t);
        return false;
    }
    t->closing[slot] = true;
    while (t->in_flight[slot] > 0u) {
        cap_host_table_wait(t);
    }
    t->slots[slot] = NULL;
    t->handles[slot] = 0uLL;
    t->closing[slot] = false;
    cap_host_table_unlock(t);
    if (close_fn) close_fn(ptr);
    return true;
}

#endif /* CAP_UI_HOST_TABLE_H */
