#!/bin/bash
set -eu
cd "$(dirname "$0")/../.."
b=$(mktemp -d)
trap 'rm -rf "$b"' EXIT
cmake -S . -B "$b" -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED=OFF -DBUILD_STATIC=ON \
  -DBUILD_DEMOS=OFF -DMUNK2D_ENABLE_LTO=OFF -DMUNK2D_ENABLE_AVX2_CONTACT_SOLVER=OFF \
  -DMUNK2D_ENABLE_NEON_CONTACT_SOLVER=OFF -DCMAKE_C_COMPILER=cc \
  '-DCMAKE_C_FLAGS=-DCP_USE_DOUBLES=1 -ffp-contract=off' >&2
cmake --build "$b" --target chipmunk_static -j4 >&2
flags=(-O3 -DNDEBUG -DCP_USE_DOUBLES=1 -ffp-contract=off -Wall -Wextra -Werror -Iinclude)
cc "${flags[@]}" benchmarks/worlds/worlds.c "$b/src/libchipmunk.a" -Wl,--wrap=calloc,--wrap=realloc,--wrap=free -lm -pthread -o "$b/worlds"
timeout 120 "$b/worlds" "$@"
