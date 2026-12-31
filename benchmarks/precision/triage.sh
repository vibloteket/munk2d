#!/usr/bin/env bash
# SCRIPT_JDOC: Reproduce #48/#46 failures and run untimed one-factor checks; no timing or protocol changes.
set -euo pipefail
export LC_ALL=C CC=${CC:-gcc}
[[ $# == 2 ]] || { echo 'usage: bash benchmarks/precision/triage.sh BOX2D-CHECKOUT NEW-OUTPUT-DIR' >&2; exit 2; }
box=$(realpath "$1"); mkdir "$2"; out=$(realpath "$2")
here=$(cd "$(dirname "$0")" && pwd); cd "$here/../.."
release1=47e051689dcd747ad0cc329669d0768767279101
release2=49cbdfbcecb4efd7d2afdba6049011e47476c0c3
pilot=32c19f7b6a456f821b3583a2b7ec7c89fbca0f1b
matched=924748c02ef7edd3dee7dd353de28a7c81c765f6
boxrev=178495ba35695aefe9c321e569d2277f06db3b90
[[ $(git -C "$box" rev-parse HEAD) == "$boxrev" && -z $(git -C "$box" status --porcelain --untracked-files=all) ]]
printf '%s\n' "$release1" "$release2" "$pilot" "$matched" "$boxrev" >"$out/pins.txt"
{ "$CC" --version | head -1; cmake --version | head -1; uname -sm; } >"$out/environment.txt"
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
for role in 241 242; do
  rev=$release1; [[ $role != 242 ]] || rev=$release2
  mkdir "$tmp/$role"; git archive "$rev" | tar -xf - -C "$tmp/$role"
done
root="$tmp/241"
mkdir -p "$root/benchmarks/precision"; cp "$here/constraint-mix.c" "$root/benchmarks/precision/constraint-mix.c"
cmake -S "$root" -B "$root/build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS='-DCP_USE_DOUBLES=1 -ffp-contract=off' \
  -DBUILD_DEMOS=OFF -DBUILD_SHARED=OFF -DBUILD_STATIC=ON -DBUILD_TESTING=OFF -DBUILD_BENCHMARKS=ON -DMUNK2D_ENABLE_LTO=OFF >"$tmp/log" 2>&1 || { cat "$tmp/log"; exit 2; }
cmake --build "$root/build" -j6 --target munkbench >>"$tmp/log" 2>&1 || { cat "$tmp/log"; exit 2; }
"$CC" -O3 -std=gnu99 -ffp-contract=off -Wall -Wextra -Werror -Wno-unused-parameter -Wno-switch -I"$root/include" \
  "$root/benchmarks/precision/constraint-mix.c" "$root/build/src/libchipmunk.a" -lm -pthread -o "$tmp/mix"
mkdir "$out/mix" "$out/friction"
for profile in smoke reference extended; do
  "$root/build/benchmarks/munkbench" --contact-solver baseline --summary-json --checkpoints 0,1,10,50,100,179,180,181,final --profile "$profile" -b ConstraintMix >"$out/mix/$profile-stock.json"
  git show "$pilot:benchmarks/pilot/evidence.tar.gz" | tar xOzf - "pilot/$profile-ConstraintMix-baseline.json" >"$tmp/mix-old"
  # Whole stock summaries, not rounded scalars.
  cmp "$tmp/mix-old" "$out/mix/$profile-stock.json"
done
for size in 100 500 2000; do
  while read -r passes it offset awake; do
    "$tmp/mix" "$size" "$passes" "$it" "$offset" "$awake" >"$out/mix/$size-$passes-$it-$offset-$awake.csv"
  done <<'CELLS'
1 10 0 0
1 20 0 0
1 40 0 0
2 10 0 0
4 10 0 0
1 10 1000000 0
1 10 1000000000 0
1 10 0 1
CELLS
done
root="$tmp/242"; dir="$root/benchmarks/matched"
mkdir "$dir"; git archive "$matched" benchmarks/matched/{CMakeLists.txt,matched.c,v1.json} | tar -xf - -C "$root"
mv "$dir/matched.c" "$dir/original.c"; bun "$here/offset-friction.ts" "$dir/original.c" "$dir/matched.c"
git show "$matched:benchmarks/matched/followup/evidence.tar.gz" | tar xOzf - ./242/data/host/0.jsonl >"$tmp/friction-old"
for mode in scalar simd; do
  vector=OFF; [[ $mode == scalar ]] || vector=ON
  build="$root/$mode"
  cmake -S "$dir" -B "$build" -DBOX="$box" -DVECTOR="$vector" >"$tmp/log" 2>&1 || { cat "$tmp/log"; exit 2; }
  cmake --build "$build" -j6 --target munk-q box-q >>"$tmp/log" 2>&1 || { cat "$tmp/log"; exit 2; }
  for engine in munk box; do
    "$build/$engine-q" test
    vectorFlag=0; [[ $mode == scalar ]] || vectorFlag=1
    old="$out/friction/$engine-$mode-stock.jsonl"
    jq -c --arg engine "$engine" --argjson vector "$vectorFlag" 'select(.scene=="friction8" and .engine==$engine and .vector==$vector)' "$tmp/friction-old" >"$old"
    while read -r steps iterations stock; do
      ISSUE43_OFFSET=0 "$build/$engine-q" friction8 "$steps" "$iterations" "$stock"
    done < <(jq -r '[.steps,.iterations,.stock]|@tsv' "$old") >"$tmp/new"
    jq -c . "$tmp/new" | cmp - "$old"
    if [[ $mode == scalar ]]; then
      if [[ $engine == munk ]]; then it=10; else it=0; fi
      for passes in 1 4; do
        ISSUE43_WITNESS=1 "$build/$engine-q" friction8 "$passes" "$it" 0 >/dev/null 2>"$out/friction/$engine-$passes-witness.txt"
      done
      if [[ $engine == munk ]]; then
        ISSUE43_WITNESS=1 "$build/munk-q" friction8 1 40 0 >"$out/friction/munk-1x40.json" 2>"$out/friction/munk-1x40-witness.txt"
        ISSUE43_WITNESS=1 "$build/munk-q" friction8 8 10 0 >"$out/friction/munk-8x10.json" 2>"$out/friction/munk-8x10-witness.txt"
      else
        ISSUE43_WITNESS=1 "$build/box-q" friction8 8 0 0 >"$out/friction/box-8.json" 2>"$out/friction/box-8-witness.txt"
      fi
      for offset in 1000 1000000; do
        if [[ $engine == munk ]]; then args=(1 10 0); else args=(1 0 0); fi
        ISSUE43_OFFSET="$offset" "$build/$engine-q" friction8 "${args[@]}" >"$out/friction/$engine-$offset.json"
      done
    fi
  done
done
bun "$here/summarize.ts" "$out" "$root/benchmarks/matched/v1.json" >"$out/triage.json"
