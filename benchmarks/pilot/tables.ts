#!/usr/bin/env bun
// SCRIPT_JDOC: Render measured coverage and size tables from the verified #48 summary.
import assert from 'node:assert/strict';
const {coverage,timings}=await Bun.file(Bun.argv[2]??'build/summary.json').json();
const fmt=(x:number)=>x.toFixed(2);
const pct=(x:number)=>x.toFixed(1);
const row=(values:unknown[])=>console.log('| '+values.join(' | ')+' |');
console.log(`# MunkBench v5 — measured coverage and size tables

## All 26 smoke scenarios

B/D/S = final bodies enumerated by the space / dynamic bodies / shapes (the embedded static body is not enumerated). Pairs/active = summed active shape-pair contacts divided by summed awake dynamic bodies, not candidate pairs or graph degree. New % = observed shape pairs absent at the previous physics step divided by pair observations after the first step; includes reactivation. Peak component = largest connected set of awake dynamic bodies via active contacts or joints, including singletons. Static and kinematic endpoints do not join sets. J/Sleep = peak active constraints / peak sleeping bodies. These are baseline observations; Wide is AVX2 steps with at least one multi-lane packet / all physics steps. AddPair uses four physics steps per frame, the others one. See README for callbacks, queries and limitations.

| Scenario | Size | B/D/S | Pairs/active | New % | Peak component | J/Sleep | Wide |
|---|---:|---:|---:|---:|---:|---:|---:|`);
for(const c of coverage.filter((x:any)=>x.profile==='smoke')){
 const b=c.baseline;
 row([c.scene,c.size,[c.body,c.dynamic,c.shapes].join('/'),fmt(b.pairs/b.active),b.pairs>b.initial?pct(100*b.newPairs/(b.pairs-b.initial)):'—',b.largest,`${b.maxJoints}/${b.maxSleeping}`,`${c.avx2.wideSteps}/${b.steps}`]);
}
console.log(`
## Timing pilot

B/A = baseline / AVX2 request. CPU µs per outer frame and per world construction, independent medians. Delta = median paired (A/B − 1) × 100 for frame time, with observed min and max. Wide % counts manifold-iterations in packets with 2–4 lanes divided by ten times active manifold observations in the AVX2 run. It is not SIMD time or hardware utilization. A dash means no contacts. Status is per cell, not a pass for the entire profile.

| Scenario | Profile (size) | Frame µs B/A | Setup µs B/A | Delta % [min, max] | Wide steps | Wide % | Interpretation |
|---|---|---:|---:|---:|---:|---:|---|`);
for(const s of [...new Set(timings.map((t:any)=>t.scene))])for(const t of timings.filter((v:any)=>v.scene===s)){
 assert(t.paired.length===4);
 row([t.scene,`${t.profile} (${t.size})`,t.frame.map(fmt).join('/'),t.init.map(fmt).join('/'),`${pct(t.delta)} [${pct(Math.min(...t.paired))}, ${pct(Math.max(...t.paired))}]`,`${t.wide}/${t.steps}`,t.wideShare==null?'—':+t.wideShare.toPrecision(4),t.status]);
}
console.log(`
## Work behind the timing pairs

Counts are summed over the run, except final bodies and shapes and peak dynamic component. B/A as above. Failures are counts of individual v5 violations for this scenario only: baseline vs itself / AVX2 vs baseline. The baseline self-check can fail absolute rules.

| Scenario | Size | B/D/S baseline | Pairs B/A | Points B/A | New B/A | Peak component B/A | Failures B/A |
|---|---:|---:|---:|---:|---:|---:|---:|`);
for(const t of timings){
 const c=coverage.find((v:any)=>v.scene===t.scene&&v.profile===t.profile);
 row([c.scene,c.size,[c.body,c.dynamic,c.shapes].join('/'),...['pairs','points','newPairs','largest'].map(k=>`${c.baseline[k]}/${c.avx2[k]}`),c.failures.map((f:any)=>f.length).join('/')]);
}
