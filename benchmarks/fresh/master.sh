#!/bin/bash
# SCRIPT_JDOC: Build a fresh #64 master-layout tree and run strict diagnostics.
set -euo pipefail
D=$PWD/benchmarks/fresh
cd "build/64/$1"
flags='-g -DCP_USE_DOUBLES=1 -ffp-contract=off -fno-fast-math'
cmake -S . -B b -DBUILD_DEMOS=OFF -DBUILD_SHARED=OFF -DBUILD_STATIC=ON -DBUILD_TESTING=ON -DMUNK2D_ENABLE_LTO=OFF -DMUNK2D_ENABLE_AVX2_CONTACT_SOLVER=OFF -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=gcc -DCMAKE_C_FLAGS="$flags"
cmake --build b -j4
ctest --test-dir b --output-on-failure
cmake --build b --target test_collision_oracle circle_capsule_repro
bash tests/check-collision.sh b/tests checks
for mode in verify plain sampled; do
  extra=()
  [[ $mode != verify ]] || extra=(-DVERIFY)
  [[ $mode != sampled ]] || extra=(-DSAMPLE)
  gcc $flags -std=gnu17 -O3 -DNDEBUG -no-pie -Iinclude -Ibenchmarks/apps "${extra[@]}" "$D/driver.c" b/src/libchipmunk.a -lm -pthread -o "$mode"
done
