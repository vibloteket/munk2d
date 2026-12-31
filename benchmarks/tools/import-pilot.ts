#!/usr/bin/env bun
// SCRIPT_JDOC: Adapt the verified #48 archive to regression report v1 without altering v5 samples.
import assert from "node:assert/strict";
import { join } from "node:path";
import { parseRows } from "./report-regressions";
const [, , summaryPath, dir] = Bun.argv;
assert(summaryPath && dir, "usage: bun benchmarks/tools/import-pilot.ts SUMMARY.json EXTRACTED_PILOT_DIR");
const read = (file:string) => Bun.file(join(dir,file)).text();
const json = (file:string) => Bun.file(join(dir,file)).json();
const {coverage,timings} = await Bun.file(summaryPath).json();
assert(coverage.length===36 && timings.length===15, "use the verified output of #48 summarize.ts");
const revision = "47e051689dcd747ad0cc329669d0768767279101";
const pin = "https://github.com/vibloteket/munk2d/tree/32c19f7b6a456f821b3583a2b7ec7c89fbca0f1b/benchmarks/pilot";
const frozen = await read("frozen.sha256");
const source = {revision, protocol_source:pin, c_flags:["-ffp-contract=off"], build_type:"Release", lto:false, checksums:frozen};
const doc = {report_schema:1, protocol:"munkbench-v5", tier:"archived", exploratory:true, threshold_pct:3,
  source:{reference:source,candidate:source}, environment:{platform:"Linux x86-64", host_log:await read("host.txt")},
  settings:{precision:"binary64", iterations:10, hz:60, workers:1, helpers:0, warmup:1, sample_count:4},
  order:(await read("order.log")).trim().split("\n"), cells:[] as any[]};
for(const t of timings) {
  const c=coverage.find((v:any)=>v.scene===t.scene&&v.profile===t.profile);
  assert(c && t.size===c.size);
  const arms = await Promise.all(["baseline","avx2"].map(async (m,i)=>{
    const stem=`${c.profile}-${c.scene}`;
    const raw = await Promise.all([0,1,2,3].map(r=>read(`${stem}-r${r}-${m}.csv`)));
    const samples = raw.map((csv,r)=>{
      const rows=parseRows(csv);
      assert(rows.length===1 && rows[0].name===c.scene && rows[0].size===c.size && rows[0].batch===t.batch && rows[0].index===1);
      return {...rows[0],index:r+1};
    });
    const counts=await json(`${stem}-${m}.counts`);
    assert.deepEqual(counts,c[m]);
    return {expected:4,status:"collected",quality:c.failures[i].length?"fail":"pass",
      quality_notes:c.failures[i].map((f:any)=>`${f.metric}${f.step===undefined?"":`@${f.step}`}`),
      validation:await json(`${stem}-${m}.json`), activity:`1 caller, 0 helpers; ${counts.wideSteps}/${counts.steps} wide steps`,counts,raw,samples};
  }));
  const sameWork = ["pairs","points","jointSteps","active","newPairs"].every(k=>c.baseline[k]===c.avx2[k]);
  assert(t.paired.length===4);
  doc.cells.push({group:"native-synthetic",profile:c.profile,name:c.scene,frames:c.frames,size:c.size,mode:"baseline vs AVX2",
    work:sameWork?"matched":"differs", reference:arms[0],candidate:{...arms[1],note:!c.avx2.wideSteps?"AVX2 requested, no wide steps":""},
    notComparable:!c.avx2.wideSteps?"no wide work":null, paired:true});
}
console.log(JSON.stringify(doc,null,2));
