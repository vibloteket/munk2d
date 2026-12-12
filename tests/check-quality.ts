#!/usr/bin/env bun
// SCRIPT_JDOC: Validate equal-duration physics probes and report both quality levels.
import assert from 'node:assert/strict';
import policy from './quality-v1.json';

const [file, option] = Bun.argv.slice(2);
assert(file && (!option || option === '--reference'), 'check-quality.ts RAW.csv [--reference]');
const lines = (await Bun.file(file).text()).trimEnd().split(/\r?\n/);
let cursor = 0;
const header = lines[cursor++];
assert([`${policy.protocol},1`, `${policy.protocol},3`].includes(header), 'invalid or missing protocol');
const modes = Number(header.split(',')[1]);
const fields = ['depth','tailDepth','reported','tailReported','tailSpeed','tailSpin','pin','tailPin',
                'frictionExcess','position','velocity','energy','momentum'];
const names = ['stack_offset_0e+00', 'joint_stack_offset_0e+00', 'friction_slide',
               'impact_mass_1e+00_boost_0e+00_e1.0','impact_mass_1e+06_boost_0e+00_e1.0',
               'impact_mass_1e+00_boost_0e+00_e0.5'];
const special = ['stack_offset_1e+09','impact_mass_1e+00_boost_1e+08_e1.0','impact_mass_1e+00_boost_1e+05_e1.0'];
const exact: string[] = [];
const summary = [];
let checkpoints = 0;
function numeric(values: string[], n: number) {
  assert(values.length === n && values.every(v => v.trim() && Number.isFinite(+v) && +v >= 0), `invalid data, line ${cursor}`);
  return values.map(Number);
}
for (const [steps,iterations] of policy.configs) {
  for (let mode=0; mode<modes; mode++) {
    let index = 0;
    function read(tag:string, id:number) {
      const line = lines[cursor++];
      const prefix = `${tag},${mode},${steps},${iterations},${id},`;
      assert(line?.startsWith(prefix), `expected ${prefix} at line ${cursor}`);
      const payload = line.slice(prefix.length);
      if (mode === 1) exact[index] = payload;
      if (mode === 2) assert.equal(payload,exact[index],`same-schedule mismatch at line ${cursor}`);
      index++;
      return payload.split(',');
    }
    const failures: {id:number, level:string, metric:string, value:number, limit:number}[] = [];
    const worst: Record<string,Record<string,number>> = {};
    for (let id=0; id<21; id++) {
      const name = id < 18 ? names[id%6] : special[id-18];
      const kind = name.startsWith('joint') ? 'pin' : name.startsWith('stack') ? 'stack' : name.startsWith('impact') ? 'impact' : 'slide';
      const frames = kind === 'impact' ? 90 : kind === 'slide' ? 300 : 900;
      let peaks = [0,0,0];
      for (let frame=30; frame<=frames; frame+=30) {
        const [tick,...next] = numeric(read('checkpoint',id),4);
        assert(tick === frame && next.every((x,j)=>x>=peaks[j]),`bad checkpoint at line ${cursor}`);
        peaks = next;
        checkpoints++;
      }
      const [label,...raw] = read('probe',id);
      const [scale,count,contacts,used,invalid,...values] = numeric(raw,5+fields.length);
      assert(label===name && scale===[0.01,1,100,1][Math.floor(id/6)] && count===frames*steps,`fixture mismatch at line ${cursor}`);
      assert(invalid===0 && contacts>0 && Number.isInteger(contacts),`invalid or unexercised fixture at line ${cursor}`);
      assert(Number.isInteger(used) && used<=count && (mode===0 ? used===0 : used>0),`unexpected packet use at line ${cursor}`);
      const metrics = Object.fromEntries(fields.map((f,i)=>[f,values[i]]));
      assert.deepEqual(peaks,[metrics.depth,metrics.pin,metrics.reported]);
      assert(metrics.tailDepth<=metrics.depth && metrics.tailReported<=metrics.reported && metrics.tailPin<=metrics.pin+1e-12);
      const maximum = worst[kind] ??= {};
      for (const level of ['ordinary','strict'] as const) {
        const limits = {...policy[level][kind],frictionExcess:policy.frictionExcess};
        for (const [metric,limit] of Object.entries(limits)) {
          const value = metrics[metric];
          assert(Number.isFinite(value));
          maximum[metric]=Math.max(maximum[metric]??0,value);
          if (value>limit) failures.push({id,level,metric,value,limit});
        }
      }
    }
    const passes = (level:string)=>!failures.some(f=>f.level===level);
    const config = `${steps}x${iterations}`;
    const ordinary = passes('ordinary'), strict = passes('strict');
    if(option==='--reference') {
      if(config==='1x10') assert(ordinary,`ordinary control failed in mode ${mode}`);
      if(config==='4x10') assert(strict,`strict control failed in mode ${mode}`);
      if(config==='1x1') assert(failures.some(f=>f.id===6 && f.level==='ordinary' && f.metric==='position'), 'negative control did not detect collapsed unit stack');
    }
    summary.push({config,mode,ordinary,strict,worst,failures});
  }
}
assert.equal(cursor,lines.length,'unexpected trailing records');
console.log(JSON.stringify({protocol:policy.protocol,modes,checkpoints,probes:summary.length*21,summary},null,2));
