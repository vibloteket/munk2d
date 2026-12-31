// SCRIPT_JDOC: Collect #49 application windows as a native #52 report bundle.
import assert from "node:assert/strict";
import { mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { render } from "../tools/report-regressions";

const [, , tier, cpu, output] = Bun.argv;
assert(Bun.argv.length === 5 && ["quick","full"].includes(tier) && /^\d+$/.test(cpu),
  "usage: bun benchmarks/apps/collect.ts quick|full CPU OUTPUT.json");
const expected = tier === "quick" ? 3 : 10;
const flags = ["-DCMAKE_BUILD_TYPE=Release","-DBUILD_SHARED=OFF","-DBUILD_STATIC=ON","-DBUILD_DEMOS=OFF",
  "-DMUNK2D_ENABLE_LTO=OFF","-DMUNK2D_ENABLE_AVX2_CONTACT_SOLVER=OFF","-DMUNK2D_ENABLE_NEON_CONTACT_SOLVER=OFF",
  "-DCMAKE_C_COMPILER=cc","-DCMAKE_C_FLAGS=-DCP_USE_DOUBLES=1 -ffp-contract=off"];
const src = `${import.meta.dir}/apps.c`;
function run(...cmd:string[]) {
  const p = Bun.spawnSync(cmd);
  if(p.exitCode || p.signalCode) throw Error(`${cmd.join(" ")}: ${p.stderr}`);
  return p.stdout.toString().trim();
}
const source = {
  reference:{label:"release 2.4.2",revision:"49cbdfbcecb4efd7d2afdba6049011e47476c0c3"},
  candidate:{label:"master",revision:"cbda14ef3deea3211e7381514bdab95c9209e046"}
};
const order:string[] = [], cells:any[] = [];
const doc = {report_schema:1,protocol:"apps-v1 release 2.4.2 / pinned master",tier,exploratory:true,threshold_pct:5,
  source,environment:{platform:run("uname","-smr"),cpu,host:run("lscpu"),compiler:run("cc","--version"),cmake:run("cmake","--version")},
  settings:{flags,harness:run("git","hash-object",src),fixture:run("git","hash-object",`${import.meta.dir}/fixture.h`),hz:120,iterations:30,precision:"binary64",warmup:1,expected},order,cells};
run("taskset","-c",cpu,"true");
const dir = mkdtempSync(`${tmpdir()}/apps49-`);
const sides = ["reference","candidate"] as const;
try {
  for(const side of sides){
    const root=`${dir}/${side}`, build=`${root}/build`;
    run("mkdir",root);
    run("git","archive","--output",`${root}.tar`,source[side].revision);
    run("tar","xf",`${root}.tar`,"-C",root);
    run("cmake","-S",root,"-B",build,...flags);
    run("cmake","--build",build,"--target","chipmunk_static","-j4");
    for(const mode of ["verify","time"]) run("cc","-std=c99","-Wall","-Werror","-O3","-DNDEBUG","-DCP_USE_DOUBLES=1",
      "-ffp-contract=off",...(mode==="verify"?["-DVERIFY"]:[]),`-I${root}/include`,src,`${build}/src/libchipmunk.a`,"-lm","-pthread","-o",`${root}/${mode}`);
  }
  for(const [scene,name] of ["Level","Sleep","Heavy","Rotor","Sandbox"].entries()){
    for(const size of tier==="quick"?[4]:[4,32]){
      const windows = ["startup","sustained","disturbance"].map((profile,i):any=>({group:"native-application",name,size,profile,
        frames:i===0?240:120,mode:"scalar",paired:true,work:"unchecked"}));
      function replay(side:string,mode:string){
        const lines=run("taskset","-c",cpu,`${dir}/${side}/${mode}`,String(scene),String(size)).split("\n");
        assert.equal(lines.length,3);
        return lines.map(line=>JSON.parse(line));
      }
      for(const side of sides){
        try {
          const checks=replay(side,"verify");
          assert.deepEqual(replay(side,"verify"),checks);
          replay(side,"time");
          windows.forEach((c,j)=>c[side]={status:"collected",quality:"pass",expected,samples:[],validation:checks[j],activity:"scalar, 1 caller, 0 helpers"});
        } catch(e){
          windows.forEach(c=>c[side]={status:"incomplete",quality:"fail",expected,samples:[],quality_notes:[String(e)]});
        }
      }
      for(let index=1;index<=expected;index++){
        for(const side of index%2?sides:[...sides].reverse()){
          if(windows[0][side].quality!=="pass") continue;
          order.push(`${name}:${size}:${index}:${side}`);
          replay(side,"time").forEach((row,j)=>windows[j][side].samples.push({...row,index,batch:1}));
        }
      }
      for(const c of windows){
        const a=c.reference.validation,b=c.candidate.validation;
        if(a && b) c.work=JSON.stringify(a)===JSON.stringify(b)?"matched":"differs";
        cells.push(c);
      }
    }
  }
  render(doc);
  await Bun.write(output,JSON.stringify(doc,null,2)+"\n");
  assert(cells.every(c=>sides.every(s=>c[s].quality==="pass")),"failed replay; inspect bundle");
} finally {rmSync(dir,{recursive:true,force:true});}
