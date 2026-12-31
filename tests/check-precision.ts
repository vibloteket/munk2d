#!/usr/bin/env bun
// SCRIPT_JDOC: Validate #43 physics windows, controls, and optional short/long agreement.
import assert from 'node:assert/strict';
import policy from './precision-v1.json';

const files = Bun.argv.slice(2);
assert(files.length === 1 || files.length === 2, 'check-precision.ts RUN.csv or SHORT.csv LONG.csv');
const metrics = ['position','velocity','energy','pin','depth','restSpeed','restSpin','restDepth','restPin','travelFraction'];
const windowTicks = policy.hz * policy.durations[0];
type Peak = {value:number, tick:number};
type Peaks = Record<string,Peak>;
const firstWindows:string[] = [];
async function read(path:string, run:number) {
  const lines = (await Bun.file(path).text()).trimEnd().split(/\r?\n/);
  const [protocol,hz,iterations,duration,count] = lines[0].split(',');
  const seconds = Number(duration), modes = Number(count);
  assert.equal(lines[0], `${policy.protocol},${policy.hz},${policy.iterations},${seconds},${modes}`);
  assert(policy.durations.includes(seconds) && [1,3].includes(modes));
  if (files.length === 2) assert.equal(seconds,policy.durations[run]);
  const windows = seconds * policy.hz / windowTicks;
  const results = [], packetRows:string[] = [];
  let line=1, controls=0, failures=0;
  for(let mode=0;mode<modes;mode++) {
    let inMode=0;
    for(const [scene,variants] of Object.entries(policy.cases)) {
      const limits:Record<string,number> = policy.limits[scene as keyof typeof policy.limits];
      const stack = scene==='stack'||scene==='pin';
      const kinetic = scene==='rotor'||scene==='impact';
      for(const [id,[scale,origin,boost]] of variants.entries()) {
        const control=scene==='drift' && id===4;
        const worst:Peaks={};
        let contacts=0, packets=0, firstEnergy=0, endEnergy=0;
        for(let w=1;w<=windows;w++) {
          const raw=lines[line++],where=`${path}:${line}`;
          assert(raw,`missing ${where}`);
          const row=raw.split(',');
          assert.equal(row.length,10+2*metrics.length,where);
          assert.equal(row[1],scene,where);
          assert(row.every((x,j)=>j===1 || (/^\d+(?:\.\d+)?(?:e[+-]?\d+)?$/i.test(x)&&Number.isFinite(+x))),where);
          const n=row.map(Number), end=w*windowTicks;
          assert.deepEqual([n[0],...n.slice(2,7)],[mode,scale,origin,boost,+control,end],where);
          if(w===1) {
            if(run===0) firstWindows.push(raw);
            else assert.equal(raw,firstWindows[mode*21+inMode],`short/long mismatch ${where}`);
          }
          if(mode===1) packetRows.push(raw.slice(2));
          if(mode===2) assert.equal(raw.slice(2),packetRows[inMode*windows+w-1],`packet mismatch ${where}`);
          assert(Number.isSafeInteger(n[7]) && n[7]>=contacts && Number.isSafeInteger(n[8]) &&
                 n[8]>=packets && n[8]-packets<=windowTicks && n[8]-packets<=n[7]-contacts,where);
          if(stack) assert(n[7]>contacts,`no stack contacts ${where}`);
          else if(scene==='impact') assert(n[7]>=8,`impact missing ${where}`);
          else assert.equal(n[7],0,where);
          if(!mode || (!stack && scene!=='impact')) assert.equal(n[8],0,where);
          else assert(n[8]>0,`packet path unused ${where}`);
          contacts=n[7];packets=n[8];endEnergy=n[9];
          if(w===1) firstEnergy=endEnergy;
          if(!kinetic) assert.equal(endEnergy,0,where);
          const current:Peaks={};
          for(const [j,key] of metrics.entries()) {
            const value=n[10+j*2],tick=n[11+j*2];
            if(!(key in limits) && key!=='position') {
              assert(value===0 && tick===0,`unused ${key} ${where}`); continue;
            }
            const rest=key.startsWith('rest') || (stack && key==='position');
            assert(Number.isSafeInteger(tick) && tick>end-(rest?2*policy.hz:windowTicks) && tick<=end,`bad ${key} tick ${where}`);
            if(scene==='impact' && key==='velocity') assert(tick!==60 && tick!==61,where);
            current[key]={value,tick};
            if(!worst[key] || value>worst[key].value) worst[key]=current[key];
          }
          if(kinetic) assert(Math.abs(endEnergy-1)<=current.energy.value+1e-14,`energy mismatch ${where}`);
          if(stack) assert(current.restDepth.value<=current.depth.value,where);
          if(scene==='pin') assert(current.restPin.value<=current.pin.value,where);
          if(scene==='drift') {
            const travel=current.travelFraction, pos=current.position;
            assert(pos.value<=travel.value*.0024*pos.tick/policy.hz+1e-15 &&
                   travel.value*.0024*travel.tick/policy.hz<=pos.value+1e-15,`travel mismatch ${where}`);
            if(control) assert(travel.value===1 && Math.abs(pos.value-.0024*end/policy.hz)<1e-12 && pos.tick===end,`lost negative control ${where}`);
          }
        }
        const exceeded=Object.keys(limits).filter(k=>worst[k].value>limits[k]);
        if(control) {assert.deepEqual(exceeded,['travelFraction']);controls++;}
        else if(exceeded.length) failures++;
        results.push({mode,scene,id,scale,origin,boost,control,contacts,packets,firstEnergy,endEnergy,worst,exceeded});
        inMode++;
      }
    }
    assert.equal(inMode,21);
  }
  assert.equal(controls,modes);assert.equal(line,lines.length,'unexpected trailing rows');
  return {protocol,hz:+hz,iterations:+iterations,seconds,modes,rows:line-1,controls,failures,results};
}
const reports=[];
for(const [run,file] of files.entries()) reports.push(await read(file,run));
if(reports.length===2)assert.equal(reports[0].modes,reports[1].modes);
console.log(JSON.stringify(reports,null,2));
if(reports.some(r=>r.failures)) process.exitCode=1;
