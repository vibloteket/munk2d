import { expect, test } from "bun:test";
import { render } from "./report-regressions";
import { requireCollisionQuality } from "./apply-collision-quality";
import { join } from "node:path";

const data = join(import.meta.dir, "../../tests/collision-evidence");
const base = "47e051689dcd747ad0cc329669d0768767279101";
const master = "270fea49fbbd6ef614a921722c3b829e2516645e";
function bundle() {
  const arm = (run: number) => ({expected:1, status:"collected", quality:"pass", samples:[{index:1,batch:1,run,setup:0}]});
  return {report_schema:1,tier:"quick",exploratory:true,threshold_pct:5,protocol:"fixture",order:[],
    source:{reference:{revision:base},candidate:{revision:master}},environment:{platform:"test"},
    cells:[{group:"native-synthetic",profile:"smoke",name:"Fixture",size:2,frames:1,mode:"scalar",work:"matched",paired:true,
      reference:arm(.002),candidate:arm(.001)}]};
}
test("strict-failing evidence blocks apparent speedup", async () => {
  const doc = await requireCollisionQuality(bundle(), join(data,"241/release"),join(data,"master/release"));
  expect(render(doc)).toContain("not ranked: failed quality");
});
test("missing and wrong-revision evidence cannot qualify a result", async () => {
  const doc = await requireCollisionQuality(bundle(), join(data,"master/release"),join(data,"missing"));
  expect(render(doc)).toContain("not ranked: unchecked quality");
});
