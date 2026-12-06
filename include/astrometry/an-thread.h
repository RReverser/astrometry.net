/*
# This file is part of the Astrometry.net suite.
# Licensed under a 3-clause BSD style license - see LICENSE
*/

#ifndef AN_THREAD_H
#define AN_THREAD_H

/**
 Some wrappers for threading functions.  We provide implementations over
 C11 threads and over pthreads; since most of the programs in the package
 are single-threaded, a null implementation could be written if necessary.
 */

/*
 The implementation must define:

 -- declare (probably at the top of your source file)
 -- a named run-once function.  'name' should be a valid C
 -- variable identifier.

 AN_THREAD_DECLARE_ONCE(name);

 -- ensure that the named run-once function 'name' has been run.

 AN_THREAD_CALL_ONCE(name, void (*func)(void));

--

 AN_THREAD_DECLARE_MUTEX(name);

 AN_THREAD_LOCK(name);
 AN_THREAD_UNLOCK(name);

--

 -- start a thread running func(arg), and wait for it to finish; both
 -- return 0 on success and -1 on failure.

 an_thread_t thread;
 int an_thread_create(an_thread_t* thread, int (*func)(void*), void* arg);
 int an_thread_join(an_thread_t thread);

 */

/*
 C11 threads where the C library provides <threads.h> (glibc 2.28 and later,
 for example), pthreads elsewhere (macOS).
 */
#if defined(__has_include)
#  if __has_include(<threads.h>) && !defined(__STDC_NO_THREADS__)
#    define AN_THREAD_C11 1
#  endif
#endif

#ifdef AN_THREAD_C11
#include "astrometry/an-thread-c11.h"
#else
#include "astrometry/an-thread-pthreads.h"
#endif



#endif
