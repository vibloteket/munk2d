#!/usr/bin/env bash
# SCRIPT_JDOC: Replay the matched-v1 sweep on the pinned 2.4.2 release, without changing historical inputs.
set -euo pipefail
cd "$(dirname "$0")/../../.."
box=$(realpath "${1:?Box2D checkout}")
out=$(realpath -m "${2:?fresh output directory}")
p=${3:?host or arm}; args=()
[[ $(git -C "$box" rev-parse HEAD) == 178495ba35695aefe9c321e569d2277f06db3b90 && -z $(git -C "$box" status --porcelain) ]]
case "$p" in
 host) ;;
 arm) args=(-DCMAKE_TOOLCHAIN_FILE="${NDK:?NDK root}/build/cmake/android.toolchain.cmake" -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-28);;
 *) exit 2;;
esac
mkdir "$out"
git archive 49cbdfbcecb4efd7d2afdba6049011e47476c0c3 | tar -x -C "$out"
cp -a benchmarks/matched "$out/benchmarks/"
cd "$out"
D=benchmarks/matched
for mode in scalar simd; do
  v=OFF; [[ $mode == scalar ]] || v=ON
  dst="build/$p/$mode"
  cmake -S "$D" -B "$dst" -DBOX="$box" -DVECTOR=$v "${args[@]}"
  cmake --build "$dst" -j3 --target munk-q munk-t box-q box-t
  if [[ $p == host ]]; then for exe in "$dst"/*-q; do "$exe" test; done; fi
done
"$D/collect.sh" "$p" 0
d=build/data/$p
bun "$D/verify.ts" build/data "$p" >"$d/quality.json"
sha256sum "$d"/{inputs.sha256,0.*,quality.json} "$D/verify.ts" >"$d/verified.sha256"
for r in 1 2 3 4 5; do "$D/collect.sh" "$p" "$r"; done
