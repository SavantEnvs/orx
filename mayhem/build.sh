#!/usr/bin/env bash
#
# mayhem/build.sh — headless static orx engine + libFuzzer harnesses + the self-test oracle.
#
# Upstream builds through setup.sh (a bundled REBOL binary that downloads extern/ and runs premake).
# We compile the same sources directly: every code/src/**/*.c except the platform mains, plus
# plugin/orxPlugin_EmbeddedList.cpp, with -D__orxHEADLESS__ -D__orxEMBEDDED__ -D__orxSTATIC__, which
# selects the dummy display/joystick/keyboard/mouse/sound plugins, the Home render plugin and the
# LiquidFun physics plugin (no GL/X11/audio). extern/ comes from /opt/toolchains/deps (Dockerfile).
# mayhem/shim/rpmalloc.c routes orx's allocator to libc so ASan sees orx heap blocks.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${SRC:=/mayhem}"
# UBSan's `function` check is relaxed (only it; ASan and the rest of UBSan stay on and halting): orx's
# plugin layer (orxPlugin_BindCoreInfo and the orxPLUGIN_* tables) calls every plugin entry point
# through a generic function-pointer type by design, so the check aborts during engine init, before
# any input is read. Appended only when UBSan is enabled.
case "$SANITIZER_FLAGS" in *undefined*) SANITIZER_FLAGS="$SANITIZER_FLAGS -fno-sanitize=function" ;; esac
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

E=/opt/toolchains/deps/orx-extern-af44fee4552f/src
LF=/opt/toolchains/deps/liquidfun-1.1.0
OUT="$SRC/mayhem/out"
cd "$SRC"

mkdir -p "$OUT/gen/base"
# Stand-in for the header upstream's setup.sh generates (gitignored upstream)
printf '#define __orxVERSION_BUILD__ 0\n' > "$OUT/gen/base/orxBuild.h"

DEFS="-D__orxHEADLESS__ -D__orxEMBEDDED__ -D__orxSTATIC__ -D_GNU_SOURCE"
INCS="-I$SRC/mayhem/shim -I$OUT/gen -I$SRC/code/include -I$SRC/code -I$E/rpmalloc/rpmalloc -I$E/xxHash -I$LF/include"
LIBS="-L$LF/lib -lliquidfun -lm -lpthread -ldl -lrt"

mapfile -t SOURCES < <(find code/src -name '*.c' ! -path 'code/src/main/android/*' ! -name orxMain.c | LC_ALL=C sort)
SOURCES+=(code/src/plugin/orxPlugin_EmbeddedList.cpp)

# build_lib <name> <cflags...>: compiles the engine into $OUT/<name>/liborx.a
build_lib() {
  local name="$1"; shift
  local flags="$*"
  local dir="$OUT/$name"
  rm -rf "$dir/obj"; mkdir -p "$dir/obj"
  printf '%s\n' "${SOURCES[@]}" | FLAGS="$flags" DEFS="$DEFS" INCS="$INCS" DIR="$dir/obj" \
    xargs -P"$MAYHEM_JOBS" -I{} bash -c '
      src="$1"; obj="$DIR/$(echo "$src" | tr / _).o"
      case "$src" in
        *.cpp) $CXX $FLAGS $DEFS $INCS -w -c "$src" -o "$obj" ;;
        *)     $CC $FLAGS $DEFS $INCS -w -c "$src" -o "$obj" ;;
      esac' _ {}
  rm -f "$dir/liborx.a"
  ar rcs "$dir/liborx.a" "$dir"/obj/*.o
}

# 1) Engine, sanitized + coverage-instrumented for the harnesses
FUZZ_CFLAGS="-O1 $SANITIZER_FLAGS $DEBUG_FLAGS -fsanitize=fuzzer-no-link"
build_lib fuzz "$FUZZ_CFLAGS"

$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c "$SRC/mayhem/lsan_off.cc" -o "$OUT/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$OUT/standalone_main.o"

# 2) Harnesses: libFuzzer binary + standalone reproducer each
mkdir -p "$OUT/bin"
for h in config command text object string; do
  $CC -O1 $SANITIZER_FLAGS $DEBUG_FLAGS -fsanitize=fuzzer-no-link $DEFS $INCS \
      -c "$SRC/mayhem/harnesses/fuzz_$h.c" -o "$OUT/fuzz_$h.o"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$OUT/fuzz_$h.o" "$OUT/lsan_off.o" \
      "$OUT/fuzz/liborx.a" $LIBS -o "$OUT/bin/fuzz_orx_$h"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS "$OUT/fuzz_$h.o" "$OUT/standalone_main.o" "$OUT/lsan_off.o" \
      "$OUT/fuzz/liborx.a" $LIBS -o "$OUT/bin/fuzz_orx_$h-standalone"
done

# 3) Self-test oracle with normal flags (no sanitizers)
build_lib test "-O2 $COVERAGE_FLAGS"
$CC -O2 $COVERAGE_FLAGS $DEFS $INCS -I"$SRC/mayhem/harnesses" -c "$SRC/mayhem/tests/orx_selftest.c" -o "$OUT/orx_selftest.o"
$CXX $COVERAGE_FLAGS "$OUT/orx_selftest.o" "$OUT/test/liborx.a" $LIBS -o "$OUT/bin/orx_selftest"

echo "built: $(ls "$OUT/bin" | tr '\n' ' ')"
