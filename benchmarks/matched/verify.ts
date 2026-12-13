// SCRIPT_JDOC: Validate matched-v1 evidence independently of measured speed.
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {probes,order} from './matrix';
import policy from './v1.json';
const read=(path:string)=>readFileSync(path,'utf8').trimEnd().split('\n');
const metrics=['peak','rest','speed','spin','height'];
const rows={stack:8,pile20:20,many4:10,friction8:8};
export function load(dir:string,p:string,r:number) {
 assert(['host','arm'].includes(p));
 const file=`${dir}/${p}/${r}`, expected=r?order(r):probes;
 const meta=read(file+'.meta');
 assert.equal(meta.filter(l=>l.trim()===`Cpus_allowed_list:\t${p==='arm'?7:4}`).length,p==='arm'?2:1);
 if(p==='arm'){
  const files=read(file+'.device');assert.equal(files.length,8);
  const hashes=read(`${dir}/arm/inputs.sha256`);
  for(const s of files)assert(hashes.includes(s.replace('  ','  build/arm/')));
  assert.deepEqual(read(file+'.transfer'),files.map(s=>s.split('  ')[1]+': OK'));
  if(!r)assert.deepEqual(read(file+'.test'),Array(4).fill('SAT controls passed'));
 }
 const commands=read(file+'.sh');assert.equal(commands.shift(),'set -e');assert.equal(commands.length,expected.length);
 const lines=read(file+'.jsonl');assert.equal(lines.length,expected.length);
 return lines.map((s,i)=>{
  const x=JSON.parse(s),key=expected[i];
  const [mode,engine,scene,...args]=key.split(' ');
  assert.equal(commands[i],`./${mode}/${engine}-${r?'t':'q'} ${scene} ${args.join(' ')}`);
  assert.deepEqual([x.scene,x.engine,x.vector,x.steps,x.iterations,x.stock],[scene,engine,Number(mode==='simd'),...args.map(Number)]);
  assert.equal(x.frames,policy.frames);assert.match(x.hash,/^[0-9a-f]{16}$/);
  const drift=scene==='drift',limits=policy.scenes[scene];assert.equal(x.count,drift?1:limits.bodies);
  function integer(k:string,min=0){assert(Number.isSafeInteger(x[k])&&x[k]>=min,key+' '+k)}
  if(r){
   for(const k of ['init','destroy','wall','cpu','startup','middle','tail','first','p99','worst','rssKiB'])integer(k,1);
   assert(x.first<=x.startup && x.first<=x.worst && x.p99<=x.worst && x.worst<=x.wall);
   assert.equal(x.wall,x.startup+x.middle+x.tail);
   return {key,...x};
  }
  for(const k of ['wide','lanes','scalar','wideFrames','activeFrames','width','escaped','slept','peakTick'])integer(k);
  for(const k of metrics)assert(Number.isFinite(x[k])&&x[k]>=0);
  assert(Number.isFinite(x.travel));assert(x.rest<=x.peak && x.peakTick<=x.frames && (x.peak>0)===(x.peakTick>0));
  assert(x.wide<=x.lanes&&x.wideFrames<=x.activeFrames&&x.activeFrames<=x.frames);
  assert.equal(x.wide>0,!!x.vector&&!drift);assert.equal(x.wideFrames>0,x.wide>0);
  assert.equal(x.activeFrames>0,!drift);assert.equal(x.lanes+x.scalar>0,!drift);
  assert.equal(x.lanes>0,!drift&&(engine==='box'||!!x.vector));
  assert.equal(x.width,!x.lanes?0:engine==='box'&&p==='host'&&x.vector?8:4);
  if(engine==='box')assert.equal(x.scalar,0);
  else {for(const k of ['scalar','lanes','wide'])assert.equal(x[k]%x.iterations,0);if(p==='arm')assert.equal(x.wide%(2*x.iterations),0)}
  if(drift){
   assert(!x.escaped&&!x.slept);const fraction=Math.abs(x.travel/(policy.precision.seconds*policy.precision.speed)-1);
   return {key,...x,fraction,precision:fraction<=policy.precision.maxTravelFraction};
  }
  assert.equal(x.travel,0);
  const reject=(l:any)=>[...['escaped','slept'].filter(k=>x[k]),...metrics.filter(k=>x[k]>l[k])];
  return {key,...x,ordinary:reject(limits),strict:reject({...policy.strict,height:rows[scene]*policy.strict.heightPerRow})};
 });
}
if(import.meta.main)console.log(JSON.stringify(load(process.argv[2],process.argv[3],0),null,2));
