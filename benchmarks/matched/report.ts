// SCRIPT_JDOC: Recheck matched-v1 data and rank only qualifying cells. No simulations.
import assert from 'node:assert/strict';
import {readFileSync,writeFileSync,mkdirSync} from 'node:fs';
import {createHash} from 'node:crypto';
import {load} from './verify';
import policy from './v1.json';
import {cells} from './matrix';
const read=(f:string)=>readFileSync(f,'utf8');
function frozen(dir:string,p:string){
 const d=`${dir}/${p}`;
 for(const name of ['inputs','verified']){
  const lines=read(`${d}/${name}.sha256`).trimEnd().split('\n');
  assert.equal(lines.length,name==='inputs'?15:p==='arm'?9:6);
  for(const line of lines){
   const [digest,path]=line.split('  ');
   assert.match(digest,/^[0-9a-f]{64}$/);
   if(path.startsWith(`build/${p}/`))continue; // executable identities, not distributed
   const file=path.startsWith('benchmarks/matched/')?`${import.meta.dir}/${path.split('/').pop()}`:`${d}/${path.split('/').pop()}`;
   assert.equal(createHash('sha256').update(readFileSync(file)).digest('hex'),digest,path);
  }
 }
}
const timeFields=['wall','cpu','init','destroy','first','p99','worst','startup','middle','tail','rssKiB'];
const units=['ms/s','ms/s','us','us','us','us','us','us/frame','us/frame','us/frame','KiB'];
const scale=[policy.frames/policy.hz*1e6,policy.frames/policy.hz*1e6,1e3,1e3,1e3,1e3,1e3,60e3,720e3,120e3,1];
const med=(v:number[])=>v.toSorted((a,b)=>a-b)[Math.floor(v.length/2)];
const fmt=(n:number)=>n.toFixed(3);
const setting=(x:any)=>x.engine==='munk'?`${x.steps}×${x.iterations}${x.stock?' default':''}`:`${x.steps} sub`;
const describe=(x:any)=>!x?'—':`${setting(x)}: ${fmt(x.wall)} [${fmt(x.min)}, ${fmt(x.max)}]`;
export function analyze(dir:string,p:string){
 const probes=load(dir,p,0);
 assert.deepEqual(probes,JSON.parse(read(`${dir}/${p}/quality.json`)));
 frozen(dir,p);
 const rounds=Array.from({length:policy.rounds},(_,i)=>new Map(load(dir,p,i+1).map(x=>[x.key,x])));
 const rows=probes.filter(x=>x.scene!=='drift').map(q=>{
  const runs=rounds.map(r=>r.get(q.key));
  for(const t of runs)assert.equal(t.hash,q.hash,`state ${p} ${q.key}`);
  const walls=runs.map(t=>t.wall/scale[0]);
  const times=Object.fromEntries(timeFields.map((k,i)=>[k,med(runs.map(t=>t[k]))/scale[i]]));
  return {...q,...times,min:Math.min(...walls),max:Math.max(...walls),walls};
 });
 assert.deepEqual(rows.map(x=>x.key),cells);
 const winners=[];
 for(const grade of ['ordinary','strict'])for(const scene of Object.keys(policy.scenes))for(const vector of [0,1]){
  const eligible=rows.filter(x=>x.scene===scene&&x.vector===vector&&!x[grade].length).sort((a,b)=>a.wall-b.wall);
  const [m,b]=['munk','box'].map(e=>eligible.find(x=>x.engine===e));
  const ratio=m&&b?m.wall/b.wall:null;
  const pairs=ratio?m.walls.map((t,i)=>t/b.walls[i]):[];
  winners.push({grade,scene,vector,m,b,ratio,pairs});
 }
 return {p,rows,winners,drift:probes.filter(x=>x.scene==='drift')};
}
if(import.meta.main){
 const [dir,out]=process.argv.slice(2);mkdirSync(out,{recursive:true});
 const fields=['key','ordinary','strict','peak','peakTick','rest','speed','spin','height','escaped','slept','width','wideFrames','activeFrames','wide','lanes','scalar','hash','min','max',...timeFields];
 const csv=[['platform',...fields.slice(0,-timeFields.length),...timeFields.map((k,i)=>k+'_'+units[i])].join(',')];
 const md=['# Matched-v1 results','', 'Fastest qualifying **median wall ms per simulated second** [min, max], five rounds. Ratio = Munk / Box medians; paired range uses the same selected settings in each round. A dash means no qualifier, not zero time. All single-caller. See `cells.csv` for every rejection and observed error.'];
 for(const p of ['host','arm']){
  const {rows,winners,drift}=analyze(dir,p);
  const passes=(g:string)=>rows.filter(x=>!x[g].length).length;
  md.push('',`## ${p==='host'?'Intel i5-12400T':'Galaxy S22'}`,'',`${rows.length} cells, ${passes('ordinary')} ordinary and ${passes('strict')} strict passes; ${rows.length*policy.rounds} final-state matches.`, '', '| Gate | Scene | Mode | Munk2D | Box2D | Ratio | Paired range |','|---|---|---|---|---|---:|---|');
  for(const w of winners){const {grade,scene,vector,m,b,ratio,pairs}=w;
   md.push(`| ${grade} | ${scene} | ${vector?'SIMD':'scalar'} | ${describe(m)} | ${describe(b)} | ${ratio?ratio.toFixed(2)+'×':'—'} | ${pairs.length?Math.min(...pairs).toFixed(2)+'–'+Math.max(...pairs).toFixed(2):'—'} |`);
  }
  md.push('','### Errors at selected settings','','Depth, height and speed normalized by side. Speed and spin are maxima over the last 120 frames. CPU in ms per simulated second, p99 in µs/frame.','','|Gate|Mode|Engine / scene / setting|Peak|Rest|Speed|Spin|Height|CPU|p99|','|---|---|---|---:|---:|---:|---:|---:|---:|---:|');
  for(const w of winners)for(const x of [w.m,w.b])if(x)md.push(`|${w.grade}|${x.vector?'SIMD':'scalar'}|${x.engine} / ${x.scene} / ${setting(x)}|${['peak','rest','speed','spin','height'].map(k=>x[k].toPrecision(5)).join('|')}|${fmt(x.cpu)}|${fmt(x.p99)}|`);
  for(const x of rows)csv.push([p,...fields.map(k=>Array.isArray(x[k])?x[k].join('+')||'pass':x[k])].join(','));
  md.push('','### Separate shifted drift control','');
  for(const engine of ['munk','box']){const group=drift.filter(x=>x.engine===engine);md.push(`- ${engine}: ${group.filter(x=>x.precision).length}/${group.length} passed; maximum travel error ${(100*Math.max(...group.map(x=>x.fraction))).toFixed(4)}%.`)}
 }
 writeFileSync(`${out}/cells.csv`,csv.join('\n')+'\n');writeFileSync(`${out}/RESULTS.md`,md.join('\n')+'\n');
}
