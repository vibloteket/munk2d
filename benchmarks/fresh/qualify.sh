#!/bin/bash
# SCRIPT_JDOC: Recheck #41–43, allocation, fallback and exact replay before timing.
set -euo pipefail
D=$PWD/benchmarks/fresh
cd build/64
diff -r master/checks quad/checks
for arm in master quad; do (
 cd "$arm"
 exe=b/tests/chipmunk_contact_solver_quality_tests
 "$exe" --equal-duration > quality.csv
 bun tests/check-quality.ts quality.csv --reference > quality.json
 for mode in short long; do "$exe" --precision-$mode > "$mode.csv"; done
 bun tests/check-precision.ts short.csv long.csv > precision.json
 gcc -O3 -DNDEBUG -ffp-contract=off -DCP_USE_DOUBLES=1 -Iinclude -Isrc "$D/fallback.c" b/src/libchipmunk.a -lm -o fallback
 ./fallback
 gcc -O3 -DNDEBUG -ffp-contract=off -DCP_USE_DOUBLES=1 -Iinclude -Ibenchmarks/apps -DHEAP -DVERIFY "$D/driver.c" b/src/libchipmunk.a -Wl,--wrap=malloc,--wrap=calloc,--wrap=realloc,--wrap=free -lm -pthread -o heap
); done
for f in quality.csv short.csv long.csv; do cmp master/$f quad/$f; done
