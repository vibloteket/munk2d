// Use the pinned v5 algorithms without requiring unrelated missing scenarios.
import {readFileSync as read, writeFileSync as write, mkdtempSync, rmSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
const [ref, other] = process.argv.slice(2);
const source = read('benchmarks/tools/compare-behavior.ts','utf8');
// v5 embeds global coverage assertions. Compare a single non-special case by
// skipping only unrelated invariant blocks, never the active case's rules.
let s = source;
for(const [start,end,name] of [
 ['const friction =','const callback =','FrictionalPyramid'],
 ['const callback =','const sleep =','CollisionCallbacks'],
 ['const sleep =','for (const [name, rule]','SleepWake'],
 ['const mix =','const report =','ConstraintMix'],
]) {
 const a=s.indexOf(start),b=s.indexOf(end,a);if(a<0 || b<0) throw Error(start);
 s=s.slice(0,a)+`if (baselineByName.has('${name}')) {\n`+s.slice(a,b)+'}\n'+s.slice(b);
}
s=s.replace('  const benchmark = candidateByName.get(name);','  if (!baselineByName.has(name)) continue;\n  const benchmark = candidateByName.get(name);');
const d=mkdtempSync(join(tmpdir(),'compare40-'));
try {
 for(const [f,p] of [['a',ref],['b',other]])write(join(d,f),JSON.stringify({benchmarks:[JSON.parse(read(p,'utf8'))]}));
 write(join(d,'v5.ts'),s);
 const q=Bun.spawnSync([process.execPath,join(d,'v5.ts'),'--baseline',join(d,'a'),'--candidate',join(d,'b')],{stderr:'inherit'});
 process.stdout.write(q.stdout);process.exitCode=q.exitCode;
}finally { rmSync(d,{recursive:true}); }
