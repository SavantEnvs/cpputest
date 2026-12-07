#!/usr/bin/env bash
# mayhem/build.sh — builds CppUTest twice with CMake:
#   _build/fuzz   the CppUTest + CppUTestExt libraries with ASan/UBSan + SanCov, linked into the
#                 libFuzzer harnesses in mayhem/harnesses/ (and a -standalone reproducer of each);
#   _build/tests  upstream's own CppUTestTests / CppUTestExtTests with normal flags (mayhem/test.sh).
# Both build dirs are under the gitignored `_build`. Idempotent; needs no network.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${STANDALONE_FUZZ_MAIN:=/opt/mayhem/StandaloneFuzzTargetMain.c}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"
TARGETS="fuzz_failure fuzz_simplestring fuzz_cli fuzz_output fuzz_mock fuzz_leakdetector"

# 1) Sanitized + coverage-instrumented libraries. CppUTest's own leak detection (operator new /
#    malloc macro overloads) is turned off so it does not fight ASan and libFuzzer.
PROJ_FLAGS="$SANITIZER_FLAGS -fsanitize=fuzzer-no-link $DEBUG_FLAGS"
cmake -S . -B _build/fuzz -G Ninja \
    -DCMAKE_BUILD_TYPE=Debug \
    -DCPPUTEST_MEM_LEAK_DETECTION_DISABLED=ON \
    -DCPPUTEST_BUILD_TESTING=OFF -DCPPUTEST_EXAMPLES=OFF -DCPPUTEST_EXTENSIONS=ON \
    -DCMAKE_C_FLAGS="$PROJ_FLAGS" -DCMAKE_CXX_FLAGS="$PROJ_FLAGS" \
    -DCMAKE_C_FLAGS_DEBUG="" -DCMAKE_CXX_FLAGS_DEBUG=""
cmake --build _build/fuzz -j"$MAYHEM_JOBS"
LIBS="_build/fuzz/src/CppUTestExt/libCppUTestExt.a _build/fuzz/src/CppUTest/libCppUTest.a -lpthread -lm"
# The PUBLIC compile definitions CMake attaches to the CppUTest target (src/CppUTest/CMakeLists.txt).
DEFS="-DCPPUTEST_USE_MEM_LEAK_DETECTION=0 -DCPPUTEST_USE_LONG_LONG=1 -DCPPUTEST_USE_STD_C_LIB=1 \
 -DCPPUTEST_USE_STD_CPP_LIB=1 -DCPPUTEST_HAVE_STRDUP -DCPPUTEST_HAVE_FORK -DCPPUTEST_HAVE_WAITPID \
 -DCPPUTEST_HAVE_KILL -DCPPUTEST_HAVE_PTHREAD_MUTEX_LOCK"

# 2) Harnesses: libFuzzer binary + standalone reproducer each, LSan off via mayhem/lsan_off.cc.
mkdir -p _build/fuzz/harness
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c mayhem/lsan_off.cc -o _build/fuzz/harness/lsan_off.o
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o _build/fuzz/harness/standalone_main.o
for t in $TARGETS; do
    $CXX $SANITIZER_FLAGS -fsanitize=fuzzer-no-link $DEBUG_FLAGS $DEFS -Iinclude -Imayhem/harnesses \
        -c "mayhem/harnesses/$t.cpp" -o "_build/fuzz/harness/$t.o"
    $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "_build/fuzz/harness/$t.o" \
        _build/fuzz/harness/lsan_off.o $LIBS -o "/mayhem/$t"
    $CXX $SANITIZER_FLAGS $DEBUG_FLAGS "_build/fuzz/harness/$t.o" _build/fuzz/harness/standalone_main.o \
        _build/fuzz/harness/lsan_off.o $LIBS -o "/mayhem/$t-standalone"
done

# 3) Upstream test suite, normal flags (leak detection on, as upstream ships it).
cmake -S . -B _build/tests -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCPPUTEST_BUILD_TESTING=ON -DCPPUTEST_EXAMPLES=OFF \
    -DCMAKE_C_FLAGS="$COVERAGE_FLAGS" -DCMAKE_CXX_FLAGS="$COVERAGE_FLAGS" \
    -DCMAKE_EXE_LINKER_FLAGS="$COVERAGE_FLAGS"
cmake --build _build/tests -j"$MAYHEM_JOBS"
