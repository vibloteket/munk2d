#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../../.."
d=$(realpath -m "${1:?output directory}"); base=$(realpath "${2:?prior panel build directory}"); c196=$(realpath "${3:?C196 worktree}")
[[ $(git -C "$c196" rev-parse HEAD) == 72379a379fcf5ed9c3ebcbf0adfbe98f3aa24135 ]]
p=$c196/build/pins/84; here=$PWD/benchmarks/research40/circles
mkdir -p "$d/gen"
cp "$base/gen/"{spaceV84,one196}.h "$d/gen/"
python3 "$here/overlay.py" c196 "$d/gen/one196.h"
cp src/cpSpaceStep.c "$d/master-phase.c"
python3 "$here/overlay.py" master "$d/master-phase.c"
baseflags=(-O3 -std=gnu17 -DNDEBUG -ffp-contract=off -fno-fast-math -Iinclude -Isrc -I"$here" -Wno-unused-variable -Wno-unused-function)
lib=("$base/munk/src/libchipmunk.a" -lm -pthread)
cc "${baseflags[@]}" -DCP_AVX2_CONTACT_SOLVER=1 -c "$d/master-phase.c" -o "$d/master-phase.o"
cc "${baseflags[@]}" -DENGINE=0 "$here/driver.c" "$d/master-phase.o" "${lib[@]}" -o "$d/master-phase"
cc "${baseflags[@]}" -DENGINE=0 "$here/driver.c" "${lib[@]}" -o "$d/master-plain"
proto=(-mavx2 -DPROBE=0 -DOBSERVE=0 -DVECTOR=1 -DBASE=0 -DPACKED=0 -DSLOTS=4096 -DENGINE=196 -DSCOPED192=1 -DC168=1 -DC196=1 -DDETAIL=0
    -iquote "$c196/benchmarks/c196" -iquote "$c196/benchmarks/c193" -iquote "$c196/benchmarks/c192" -iquote "$c196/benchmarks/c168" -iquote "$d/gen" -iquote "$p/build" -iquote "$p/build/T" -iquote "$p/benchmarks/c55" -iquote "$p/benchmarks/c56" -iquote "$c196/benchmarks/c133")
for m in plain phase witness reject reject-witness; do
  flags=(); [[ $m != phase ]] || flags+=(-DFC_PHASE=1)
  [[ $m != *witness ]] || flags+=(-DFC_WITNESS=1)
  [[ $m != reject* ]] || flags+=(-DFC_REJECT=1)
  cc "${baseflags[@]}" "${proto[@]}" "${flags[@]}" "$here/driver.c" "${lib[@]}" -o "$d/c196-$m"
done
