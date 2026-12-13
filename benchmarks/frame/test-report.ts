// SCRIPT_JDOC: Independently reconcile reported costs to raw windows and challenge ingestion on disposable copies.
import assert from 'node:assert/strict';
import {mkdtempSync,readFileSync,writeFileSync,rmSync,mkdirSync,copyFileSync,readdirSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {cases,phases} from './matrix';
const root=process.argv[2];
const tmp=mkdtempSync(join(tmpdir(),'check47-'));
const read=(file:string)=>readFileSync(tmp+'/'+file,'utf8');
const csv=(name:string)=>{
 const [head,...rows]=read('out/'+name+'.csv').trim().split('\n');
 return rows.map(line=>{const values=line.split(',');return Object.fromEntries(head.split(',').map((k,i)=>[k,values[i]]));});
};
function run(){return Bun.spawnSync([process.execPath,import.meta.dir+'/report.ts',tmp,tmp+'/out'],{stdout:'pipe',stderr:'pipe'});}
const near=(x:number,y:number)=>assert(Math.abs(x-y)<0.0000051,`${x} != ${y}`);
const med=(v:number[])=>{assert.equal(v.length,4);return (v.reduce((a,b)=>a+b)-Math.max(...v)-Math.min(...v))/2;};
function change(label:string,file:string,mutate:(s:string)=>string){
 const before=read(file),after=mutate(before);assert.notEqual(before,after);
 writeFileSync(tmp+'/'+file,after);const p=run();writeFileSync(tmp+'/'+file,before);
 assert.equal(p.exitCode,1,label);assert.match(p.stderr.toString(),/AssertionError|SyntaxError/);console.log('Rejected: '+label);
}
const mutate=(fn:(rows:any[])=>void)=>(s:string)=>{const a=s.trim().split('\n').map(l=>JSON.parse(l));fn(a);return a.map(x=>JSON.stringify(x)).join('\n')+'\n';};
try{
 for(const dir of ['frame','samples']){
  mkdirSync(tmp+'/'+dir);for(const file of readdirSync(root+'/'+dir))if(/^(?:[0-4]\.(?:jsonl|sh|meta)|symbols|.*-\d\-\d\.(?:pc|jsonl))$/.test(file))copyFileSync(root+'/'+dir+'/'+file,tmp+'/'+dir+'/'+file);
 }
 const p=run();assert.equal(p.exitCode,0,p.stderr.toString());
 const raw=[1,2,3,4].map(r=>read('frame/'+r+'.jsonl').trim().split('\n').map(l=>JSON.parse(l)));
 const parts=csv('parts'),times=csv('times'),whole=csv('whole'),costs=csv('costs'),symbols=csv('symbols');
 assert.deepEqual([whole.length,times.length,parts.length,costs.length],[18,216,2592,54]);
 for(const c of cases){
  const match=(x:any)=>x.scene===c.scene&&+x.steps===c.steps&&x.backend===(c.vector?'AVX2':'scalar');
  const rows=raw.map(a=>a.filter(x=>x.scene===c.scene&&x.steps===c.steps&&x.vector===c.vector));
  const total=whole.find(match)!;
  for(const field of ['wall','cpu'])near(+total[field+'_us'],med(rows.map(a=>a.reduce((s,x)=>s+(x.mode==='control'?x[field]:0),0)/1000/c.n)));
  for(const [w,name] of ['first','middle','last'].entries()){
   const group=(x:any)=>match(x)&&x.window===name;
   const get=(mode:string)=>rows.map(a=>a.find(x=>x.mode===mode&&x.window===w));
   const b=costs.find(group)!;
   const delta=med(get('on').map((x,i)=>100*x.wall/get('control')[i].wall-100));near(+b.on_control,delta);assert.equal(+b.flag,+(Math.abs(delta)>10));
   for(const t of times.filter(group))near(+t.wall_us,med(get(t.mode).map(x=>x.wall/1000/x.frames)));
   for(const x of parts.filter(group)){
    const pct=get(x.mode).map(y=>x.phase==='residual'?100-phases.reduce((v,k)=>v+y[k]*100/y.wall,0):100*y[x.phase]/y.wall);
    near(+x.pct,med(pct));near(+x.pct_min,Math.min(...pct));near(+x.pct_max,Math.max(...pct));
    assert.equal(+x.priority,+(x.mode==='on'&&w===1&&x.phase!=='residual'&&Math.min(...pct)>=15));
   }
  }
 }
 for(const a of csv('samples')){
  const g=symbols.filter(x=>x.scene===a.scene&&x.backend===a.backend);assert.equal(+a.n,g.reduce((s,x)=>s+Number(x.n),0));
  for(const k of ['geometry','tree','dispatch','iteration','other'])assert.equal(+a[k],g.filter(x=>x.bucket===k).reduce((s,x)=>s+Number(x.n),0));
 }
 console.log('Reconciled 18 whole runs (4 rounds each), 216 window summaries, 54 bias flags, 2592 phase ranges/priorities and 8 sample groups.');
 const f='frame/1.jsonl';
 change('missing window',f,mutate(a=>a.pop()));
 change('malformed row',f,s=>s+'{\n');
 change('wrong affinity','frame/1.meta',s=>s.replace('list:\t4','list:\t3'));
 change('command order','frame/2.sh',s=>s.trim().split('\n').reverse().join('\n')+'\n');
 change('rolling fingerprint','frame/0.jsonl',mutate(a=>a[3].roll='1234567890ffffff'));
 change('timed boundary',f,mutate(a=>a[0].hash='eeeeeeeeeeeeeeee'));
 change('callback state',f,mutate(a=>a.find(x=>x.scene==='CollisionCallbacks').cb[1]++));
 change('invalid memory peak','frame/0.jsonl',mutate(a=>a.find(x=>x.mode==='memory').peak=0));
 change('lost ticks',f,mutate(a=>a.find(x=>x.mode==='off').ticks--));
 change('impossible p99',f,mutate(a=>a[2].p99=a[2].worst+1));
 change('negative residual',f,mutate(a=>{const x=a.find(x=>x.mode==='on');x.query=x.wall;}));
 change('wide work mismatch',f,mutate(a=>a.find(x=>x.wide>0).wide-=8));
 change('candidate count',f,mutate(a=>a.find(x=>x.pass>0).candidates=0));
 change('reference hash across all validation modes','frame/0.jsonl',mutate(a=>a.filter(x=>x.scene==='stack'&&x.window===2).forEach(x=>x.ref='aaaaaaaaaaaaaaaa')));
 change('sample state','samples/pile20-0-6.jsonl',mutate(a=>a[1].hash='ffffffffffffffff'));
 change('non-hex PC','samples/many4-1-3.pc',s=>s+'bad-PC\n');
}finally{rmSync(tmp,{recursive:true,force:true});}
