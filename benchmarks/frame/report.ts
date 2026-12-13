// SCRIPT_JDOC: Rebuild frame-v1 tables and independent CPU sample cross-check from saved data.
import assert from 'node:assert/strict';
import {readFileSync,writeFileSync,mkdirSync} from 'node:fs';
import {load,key} from './check';
import {cases,phases,counts,detail} from './matrix';
const [root,out]=process.argv.slice(2);
const data=load(root+'/frame');
const table:string[]=[],times:any[]=[],costs:any[]=[],parts:any[]=[],work:any[]=[],whole:any[]=[],samples:any[]=[],symbols:any[]=[];
const fixed=(n:number)=>+n.toFixed(5);
function median(v:number[]){const a=v.toSorted((x,y)=>x-y);assert.equal(a.length,4);return (a[1]+a[2])/2}
function stats(x:any,k:string,v:number[]){assert(v.every(Number.isFinite));x[k]=fixed(median(v));x[k+'_min']=fixed(Math.min(...v));x[k+'_max']=fixed(Math.max(...v));}
const text=(...s:string[])=>table.push(...s);
const fmt=(n:number)=>n.toFixed(2);
const line=(...a:any[])=>text('| '+a.join(' | ')+' |');
const raw=(s:string)=>readFileSync(root+'/samples/'+s,'utf8').trimEnd().split('\n');
const map=raw('symbols').map(l=>l.trim().split(/\s+/)).filter(a=>a.length===4&&/^[tT]$/.test(a[2])).map(([p,n,_,name])=>({p:parseInt(p,16),n:parseInt(n,16),name}));
for(const name of ['cpCollide','cpSpaceCollideShapes','cpArbiterApplyImpulse','MarkLeaf','GJKRecurse'])assert(map.some(s=>s.name===name));
function bucket(name:string){
 if(/^(cpCollide$|GJKRecurse|EPARecurse|cpCheckPointGreater|cpCheckAxis|(?:Support|Cached)(?:EdgeForPoly|PolyPoly|SegmentPoly|CirclePoly))/.test(name))return 'geometry';
 if(/^(MarkLeaf|MarkSubtree|SubtreeInsert|LeafUpdate|PairsClear|PairInsert|NodeNew|cpBBTreeReindexQuery)/.test(name))return 'tree';
 if(name==='cpSpaceCollideShapes')return 'dispatch';
 if(/^(cpArbiterApplyImpulse$|solvePacket|cpContactSolverKernelAvx2)/.test(name))return 'iteration';
 return 'other';
}
for(const c of cases){
 const {scene,vector,steps,it}=c,backend=vector?'AVX2':'scalar',id={scene,steps,it,backend};
 const all=data.filter(x=>x.scene===scene&&x.steps===steps&&x.vector===vector);
 const total:any={...id,frames:c.n};
 const controls=[1,2,3,4].map(r=>all.filter(x=>x.mode==='control'&&x.round===r));
 for(const field of ['wall','cpu'])stats(total,field+'_us',controls.map(rows=>rows.reduce((s,x)=>s+x[field],0)/c.n/1000));
 stats(total,'init_us',controls.map(rows=>rows[0].init/1000));
 stats(total,'max_us',controls.map(rows=>Math.max(...rows.map(x=>x.worst))/1000));
 stats(total,'rss_KiB',controls.map(rows=>rows[0].rss));
 const mem=all.filter(x=>x.mode==='memory');total.live_B=mem[2].live;total.peak_B=Math.max(mem[0].basePeak,...mem.map(x=>x.peak));whole.push(total);
 for(const [w,window] of ['first','middle','last'].entries()){
  const g=all.filter(x=>x.window===w),take=(mode:string)=>g.filter(x=>x.round&&x.mode===mode);
  const row={...id,window,frames:g[0].frames};
  const d=g.find(x=>!x.round&&x.mode==='detail'),m=mem[w];
  const activity:any={...row};for(const k of [...counts,...detail,'seen','asleep'])activity[k]=d[k];
  for(const [j,k] of ['begin','pre','post','separate','wildcard'].entries())activity[k]=d.cb[j]-(w?mem[w-1].cb[j]:0);
  for(const k of ['base','basePeak','baseCalls','baseVolume','live','peak','allocs','volume','rss'])activity[k]=m[k];
  work.push(activity);
  for(const mode of ['control','off','on','detail']){
   const rows=take(mode),x:any={...row,mode};
   for(const k of ['wall','cpu','first','p99','worst'])stats(x,k+'_us',rows.map(y=>y[k]/1000/(['wall','cpu'].includes(k)?y.frames:1)));
   times.push(x);
   if(mode==='on'||mode==='detail')for(const k of [...phases,'residual']){
    const p:any={...row,mode,phase:k};stats(p,'us',rows.map(y=>y[k]/y.frames/1000));stats(p,'pct',rows.map(y=>100*y[k]/y.wall));
    p.priority=+(mode==='on'&&w===1&&k!=='residual'&&rows.every(y=>y[k]*100>=15*y.wall));parts.push(p);
   }
  }
  const bias:any={...row};
  for(const pair of ['off_control','on_control','on_off','detail_control','detail_on','detail_off']){
   const [a,b]=pair.split('_');const delta=take(a).map((x,i)=>100*(x.wall/take(b)[i].wall-1));stats(bias,pair,delta);
   if(pair==='on_control')bias.flag=+(Math.abs(median(delta))>10);
  }
  costs.push(bias);
 }
 if(!['many4','pile20','Tumbler','AddPair'].includes(scene))continue;
 const tally:any={...id,n:0,geometry:0,tree:0,dispatch:0,iteration:0,other:0};
 const freq=new Map<string,number>();
 for(let r=1;r<=6;r++){
  const base=`${scene}-${vector}-${r}`,rows=raw(base+'.jsonl').map(l=>JSON.parse(l));assert.equal(rows.length,3);
  for(const [w,x] of rows.entries()){
   const y=controls[0][w];assert.equal(x.round,r);assert.equal(key(x),key(y));
   for(const k of ['mode','validation','frames','it','size','hash','ref','seen','asleep','cb'])assert.deepEqual(x[k],y[k],base+' '+k);
  }
  const ips=raw(base+'.pc');assert(ips.length>0&&ips.length<8192);
  for(const pc of ips){assert.match(pc,/^[0-9a-f]{1,16}$/);const i=parseInt(pc,16),name=map.find(s=>s.p<=i&&i<s.p+s.n)?.name??'unmapped';
   freq.set(name,(freq.get(name)??0)+1);tally[bucket(name)]++;tally.n++;
  }
 }
 assert(tally.iteration+tally.tree+tally.geometry+tally.dispatch>0);
 for(const [name,n] of [...freq].sort())symbols.push({...id,name,bucket:bucket(name),n});
 samples.push(tally);
}
text('# #47 — frame-v1, Munk2D 2.4.1 on x86-64','',
'One caller, doubles, CPU 4. Each backend is checked against its own unmodified reference. Four balanced measurements per condition. Values below are medians, not forecasts. The first four configurations reuse #46; the v5 rows are diagnostic, not cross-engine rankings. See README for interpretations and limits.','',
'## Whole run and middle window','',
'Whole wall and process CPU are µs per outer frame over the entire run (setup excluded). Middle window: stock wall µs/frame; coarse collision, original or packet iterations, graph + pack and residual as % of coarse wall; paired instrumentation changes vs stock. Graph + pack is a simultaneous sum, not a separate priority test.','',
'| Case | Mode | Whole wall | CPU | Middle wall | Collision % | Iteration % | Graph + pack % | Residual % | On Δ% | Detail Δ% | ≥15% all four |',
'|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|');
const match=(a:any,b:any)=>a.scene===b.scene&&a.steps===b.steps&&a.backend===b.backend;
const label=(a:any)=>`${a.scene} ${a.steps}×${a.it}`;
for(const a of whole){
 const mid=(x:any)=>match(a,x)&&x.window==='middle',p=parts.filter(x=>mid(x)&&x.mode==='on'),b=costs.find(mid);
 const share=(k:string)=>p.find(x=>x.phase===k).pct;
 const gp=median(data.filter(x=>x.round&&x.mode==='on'&&x.scene===a.scene&&x.steps===a.steps&&x.vector===+(a.backend==='AVX2')&&x.window===1).map(x=>100*(x.graph+x.pack)/x.wall));
 line(label(a),a.backend,...[a.wall_us,a.cpu_us,times.find(x=>mid(x)&&x.mode==='control').wall_us,share('query'),share(a.backend==='AVX2'?'packet':'original'),gp,share('residual'),b.on_control,b.detail_control].map(fmt),p.filter(x=>x.priority).map(x=>x.phase).join(', '));
}
text('', 'Bias flags (absolute paired median coarse change >10%): '+costs.filter(x=>x.flag).map(x=>`${label(x)} ${x.backend} ${x.window} ${fmt(x.on_control)}%`).join('; ')+'.','',
'## Stock frame tails and separate memory census','',
'First frame, median µs/frame by window, median of middle-window p99s, maximum frame observed across all rounds (µs); retained and peak requested live bytes in KiB. See times.csv for every window and range.','',
'| Case | Mode | Frame 1 | First 60 | Middle | Last 120 | Mid p99 | Max | End KiB | Peak KiB |','|---|---|---:|---:|---:|---:|---:|---:|---:|---:|');
for(const a of whole){const [f,m,l]=times.filter(x=>match(a,x)&&x.mode==='control');line(label(a),a.backend,...[f.first_us,f.wall_us,m.wall_us,l.wall_us,m.p99_us,a.max_us_max,a.live_B/1024,a.peak_B/1024].map(fmt));}
text('','## Independent CPU sample check (middle window)','',
'Flat interrupted program counters, six processes per row. Counts and % of all samples (including unmapped). Not a call tree; dispatch includes inlined filter and persistence code. Not a split of the coarse wall timer.','',
'| Case | Mode | n | Geometry | Tree | Dispatch | Contact iteration | Other |','|---|---|---:|---:|---:|---:|---:|---:|');
for(const x of samples)line(x.scene,x.backend,x.n,...['geometry','tree','dispatch','iteration','other'].map(k=>`${x[k]} (${fmt(100*x[k]/x.n)}%)`));
text('','## Middle-window activity','',
'Counts over the window; pass = reached contact generation; hit = nonempty geometry; active pairs = solver manifolds accumulated across ticks. Wide = manifold-lane applications, not points.','',
'| Case | Mode | Ticks | Candidates | Pass | Hit | First collision | Active pairs | Linked constraints | Wide | Scalar fallback or original |','|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|');
for(const x of work.filter(x=>x.window==='middle'))line(label(x),x.backend,x.ticks,x.candidates,x.pass,x.hit,x.fresh,x.pairs,x.edges,x.wide,x.scalar);
mkdirSync(out,{recursive:true});
for(const [name,rows] of Object.entries({whole,times,costs,parts,work,samples,symbols})){
 const cols=Object.keys(rows[0]);const csv=[cols,...rows.map(x=>cols.map(k=>x[k]))].map(a=>a.join(',')).join('\n');writeFileSync(`${out}/${name}.csv`,csv+'\n');
}
writeFileSync(out+'/RESULTS.md',table.join('\n')+'\n');
console.log(`Checked ${data.length} windows; 48 sampling runs, ${samples.reduce((s,x)=>s+x.n,0)} PCs; ${parts.length} phase rows.`);
