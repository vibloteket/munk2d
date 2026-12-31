#!/bin/bash
# SCRIPT_JDOC: Verify ordered per-frame body and active contact bytes including Sleep (untimed).
set -euo pipefail
D=$PWD/benchmarks/fresh
cd build/64
for arm in master quad; do (
  cd "$arm"
  gcc -O3 -DNDEBUG -ffp-contract=off -DCP_USE_DOUBLES=1 -Iinclude -Ibenchmarks/apps -DEXACT -DVERIFY "$D/driver.c" b/src/libchipmunk.a -lm -pthread -o exact
); done
for scene in 0 1 2 3 4 5; do
  lanes=32; if [[ $scene == 0 ]]; then lanes=4; fi
  for arm in master quad; do taskset -c 4 "$arm/exact" "$scene" "$lanes" > "$arm/trace"; done
  cmp master/trace quad/trace
  echo "$scene $lanes $(sha256sum < master/trace)"
done
