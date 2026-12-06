/*
# This file is part of the Astrometry.net suite.
# Licensed under a 3-clause BSD style license - see LICENSE
*/

#ifndef AN_THREAD_PTHREADS_H
#define AN_THREAD_PTHREADS_H

#include <pthread.h>
#include <stdlib.h>

#define AN_THREAD_DECLARE_ONCE(X) pthread_once_t X = PTHREAD_ONCE_INIT

#define AN_THREAD_DECLARE_STATIC_ONCE(X) static pthread_once_t X = PTHREAD_ONCE_INIT

#define AN_THREAD_CALL_ONCE(X, F) pthread_once(&X, F)

#define AN_THREAD_DECLARE_MUTEX(X) pthread_mutex_t X = PTHREAD_MUTEX_INITIALIZER

#define AN_THREAD_DECLARE_STATIC_MUTEX(X) static pthread_mutex_t X = PTHREAD_MUTEX_INITIALIZER

#define AN_THREAD_LOCK(X) pthread_mutex_lock(&X)

/*
DEBUG

#define AN_THREAD_DECLARE_STATIC_MUTEX(X) \
    static pthread_mutex_t X; \
static inline void init_mutex_ ## X() { \
    pthread_mutexattr_t attr; \
    pthread_mutexattr_init(&attr); \
    pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_ERRORCHECK); \
    pthread_mutex_init(&X, &attr); \
    pthread_mutexattr_destroy(&attr); \
} \
    static pthread_once_t X_once = PTHREAD_ONCE_INIT

 #define AN_THREAD_LOCK(X) {				 \
 pthread_once(&X_once, init_mutex_ ## X);	 \
 pthread_mutex_lock(&X);					 \
 }
*/

#define AN_THREAD_UNLOCK(X) pthread_mutex_unlock(&X)

typedef pthread_t an_thread_t;

/* The interface takes a C11-style start function, which returns int; a
 pthreads start function returns a pointer. */
typedef struct {
    int (*func)(void*);
    void* arg;
} an_thread_start_t;

static inline void* an_thread_trampoline(void* p) {
    an_thread_start_t start = *(an_thread_start_t*)p;
    free(p);
    start.func(start.arg);
    return NULL;
}

static inline int an_thread_create(an_thread_t* thread, int (*func)(void*), void* arg) {
    an_thread_start_t* start = malloc(sizeof(an_thread_start_t));
    if (!start)
        return -1;
    start->func = func;
    start->arg = arg;
    if (pthread_create(thread, NULL, an_thread_trampoline, start)) {
        free(start);
        return -1;
    }
    return 0;
}

static inline int an_thread_join(an_thread_t thread) {
    return pthread_join(thread, NULL) ? -1 : 0;
}

#endif
