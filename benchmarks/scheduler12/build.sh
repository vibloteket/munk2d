#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
repo=$(git -C "$here" rev-parse --show-toplevel)
out=$(realpath -m "${1:?output directory}"); mode=${2:?opt/witness/asan/ubsan/tsan/noavx/stock}
mkdir -p "$out/src"
git -C "$repo" archive bc4d2ff8031586e2252248f8eb8bb463fa2af1b0 | tar -xf - -C "$out/src"
flags=(-march=x86-64 -mtune=generic -ffp-contract=off -pthread)
avx=ON
case "$mode" in
opt|stock) ;;
witness) flags+=(-DS12_WITNESS) ;;
asan|ubsan|tsan)
    declare -A kind=([asan]=address [ubsan]=undefined [tsan]=thread)
    flags+=(-DS12_WITNESS -g -fno-omit-frame-pointer -fno-pie -fsanitize="${kind[$mode]}") ;;
noavx) avx=OFF; flags+=(-DS12_WITNESS -DS12_NOAVX) ;;
*) exit 2;;
esac
if [[ $mode == stock ]]; then flags+=(-DS12_STOCK); else bun "$here/overlay.ts" "$out/src"; fi
cmake -S "$out/src" -B "$out/build" -DCMAKE_BUILD_TYPE=Release -DBUILD_DEMOS=OFF -DBUILD_BENCHMARKS=OFF -DBUILD_TESTING=OFF \
  -DBUILD_SHARED=OFF -DBUILD_STATIC=ON -DMUNK2D_ENABLE_LTO=OFF -DMUNK2D_ENABLE_AVX2_CONTACT_SOLVER="$avx" -DCMAKE_EXE_LINKER_FLAGS=-no-pie -DCMAKE_C_FLAGS="${flags[*]}"
cmake --build "$out/build" --target chipmunk_static -j "${JOBS:-4}"
cc -std=gnu11 -Wall -Wextra -Werror -O3 "${flags[@]}" -no-pie -DCP_AVX2_CONTACT_SOLVER="$([[ $avx == ON ]] && echo 1 || echo 0)" \
  -I"$out/src/include" -I"$out/src/src" "$here/run.c" "$out/build/src/libchipmunk.a" -lm -o "$out/run"
