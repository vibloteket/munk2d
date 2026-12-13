// SCRIPT_JDOC: Validate each frame-v1 window against release fingerprints, phase and work invariants.
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {schedule,counts,detail,phases} from './matrix';
const lines=(s:string)=>readFileSync(s,'utf8').trimEnd().split('\n');
const zero='0000000000000000';
const mem='base basePeak baseVolume baseCalls live peak allocs volume'.split(' ');
const select=(x:any,keys:string[])=>keys.map(k=>x[k]);
export const key=(x:any)=>[x.scene,x.steps,x.vector,x.window].join('/');
export function load(dir:string,last=4){
 const all:any[]=[],ref=new Map<string,any>(),work=new Map<string,any>(),extra=new Map<string,any>();
 for(let r=0;r<=last;r++){
  const file=dir+'/'+r,expected=schedule(r);
  assert.deepEqual(lines(file+'.sh'),expected.map(x=>x.command));
  assert.equal(lines(file+'.meta').filter(l=>l==='Cpus_allowed_list:\t4').length,2);
  const data=lines(file+'.jsonl').map(l=>JSON.parse(l));assert.equal(data.length,expected.length*3);
  for(const [i,{c,mode}] of expected.entries()){
   const rows=data.slice(i*3,i*3+3), clocks=['on','detail'].includes(mode), instrumented=clocks||mode==='off';
   for(const [w,x] of rows.entries()){
    const k=key(x),id=`${k} ${mode} r${r}`;
    assert.deepEqual([x.scene,x.steps,x.it,x.size,x.vector,x.window,x.mode,x.round,x.validation,x.frames],
      [c.scene,c.steps,c.it,c.size,c.vector,w,mode,r,+!r,[60,c.n-180,120][w]],id);
    for(const f of [...phases,...counts,...detail,...mem,'seen','asleep','rss','marks','wall','cpu','init','first','p99','worst'])assert(Number.isSafeInteger(x[f])&&x[f]>=0,id+' '+f);
    for(const f of ['hash','roll','ref'])assert.match(x[f],/^[a-f0-9]{16}$/);
    assert(x.hash!==zero && (x.roll===zero)===!!r && (x.ref===zero)===!!c.size,id);
    assert(x.seen>0 && x.asleep<=x.seen && x.rss>0 && x.first>0 && x.cpu>0 && x.p99>0 && Math.max(x.p99,x.first)<=x.worst && x.worst<=x.wall,id);
    assert(x.cb.length===5&&x.cb.every((n:number)=>Number.isSafeInteger(n)&&n>=0));
    if(!r&&mode==='control')ref.set(k,x);
    const fields=['hash','ref','seen','asleep','cb',...(!r?['roll']:[])];
    assert.deepEqual(select(x,fields),select(ref.get(k),fields),id+' state');
    if(!r&&mode==='off')work.set(k,select(x,counts));
    if(instrumented){
     assert.deepEqual(select(x,counts),work.get(k),id+' work');
     assert.equal(x.ticks,c.steps*x.frames,id);assert.equal(x.attempts,x.ticks*c.vector,id);
     assert(x.used+x.small+x.failed===x.attempts&&x.mixed<=x.used&&x.empty<=x.ticks,id);
    }else assert(select(x,counts).every(n=>!n),id);
    if(mode==='detail'){
     if(!r)extra.set(k,select(x,detail));assert.deepEqual(select(x,detail),extra.get(k),id+' detail');
     assert(x.candidates>=x.pass&&x.pass>=x.hit&&x.hit>=x.fresh&&x.lanes>=x.wide,id);
     assert.equal(x.lanes+x.scalar,x.pairs*c.it,id);assert.equal(x.lanes>0,x.used>0,id);
     for(const f of ['lanes','wide','scalar'])assert.equal(x[f]%x.it,0,id);
    }else assert(select(x,detail.concat(['filter','narrow','persist','decide'])).every(n=>!n),id);
    const measured=phases.reduce((v,k)=>v+x[k],0);x.residual=x.wall-measured;
    if(clocks){
     assert(x.marks>=x.ticks*14&&x.residual>=0&&measured>0,id+' time');
     for(const f of ['reset','position','bounds','query','components','expire','prestep','warm','post','unlock'])assert(x[f]>0,id+' '+f);
     assert.equal(x.packet>0,x.used>0,id);assert.equal(x.commit>0,x.used>0,id);assert.equal(x.joints>0,x.edges>0,id);
     if(mode==='detail')assert((x.candidates>0)===(x.filter>0)&&(x.pass>0)===(x.narrow>0),id);
    }else assert(!measured&&!x.marks,id);
    if(mode==='memory'){
     const prev=w?rows[w-1].live:x.base;
     assert(x.base>0&&x.baseCalls>0&&x.basePeak>=x.base&&x.baseVolume>=x.basePeak,id);
     assert(x.peak>=Math.max(prev,x.live)&&x.peak<=prev+x.volume&&x.live>0,id+' ledger');
     if(!x.allocs)assert(x.live<=prev&&!x.volume);
    }else assert(select(x,mem).every(n=>!n),id);
    all.push(x);
   }
   if(!c.size){
    assert.equal(rows[2].ref,c.ref[c.vector],c.scene+' #46');
    if(mode==='detail'){
     const totals=['lanes','wide','scalar'].map(f=>rows.reduce((s,x)=>s+x[f],0));
     assert.deepEqual(totals,c.vector?c.ref.slice(3).map(Number):[0,0,+c.ref[2]],c.scene+' #46 work');
    }
   }
   if(c.scene==='SleepWake')assert.equal(rows[2].asleep,50);
   if(c.scene==='CollisionCallbacks')assert(rows[2].cb.every(n=>n>0));
  }
 }
 return all;
}
if(import.meta.main){
 const n=Number(process.argv[3]??4);assert([0,1,2,3,4].includes(n));
 const rows=load(process.argv[2],n);
 console.log(JSON.stringify({runs:rows.length/3,windows:rows.length,frames:rows.reduce((v,x)=>v+x.frames,0),rounds:n}));
}
