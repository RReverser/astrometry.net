/*
# This file is part of the Astrometry.net suite.
# Licensed under a 3-clause BSD style license - see LICENSE
*/

#ifndef AN_THREAD_C11_H
#define AN_THREAD_C11_H

#include <threads.h>

#define AN_THREAD_DECLARE_ONCE(X) once_flag X = ONCE_FLAG_INIT

#define AN_THREAD_DECLARE_STATIC_ONCE(X) static once_flag X = ONCE_FLAG_INIT

#define AN_THREAD_CALL_ONCE(X, F) call_once(&X, F)

/*
 C11 has no static initializer for mtx_t, so each mutex is initialized by
 call_once on its first lock.
 */
#define AN_THREAD_DECLARE_MUTEX(X)                              \
    mtx_t X;                                                    \
    static once_flag X ## _once = ONCE_FLAG_INIT;               \
    static void X ## _init(void) { mtx_init(&X, mtx_plain); }

#define AN_THREAD_DECLARE_STATIC_MUTEX(X)                       \
    static mtx_t X;                                             \
    static once_flag X ## _once = ONCE_FLAG_INIT;               \
    static void X ## _init(void) { mtx_init(&X, mtx_plain); }

#define AN_THREAD_LOCK(X) (call_once(&X ## _once, X ## _init), mtx_lock(&X))

#define AN_THREAD_UNLOCK(X) mtx_unlock(&X)

typedef thrd_t an_thread_t;

static inline int an_thread_create(an_thread_t* thread, int (*func)(void*), void* arg) {
    return (thrd_create(thread, func, arg) == thrd_success) ? 0 : -1;
}

static inline int an_thread_join(an_thread_t thread) {
    return (thrd_join(thread, NULL) == thrd_success) ? 0 : -1;
}

#endif
