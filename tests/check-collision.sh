#!/usr/bin/env bash
# SCRIPT_JDOC: Capture #42 strict diagnostics and verify all fault controls.
set -euo pipefail
export LC_ALL=C
[[ $# == 2 ]] || { echo 'usage: check-collision.sh BUILD/tests OUTPUT-DIR' >&2; exit 2; }
bin=$1 out=$2
mkdir -p "$out"
run() {
  local name=$1 rc=0; shift
  "$@" >"$out/$name.csv" 2>"$out/$name.stderr" || rc=$?
  printf '%s\n' "$rc" >"$out/$name.exit"
  [[ $rc == 0 || $rc == 1 ]]
}
for control in minimal drop-pair drop-contact spurious-contact invalid-normal; do
  run "$control" "$bin/test_collision_oracle" "--$control"
  case $control in
    minimal) [[ $(cat "$out/$control.exit") == 0 && ! -s "$out/$control.stderr" ]]; continue;;
    drop-pair) prefix='tree/two-disks sample=0 step=0 substep=0 pair=0:1 gap=-0.5'; expected='candidate=0 pre=0 post=0 missing candidate';;
    drop-contact) prefix='tree/two-disks sample=0 step=0 substep=0 pair=0:1 gap=-0.5'; expected='candidate=1 pre=0 post=0 missing contact';;
    invalid-normal) prefix='tree/two-disks sample=0 step=0 substep=0 pair=0:1 gap=-0.5'; expected='candidate=1 pre=1 post=1 invalid manifold';;
    spurious-contact) prefix='tree/issue53-half-turn sample=0 step=0 substep=0 pair=0:1 gap=0.1213203436'; expected='candidate=1 pre=1 post=0 spurious contact';;
  esac
  [[ $(cat "$out/$control.exit") == 1 ]]
  grep -Fqx "$prefix $expected" "$out/$control.stderr"
done
run step "$bin/test_collision_oracle"
run public "$bin/circle_capsule_repro"
