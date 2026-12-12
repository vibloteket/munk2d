#!/bin/bash
set -euo pipefail
out=${1:-build/pilot}
mkdir -p "$out"
stock=build/benchmarks/munkbench
probe=build/probe
cpu=${CPU:-4}
files=($stock $probe benchmarks/{munkbench.c,behavior-envelope-v5.json,tools/compare-behavior.ts,pilot/{collect.sh,probe.c,build.sh,protocol.md}})
if [[ ! -s $out/frozen.sha256 ]]; then
 sha256sum "${files[@]}" > "$out/frozen.sha256"
 { date -u; echo "cpu=$cpu"; cat /sys/fs/cgroup/cpu.max; lscpu|grep 'Model name'; cc --version|head -1; bun --version; uptime; } >"$out/host.txt"
fi
sha256sum -c "$out/frozen.sha256"
profiles=(smoke reference extended)
pilots=(FrictionalPyramid Multifixture MostlyStaticSingleBody PivotConstraints ConstraintMix)
# Per profile: a stock batch of independent worlds, same on both sides.
batches=(3 2 12 12 3  1 1 2 2 1  1 1 1 1 1)
mapfile -t all < <(sed -n '/^static Benchmark benchmarks\[\] = {/,/^};/s/^[[:space:]]*{"\([^"]*\)".*/\1/p' benchmarks/munkbench.c)
[[ ${#all[@]} == 26 ]]
for p in "${profiles[@]}"; do
 scenes=("${pilots[@]}"); if [[ $p == smoke ]]; then scenes=("${all[@]}"); fi
 for s in "${scenes[@]}"; do
  for m in baseline avx2; do
   stem="$out/$p-$s-$m"
   if [[ -s $stem.json && -s $stem.counts ]]; then continue; fi
   args=(--summary-json --checkpoints 0,1,10,50,100,179,180,181,final --profile "$p" -b "$s")
   taskset -c "$cpu" "$stock" --contact-solver "$m" "${args[@]}" >"$stem.tmp"
   PILOT_SOLVER=$m taskset -c "$cpu" "$probe" "${args[@]}" >"$stem.check" 2>"$stem.meta"
   cmp "$stem.tmp" "$stem.check"; jq -e '.steps>0' "$stem.meta" >/dev/null
   jq -e '.benchmarks[0]|.steps==.simulated_steps and all(.checkpoints[];.invalid_values==0)' "$stem.tmp" >/dev/null
   mv "$stem.meta" "$stem.counts"; mv "$stem.tmp" "$stem.json"; rm "$stem.check"
  done
 done
 for m in baseline avx2; do
  list=(); for s in "${all[@]}"; do f="$out/$p-$s-$m.json"; [[ -s $f ]] || f="$out/smoke-$s-$m.json"; list+=("$f"); done
  jq -s '{version:.[0].version,benchmarks:map(.benchmarks[0])}' "${list[@]}" >"$out/$p-$m.full"
 done
 for m in baseline avx2; do
  result="$out/$p-$m.envelope"
  bun benchmarks/tools/compare-behavior.ts --baseline "$out/$p-baseline.full" --candidate "$out/$p-$m.full" >"$result" || jq -e '.passed==false and (.failures|length)>0' "$result" >/dev/null
  jq -c '[.protocol,.passed,.compared_benchmarks,(.failures|length)]' "$result"
 done
done
touch "$out/diagnostics.done"
for r in 0 1 2 3; do
 for j in {0..14}; do
  i=$(((j+r*4)%15)); p=${profiles[i/5]}; s=${pilots[i%5]}; batch=${batches[i]}
  modes=(baseline avx2); if (((r+i)%2)); then modes=(avx2 baseline); fi
  for m in "${modes[@]}"; do
   f="$out/$p-$s-r$r-$m.csv"; [[ ! -s $f ]] || continue
   printf '%s %s\n' "$(date -u +%FT%T.%NZ)" "${f##*/}" >>"$out/order.log"
   taskset -c "$cpu" "$stock" --profile "$p" -b "$s" --contact-solver "$m" --samples 1 --warmup 1 --batch "$batch" >"$f.tmp"
   test "$(wc -l <"$f.tmp")" = 2; mv "$f.tmp" "$f"
  done
 done
 echo "round $r finished"
done
sha256sum -c "$out/frozen.sha256"; date -u; uptime; touch "$out/complete"
