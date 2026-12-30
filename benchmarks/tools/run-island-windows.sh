#!/usr/bin/env bash
# SCRIPT_JDOC: Compile and run the #57 awake/settled/disturbance matrix against two prebuilt release libraries.
set -euo pipefail
if [[ $# != 5 ]]; then
  echo "usage: $0 BASE_SRC BASE_BUILD CAND_SRC CAND_BUILD OUTPUT_DIR" >&2; exit 2
fi
here=$(cd "$(dirname "$0")" && pwd)
base_src=$1 base_build=$2 cand_src=$3 cand_build=$4 out=$5
mkdir -p "$out"
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
for variant in base cand; do
  if [[ $variant == base ]]; then src=$base_src build=$base_build; else src=$cand_src build=$cand_build; fi
  "${CC:-cc}" -std=gnu99 -O3 -DNDEBUG -ffp-contract=off -I"$src/include" "$here/island-windows.c" "$build/src/libchipmunk.a" -lm -pthread -o "$tmp/$variant"
done
printf '%s\n' "$(uname -sm)" "$("${CC:-cc}" --version | head -1)" "$(grep -m1 'model name' /proc/cpuinfo)" "cpu=${ISLAND_CPU:-2}" > "$out/host.txt"
for rep in 1 2 3 4 5; do
  for entry in tiny:1 stacks:24 mechanisms:24 sparse:256; do
    IFS=: read -r scene groups <<<"$entry"
    for mode in 0 1 2; do
      order=(base cand); if ((rep%2==0)); then order=(cand base); fi
      for variant in "${order[@]}"; do
        taskset -c "${ISLAND_CPU:-2}" "$tmp/$variant" "$scene" "$groups" "$mode" 600 0 > "$out/$variant-$scene-$mode-$rep.csv"
      done
    done
  done
done
for scene in stacks mechanisms; do
  for origin in 0 1000000000; do
    for rep in a b; do
      taskset -c "${ISLAND_CPU:-2}" "$tmp/cand" "$scene" 4 1 36000 "$origin" > "$out/precision-$scene-$origin-$rep.csv"
    done
  done
done
for scene in stacks mechanisms; do
  for origin in 0 1000000000; do
    for window in settled wake+step; do
      file="precision-$scene-$origin"
      diff -u <(awk -F, -v w="$window" '$5==w{print $13,$14,$15,$16,$17,$18}' "$out/$file-a.csv") \
        <(awk -F, -v w="$window" '$5==w{print $13,$14,$15,$16,$17,$18}' "$out/$file-b.csv")
    done
  done
done
# Stable numerical outcomes are required across trials and across the two
# builds in the always-awake controls. Exclude all timings and RSS.
trace(){ awk -F, 'NR>1{print $5,$13,$14,$15,$16,$17,$18}' "$1"; }
for scene in tiny stacks mechanisms sparse; do
  for mode in 0 1 2; do
    for variant in base cand; do
      for trial in 2 3 4 5; do
        diff -u <(trace "$out/$variant-$scene-$mode-1.csv") <(trace "$out/$variant-$scene-$mode-$trial.csv")
      done
    done
    if [[ $mode != 1 ]]; then
      diff -u <(trace "$out/base-$scene-$mode-1.csv") <(trace "$out/cand-$scene-$mode-1.csv")
    fi
  done
done
