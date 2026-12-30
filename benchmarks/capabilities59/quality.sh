#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
d=$(mktemp -d); trap 'rm -rf "$d"' EXIT
if [[ $1 == release ]]; then
  git -C ../.. archive 47e051689dcd747ad0cc329669d0768767279101 | tar -x -C "$d"
  cmake -S "$d" -B "$d/build" -DBUILD_DEMOS=OFF -DBUILD_SHARED=OFF -DMUNK2D_ENABLE_LTO=OFF -DCMAKE_BUILD_TYPE=Release >/dev/null
  cmake --build "$d/build" -j4 --target chipmunk_static >/dev/null
  cc -O2 -DRELEASE59 -I"$d/include" quality.c "$d/build/src/libchipmunk.a" -lm -pthread -o "$d/run"
else
  cd ../execution58
  SOURCE=../capabilities59/quality.c bash build.sh "$d" scalar
fi
"$d/run"
