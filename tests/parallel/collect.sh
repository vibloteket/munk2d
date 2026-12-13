#!/usr/bin/env bash
# SCRIPT_JDOC: Collect #45 traces once per build. Keep failures and timeouts in the manifest.
set -euo pipefail
cd "$(dirname "$0")/../.."
mode=${1:?release|address|undefined|thread}
b=build/$mode
out=build/evidence/$mode
case $mode in
  release) reps=3;;
  address|undefined|thread) reps=1;;
  *) exit 2;;
esac
test -x "$b/trace"
mkdir "$out"
sha256sum tests/parallel/{protocol.md,build.sh,boundary.c,trace.c,collect.sh} "$b"/{trace,boundary} >"$out/inputs.sha256"
export TSAN_OPTIONS=halt_on_error=1:exitcode=66 ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1
for seed in 45 1949; do
  for rep in $(seq 1 $reps); do
    for scene in tiny edge50 edge51 chain churn sleep stack; do
      for backend in scalar packet avx2 h1 h2 switch; do
        key=$scene-$backend-$seed-$rep
        rc=0
        timeout 40 "$b/trace" "$scene" "$backend" "$seed" >"$out/$key.csv" 2>"$out/$key.err" || rc=$?
        if [[ ! -s $out/$key.err ]]; then rm "$out/$key.err"; fi
        printf '%s,%s\n' "$key" "$rc" >>"$out/status.csv"
      done
    done
  done
done
cut -d, -f2 "$out/status.csv" | sort | uniq -c
