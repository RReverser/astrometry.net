/*
 Windows port of Astrometry.net: the POSIX functions that need real code.

 The headers beside this file declare them under their POSIX names. Nothing
 here changes what the solver computes: these are file mapping (for
 `qfits_map`), clocks and wildcard expansion.
 */

#include <windows.h>
#include <psapi.h>
#include <io.h>
#include <fcntl.h>
#include <errno.h>
#include <direct.h>

#include "unistd.h"
#include "sys/time.h"
#include "sys/resource.h"
#include "libgen.h"
#include "glob.h"
#include "qfits_memory.h"

/* ---- file mapping ------------------------------------------------------ */

/* The Windows versions of `qfits_map` and `qfits_unmap`, which
 `qfits-an/qfits_memory.c` compiles over `mmap` only outside Windows. */
void* qfits_map(int fd, off_t start, size_t size, int writable,
                void** base, size_t* basesize) {
    HANDLE file = (HANDLE)_get_osfhandle(fd);
    HANDLE mapping;
    SYSTEM_INFO si;
    off_t gap;
    char* view;

    if (file == INVALID_HANDLE_VALUE) {
        errno = EBADF;
        return NULL;
    }
    /* `MapViewOfFile` takes a length of 0 to mean the rest of the file. */
    if (size == 0) {
        errno = EINVAL;
        return NULL;
    }
    /* A view must start at a multiple of the allocation granularity. */
    GetSystemInfo(&si);
    gap = start % si.dwAllocationGranularity;
    /* A writable mapping is copy-on-write: its changes stay in this process. */
    mapping = CreateFileMappingA(file, NULL, writable ? PAGE_WRITECOPY : PAGE_READONLY,
                                 0, 0, NULL);
    if (!mapping) {
        errno = EACCES;
        return NULL;
    }
    /* A view that runs past the end of the file (a truncated file) fails
     here, where POSIX maps it and faults on the first access beyond the end. */
    view = MapViewOfFile(mapping, writable ? FILE_MAP_COPY : FILE_MAP_READ,
                         (DWORD)((unsigned long long)(start - gap) >> 32),
                         (DWORD)((start - gap) & 0xffffffff), size + gap);
    /* The view keeps the mapping object alive. */
    CloseHandle(mapping);
    if (!view) {
        errno = ENOMEM;
        return NULL;
    }
    if (base)
        *base = view;
    if (basesize)
        *basesize = size + gap;
    return view + gap;
}

int qfits_unmap(void* base, size_t basesize) {
    (void)basesize;
    if (!UnmapViewOfFile(base)) {
        errno = EINVAL;
        return -1;
    }
    return 0;
}

/* ---- clocks and resources --------------------------------------------- */

/* A `FILETIME` counts 100 ns ticks. */
#define AN_FILETIME_TICKS_PER_SEC 10000000ULL

static unsigned long long filetime_ticks(const FILETIME* ft) {
    return ((unsigned long long)ft->dwHighDateTime << 32) | ft->dwLowDateTime;
}

static void ticks_to_timeval(unsigned long long ticks, struct timeval* tv) {
    tv->tv_sec = (long)(ticks / AN_FILETIME_TICKS_PER_SEC);
    tv->tv_usec = (long)((ticks % AN_FILETIME_TICKS_PER_SEC) / 10);
}

int getrusage(int who, struct rusage* usage) {
    FILETIME creation, exited, kernel, user;
    PROCESS_MEMORY_COUNTERS pmc;
    HANDLE proc = GetCurrentProcess();

    if (who != RUSAGE_SELF) {
        errno = EINVAL;
        return -1;
    }
    if (!GetProcessTimes(proc, &creation, &exited, &kernel, &user)) {
        errno = EINVAL;
        return -1;
    }
    ticks_to_timeval(filetime_ticks(&user), &usage->ru_utime);
    ticks_to_timeval(filetime_ticks(&kernel), &usage->ru_stime);
    usage->ru_maxrss = 0;
    if (GetProcessMemoryInfo(proc, &pmc, sizeof(pmc)))
        usage->ru_maxrss = (long)(pmc.PeakWorkingSetSize / 1024);
    return 0;
}

/* The limit on open files is the C runtime's limit on `FILE` streams, which
 `_setmaxstdio` raises. No caller asks for another limit on Windows. */
int getrlimit(int resource, struct rlimit* rlim) {
    if (resource != RLIMIT_NOFILE) {
        errno = EINVAL;
        return -1;
    }
    rlim->rlim_cur = rlim->rlim_max = (rlim_t)_getmaxstdio();
    return 0;
}

int setrlimit(int resource, const struct rlimit* rlim) {
    if (resource != RLIMIT_NOFILE || _setmaxstdio((int)rlim->rlim_cur) == -1) {
        errno = EINVAL;
        return -1;
    }
    return 0;
}

unsigned int sleep(unsigned int seconds) {
    Sleep(seconds * 1000);
    return 0;
}

/* ---- files -------------------------------------------------------------- */

/* The number of names to try before giving up; `TMP_MAX` is the C library's
 own bound for the same purpose. */
#define AN_TEMP_ATTEMPTS TMP_MAX

/* Replaces the trailing "XXXXXX" of `tmpl` with names built from the process
 id, the clock and a counter, until `create` succeeds on one that did not
 exist. Returns what `create` returned, or -1 with `errno` set. */
static int create_unique(char* tmpl, int (*create)(const char* path)) {
    static const char digits[] = "abcdefghijklmnopqrstuvwxyz0123456789";
    size_t len = strlen(tmpl);
    unsigned int attempt;
    if (len < 6 || strcmp(tmpl + len - 6, "XXXXXX")) {
        errno = EINVAL;
        return -1;
    }
    for (attempt = 0; attempt < AN_TEMP_ATTEMPTS; attempt++) {
        unsigned long long v = ((unsigned long long)GetCurrentProcessId() << 20)
            ^ ((unsigned long long)GetTickCount64() << 8) ^ attempt;
        int rtn, i;
        for (i = 0; i < 6; i++) {
            tmpl[len - 6 + i] = digits[v % 36];
            v /= 36;
        }
        rtn = create(tmpl);
        if (rtn >= 0)
            return rtn;
        if (errno != EEXIST)
            return -1;
    }
    errno = EEXIST;
    return -1;
}

static int create_file(const char* path) {
    return _open(path, _O_CREAT | _O_EXCL | _O_RDWR | _O_BINARY, _S_IREAD | _S_IWRITE);
}

static int create_dir(const char* path) {
    return _mkdir(path);
}

int mkstemp(char* tmpl) {
    return create_unique(tmpl, create_file);
}

char* mkdtemp(char* tmpl) {
    return (create_unique(tmpl, create_dir) == 0) ? tmpl : NULL;
}

/* ---- strings ------------------------------------------------------------ */

int vasprintf(char** strp, const char* format, va_list ap) {
    va_list ap2;
    int len;
    /* The first pass measures the string, the second writes it. The _p
     functions accept POSIX positional arguments ("%1$s") as glibc's
     vasprintf does, and behave like vsnprintf on formats without them. */
    va_copy(ap2, ap);
    len = _vscprintf_p(format, ap2);
    va_end(ap2);
    *strp = (len < 0) ? NULL : malloc((size_t)len + 1);
    if (!*strp)
        return -1;
    _vsprintf_p(*strp, (size_t)len + 1, format, ap);
    return len;
}

static int is_sep(char c) {
    return c == '/' || c == '\\';
}

/* The length of a leading "X:" drive prefix, or 0. */
static size_t drive_prefix(const char* path) {
    if (((path[0] >= 'A' && path[0] <= 'Z') || (path[0] >= 'a' && path[0] <= 'z'))
        && path[1] == ':')
        return 2;
    return 0;
}

char* dirname(char* path) {
    static char dot[] = ".";
    size_t root, len;
    if (!path || !*path)
        return dot;
    root = drive_prefix(path);
    len = strlen(path);
    /* Trailing separators, then the last component, then the separators
     before it. */
    while (len > root + 1 && is_sep(path[len - 1]))
        len--;
    while (len > root && !is_sep(path[len - 1]))
        len--;
    if (len == root) {
        if (root == 0)
            return dot;
        /* "C:name": the directory is the current one on that drive. */
        path[root] = '\0';
        return path;
    }
    while (len > root + 1 && is_sep(path[len - 1]))
        len--;
    path[len] = '\0';
    return path;
}

char* basename(char* path) {
    static char dot[] = ".";
    size_t root, len, start;
    if (!path || !*path)
        return dot;
    root = drive_prefix(path);
    len = strlen(path);
    while (len > root + 1 && is_sep(path[len - 1]))
        len--;
    path[len] = '\0';
    start = len;
    while (start > root && !is_sep(path[start - 1]))
        start--;
    if (start == len)
        /* The path is a root such as "/" or "C:\". */
        return path;
    return path + start;
}

/* ---- wildcard expansion -------------------------------------------------- */

static int compare_strings(const void* a, const void* b) {
    return strcmp(*(char* const*)a, *(char* const*)b);
}

int glob(const char* pattern, int flags, int (*errfunc)(const char*, int), glob_t* pglob) {
    WIN32_FIND_DATAA data;
    HANDLE h;
    size_t dirlen = strlen(pattern);
    size_t cap = 0;

    pglob->gl_pathc = 0;
    pglob->gl_pathv = NULL;
    if (flags || errfunc)
        return GLOB_ABORTED;
    /* The matches are names within the directory part of the pattern. */
    while (dirlen > 0 && !is_sep(pattern[dirlen - 1]) && pattern[dirlen - 1] != ':')
        dirlen--;

    h = FindFirstFileA(pattern, &data);
    if (h == INVALID_HANDLE_VALUE)
        return GLOB_NOMATCH;
    do {
        size_t namelen = strlen(data.cFileName);
        char* full;
        if (!strcmp(data.cFileName, ".") || !strcmp(data.cFileName, ".."))
            continue;
        /* One more slot for the NULL that ends `gl_pathv`. */
        if (pglob->gl_pathc + 1 >= cap) {
            char** grown;
            cap = cap ? cap * 2 : 16;
            grown = realloc(pglob->gl_pathv, cap * sizeof(char*));
            if (!grown)
                goto nospace;
            pglob->gl_pathv = grown;
        }
        full = malloc(dirlen + namelen + 1);
        if (!full)
            goto nospace;
        memcpy(full, pattern, dirlen);
        memcpy(full + dirlen, data.cFileName, namelen + 1);
        pglob->gl_pathv[pglob->gl_pathc++] = full;
        pglob->gl_pathv[pglob->gl_pathc] = NULL;
    } while (FindNextFileA(h, &data));
    FindClose(h);
    if (!pglob->gl_pathc)
        return GLOB_NOMATCH;
    qsort(pglob->gl_pathv, pglob->gl_pathc, sizeof(char*), compare_strings);
    return 0;

nospace:
    FindClose(h);
    globfree(pglob);
    return GLOB_NOSPACE;
}

void globfree(glob_t* pglob) {
    size_t i;
    for (i = 0; i < pglob->gl_pathc; i++)
        free(pglob->gl_pathv[i]);
    free(pglob->gl_pathv);
    pglob->gl_pathv = NULL;
    pglob->gl_pathc = 0;
}
