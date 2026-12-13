#!/usr/bin/env bash
# SCRIPT_JDOC: Cross-check middle windows using CPU-time signals, not per-pair timers.
set -euo pipefail
cd "$(dirname "$0")/../.."
D=benchmarks/frame; S=build/samples
sha256sum --quiet -c build/frame/{inputs,validated}.sha256
mkdir "$S"
sed '/uint64_t cpu = CPU()/i\        if(win==1)startSampling();
 /w->cpu = CPU()/a\        if(win==1)stopSampling();' "$D/run.c" >"$S/main.c"
grep -q startSampling "$S/main.c"; grep -q stopSampling "$S/main.c"
cc -D_GNU_SOURCE -DCP_AVX2_CONTACT_SOLVER=1 -O3 -DNDEBUG -ffp-contract=off -std=gnu17 -Wall -Wextra -Werror -no-pie -Iinclude -I"$D" -include "$D/sample.h" "$S/main.c" build/native/src/libchipmunk.a -lm -pthread -o "$S/runner"
nm -Sn "$S/runner" >"$S/symbols"
sha256sum "$S"/{runner,main.c,symbols} "$D"/sample.{sh,h} >"$S/frozen.sha256"
# Six fresh processes for each combination; no changes to timing evidence.
for r in {1..6};do
 while read -r name s i n arg _;do
  case $name in pile20|many4) size=0;; AddPair|Tumbler) size=$arg;; *) continue;; esac
  for v in 0 1;do
   id=$S/$name-$v-$r
   taskset -c 4 "$S/runner" "$name" "$s" "$i" "$n" "$size" "$v" control 0 "$r" >"$id.jsonl" 2>"$id.pc"
   test -s "$id.pc"
  done
 done <"$D/cases.tsv"
done
wc -l "$S"/*.pc|tail -1
