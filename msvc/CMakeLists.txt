# Windows build of Astrometry.net with Clang for the MSVC target (`clang-cl`,
# or `clang` with an `x86_64-pc-windows-msvc` target).
#
# This file builds the same object lists as util/Makefile, libkd/Makefile,
# qfits-an/Makefile, gsl-an/Makefile, catalogs/Makefile and solver/Makefile,
# and the programs that `make` builds there, less the parts that need cairo,
# netpbm or Python.
#
#   cmake -G Ninja -S msvc -B msvc/build -DCMAKE_BUILD_TYPE=Release ^
#         -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl
#   cmake --build msvc/build

cmake_minimum_required(VERSION 3.20)
project(astrometry_windows C CXX)

if(NOT CMAKE_C_COMPILER_ID STREQUAL "Clang" OR NOT CMAKE_C_SIMULATE_ID STREQUAL "MSVC")
  message(FATAL_ERROR
    "This build file needs Clang that targets the MSVC ABI (clang-cl, or clang with an "
    "x86_64-pc-windows-msvc target), and found ${CMAKE_C_COMPILER_ID} "
    "(simulating \"${CMAKE_C_SIMULATE_ID}\"). Use the stock Makefile elsewhere.")
endif()

set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(COMPAT ${CMAKE_CURRENT_SOURCE_DIR}/compat)
# C11 gives `inline`, mixed declarations and designated initialisers.
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

# The programs depend on no DLL of Visual C++, only on the Universal C Runtime
# (`ucrtbase.dll`), which is part of Windows 10 and later. `/MT` links the
# compiler support library (vcruntime) and the C++ library statically, and
# the static UCRT is then replaced by the import library of the system one.
# Both settings apply to targets created after them, so they come first.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
add_link_options(
  "LINKER:/NODEFAULTLIB:libucrt$<$<CONFIG:Debug>:d>.lib"
  "LINKER:/DEFAULTLIB:ucrt$<$<CONFIG:Debug>:d>.lib")

# ---- third-party libraries --------------------------------------------------
# cfitsio (for `image2xy`, `solve-field`, `augment-xylist` and the FITS
# utilities), zlib (for cfitsio and `2masstofits`), bzip2 (for
# `ucac5tofits`), tronkko/dirent (<dirent.h>, a header only) and
# alex85k/wingetopt (<getopt.h> with `getopt_long`). Each release is
# downloaded once into the build directory, checked against its SHA-256 and
# compiled from the source list below, the list that its own build files
# use. They come before the settings of the Astrometry.net sources further
# down, which apply only to targets created after them.
set(AN_DEPS_DIR ${CMAKE_BINARY_DIR}/deps)

# Sets `AN_<name>_SRC` to the extracted directory `topdir` of the archive.
function(an_fetch name url sha256 topdir)
  set(dir ${AN_DEPS_DIR}/${topdir})
  if(NOT EXISTS ${dir})
    set(archive ${AN_DEPS_DIR}/${name}.tar.gz)
    file(DOWNLOAD ${url} ${archive} EXPECTED_HASH SHA256=${sha256} STATUS status)
    list(GET status 0 code)
    if(code)
      message(FATAL_ERROR "Failed to download ${url}: ${status}")
    endif()
    # Extracted beside, then renamed, so that an interrupted extraction is
    # not taken for a complete one by the next run.
    set(partial ${AN_DEPS_DIR}/partial-${name})
    file(REMOVE_RECURSE ${partial})
    file(ARCHIVE_EXTRACT INPUT ${archive} DESTINATION ${partial})
    file(RENAME ${partial}/${topdir} ${dir})
    file(REMOVE_RECURSE ${partial} ${archive})
  endif()
  set(AN_${name}_SRC ${dir} PARENT_SCOPE)
endfunction()

an_fetch(zlib https://github.com/madler/zlib/releases/download/v1.3.2/zlib-1.3.2.tar.gz
  bb329a0a2cd0274d05519d61c667c062e06990d72e125ee2dfa8de64f0119d16 zlib-1.3.2)
an_fetch(bzip2 https://sourceware.org/pub/bzip2/bzip2-1.0.8.tar.gz
  ab5a03176ee106d3f0fa90e381da478ddae405918153cca248e682cd0c4a2269 bzip2-1.0.8)
an_fetch(dirent https://github.com/tronkko/dirent/archive/refs/tags/1.26.tar.gz
  a91662ee5243d2dae5aee7ed8527f95097afda517cc5cc7ca2699648a74a419c dirent-1.26)
an_fetch(wingetopt https://github.com/alex85k/wingetopt/archive/refs/tags/v1.00.tar.gz
  6d70db0b1842d9c4065f4bf0539e5771b5b941d881983a9fb0924655d8d52102 wingetopt-1.00)
an_fetch(cfitsio https://github.com/HEASARC/cfitsio/archive/refs/tags/cfitsio-4.7.0.tar.gz
  f281ca292407d8682e83a37ea68fce6e1383d2449d923647ea62fa0570c59aee cfitsio-cfitsio-4.7.0)

# zlib: ZLIB_SRCS of zlib's CMakeLists.txt.
set(ZLIB_SRC)
foreach(f adler32 compress crc32 deflate gzclose gzlib gzread gzwrite infback
    inffast inflate inftrees trees uncompr zutil)
  list(APPEND ZLIB_SRC ${AN_zlib_SRC}/${f}.c)
endforeach()
add_library(an-zlib STATIC ${ZLIB_SRC})
target_include_directories(an-zlib PUBLIC ${AN_zlib_SRC})
target_compile_definitions(an-zlib PRIVATE _CRT_SECURE_NO_DEPRECATE _CRT_NONSTDC_NO_DEPRECATE)

# bzip2: the objects of `libbz2.a` in bzip2's Makefile.
set(BZIP2_SRC)
foreach(f blocksort huffman crctable randtable compress decompress bzlib)
  list(APPEND BZIP2_SRC ${AN_bzip2_SRC}/${f}.c)
endforeach()
add_library(an-bzip2 STATIC ${BZIP2_SRC})
target_include_directories(an-bzip2 PUBLIC ${AN_bzip2_SRC})
target_compile_definitions(an-bzip2 PRIVATE _CRT_SECURE_NO_DEPRECATE)

# wingetopt: its CMakeLists.txt builds the one source file.
add_library(an-wingetopt STATIC ${AN_wingetopt_SRC}/src/getopt.c)
target_include_directories(an-wingetopt PUBLIC ${AN_wingetopt_SRC}/src)
target_compile_definitions(an-wingetopt PRIVATE _CRT_SECURE_NO_WARNINGS)

# cfitsio: SRC_FILES of cfitsio's CMakeLists.txt. `eval_l.c` is generated by
# flex, which includes <unistd.h> unless `YY_NO_UNISTD_H` is defined; cfitsio's
# own build writes an empty `unistd.h` instead. Either way the file calls
# `isatty()` undeclared, which MSVC accepts and Clang refuses, so <io.h>, where
# the C runtime declares it, is included ahead of that file.
set(CFITSIO_SRC)
foreach(f
    buffers cfileio checksum drvrfile drvrmem drvrnet drvrsmem editcol edithdu
    eval_f eval_l eval_y f77_wrap1 f77_wrap2 f77_wrap3 f77_wrap4
    fits_hcompress fits_hdecompress fitscore
    getcol getcolb getcold getcole getcoli getcolj getcolk getcoll getcols
    getcolsb getcolui getcoluj getcoluk getkey group grparser histo imcompress
    iraffits modkey pliocomp
    putcol putcolb putcold putcole putcoli putcolj putcolk putcoll putcols
    putcolsb putcolu putcolui putcoluj putcoluk putkey quantize region
    ricecomp scalnull simplerng swapproc wcssub wcsutil zcompress zuncompress)
  list(APPEND CFITSIO_SRC ${AN_cfitsio_SRC}/${f}.c)
endforeach()
add_library(an-cfitsio STATIC ${CFITSIO_SRC})
target_include_directories(an-cfitsio PUBLIC ${AN_cfitsio_SRC})
target_compile_definitions(an-cfitsio PRIVATE _CRT_SECURE_NO_DEPRECATE YY_NO_UNISTD_H)
if(CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
  set_source_files_properties(${AN_cfitsio_SRC}/eval_l.c PROPERTIES COMPILE_OPTIONS "/FIio.h")
else()
  set_source_files_properties(${AN_cfitsio_SRC}/eval_l.c PROPERTIES COMPILE_OPTIONS "SHELL:-include io.h")
endif()
target_link_libraries(an-cfitsio PUBLIC an-zlib)

# ---- settings of the Astrometry.net sources ----------------------------------
add_compile_definitions(
  _CRT_SECURE_NO_WARNINGS
  _CRT_NONSTDC_NO_WARNINGS
  _USE_MATH_DEFINES
  WIN32_LEAN_AND_MEAN
  NOMINMAX
  # <wingdi.h> defines `ERROR`, the name of the macro of `errors.h`.
  NOGDI
  AN_GIT_REVISION="0.99"
  AN_GIT_DATE="windows-port"
  AN_GIT_URL="https://github.com/dstndstn/astrometry.net"
)
# `an_msvc_prelude.h` is included ahead of every C file. It holds what a header
# with a POSIX name cannot provide: a 64-bit `off_t` and the macros that
# `keywords.h` leaves undefined when `__GNUC__` is not. CMake has no
# abstraction for a forced include.
if(CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
  set(AN_PRELUDE "/FI${COMPAT}/an_msvc_prelude.h")
else()
  set(AN_PRELUDE "SHELL:-include ${COMPAT}/an_msvc_prelude.h")
endif()
add_compile_options("$<$<COMPILE_LANGUAGE:C>:${AN_PRELUDE}>")

# The compat directory, tronkko/dirent and wingetopt come first, so their
# POSIX-named headers are found where the Windows SDK has none. `config`
# holds the two headers that the Makefile build generates; `config/astrometry`
# is on the path because `an-pnmtofits.c` includes `os-features-config.h`
# without the directory.
include_directories(BEFORE
  ${COMPAT}
  ${AN_dirent_SRC}/include
  ${AN_wingetopt_SRC}/src
  ${CMAKE_CURRENT_SOURCE_DIR}/config
  ${CMAKE_CURRENT_SOURCE_DIR}/config/astrometry
  ${ROOT}/include
  ${ROOT}/include/astrometry
  ${ROOT}/util
  ${ROOT}/gsl-an
)

# ---- compatibility layer -------------------------------------------------
add_library(ancompat STATIC
  ${COMPAT}/an_msvc_compat.c
  ${COMPAT}/an_msvc_regex.cpp
)
# `binmode.obj` ships with the C runtime and makes binary mode the default for
# `fopen` and `open`. The sources open FITS files with "r", "w" and "a", which
# is binary on POSIX but would translate line endings on Windows.
target_link_options(ancompat INTERFACE LINKER:binmode.obj)
target_link_libraries(ancompat INTERFACE psapi an-wingetopt)
# `libkd/kdint_ttype_l.h` uses `unsigned __int128`, which Clang defines.
# Converting it to and from `double` calls `__floatuntidf` and `__fixunsdfti`
# of the compiler runtime. The linker does not add that library by itself when
# CMake links with `lld-link`. The option that prints the resource directory
# has a different spelling in each driver.
if(CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
  set(AN_PRINT_RESOURCE_DIR /clang:-print-resource-dir)
else()
  set(AN_PRINT_RESOURCE_DIR -print-resource-dir)
endif()
execute_process(COMMAND "${CMAKE_C_COMPILER}" ${AN_PRINT_RESOURCE_DIR}
  OUTPUT_VARIABLE CLANG_RESOURCE_DIR OUTPUT_STRIP_TRAILING_WHITESPACE)
find_library(CLANG_BUILTINS clang_rt.builtins-x86_64
  PATHS "${CLANG_RESOURCE_DIR}/lib/windows" NO_DEFAULT_PATH REQUIRED)
target_link_libraries(ancompat INTERFACE "${CLANG_BUILTINS}")

# ---- gsl-an ---------------------------------------------------------------
file(GLOB GSL_CBLAS ${ROOT}/gsl-an/cblas/*.c)
set(GSL_SRC ${GSL_CBLAS})
foreach(f
    linalg/qr linalg/householder linalg/cholesky linalg/svd linalg/bidiag linalg/lu
    matrix/matrix matrix/rowcol matrix/init matrix/submatrix matrix/copy matrix/swap matrix/view
    vector/vector vector/subvector vector/copy vector/init vector/swap vector/oper vector/prop
    block/block block/init
    err/error err/stream err/strerror
    sys/infnan sys/fdiv sys/coerce sys/ldfrexp
    blas/blas
    permutation/init permutation/permutation permutation/permute
    multiroots/fdjac multiroots/fsolver multiroots/fdfsolver multiroots/convergence
    multiroots/newton multiroots/gnewton multiroots/dnewton multiroots/broyden
    multiroots/hybrid multiroots/hybridj)
  list(APPEND GSL_SRC ${ROOT}/gsl-an/${f}.c)
endforeach()
add_library(gsl-an STATIC ${GSL_SRC})
target_compile_definitions(gsl-an PRIVATE HAVE_CONFIG_H)

# ---- qfits-an -------------------------------------------------------------
set(QFITS_SRC)
foreach(f anqfits qfits_card qfits_convert qfits_error qfits_header qfits_image
    qfits_md5 qfits_table qfits_time qfits_tools qfits_byteswap qfits_memory
    qfits_rw qfits_float md5)
  list(APPEND QFITS_SRC ${ROOT}/qfits-an/${f}.c)
endforeach()
add_library(qfits STATIC ${QFITS_SRC})

# ---- libkd ----------------------------------------------------------------
set(KD_SRC)
foreach(f kdint_ddd kdint_fff kdint_lll kdint_ddu kdint_duu kdint_dds kdint_dss
    kdtree kdtree_dim kdtree_mem kdtree_fits_io
    dualtree dualtree_rangesearch dualtree_nearestneighbour)
  list(APPEND KD_SRC ${ROOT}/libkd/${f}.c)
endforeach()
add_library(kd STATIC ${KD_SRC})
target_include_directories(kd PRIVATE ${ROOT}/libkd)

# ---- util: anbase, anutils, anfiles --------------------------------------
set(UTIL_SRC)
foreach(f
    # ANBASE_OBJ
    starutil mathutil bl-sort bl bt healpix-utils healpix permutedsort ioutils
    fileutils md5 an-endian errors an-opts tic log datalog sparsematrix coadd
    convolve-image resample intmap histogram histogram2d
    # ANUTILS_OBJ
    sip-utils fit-wcs sip anwcs wcs-resample gslutils wcs-pv2sip matchobj
    fitsioutils sip_qfits fitstable fitsbin fitsfile xylist-filter
    # SIMPLEXY_OBJ
    dallpeaks dcen3x3 dfind dmedsmooth dobjects dpeaks dselip dsigma dsmooth
    image2xy simplexy ctmf
    # ANFILES_OBJ
    multiindex index indexset codekd starkd rdlist xylist starxy qidxfile
    quadfile scamp scamp-catalog tabsort wcs-xy2rd wcs-rd2xy matchfile)
  list(APPEND UTIL_SRC ${ROOT}/util/${f}.c)
endforeach()
# The Windows versions of the functions of `ioutils.c` and `fileutils.c` that
# start programs and look at paths.
list(APPEND UTIL_SRC ${COMPAT}/an_msvc_ioutils.c)
add_library(anutil STATIC ${UTIL_SRC})
# These two files define functions as `inline void f() {...}` that their
# headers declare without `inline`. C99 makes that an external definition,
# but Clang for the MSVC target follows the Microsoft rule: it emits an
# `inline` function only in a file that calls it, and the callers in other
# files fail to link (`v32_ntoh`, `ra2hms` and others). Compiling the two
# files with `inline` defined away gives the external definitions that C99
# specifies.
set_source_files_properties(${ROOT}/util/an-endian.c ${ROOT}/util/starutil.c
  PROPERTIES COMPILE_DEFINITIONS "inline=")

# ---- catalogs: OBJS of catalogs/Makefile -----------------------------------
# Less `openngc.c`, which includes two files that the Makefile generates from
# a catalogue with awk; only the plotting programs use it.
set(CATALOGS_SRC)
foreach(f brightstars constellations constellation-boundaries hd
    tycho2-fits tycho2 usnob-fits usnob nomad nomad-fits
    ucac3-fits ucac3 ucac4-fits ucac4 ucac5-fits ucac5 2mass-fits 2mass)
  list(APPEND CATALOGS_SRC ${ROOT}/catalogs/${f}.c)
endforeach()
add_library(catalogs STATIC ${CATALOGS_SRC})
target_include_directories(catalogs PUBLIC ${ROOT}/catalogs)

# ---- solver: ENGINE_OBJS --------------------------------------------------
set(ENGINE_SRC)
foreach(f
    engine solverutils onefield solver quad-utils solvedfile tweak2 verify tweak
    new-wcs fits-guess-scale cut-table resort-xylist engine-main
    build-index uniformize-catalog startree hpquads quad-builder codefile
    codetree unpermute-stars unpermute-quads merge-index)
  list(APPEND ENGINE_SRC ${ROOT}/solver/${f}.c)
endforeach()
add_library(anengine STATIC ${ENGINE_SRC})
target_include_directories(anengine PRIVATE ${ROOT}/solver)

set(AN_LIBS anengine anutil kd qfits gsl-an ancompat)

# The objects that `solve-field`, `augment-xylist` and `image2xy` share in
# solver/Makefile, with cfitsio.
add_library(anaugment STATIC ${ROOT}/solver/augment-xylist.c ${ROOT}/solver/image2xy-files.c)
target_include_directories(anaugment PRIVATE ${ROOT}/solver)
target_link_libraries(anaugment PUBLIC an-cfitsio)

# ---- programs -------------------------------------------------------------
# Each one is built from its upstream source files, unedited.
function(an_program name)
  set(sources)
  foreach(src ${ARGN})
    list(APPEND sources ${ROOT}/${src})
  endforeach()
  add_executable(${name} ${sources})
  target_include_directories(${name} PRIVATE ${ROOT}/solver)
  target_link_libraries(${name} ${AN_LIBS})
endfunction()

# util/Makefile: PROGS and MAIN_PROGS
an_program(an-fitstopnm util/an-fitstopnm.c)
an_program(an-pnmtofits util/an-pnmtofits.c)
an_program(downsample-fits util/downsample-fits.c)
an_program(fits-flip-endian util/fits-flip-endian.c)
an_program(hpsplit util/hpsplit.c)
an_program(wcs-to-tan util/wcs-to-tan.c)
an_program(get-healpix util/get-healpix.c)
an_program(fits-column-merge util/fits-column-merge.c)
an_program(subtable util/subtable.c)
an_program(fitsgetext util/fitsgetext.c)
an_program(wcsinfo util/wcsinfo.c)
an_program(pad-file util/pad-file.c)
an_program(wcs-match util/wcs-match.c)
an_program(removelines util/removelines.c)
an_program(uniformize util/uniformize.c)
an_program(wcs-resample util/wcs-resample-main.c)
an_program(tabsort util/tabsort-main.c)
an_program(wcs-xy2rd util/wcs-xy2rd-main.c)
an_program(wcs-rd2xy util/wcs-rd2xy-main.c)
an_program(fit-wcs util/fit-wcs-main.c)
an_program(wcs-pv2sip util/wcs-pv2sip-main.c)

# libkd/Makefile
an_program(checktree libkd/checktree.c)
an_program(fix-bb libkd/fix-bb.c)

# catalogs/Makefile: PROGS
foreach(p build-hd-tree tycho2tofits usnobtofits nomadtofits 2masstofits ucac5tofits)
  an_program(${p} catalogs/${p}.c)
  target_link_libraries(${p} catalogs)
endforeach()
target_link_libraries(2masstofits an-zlib)
target_link_libraries(ucac5tofits an-bzip2)

# solver/Makefile: PROGS, PIPELINE and FITS_UTILS
an_program(astrometry-engine solver/astrometry-engine.c)
an_program(build-astrometry-index solver/build-index-main.c)
an_program(new-wcs solver/new-wcs-main.c)
an_program(fits-guess-scale solver/fits-guess-scale-main.c)
an_program(startree solver/startree-main.c)
an_program(wcs-grab solver/wcs-grab.c)
an_program(get-wcs solver/get-wcs.c)
an_program(query-starkd solver/query-starkd.c)
an_program(resort-xylist solver/resort-xylist-main.c)
an_program(image2xy solver/image2xy-main.c)
an_program(solve-field solver/solve-field.c)
an_program(augment-xylist solver/augment-xylist-main.c)
foreach(p image2xy solve-field augment-xylist)
  target_link_libraries(${p} anaugment)
endforeach()
# The cfitsio example programs that solver/Makefile builds against cfitsio
# alone.
foreach(p tablist modhead tabmerge liststruc listhead imarith imstat)
  add_executable(${p} ${ROOT}/solver/${p}.c)
  target_link_libraries(${p} an-cfitsio)
endforeach()

# ---- tests ------------------------------------------------------------------
# The CuTest suites that `make test` builds as the program `test` in util,
# libkd and solver, each run from its own directory as CI runs them. The
# runner calls every function whose line starts with "void test_", as the
# one that util/make-tests.sh writes; `EXCLUDE` names functions it skips.
# Run them with `ctest --test-dir msvc/build`.
enable_testing()

function(an_test_suite dir)
  cmake_parse_arguments(T "" "" "FILES;EXCLUDE" ${ARGN})
  set(sources ${ROOT}/util/cutest.c)
  set(names)
  foreach(f ${T_FILES})
    list(APPEND sources ${ROOT}/${dir}/${f}.c)
    file(STRINGS ${ROOT}/${dir}/${f}.c lines REGEX "^void test_[A-Za-z0-9_]+\\(")
    foreach(line ${lines})
      string(REGEX MATCH "test_[A-Za-z0-9_]+" name "${line}")
      if(NOT name IN_LIST T_EXCLUDE)
        list(APPEND names ${name})
      endif()
    endforeach()
  endforeach()
  set(DECLARATIONS "")
  set(CALLS "")
  foreach(name ${names})
    string(APPEND DECLARATIONS "extern void ${name}(CuTest*);\n")
    string(APPEND CALLS "    SUITE_ADD_TEST(suite, ${name});\n")
  endforeach()
  set(runner ${CMAKE_CURRENT_BINARY_DIR}/test-${dir}-main.c)
  file(CONFIGURE OUTPUT ${runner} @ONLY CONTENT [=[
/* Generated by msvc/CMakeLists.txt, as util/make-tests.sh does. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "cutest.h"

@DECLARATIONS@
void RunAllTests(void) {
    CuString *output = CuStringNew();
    CuSuite* suite = CuSuiteNew();

@CALLS@
    CuSuiteRun(suite);
    CuSuiteSummary(suite, output);
    CuSuiteDetails(suite, output);
    printf("%s\n", output->buffer);
    CuSuiteFree(suite);
    CuStringFree(output);
}

int main(int argc, char** args) {
    if (argc > 1 && !strcmp(args[1], "-d")) {
        printf("Setting die on fail.\n");
        CuDieOnFail();
    }
    RunAllTests();
    return 0;
}
]=])
  add_executable(test-${dir} ${sources} ${runner})
  target_include_directories(test-${dir} PRIVATE ${ROOT}/${dir} ${ROOT}/solver)
  target_link_libraries(test-${dir} ${AN_LIBS})
  add_test(NAME ${dir} COMMAND test-${dir} WORKING_DIRECTORY ${ROOT}/${dir})
  # The runner exits with 0 either way; CuTest prints "OK (N tests)" when all
  # pass and "!!!FAILURES!!!" otherwise.
  set_tests_properties(${dir} PROPERTIES
    PASS_REGULAR_EXPRESSION "OK \\([0-9]+ tests?\\)"
    FAIL_REGULAR_EXPRESSION "!!!FAILURES!!!")
endfunction()

# ALL_TEST_FILES of util/Makefile. The two run_command tests run shell
# commands, which this build does not support.
an_test_suite(util
  FILES test_bl test_bt test_endian test_fitstable test_xylist test_rdlist
    test_healpix test_fitsioutils test_fitsbin test_log test_scamp_catalog
    test_starutil test_svd test_ioutils test_anwcs test_sip-utils test_errors
    test_multiindex test_convolve_image test_qsort_r test_wcs test_big_tables
    test_dfind test_ctmf test_dsmooth test_dcen3x3 test_simplexy test_fit_wcs
    test_matchfile
  EXCLUDE test_run_command_1 test_run_command)
# ALL_TEST_FILES of libkd/Makefile and solver/Makefile.
an_test_suite(libkd FILES test_libkd test_libkd_io test_dualtree_nn)
an_test_suite(solver
  FILES test_solverutils test_resort-xylist test_tweak test_multiindex2
    test_predistort)
