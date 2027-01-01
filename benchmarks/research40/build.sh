#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
out=$(realpath -m "${1:?output directory}"); c69=$(realpath "${2:?C69 worktree}"); c196=$(realpath "${3:?C196 worktree}")
[[ $(git rev-parse HEAD:benchmarks/munkbench.c) == $(git rev-parse 58a90929:benchmarks/munkbench.c) ]]
[[ $(git -C "$c69" rev-parse HEAD) == ee7713173371ee2032907070a7e76a4c146bad90 ]]
[[ $(git -C "$c196" rev-parse HEAD) == 72379a379fcf5ed9c3ebcbf0adfbe98f3aa24135 ]]
mkdir -p "$out"
cmake -S . -B "$out/munk" -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS='-march=x86-64 -mtune=generic -ffp-contract=off' -DBUILD_DEMOS=OFF -DBUILD_SHARED=OFF -DBUILD_STATIC=ON -DBUILD_TESTING=OFF -DBUILD_BENCHMARKS=OFF -DMUNK2D_ENABLE_LTO=OFF
cmake --build "$out/munk" -j4 --target chipmunk_static
p=$c196/build/pins/84
(cd "$c196"; sha256sum --quiet -c benchmarks/c119/pins.sha256; (cd "$p"; sha256sum --quiet -c "$c196/benchmarks/c192/parent.sha256"); python3 benchmarks/c192/generate.py "$p/build" "$out/gen"; python3 benchmarks/c193/gen.py "$out/gen"; python3 benchmarks/c196/gen.py "$out/gen")
base=(-O3 -std=gnu17 -DNDEBUG -ffp-contract=off -fno-fast-math -Iinclude -Isrc -Wall -Wextra -Werror -Wno-switch -Wno-unused-parameter -Wno-unused-variable -Wno-unused-function)
proto=(-mavx2 -DPROBE=0 -DOBSERVE=0 -DVECTOR=1 -DBASE=0 -DPACKED=0)
lib=("$out/munk/src/libchipmunk.a" -lm -pthread)
cc "${base[@]}" -DENGINE=0 benchmarks/research40/runner.c "${lib[@]}" -o "$out/master"
cc "${base[@]}" "${proto[@]}" -DSLOTS=4096 -DENGINE=69 -iquote "$c69/build" -iquote "$c69/build/T" -iquote "$c69/benchmarks/c55" -iquote "$c69/benchmarks/c56" -iquote "$c69/benchmarks/c59" benchmarks/research40/runner.c "${lib[@]}" -o "$out/c69"
cc "${base[@]}" "${proto[@]}" -DSLOTS=4096 -DENGINE=196 -DSCOPED192=1 -DC168=1 -DC196=1 -DDETAIL=0 \
   -iquote "$c196/benchmarks/c196" -iquote "$c196/benchmarks/c193" -iquote "$c196/benchmarks/c192" -iquote "$c196/benchmarks/c168" -iquote "$out/gen" -iquote "$p/build" -iquote "$p/build/T" -iquote "$p/benchmarks/c55" -iquote "$p/benchmarks/c56" -iquote "$c196/benchmarks/c133" \
   benchmarks/research40/runner.c "${lib[@]}" -o "$out/c196"
