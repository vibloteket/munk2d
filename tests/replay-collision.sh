#!/usr/bin/env bash
# SCRIPT_JDOC: Rebuild pinned #42 engine sources and record diagnostics without modifying the source trees.
set -euo pipefail
export LC_ALL=C CC=${CC:-gcc}
[[ $# == 1 ]] || { echo 'usage: bash tests/replay-collision.sh NEW-OUTPUT-DIR' >&2; exit 2; }
mkdir "$1"
out=$(realpath "$1"); here=$(cd "$(dirname "$0")" && pwd)
cd "$here/.."
{ "$CC" --version | head -1; cmake --version | head -1; uname -sm; } >"$out/environment.txt"
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
for role in 241 242 master; do
  case $role in
    241) rev=47e051689dcd747ad0cc329669d0768767279101;;
    242) rev=49cbdfbcecb4efd7d2afdba6049011e47476c0c3;;
    master) rev=270fea49fbbd6ef614a921722c3b829e2516645e;;
  esac
  mkdir "$tmp/$role" "$out/$role"
  git archive "$rev" | tar -xf - -C "$tmp/$role"
  echo "$rev" >"$out/$role/revision.txt"
  for build in release $(if [[ $role == master ]]; then echo sanitizer; fi); do
    root="$tmp/$role"; dest="$out/$role/$build"; mkdir "$dest"
    flags='-DCP_USE_DOUBLES=1 -ffp-contract=off -fno-fast-math'
    link=''; kind=Release
    if [[ $build == sanitizer ]]; then
      kind=Debug
      flags+=' -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all -fno-pie'
      link='-no-pie -fsanitize=address,undefined'
    fi
    BUILD="$root/$build"
    cmake -S "$root" -B "$BUILD" -DBUILD_DEMOS=OFF -DBUILD_SHARED=OFF -DBUILD_STATIC=ON \
      -DBUILD_TESTING=ON -DBUILD_BENCHMARKS=ON -DMUNK2D_ENABLE_LTO=OFF -DCMAKE_BUILD_TYPE="$kind" \
      -DCMAKE_C_FLAGS="$flags" -DCMAKE_EXE_LINKER_FLAGS="$link" >"$tmp/log" 2>&1 || { cat "$tmp/log"; exit 2; }
    cmake --build "$BUILD" -j6 >>"$tmp/log" 2>&1 || { cat "$tmp/log"; exit 2; }
    if [[ $build == release ]]; then
      ctest --test-dir "$BUILD" --output-on-failure | tee "$tmp/ctest" | sed -nE 's/^([0-9]+% tests passed, [0-9]+ tests failed out of [0-9]+).*/\1/p' >"$dest/ctest.txt"
    fi
    mkdir "$BUILD/oracle"; read -ra ccflags <<<"$flags"; read -ra linker <<<"$link"
    for unit in test_collision_oracle circle_capsule_repro; do
      # Match private structure layout to the actual static library flags.
      defs=$(sed -n 's/^C_DEFINES = \(.*\)$/\1/p' "$BUILD/src/CMakeFiles/chipmunk_static.dir/flags.make")
      read -ra definitions <<<"$defs"
      extra=(-O3 -DNDEBUG); [[ $build != sanitizer ]] || extra=(-O1)
      "$CC" -std=gnu17 -Wall -Wextra -Werror "${ccflags[@]}" "${extra[@]}" "${definitions[@]}" -I"$root/include" \
        "$here/$unit.c" "$BUILD/src/libchipmunk.a" "${linker[@]}" -lm -pthread -o "$BUILD/oracle/$unit"
    done
    ASAN_OPTIONS=detect_leaks=1 bash "$here/check-collision.sh" "$BUILD/oracle" "$dest"
    # Debug library prints a banner to stdout during its first space construction.
    if [[ $build == sanitizer ]]; then
      sed -i '/^Initializing cpSpace /d; /^Compile with -DNDEBUG /d' "$dest"/*.csv
    fi
    grep -Eq '^tree,[0-9]+,' "$dest/step.csv"
    grep -Eq '^hash,[0-9]+,' "$dest/step.csv"
    if grep -Ei 'Sanitizer|runtime error:' "$dest"/*.stderr; then exit 2; fi
  done
done
mkdir "$out/experimental"
rev=52a996f61b301c70ef090397b9381de41a0b6b24
printf '%s\n' "$rev" >"$out/experimental/revision.txt"
if git cat-file -e "$rev:benchmarks/core/core.h" 2>/dev/null; then
  git show "$rev:benchmarks/core/core.h" >"$tmp/core.h"
  printf '%s  %s\n' 816872a642f5eb1c079d19e1d350dc420d526c8072464aa443fb0b0ff47afb3c "$tmp/core.h" | sha256sum --status -c -
  "$CC" -std=gnu17 -O2 -Wall -Wextra -Werror -ffp-contract=off -I"$tmp" "$here/collision-oracle-experimental.c" -lm -o "$tmp/c1"
  "$tmp/c1" >"$out/experimental/result.txt"
else
  echo 'Pinned local research object unavailable; adapter not run.' >"$out/experimental/result.txt"
fi
