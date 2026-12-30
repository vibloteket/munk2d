#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
d=$(mktemp -d); trap 'rm -rf "$d"' EXIT
for tag in 2.4.1 2.4.2; do
  root=$d/$tag; mkdir "$root"
  git -C ../.. archive "$tag" | tar -x -C "$root"
  sed -i '/if(QueryReject(a,b)) return id;/a\    extern int eligible59; ++eligible59;' "$root/src/cpSpaceStep.c"
  cmake -S "$root" -B "$root/build" -DBUILD_DEMOS=OFF -DBUILD_SHARED=OFF -DMUNK2D_ENABLE_LTO=OFF -DCMAKE_BUILD_TYPE=Release > /dev/null
  cmake --build "$root/build" -j4 --target chipmunk_static > /dev/null
  cc -O2 -I"$root/include" historical.c "$root/build/src/libchipmunk.a" -lm -pthread -o "$d/test"
  echo "$tag $(git rev-parse "$tag^{commit}")"
  "$d/test"
done
