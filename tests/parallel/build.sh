#!/usr/bin/env bash
# SCRIPT_JDOC: Compile isolated #45 release and single-sanitizer native probes.
set -euo pipefail
cd "$(dirname "$0")/../.."
mode=${1:?release, thread, address or undefined}
b=build/$mode
flags='-ffp-contract=off -g -fno-omit-frame-pointer'
link='-no-pie'
case $mode in
  release) opt=-O3;;
  thread|address|undefined) opt=-O1; flags+=" -fsanitize=$mode -fno-sanitize-recover=all -fno-pie";;
  *) exit 2;;
esac
cmake -S . -B "$b" -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS="$flags" -DCMAKE_C_FLAGS_RELEASE="$opt -DNDEBUG" \
  -DCMAKE_EXE_LINKER_FLAGS="$link" -DBUILD_DEMOS=OFF -DBUILD_SHARED=OFF -DBUILD_STATIC=ON -DBUILD_TESTING=ON \
  -DBUILD_BENCHMARKS=ON -DMUNK2D_ENABLE_LTO=OFF
if [[ $mode == release ]]; then cmake --build "$b" -j4; else cmake --build "$b" -j4 --target chipmunk_static; fi
compile() {
  cc -std=gnu99 -Wall -Wextra -Werror $flags "$opt" $link -DNDEBUG -Iinclude "$@" "$b/src/libchipmunk.a" -lm -pthread
}
compile tests/parallel/boundary.c -o "$b/boundary"
if [[ -f tests/parallel/trace.c ]]; then
  compile tests/parallel/trace.c -Wl,--wrap=cpArbiterApplyImpulse -o "$b/trace"
fi
