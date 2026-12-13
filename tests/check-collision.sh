#!/usr/bin/env bash
# SCRIPT_JDOC: Check #42 negative controls and either strict geometry or the pinned Linux 2.4.1 observations.
set -euo pipefail
bin=${1:-build/tests}
mode=${2:---strict}
if [[ $# -gt 2 || ( $mode != --strict && $mode != --reference ) ]]; then
  echo 'usage: bash tests/check-collision.sh [build/tests [--strict|--reference]]' >&2; exit 2
fi
here=$(cd "$(dirname "$0")" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
oracle=$bin/test_collision_oracle
"$oracle" --minimal
for control in drop-pair drop-contact flip-normal; do
  rc=0
  "$oracle" "--$control" >"$tmp/control" 2>&1 || rc=$?
  cat "$tmp/control"
  test "$rc" = 1
  case $control in
    drop-pair) expected='candidate=0 pre=0 post=0 missing candidate';;
    drop-contact) expected='candidate=1 pre=0 post=0 missing contact';;
    flip-normal) expected='candidate=1 pre=1 post=1 wrong normal';;
  esac
  grep -Fqx "tree/two-disks sample=0 step=0 pair=0:1 gap=-0.5 $expected" "$tmp/control"
done
echo 'Controls: minimal pair passed; all three faults detected at the intended stage.'
a=0; b=0
"$oracle" >"$tmp/oracle" 2>"$tmp/errors" || a=$?
"$bin/circle_capsule_repro" >"$tmp/public" || b=$?
cat "$tmp/oracle" "$tmp/errors" "$tmp/public"
echo "Strict exits: oracle=$a public=$b"
if [[ $mode == --strict ]]; then
  test "$a" = 0 && test "$b" = 0 || exit 1
  echo 'Strict geometry checks passed.'
  exit 0
fi
test "$a" = 1; test "$b" = 1
cmp "$here/collision-oracle-241.csv" "$tmp/oracle"
for index in tree hash; do
  echo "$index/grid sample=36 step=0 pair=0:1 gap=-0.95 candidate=1 pre=1 post=1 wrong normal"
  echo 'normal=(1,0) projected_gap=-1.35'
done >"$tmp/expected"
cmp "$tmp/expected" "$tmp/errors"
# Check the public API fixture independently of the observer; allow signed zero.
LC_ALL=C awk -F, '
 NR==1 {if ($0!="offset,y,order,nx,ny,distance,projected,overlap_after_separation,normal_ok,depth_ok") exit 1; next}
 {i=NR-2; rev=i%2; y=int(i/2)%3; bad=(i<2); d=y?0.949:0.95;
  if(NF!=10 || $1!=(i<6?0.35:0.25) || $2!=(y==0?0:(y==1?0.001:-0.001)) ||
     $3!=(rev?"capsule-first":"circle-first") || $6!=(rev?d:-d) || $7!=-d ||
     $8!=bad || $9!=1-bad || $10!=1-rev) exit 1;
  if(bad ? ($4!=(rev?-1:1) || $5!=0) : ($4^2>1e-20 || $5^2!=1)) exit 1}
 END {if(NR!=13) exit 1}' "$tmp/public"
echo 'Reference reproduced, including known failures. This is NOT a strict geometry pass.'
