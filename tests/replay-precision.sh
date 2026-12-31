#!/usr/bin/env bash
# SCRIPT_JDOC: Rebuild #43 and verify the long/short precision probes and historical #41 replay.
set -euo pipefail
export LC_ALL=C CC=${CC:-gcc}
[[ $# == 1 ]] || { echo 'usage: bash tests/replay-precision.sh NEW-OUTPUT-DIR' >&2; exit 2; }
mkdir "$1"; out=$(realpath "$1"); cd "$(dirname "$0")/.."
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
{ "$CC" --version | head -1; cmake --version | head -1; bun --version; uname -sm; } >"$out/environment.txt"
for mode in default no-avx2; do
  enable=ON; [[ $mode == default ]] || enable=OFF
  build="$tmp/$mode"; dest="$out/$mode"; mkdir "$dest"
  cmake -S . -B "$build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS='-DCP_USE_DOUBLES=1 -ffp-contract=off -fno-fast-math' \
    -DBUILD_DEMOS=OFF -DBUILD_SHARED=OFF -DBUILD_STATIC=ON -DBUILD_TESTING=ON -DBUILD_BENCHMARKS=ON \
    -DMUNK2D_ENABLE_LTO=OFF -DMUNK2D_ENABLE_AVX2_CONTACT_SOLVER="$enable" >"$tmp/log" 2>&1 || { cat "$tmp/log"; exit 2; }
  cmake --build "$build" -j6 >>"$tmp/log" 2>&1 || { cat "$tmp/log"; exit 2; }
  ctest --test-dir "$build" --output-on-failure | tee "$tmp/ctest" | sed -nE 's/^([0-9]+% tests passed, [0-9]+ tests failed out of [0-9]+).*/\1/p' >"$dest/ctest.txt"
  exe="$build/tests/chipmunk_contact_solver_quality_tests"
  for trial in short long; do "$exe" "--precision-$trial" >"$dest/$trial.csv"; done
  bun tests/check-precision.ts "$dest/short.csv" "$dest/long.csv" >"$dest/summary.json"
  if [[ $mode == default ]]; then
    bun tests/test-precision-checker.ts "$dest/short.csv" "$dest/long.csv" >"$dest/checker.txt"
    "$exe" --equal-duration >"$tmp/quality.csv"
    bun tests/check-quality.ts "$tmp/quality.csv" --reference >"$tmp/quality.json"
    git show 869efd888a6d09bc11c8790e9a6672c6aef59eed:tests/quality-v1-evidence.tar.gz | tar xOzf - ./quality.csv | cmp - "$tmp/quality.csv"
    sha256sum "$tmp/quality.csv" | cut -d' ' -f1 >"$dest/quality-v1.sha256"
  fi
done
for trial in short long; do
  grep '^0,' "$out/default/$trial.csv" | cmp - <(grep '^0,' "$out/no-avx2/$trial.csv")
done
