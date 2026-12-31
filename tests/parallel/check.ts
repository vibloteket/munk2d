#!/usr/bin/env bun
// SCRIPT_JDOC: Validate #45 saved traces and report the first divergent tick in each comparison.
import assert from 'node:assert/strict';
import {readFileSync, readdirSync} from 'node:fs';
import {createHash} from 'node:crypto';
const [root, policy, pin = '47e05168'] = Bun.argv.slice(2);
assert(root && ['--strict','--reference'].includes(policy),'check.ts EVIDENCE --strict|--reference [47e05168|e35863e6]');
const stockCounts: Record<string, number> = {'47e05168':28, e35863e6:32};
assert(Object.hasOwn(stockCounts,pin),'unexpected matrix pin');
const text=(name:string)=>readFileSync(`${root}/${name}`,'utf8').trimEnd();
const header='tick,requested,actual,arbiters,joints,asleep,caller,helper,lanes,wide,body,contact,joint,friction,depth,speed,spin,height';
const labels=header.split(',');
const steps={tiny:32,edge50:32,edge51:32,chain:240,churn:240,sleep:240,stack:3600};
const modes=['scalar','packet','avx2','h1','h2','switch'];
const budgets={depth:.03,tailDepth:.007,tailSpeed:.025,tailSpin:.01,height:.05};
const violations:string[]=[];
const reports=[];
const compareResults=[];
function trace(build:string,key:string,scene:string,mode:string,count:number){
  const lines=text(`${build}/${key}.csv`).split('\n');
  assert.equal(lines.shift(),header,key);assert.equal(lines.length,count,key);
  const packet=mode==='avx2'||mode==='packet';
  const iterations=scene.startsWith('edge')?9:10;
  const summary={build,key,scene,mode,count,firstHelper:0,helperSteps:0,helperCalls:0,callerCalls:0,packetSteps:0,wideSteps:0,wideLanes:0,fallback:0,empty:0,friction:0,depth:0,tailDepth:0,tailSpeed:0,tailSpin:0,height:0};
  const rows=lines.map((line,i)=>{
    const row=line.split(','), tick=i+1, at=`${build}/${key}:${tick}`;
    assert.equal(row.length,18,at);
    for(let j=0;j<18;j++){
      const x=row[j];
      if(j<10)assert(/^\d+$/.test(x)&&Number.isSafeInteger(+x),at);
      else if(j<13)assert(/^[a-f0-9]{16}$/.test(x),at);
      else assert(/^\d+(?:\.\d+)?(?:e[+-]?\d+)?$/.test(x)&&Number.isFinite(+x),at);
    }
    const [t,requested,actual,a,joints,sleep,caller,helper,lanes,wide,,,,friction,depth,speed,spin,height]=row.map(Number);
    const req=mode==='switch'?[1,2,4,1][Math.floor(4*i/count)]:mode==='h2'?2:1;
    assert(t===tick&&requested===req&&actual===Math.min(2,req),at);
    assert.equal(joints,scene==='chain'?63:0,at);
    assert.equal(sleep,scene==='sleep'&&tick%60>=10&&tick%60<40?32:0,at);
    const fixed:Record<string,number>={tiny:3,edge50:50,edge51:51,chain:64,sleep:64-sleep};
    if(scene in fixed)assert.equal(a,fixed[scene],at);
    if(scene==='churn')assert(a>0&&a<=64,at);
    const split=actual===2&&a+joints>50;
    const each=a*(split?Math.ceil(iterations/2):iterations);
    assert.equal(helper,split?each:0,at);
    assert.equal(caller+lanes,each,at);
    assert.equal(lanes,packet&&a>=4?each:0,at);
    assert(wide<=lanes&&wide%iterations===0,at);
    if(helper){summary.firstHelper ||= tick;summary.helperSteps++;}
    summary.helperCalls+=helper;summary.callerCalls+=caller;
    summary.packetSteps+=+(lanes>0);summary.wideSteps+=+(wide>0);summary.wideLanes+=wide;
    summary.fallback+=+(packet&&a>0&&!lanes);summary.empty+=+(a===0);
    summary.friction=Math.max(summary.friction,friction);
    if(scene==='stack'){
      summary.depth=Math.max(summary.depth,depth);
      if(tick>3120){
        summary.tailDepth=Math.max(summary.tailDepth,depth);
        summary.tailSpeed=Math.max(summary.tailSpeed,speed);
        summary.tailSpin=Math.max(summary.tailSpin,spin);
      }
      if(tick===count) summary.height=height;
    }else assert(depth===0&&height===0,at);
    return row;
  });
  if(packet&&scene!=='tiny') assert(summary.wideSteps>0,key);
  if(['switch','h2'].includes(mode)&&!['tiny','edge50'].includes(scene))assert(summary.helperSteps>0,key);
  if(summary.friction>1e-6)violations.push(`${build}/${key} friction`);
  if(scene==='stack')for(const [metric,limit] of Object.entries(budgets)){
    if(summary[metric as keyof typeof budgets]>limit)violations.push(`${build}/${key} ${metric}`);
  }
  reports.push(summary);
  return {rows,summary};
}
type Run=ReturnType<typeof trace>;
function compare(kind:string,ref:Run,run:Run,physicsOnly=false){
  const {build,key,scene,mode,firstHelper}=run.summary;
  const requiredUntil=firstHelper?firstHelper-1:run.rows.length;
  let first=0,fields:string[]=[],differingTicks=0;
  for(let i=0;i<run.rows.length;i++){
    const x=ref.rows[i],y=run.rows[i];
    const changed=x.map((v,j)=>v!==y[j]&&(!physicsOnly||![1,2,6,7,8,9].includes(j))?labels[j]:'').filter(Boolean);
    if(changed.length){differingTicks++;if(!first){first=i+1;fields=changed;}}
  }
  if(first&&first<=requiredUntil)violations.push(`${build}/${key} ${kind} tick ${first} ${fields.join(',')}`);
  compareResults.push({build,kind,scene,mode,ref:ref.summary.key,key,requiredUntil,first,fields,differingTicks});
}
for(const build of ['release','address','undefined']){
  const reps=build==='release'?3:1;
  const manifest=text(`${build}/status.csv`).split('\n');
  const names=readdirSync(`${root}/${build}`).sort();
  const expected=['inputs.sha256','status.csv'];
  const hashes=text(`${build}/inputs.sha256`).split('\n');
  const sources=['protocol.md','build.sh','boundary.c','trace.c','collect.sh'];
  assert.equal(hashes.length,7);
  for(const [i,name] of sources.entries()){
    const digest=createHash('sha256').update(readFileSync(`${import.meta.dir}/${name}`)).digest('hex');
    assert.equal(hashes[i],`${digest}  tests/parallel/${name}`);
  }
  for(const [i,file] of ['trace','boundary'].entries())assert(new RegExp(`^[a-f0-9]{64}  build/${build}/${file}$`).test(hashes[5+i]));
  for(const seed of [45,1949]){
    const base=new Map<string,Run>();
    for(let rep=1;rep<=reps;rep++)for(const [scene,n] of Object.entries(steps)){
      const cell=new Map<string,Run>();
      for(const mode of modes){
        const key=`${scene}-${mode}-${seed}-${rep}`;
        assert.equal(manifest.shift(),`${key},0`);expected.push(`${key}.csv`);
        const run=trace(build,key,scene,mode,n);cell.set(mode,run);
        const id=`${scene}-${mode}`;
        if(rep===1)base.set(id,run);else compare('repeat',base.get(id)!,run);
      }
      compare('ordered',cell.get('packet')!,cell.get('avx2')!);
      compare('serial',cell.get('scalar')!,cell.get('h1')!);
      for(const mode of ['h2','switch'])compare('vs-h1',cell.get('h1')!,cell.get(mode)!,true);
      if(scene==='tiny')compare('fallback',cell.get('scalar')!,cell.get('avx2')!);
    }
  }
  assert.equal(manifest.length,0);assert.deepEqual(names,expected.sort());
}
let race=false;
for(const tool of ['thread','address','undefined'])for(const [n,p] of [[50,2],[51,1],[51,2]]){
  const log=text(`${tool}-${n}-${p}.log`),prefix=`bodies=${n} threads=${p}\n`;
  if(tool==='thread'&&n===51&&p===2&&log.includes('WARNING: ThreadSanitizer: data race')){
    assert(log.startsWith(prefix)&&log.endsWith('exit=66')&&log.includes('SUMMARY: ThreadSanitizer: data race'));
    for(const frame of ['WorkerThreadLoop','RunWorkers','cpArbiterApplyImpulse','cpHastySpaceStep','main thread'])assert(log.includes(frame),frame);
    race=true;
  }else assert.equal(log,prefix+'completed\nexit=0');
}
assert(text('ctest.log').split('\n').includes(`100% tests passed, 0 tests failed out of ${stockCounts[pin]}`));
const totals={runs:reports.length,ticks:reports.reduce((a,r)=>a+r.count,0),race,violations};
console.log(JSON.stringify({totals,reports,comparisons:compareResults},null,2));
if(violations.length||race!==(policy==='--reference'))process.exitCode=1;
