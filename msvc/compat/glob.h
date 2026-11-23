/* <glob.h> for the MSVC port (see `an_msvc_compat.c`): the part that
 `solver/engine-main.c` uses. Wildcards `*` and `?` are expanded in the last
 path component only, by `FindFirstFile`. No flags are supported;
 `engine-main.c` defines `GLOB_BRACE` and `GLOB_TILDE` as 0 where the system
 lacks them. */
#ifndef AN_MSVC_GLOB_H
#define AN_MSVC_GLOB_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    size_t gl_pathc;
    char** gl_pathv;
} glob_t;

#define GLOB_NOSPACE 1
#define GLOB_ABORTED 2
#define GLOB_NOMATCH 3

/* `flags` must be 0 and `errfunc` NULL; anything else returns GLOB_ABORTED.
 The matches are sorted, as POSIX `glob` sorts them by default. */
int glob(const char* pattern, int flags, int (*errfunc)(const char*, int), glob_t* pglob);
void globfree(glob_t* pglob);

#ifdef __cplusplus
}
#endif

#endif
