/* <sys/wait.h> for the MSVC port: the status macros that `solve-field.c`
 applies to the value of `system`, which on Windows is the exit code of the
 command itself: no signal ends a process. */
#ifndef AN_MSVC_SYS_WAIT_H
#define AN_MSVC_SYS_WAIT_H

#define WIFEXITED(status) 1
#define WEXITSTATUS(status) (status)
#define WIFSIGNALED(status) 0
#define WTERMSIG(status) 0

#endif
