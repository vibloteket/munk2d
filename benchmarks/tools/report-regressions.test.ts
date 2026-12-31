// SCRIPT_JDOC: Verify report gating, input validation and category separation without running a benchmark.
import { expect, test } from "bun:test";
import { header, parseRows, render } from "./report-regressions";

function sample(index: number, us: number) {
  return {index, batch:2, run:2*100*us/1e6, setup:.002};
}
function cell(name: string, value: number, group = "native-synthetic") {
  const arm = (us: number) => ({expected:3,status:"collected",quality:"pass",samples:[1,2,3].map(i=>sample(i,us))});
  return {group, name, size:8, profile:"smoke", frames:100, mode:"baseline", work:"matched", paired:true,
    reference:arm(10),candidate:arm(value)};
}
function fixture() {
  const missing = cell("Missing sample",2);
  missing.candidate.samples.splice(1,1);
  const invalid = cell("Invalid fast result",1);
  invalid.candidate.quality="fail";
  const unsupported = cell("No backend",2);
  unsupported.candidate.status="unsupported";
  unsupported.candidate.samples=[];
  return {report_schema:1,tier:"quick",exploratory:true,threshold_pct:5,protocol:"fixture-v1",order:[],
    source:{reference:{revision:"base"},candidate:{revision:"candidate"}},environment:{platform:"test"},
    cells:[cell("Known regression",12),missing,invalid,unsupported,cell("Actual improvement",8)]};
}
const line = (md: string, name: string) => md.split("\n").find(l=>l.startsWith(`| ${name} (`));

test("known regression, missing sample and failed quality are visible; invalid speed cannot win", () => {
  const md = render(fixture());
  expect(md).toContain("quick (exploratory)");
  expect(line(md,"Known regression")).toContain("20.00 [20.00, 20.00] | regression");
  expect(line(md,"Missing sample")).toContain("3/3 / 2/3");
  expect(line(md,"Missing sample")).toContain("not ranked: incomplete");
  expect(line(md,"Invalid fast result")).toContain("-90.00 [-90.00, -90.00] | not ranked: failed quality");
  expect(line(md,"No backend")).toContain("not ranked: unsupported");
  expect(line(md,"Actual improvement")).toContain("-20.00 [-20.00, -20.00] | improvement");
  expect(md).not.toContain("## python");
});
test("native categories are separate; report optional memory and supported frame tails", () => {
  const f = fixture();
  const app = cell("App",10,"native-application");
  const metrics = {rss_kib:[1200,1250,1300],wall_us_per_frame:[11,11,11],p99_frame_us:[40,45,50]};
  f.cells.push({...app,candidate:{...app.candidate,metrics:{...metrics,frame_count:300}},reference:{...app.reference,metrics:{...metrics,frame_count:12000}}},
    cell("Independent spaces",10,"native-many-world"),cell("Interpreter sanity check",10,"python"));
  const md=render(f);
  for(const name of ["native-application","native-many-world","python"]) expect(md).toContain(`## ${name}`);
  expect(line(md,"App")).toContain("1250 [1200, 1300]");
  expect(line(md,"App")).toContain("45.00 [40.00, 50.00] / withheld (<10000 frames)");
});
test("reject malformed CSV, duplicate cells and duplicate sample indices", () => {
  expect(parseRows(`${header}\n2.4.1,Pile,8,1,2,0.001,0.002\n`)).toEqual([
    {version:"2.4.1",name:"Pile",size:8,index:1,batch:2,setup:.001,run:.002}]);
  expect(()=>parseRows(`${header}\n2.4.1,Pile,8,1,2,0.001,0.000\n`)).toThrow();
  const f=fixture();
  expect(()=>render({...f,cells:[f.cells[0],f.cells[0]]})).toThrow("duplicate cell");
  f.cells[0].candidate.samples[1].index=1;
  expect(()=>render(f)).toThrow();
});
test("work changes, fallback and unverified quality are never ranked", () => {
  const f=fixture();
  f.cells=[{...cell("Different work",.5),work:"differs"}];
  const fallback = cell("Fallback",.5);
  const unchecked = cell("Unchecked",.5); unchecked.reference.quality="unchecked";
  f.cells.push({...fallback,notComparable:"no wide work"},unchecked);
  const md=render(f);
  expect(line(md,"Different work")).toContain("not ranked: work differs");
  expect(line(md,"Fallback")).toContain("not ranked: no wide work");
  expect(line(md,"Unchecked")).toContain("not ranked: unchecked quality");
});
