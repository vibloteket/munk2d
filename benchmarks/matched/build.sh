#!/usr/bin/env bash
# SCRIPT_JDOC: Compile matched-v1 static linked probes and timing binaries.
set -euo pipefail
cd "$(dirname "$0")/../.."
box=$(realpath "${1:?path to pinned Box2D checkout}")
[[ $(git -C "$box" rev-parse HEAD) == 178495ba35695aefe9c321e569d2277f06db3b90 && -z $(git -C "$box" status --porcelain) ]]
git diff --exit-code 47e051689dcd747ad0cc329669d0768767279101 -- src include CMakeLists.txt
platform=${2:-host}; args=()
case $platform in
 host) ;;
 arm) args=(-DCMAKE_TOOLCHAIN_FILE="${NDK:?NDK root}/build/cmake/android.toolchain.cmake" -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-28);;
 *) exit 2;;
esac
for mode in scalar simd; do
 b=build/$platform/$mode
 v=OFF; if [[ $mode == simd ]];then v=ON;fi
 cmake -S benchmarks/matched -B "$b" -DBOX="$box" -DVECTOR=$v "${args[@]}"
 cmake --build "$b" -j4 --target box-q box-t munk-q munk-t
done
