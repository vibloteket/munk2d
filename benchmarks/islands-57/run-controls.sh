#!/usr/bin/env bash
# SCRIPT_JDOC: Re-run the archived #41–#44 controls against the release base and #57.
set -euo pipefail
if [[ $# != 5 ]]; then
  echo "usage: $0 BASE_SRC BASE_BUILD CAND_SRC CAND_BUILD OUTPUT_DIR" >&2; exit 2
fi
here=$(cd "$(dirname "$0")" && pwd)
base_src=$1 base_build=$2 cand_src=$3 cand_build=$4 out=$5
mkdir -p "$out"
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
tar -xf "$here/control-inputs.tar.gz" -C "$tmp"
c=$tmp/controls
for variant in base cand; do
  if [[ $variant == base ]]; then src=$base_src build=$base_build; else src=$cand_src build=$cand_build; fi
  dest=$out/$variant
  mkdir -p "$dest"
  lib=$build/src/libchipmunk.a
  common=(-O3 -DNDEBUG -ffp-contract=off -I"$src/include")
  "${CC:-cc}" "${common[@]}" -DCP_AVX2_CONTACT_SOLVER=1 -I"$src/src" \
    "$c/43/test_contact_solver_quality.c" "$lib" -lm -pthread -o "$tmp/quality"
  for name in test_collision_oracle circle_capsule_repro; do
    "${CC:-cc}" "${common[@]}" "$c/42/$name.c" "$lib" -lm -pthread -o "$dest/$name"
  done
  "${CC:-cc}" "${common[@]}" "$c/44/decision.c" "$lib" -lm -pthread -o "$tmp/decision"
  "$tmp/quality" --equal-duration > "$dest/quality.csv"
  bun "$c/43/check-quality.ts" "$dest/quality.csv" --reference > "$dest/quality.json"
  "$tmp/quality" --precision-short > "$dest/short.csv"
  "$tmp/quality" --precision-long > "$dest/long.csv"
  bun "$c/43/check-precision.ts" "$dest/short.csv" "$dest/long.csv" > "$dest/precision.json"
  rc=0; bash "$c/42/check-collision.sh" "$dest" --strict > "$dest/collision.txt" 2>&1 || rc=$?
  # This strict oracle still reports the two pre-existing narrow-phase defects.
  test "$rc" = 1
  grep -Fxq 'Controls: minimal pair passed; all three faults detected at the intended stage.' "$dest/collision.txt"
  grep -Fxq 'Strict exits: oracle=1 public=1' "$dest/collision.txt"
  rc=0; "$tmp/decision" > "$dest/decision.txt" || rc=$?
  if [[ $variant == base ]]; then test "$rc" = 1; else test "$rc" = 0; fi
done
for f in quality.csv short.csv long.csv collision.txt; do cmp "$out/base/$f" "$out/cand/$f"; done
if [[ -n ${PYMUNK_DIR:-} ]]; then
  # Optional: compare a Pymunk 7.4.0 checkout already built with the candidate.
  rc=0; PYTHONPATH="$PYMUNK_DIR" "${PYTHON:-python3}" "$c/44/decision.py" > "$out/pymunk.txt" || rc=$?
  test "$rc" = 1
  test "$(grep -c '^FAIL ' "$out/pymunk.txt")" = 4
  test "$(grep -c '^FAIL .* two-point identity edit' "$out/pymunk.txt")" = 2
  test "$(grep -c '^FAIL .* active begin veto lost after copy and pickle' "$out/pymunk.txt")" = 2
fi
echo 'Awake accuracy/precision traces match; collision controls unchanged; native API decision probe passes on candidate.'
