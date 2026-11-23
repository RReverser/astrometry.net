/* <sys/time.h> for the MSVC port: `struct timeval`, which `struct rusage`
 of <sys/resource.h> uses. */
#ifndef AN_MSVC_SYS_TIME_H
#define AN_MSVC_SYS_TIME_H

#include <time.h>

/* `struct timeval` has the layout of the one in <winsock2.h>, and the same
 guard, so the two headers can meet in one file. */
#ifndef _TIMEVAL_DEFINED
#define _TIMEVAL_DEFINED
struct timeval {
    long tv_sec;
    long tv_usec;
};
#endif

#endif
