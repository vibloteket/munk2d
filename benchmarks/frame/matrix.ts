// SCRIPT_JDOC: Ordered frame-v1 workloads and four balanced runner sequences.
import {readFileSync} from 'node:fs';
export const cases=readFileSync(import.meta.dir+'/cases.tsv','utf8').trim().split('\n').flatMap(line=>{
 const [scene,s,it,n,...ref]=line.split(/\s+/);
 return [0,1].map(vector=>({scene,steps:+s,it:+it,n:+n,size:ref.length===1?+ref[0]:0,vector,ref}));
});
export const phases='reset position bounds query filter narrow persist decide wake components expire prestep velocity warm graph pack sync packet original joints commit post unlock'.split(' ');
export const counts='ticks active pairs edges attempts used mixed small failed empty'.split(' ');
export const detail='candidates pass hit fresh lanes wide scalar'.split(' ');
export const modes=['control','off','on','detail','memory'];
export function schedule(r:number){
 const seq=['01234','0132','1203','2310','3021'][r];
 return (r%2?cases:cases.toReversed()).flatMap(c=>Array.from(seq,k=>{
  const mode=modes[+k],exe=['control','memory'].includes(mode)?mode:'profile';
  const command=`build/frame/${exe} ${c.scene} ${c.steps} ${c.it} ${c.n} ${c.size} ${c.vector} ${mode} ${Number(!r)} ${r}`;
  return {c,mode,command};
 }));
}
if(import.meta.main)for(const x of schedule(Number(process.argv[2])))console.log(x.command);
