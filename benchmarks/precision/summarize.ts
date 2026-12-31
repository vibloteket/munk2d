// SCRIPT_JDOC: Verify reproductions and report unchanged #48/#46 quality limits.
import assert from "node:assert/strict";
const [dir, policyFile] = Bun.argv.slice(2);
const read = (path: string) => Bun.file(`${dir}/${path}`).text();
const policy = await Bun.file(policyFile).json();
const mixLimits = (await Bun.file(new URL("../behavior-envelope-v5.json", import.meta.url)).json()).scenario_invariants.ConstraintMix.max_error_max;
const names = ["slide", "pivot", "groove", "gear", "ratchet", "rotary-limit", "spring", "rotary-spring", "pin", "motor"];
const mix = [];
for (const [size, profile] of [[100,"smoke"],[500,"reference"],[2000,"extended"]] as const) {
  const stock = JSON.parse(await read(`mix/${profile}-stock.json`)).benchmarks[0].benchmark_metrics;
  for (const [steps, iterations, offset, noSleep] of [[1,10,0,0],[1,20,0,0],[1,40,0,0],[2,10,0,0],[4,10,0,0],[1,10,1e6,0],[1,10,1e9,0],[1,10,0,1]]) {
    const rows = (await read(`mix/${size}-${steps}-${iterations}-${offset}-${noSleep}.csv`)).trimEnd().split("\n").slice(1);
    assert.equal(rows.length, 10);
    const failed = rows.flatMap((line,k) => {
      const a = line.split(",").map(Number);
      assert(a.every(Number.isFinite) && a.length === 14 && a[0] === k && a[3] % 10 === k && a[3] < size);
      const [, final, peak, id, finalIdPeak, finalIdPeakFrame, sleepFrame, asleep, bodyAType, contactsA, contactsB, peakImpulse, wakeSleep, wakeAwake] = a;
      if (steps === 1 && iterations === 10 && offset === 0 && noSleep === 0) {
        const s = stock.per_type[k];
        assert.deepEqual([final,peak,peakImpulse,!!wakeSleep,!!wakeAwake],[s.max_error,s.peak_error,s.peak_impulse,stock.wake_body_was_sleeping,stock.wake_body_is_awake]);
      }
      return final <= mixLimits[k] ? [] : [{kind:names[k],final,limit:mixLimits[k],peak,id,finalIdPeak,finalIdPeakFrame,sleepFrame,asleep,bodyAType,contactsA,contactsB}];
    });
    mix.push({size,steps,iterations,offset,noSleep,failed});
  }
}
const friction = [];
function add(row: any, offset: number) {
  const ordinary = ["peak","rest","speed","spin","height"] as const;
  assert(ordinary.every(k => Number.isFinite(row[k]) && row[k] >= 0));
  const failed = ordinary.filter(k => row[k] > policy.scenes.friction8[k]);
  const strict = ordinary.filter(k => row[k] > (k === "height" ? 8 * policy.strict.heightPerRow : policy.strict[k]));
  if (row.escaped || row.slept) assert(failed.includes("peak"));
  friction.push({offset,...row,failed,strict});
}
for (const engine of ["munk","box"]) {
  for (const mode of ["scalar","simd"]) {
    const rows = (await read(`friction/${engine}-${mode}-stock.jsonl`)).trimEnd().split("\n").map(JSON.parse);
    assert.equal(rows.length, engine === "munk" ? 10 : 3);
    for (const row of rows) {
      assert.equal(row.engine, engine);
      assert.equal(row.vector, Number(mode === "simd"));
      assert(row.peak > policy.scenes.friction8.peak);
      add(row, 0);
    }
  }
  for (const offset of [1e3,1e6]) add(JSON.parse(await read(`friction/${engine}-${offset}.json`)),offset);
}
for (const name of ["munk-1x40", "munk-8x10", "box-8"])
  add(JSON.parse(await read(`friction/${name}.json`)), 0);
console.log(JSON.stringify({mix,friction},null,2));
