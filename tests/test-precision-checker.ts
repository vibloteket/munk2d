#!/usr/bin/env bun
// SCRIPT_JDOC: Exercise the precision-v1 checker on saved data and deliberately corrupt copies.
import assert from 'node:assert/strict';
import {mkdtempSync,rmSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
const [short,long] = Bun.argv.slice(2);
assert(short && long, 'test-precision-checker.ts SHORT.csv LONG.csv');
const tmp = mkdtempSync(join(tmpdir(),'precision-'));
const file = join(tmp,'mutant.csv');
const data = (await Bun.file(short).text()).trimEnd().split('\n');
assert.equal(data[0],'precision-v1,240,10,15,3');
function execute(...files:string[]) {
  return Bun.spawnSync([process.execPath,join(import.meta.dir,'check-precision.ts'),...files]);
}
function change(rows:string[],line:number,field:number,value:string) {
  const row=rows[line].split(','); row[field]=value; rows[line]=row.join(',');
}
async function reject(name:string, mutate:(rows:string[])=>void, paired=false) {
  const rows=data.slice(); mutate(rows);
  await Bun.write(file,rows.join('\n')+'\n');
  const result=paired?execute(file,long):execute(file);
  assert.equal(result.exitCode,1,name);
  if(name==='budget exceeded') {
    const [report]=JSON.parse(result.stdout.toString());
    assert.equal(report.failures,1); assert.deepEqual(report.results[5].exceeded,['position']);
  } else assert.match(result.stderr.toString(),/AssertionError/,name);
  console.log(`Rejected: ${name}`);
}
try {
  for(const files of [[short],[long],[short,long]]) assert.equal(execute(...files).exitCode,0);
  await reject('truncated',rows=>rows.pop());
  await reject('nonfinite',rows=>change(rows,1,10,'NaN'));
  await reject('wrong scale',rows=>change(rows,1,2,'100'));
  await reject('out of window',rows=>change(rows,1,11,'3601'));
  await reject('rest before tail',rows=>change(rows,17,21,'3120'));
  await reject('missing contact work',rows=>change(rows,11,7,'0'));
  await reject('missing negative control',rows=>{
    const control=rows[4].split(',');control[5]='1';rows[5]=control.join(',');
  });
  await reject('packet mismatch',rows=>change(rows,48,10,'0.01'));
  await reject('short/long mismatch',rows=>change(rows,6,10,'0.01'),true);
  await reject('budget exceeded',rows=>change(rows,6,10,'0.101'));
} finally {rmSync(tmp,{recursive:true,force:true});}
