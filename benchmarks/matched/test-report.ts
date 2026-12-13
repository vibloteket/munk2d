// SCRIPT_JDOC: Audit matched-v1 selection and reject corrupted records without rerunning physics.
import {analyze} from './report';
import {mkdtempSync,cpSync,readFileSync,writeFileSync,rmSync} from 'node:fs';
import {tmpdir} from 'node:os';
import assert from 'node:assert/strict';
const dir=process.argv[2];
for(const p of ['host','arm']){
 const {rows,winners}=analyze(dir,p);
 for(const w of winners) for(const [engine,best] of [['box',w.b],['munk',w.m]] as const){
  const costs=rows.filter(x=>x.engine===engine&&x.scene===w.scene&&x.vector===w.vector&&!x[w.grade].length)
    .map(x=>x.walls.toSorted((a,b)=>a-b)[2]);
  assert.equal(best?.wall??Infinity, Math.min(...costs));
  assert.equal(w.ratio===null,!w.m||!w.b);
 }
 console.log(`${p}: all ${winners.length*2} minimum/absence checks passed`);
}
const t=mkdtempSync(tmpdir()+'/matched-');
try{
 cpSync(dir,t,{recursive:true});
 function reject(path:string,change:(lines:string[])=>void){
  const file=t+'/'+path,original=readFileSync(file,'utf8'),lines=original.trimEnd().split('\n');
  change(lines);const edited=lines.join('\n')+'\n';assert.notEqual(edited,original);writeFileSync(file,edited);
  assert.throws(()=>analyze(t,path.split('/')[0]),{name:'AssertionError'});
  writeFileSync(file,original);console.log('Rejected',path,change.toString().split('=>').pop()!.trim());
 }
 reject('host/2.jsonl',l=>l.pop());
 reject('arm/3.sh',l=>l.splice(1,2,l[2],l[1]));
 reject('host/1.jsonl',l=>l[0]=l[0].replace(/"hash":"\w+"/,'"hash":"0000000000000000"'));
 reject('arm/4.jsonl',l=>l[0]=l[0].replace(/"wall":\d+/,'"wall":1'));
 reject('host/5.jsonl',l=>l[0]=l[0].replace(/"cpu":\d+/,'"cpu":null'));
 reject('arm/1.transfer',l=>l.pop());
 reject('arm/2.meta',l=>l.splice(l.findIndex(s=>s.includes('Cpus_allowed')),1));
 reject('host/0.jsonl',l=>l[13]=l[13].replace(/"wide":\d+/,'"wide":0'));
 reject('host/0.jsonl',l=>l[0]=l[0].replace(/"peak":[^,]+/,'"peak":0.4'));
 reject('arm/quality.json',l=>l[l.findIndex(s=>s.includes('"precision": false'))]='    "precision": true');
} finally {rmSync(t,{recursive:true,force:true})}
