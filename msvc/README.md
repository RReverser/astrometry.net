# Astrometry.net on Windows

This directory builds Astrometry.net as native Windows programs, with Clang
that targets the MSVC ABI and against the Microsoft C runtime. It holds a
compatibility layer for the POSIX headers that the sources include, a CMake
build and tests. Two upstream files get a `_WIN32` conditional (see the
end).

## Requirements

- Clang for the MSVC target: `clang-cl`, or `clang` with the
  `x86_64-pc-windows-msvc` target
- The Windows SDK and the MSVC runtime (Visual Studio Build Tools)
- CMake 3.20 or later and Ninja
- Network access at the first configure: it downloads the releases of
  cfitsio 4.7.0, zlib 1.3.2, bzip2 1.0.8, tronkko/dirent 1.26 and
  alex85k/wingetopt 1.00 into the build directory and checks each against
  its SHA-256

## Build and test

From an "x64 Native Tools Command Prompt":

    cmake -G Ninja -S msvc -B msvc/build -DCMAKE_BUILD_TYPE=Release ^
        -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl
    cmake --build msvc/build
    ctest --test-dir msvc/build

The programs need no Visual C++ redistributable: the compiler support and
C++ libraries are linked in, and the C runtime is the Universal C Runtime
that Windows 10 and later include. `dumpbin /dependents` on a program
lists `api-ms-win-crt-*.dll` and `KERNEL32.dll`, and no `VCRUNTIME140.dll`.

With `clang`, use `-DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++`.
Extra flags go through `CMAKE_C_FLAGS`. `cl` cannot compile these sources.

`ctest` runs the CuTest suites of `util`, `libkd` and `solver`, the ones
that `make test` builds, each from its own directory. It skips the two
`run_command` tests of `util/test_ioutils.c`, which run shell commands.

## What is built

The libraries of `util`, `libkd`, `qfits-an`, `gsl-an`, `catalogs` and
`solver`, and the programs that `make` builds in those directories, each
from its upstream sources:

- `util`: `an-fitstopnm`, `an-pnmtofits`, `downsample-fits`,
  `fits-flip-endian`, `hpsplit`, `wcs-to-tan`, `get-healpix`,
  `fits-column-merge`, `subtable`, `fitsgetext`, `wcsinfo`, `pad-file`,
  `wcs-match`, `removelines`, `uniformize`, `wcs-resample`, `tabsort`,
  `wcs-xy2rd`, `wcs-rd2xy`, `fit-wcs`, `wcs-pv2sip`
- `libkd`: `checktree`, `fix-bb`
- `catalogs`: `build-hd-tree`, `tycho2tofits`, `usnobtofits`,
  `nomadtofits`, `2masstofits`, `ucac5tofits`
- `solver`: `solve-field`, `augment-xylist`, `astrometry-engine`,
  `build-astrometry-index`, `image2xy`, `new-wcs`, `fits-guess-scale`,
  `startree`, `wcs-grab`, `get-wcs`, `query-starkd`, `resort-xylist`, and
  the cfitsio programs `tablist`, `modhead`, `tabmerge`, `liststruc`,
  `listhead`, `imarith`, `imstat`

Not built: the programs of `plot`, which need cairo, and `openngc.c` of
`catalogs`, whose data the Makefile generates with awk; only the plotting
programs use it.

## Running solve-field

`solve-field` runs the engine in its own process, and reads
`..\etc\astrometry.cfg` relative to its own directory unless `--config` names
another file. Give the index files with `--config`, `--index-dir` or
`--index-file`.

Windows runs no other programs for `solve-field`, so give the options that
skip the steps that would:

- `--no-plots`: the plots are drawn by the programs of `plot`.
- `--fits-image` for a FITS image, or an xylist as input: any other image
  is converted by `image2pnm`, a Python program of the `astrometry` package
  that runs netpbm programs.

## Compatibility layer

`msvc/compat` comes first on the include path. It holds headers with POSIX
names (`unistd.h`, `regex.h` and others), implemented in
`an_msvc_compat.c` and `an_msvc_regex.cpp` over the Win32 API and
`std::regex`. `an_msvc_compat.c` also holds the Windows `qfits_map()`, over
`MapViewOfFile`. `<dirent.h>` comes from tronkko/dirent, `<getopt.h>` and
`getopt_long` from alex85k/wingetopt, and `an-thread.h` uses the C
runtime's C11 `<threads.h>`.
`an_msvc_prelude.h` is included ahead of every C file: a 64-bit `off_t`,
`stat` as `_stat64`, POSIX functions that the C runtime declares under
another name, and the `Inline*` macros that `keywords.h` leaves undefined
without `__GNUC__`. `msvc/config` holds the two headers that the Makefile
build generates.

`an_msvc_ioutils.c` holds the Windows versions of four functions.
`find_this_executable()` asks `GetModuleFileNameA()` for the program's own
path. `resolve_path()` knows drive letters and backslashes.
`run_command_get_outputs()` reports that running commands is not supported,
so `find_executable()` returns NULL: no other program could be run.

The two conditionals: `util/ioutils.c` compiles its POSIX
`run_command_get_outputs()` (`fork`, `pipe`, `select`, `waitpid`) only
outside Windows, and `util/fileutils.c` its `find_executable()`,
`find_this_executable()` and `resolve_path()`.
