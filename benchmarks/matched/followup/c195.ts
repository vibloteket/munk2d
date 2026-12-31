// SCRIPT_JDOC: Confirm a direct three-arm native comparison using qualified #56 external fixtures.
import assert from 'node:assert/strict';
import {join,resolve} from 'node:path';
const dir=resolve(Bun.argv[2]??'.'); // extracted #56 evidence root
const run=join(dir,'build/run');
const read=(f:string)=>Bun.file(join(run,f)).text();
const arms=['U','V','B'];
const scenes=['L','P','F'];
const admission=JSON.parse(await read('admission.json')).external;
const hashes=await read('timing-inputs.sha256');
const cmd=(args:string[])=>{const p=Bun.spawnSync(args,{cwd:dir});assert.equal(p.exitCode,0,p.stderr.toString());return p.stdout.toString().trim();};
const med=(ns:number[])=>{const a=ns.toSorted((x,y)=>x-y);return (a[Math.floor((a.length-1)/2)]+a[Math.floor(a.length/2)])/2;};
const q=new Map<string,any>(), rows=[];
for(const arm of arms){
  const path=`build/run/ext/t${arm}`;
  assert(hashes.split('\n').includes(cmd(['sha256sum',path])));
  for(const s of scenes){
    const grade=admission[s+arm];assert.deepEqual(grade.rejected,[]);
    const [head,count,...raw]=(await read(`q/x${s}${arm}q/log`)).trim().split('\n');
    const [id,scene,steps,it,n,bodies,edits]=head.split(' ');
    assert(id===arm&&scene===s&&+n===768&&raw.length===768);
    const [tag,heap,alloc,lanes,wide,...work]=count.split(' ');
    assert(tag==='q'&&+heap>0&&+wide>0&&+wide<=+lanes);
    q.set(s+arm,{head,args:[s,steps,it],grade,heap:+heap,alloc:+alloc,lanes:+lanes,wide:+wide,work:work.map(Number),states:raw.map(l=>l.split(' ')[0]),bodies:+bodies,edits:+edits});
  }
}
const start=new Date().toISOString();
const cpuStat=()=>cmd(["cat","/sys/fs/cgroup/cpu.stat"]);
const cpuBefore=cpuStat();
// Six rounds: each arm appears twice in each order position.
for(let r=0;r<6;r++)for(const s of (r%2?scenes.toReversed():scenes))for(const a of (([0,1,2].map(i=>arms[(r%3+(r<3?i:3-i))%3])))){
  const c=q.get(s+a), text=cmd(['taskset','-c','4',`./build/run/ext/t${a}`,...c.args]);
  const [head,total,...raw]=text.split('\n'); assert.equal(head,c.head);
  assert.deepEqual(raw.map(l=>l.split(' ')[0]),c.states);
  const [tag,cpu,wall]=total.split(' ');const ns=raw.map(l=>+l.split(' ')[1]);
  assert(tag==='t'&&+cpu>0&&ns.every(n=>Number.isSafeInteger(n)&&n>0)&&ns.reduce((x,y)=>x+y,0)<=+wall);
  rows.push({round:r,scene:s,arm:a,raw:text,wall:+wall,step:ns.reduce((x,y)=>x+y,0),cpu:+cpu,p99:ns.toSorted((x,y)=>x-y)[Math.ceil(.99*768)-1],frames:768});
}
const summary=scenes.flatMap(scene=>arms.map(arm=>{
  const v=rows.filter(x=>x.scene===scene&&x.arm===arm), rate=(n:number)=>n/12000000;
  const c=q.get(scene+arm);
  return {scene,arm,settings:c.args.slice(1).map(Number),bodies:c.bodies,edits:c.edits,wall_ms_s:rate(med(v.map(x=>x.step))),wall_range_ms_s:[rate(Math.min(...v.map(x=>x.step))),rate(Math.max(...v.map(x=>x.step)))],loop_wall_ms_s:rate(med(v.map(x=>x.wall))),loop_cpu_ms_s:rate(med(v.map(x=>x.cpu))),p99_us:med(v.map(x=>x.p99))/1000,peak_heap_bytes:c.heap,allocation_requests:c.alloc,lanes:c.lanes,wide:c.wide,work:c.work,quality:c.grade.metrics};
}));
console.log(JSON.stringify({protocol:'frozen-56-external',start,end:new Date().toISOString(),cpu:4,host:cmd(['lscpu']),cpuBefore,cpuAfter:cpuStat(),hashes,summary,rows},null,2));
