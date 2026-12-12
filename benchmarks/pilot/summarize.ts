#!/usr/bin/env bun
// SCRIPT_JDOC: Verify saved #48 MunkBench pilot data and generate coverage and timing tables.
import assert from 'node:assert/strict';
import {readFileSync, readdirSync, existsSync} from 'node:fs';
const dir=Bun.argv[2]??'build/pilot';
const read=(file:string)=>readFileSync(`${dir}/${file}`,'utf8').trim();
const json=(file:string)=>JSON.parse(read(file));
const profiles=['smoke','reference','extended'], modes=['baseline','avx2'];
const pilots=['FrictionalPyramid','Multifixture','MostlyStaticSingleBody','PivotConstraints','ConstraintMix'];
const batches=[3,2,12,12,3,1,1,2,2,1,1,1,1,1,1];
const med=(v:number[])=>{const s=v.toSorted((a,b)=>a-b);assert(s.length===4);return (s[1]+s[2])/2};
const rows=readdirSync(dir);
assert(existsSync(dir+'/complete')&&existsSync(dir+'/diagnostics.done'));
assert(!rows.some(n=>/\.(tmp|check|meta)$/.test(n)));
for(const [ext,n] of Object.entries({csv:120,json:72,counts:72,envelope:6,full:6})) assert.equal(rows.filter(x=>x.endsWith('.'+ext)).length,n);
const order=read('order.log').split('\n').map(l=>l.split(' ')[1]);
const expected=[];
for(let r=0;r<4;r++)for(let j=0;j<15;j++){
 const i=(j+r*4)%15;
 for(const m of (i+r)%2?modes.toReversed():modes) expected.push(`${profiles[Math.floor(i/5)]}-${pilots[i%5]}-r${r}-${m}.csv`);
}
assert.deepEqual(order,expected);
// Read the release registry independently of the captured data. No timing replays.
const registry=[...readFileSync('benchmarks/munkbench.c','utf8').matchAll(/^\s*\{"(\w+)", (\d+), \d+, (\d+), (\d+), (\d+),/gm)];
const scenes=registry.map(r=>r[1]);
assert.equal(scenes.length,26);
assert.equal(new Set(scenes).size,26);
const coverage=[],timings=[];
let steps=0, measured=0, cpu=0;
for(const [pi,p] of profiles.entries()){
 const checks=modes.map(m=>{
  const out=json(`${p}-${m}.envelope`),full=json(`${p}-${m}.full`);
  assert(out.compared_benchmarks===26 && out.protocol==='munkbench-v5' && out.passed===(out.failures.length===0) && !out.warnings.length);
  const check=Bun.spawnSync([process.execPath,'benchmarks/tools/compare-behavior.ts',
   '--baseline',`${dir}/${p}-baseline.full`,'--candidate',`${dir}/${p}-${m}.full`]);
  assert.equal(check.exitCode,out.passed?0:1);
  assert.deepEqual(JSON.parse(check.stdout.toString()),out);
  assert.equal(full.version,'2.4.1');
  assert.deepEqual(full.benchmarks,scenes.map((s:string)=>json(`${pilots.includes(s)?p:'smoke'}-${s}-${m}.json`).benchmarks[0]));
  return out.failures;
 });
 for(const s of pi?pilots:scenes){
  const counts=modes.map(m=>json(`${p}-${s}-${m}.counts`));
  const docs=modes.map(m=>json(`${p}-${s}-${m}.json`).benchmarks[0]);
  const {size,steps:frames}=docs[0];
  const fixture=registry[scenes.indexOf(s)];
  assert.equal(size,Number(fixture[3+pi]));
  assert.equal(frames,Number(fixture[2]));
  const problems=checks.map(fs=>fs.filter((f:any)=>f.benchmark===s));
  const [b,a]=counts;
  for(const [k,d] of docs.entries()){
   const c=counts[k];
   assert(d.benchmark===s&&d.size===size&&d.steps===frames&&d.simulated_steps===frames);
   assert.deepEqual(d.checkpoints.map((v:any)=>v.step),[0,1,10,50,100,179,180,181].filter(n=>n<frames).concat(frames));
   assert(d.checkpoints.every((v:any)=>v.invalid_values===0));
   const fields='steps active pairs initial newPairs points maxPairs largest components maxSleeping maxJoints jointSteps packetSteps wideSteps wideLanes'.split(' ');
   assert(fields.every(k=>Number.isSafeInteger(c[k])&&c[k]>=0));
   assert(c.wideLanes<=10*c.pairs && c.maxPairs<=c.pairs && c.largest<=d.checkpoints.at(-1).dynamic_bodies);
   assert(c.steps===frames*(s==='AddPair'?4:1) && c.pairs<=c.points && c.points<=2*c.pairs && c.newPairs<=c.pairs-c.initial);
   assert(c.wideSteps<=c.packetSteps&&c.packetSteps<=c.steps&&(c.wideSteps>0)===(c.wideLanes>0));
   assert(k||!c.packetSteps); steps+=c.steps;
  }
  const last=docs[0].checkpoints.at(-1);
  coverage.push({profile:p,scene:s,size,frames,body:last.bodies,dynamic:last.dynamic_bodies,shapes:last.shapes,baseline:b,avx2:a,failures:problems});
  if(!pilots.includes(s))continue;
  const batch=batches[5*pi+pilots.indexOf(s)];
  const samples=modes.map(m=>[0,1,2,3].map(r=>{
   const lines=read(`${p}-${s}-r${r}-${m}.csv`).split('\n');
   assert(lines.length===2&&lines[0]==='version,benchmark,size,sample,batch,init_time,run_time');
   const v=lines[1].split(',');assert.equal(v.length,7);assert.equal(v.slice(0,5).join(','),`2.4.1,${s},${size},1,${batch}`);
   assert(v.slice(5).every(value=>/^\d+\.\d{9}$/.test(value)));
   const init=+v[5],run=+v[6];assert(Number.isFinite(init+run)&&init>=0&&run>0);
   measured+=batch*frames;cpu+=run+init;
   return {initUs:1e6*init/batch,frameUs:1e6*run/batch/frames};
  }));
  const paired=samples[0].map((x,r)=>100*(samples[1][r].frameUs/x.frameUs-1));
  const frame=samples.map(v=>med(v.map(x=>x.frameUs))),init=samples.map(v=>med(v.map(x=>x.initUs)));
  const compatible=!problems.flat().length;
  const identicalWork=['pairs','points','jointSteps','active','newPairs'].every(k=>a[k]===b[k]);
  const signal=Math.abs(med(paired))>=3&&(paired.every(x=>x<0)||paired.every(x=>x>0));
  const status=!compatible?'outside v5':!a.wideSteps?'no wide work':!identicalWork?'work differs':!signal?'unresolved':med(paired)<0?'faster (pilot)':'slower (pilot)';
  timings.push({profile:p,scene:s,size,batch,frame,init,paired,delta:med(paired),status,wide:a.wideSteps,steps:a.steps,wideShare:a.pairs?100*a.wideLanes/(10*a.pairs):null});
 }
}
assert(coverage.length===36 && timings.length===15);
console.log(JSON.stringify({steps,measured,cpu,coverage,timings},null,2));
