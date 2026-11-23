/*
 Windows port of Astrometry.net: the functions of `util/ioutils.c` and
 `util/fileutils.c` that start programs and look at paths. Those files
 compile their POSIX versions only when `_WIN32` is not defined.

 `solve-field` runs the engine in its own process. The commands that remain
 (plots, `image2pnm`, KMZ output) start programs that this build does not
 provide, so they are not supported here.
 */

#include <windows.h>
#include <stdlib.h>

#include "bl.h"
#include "errors.h"
#include "ioutils.h"
#include "fileutils.h"

int run_command_get_outputs(const char* cmd, sl** outlines, sl** errlines) {
    (void)outlines; (void)errlines;
    ERROR("Running commands is not supported on Windows: %s", cmd);
    return -1;
}

/* No other program can be run, so none is looked for: `solve-field` then
 turns its plots off, and `augment-xylist` reports the missing program. */
char* find_executable(const char* progname, const char* sibling) {
    (void)progname; (void)sibling;
    return NULL;
}

char* find_this_executable(const char* argv0) {
    DWORD size = MAX_PATH;
    (void)argv0;
    for (;;) {
        char* path = malloc(size);
        DWORD len;
        if (!path)
            return NULL;
        len = GetModuleFileNameA(NULL, path, size);
        if (len == 0) {
            free(path);
            return NULL;
        }
        /* A path that did not fit was cut short: try a larger buffer. */
        if (len < size)
            return path;
        free(path);
        size *= 2;
    }
}

/* "C:\x", "C:/x", "\x", "/x" and "\\server\share\x". */
static int is_absolute(const char* path) {
    if (path[0] == '/' || path[0] == '\\')
        return 1;
    return ((path[0] >= 'A' && path[0] <= 'Z') || (path[0] >= 'a' && path[0] <= 'z'))
        && path[1] == ':' && (path[2] == '/' || path[2] == '\\');
}

char* resolve_path(const char* filename, const char* basedir) {
    char* path;
    char* rtn;
    if (is_absolute(filename))
        return an_canonicalize_file_name(filename);
    asprintf_safe(&path, "%s/%s", basedir, filename);
    rtn = an_canonicalize_file_name(path);
    free(path);
    return rtn;
}
