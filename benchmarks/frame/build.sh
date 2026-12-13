#!/usr/bin/env bash
# SCRIPT_JDOC: Compile stock, instrumented and allocation census frame runners on Linux x86-64.
set -euo pipefail
cd "$(dirname "$0")/../.."
D=benchmarks/frame; B=build/frame
[[ ! -e $B/inputs.sha256 ]]
git diff --exit-code 47e051689dcd747ad0cc329669d0768767279101 -- src include CMakeLists.txt benchmarks/munkbench.c
cmake -S . -B build/native -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS=-ffp-contract=off -DBUILD_DEMOS=OFF -DBUILD_SHARED=OFF -DBUILD_STATIC=ON -DBUILD_TESTING=ON -DBUILD_BENCHMARKS=ON -DMUNK2D_ENABLE_LTO=OFF
cmake --build build/native -j4
mkdir -p $B; bun $D/instrument.ts $B
flags=(-O3 -DNDEBUG -ffp-contract=off -Iinclude -Isrc -I$D -DCP_AVX2_CONTACT_SOLVER=1)
for src in cpSpaceStep cpContactSolver; do cc -std=gnu99 "${flags[@]}" -c "$B/$src.c" -o "$B/$src.c.o";done
lib=build/native/src/libchipmunk.a
cp "$lib" $B/phase.a
ar rcs $B/phase.a $B/{cpSpaceStep,cpContactSolver}.c.o
for src in cpSpaceStep cpContactSolver; do [[ $(ar t $B/phase.a |grep -cxF "$src.c.o") == 1 ]];done
compile(){ cc -std=gnu17 -Wall -Wextra -Werror "${flags[@]}" $D/run.c "$@" -lm -pthread; }
compile "$lib" -o $B/control
compile $B/phase.a -o $B/profile
compile -DCENSUS -Wl,--wrap=malloc,--wrap=calloc,--wrap=realloc,--wrap=free "$lib" -o $B/memory
