/* <unistd.h> for the MSVC port, over <io.h>, <process.h> and <direct.h>.

 The C runtime already exports `read`, `write`, `close`, `unlink`, `getcwd`,
 `isatty`, `getpid`, `dup2`, `chdir`, `rmdir` and `lseek` under their POSIX
 names (as aliases of the underscore names), so including its headers covers
 them. The rest is declared here and implemented in `an_msvc_compat.c`. */
#ifndef AN_MSVC_UNISTD_H
#define AN_MSVC_UNISTD_H

#include <io.h>
#include <process.h>
#include <direct.h>
#include <fcntl.h>
/* POSIX declares `getopt`, `optarg` and `optind` in <unistd.h>; this
 <getopt.h> is wingetopt's. */
#include <getopt.h>

#ifdef __cplusplus
extern "C" {
#endif

#define F_OK 0
#define X_OK 1
#define W_OK 2
#define R_OK 4

#define STDIN_FILENO 0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2

/* Function-like, so that the names stay usable as tokens elsewhere (`bl-nl.h`
 pastes `access` into function names). `_access` rejects `X_OK`, so it is
 tested as existence; `mkdir` takes no mode on Windows. */
#define access(path, mode) _access((path), (mode) & (R_OK | W_OK))
#define mkdir(path, mode) _mkdir(path)

unsigned int sleep(unsigned int seconds);

#ifdef __cplusplus
}
#endif

#endif
