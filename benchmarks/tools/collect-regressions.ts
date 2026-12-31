#!/usr/bin/env bun
// SCRIPT_JDOC: Collect a pinned native MunkBench comparison bundle without publishing or changing v5 records.
import assert from "node:assert/strict";
import { mkdtemp, mkdir, readFile, rm } from "node:fs/promises";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import { header, parseRows } from "./report-regressions";

const [, , tier, ref, cand, output, cpu] = Bun.argv;
assert(Bun.argv.length === 7 && ["quick","extended","full"].includes(tier) && /^\d+$/.test(cpu),
  "usage: bun benchmarks/tools/collect-regressions.ts quick|extended|full REF CAND OUTPUT.json CPU");
const names = ["reference", "candidate"];
const quick = ["FrictionalPyramid","Multifixture","ConstraintMix","PivotConstraints","SleepWake","CollisionCallbacks"];
const pilot = quick.slice(0,4).concat("MostlyStaticSingleBody");
const profiles = tier === "quick" ? ["smoke"] : ["smoke","reference","extended"];
const expected = tier === "quick" ? 3 : tier === "extended" ? 4 : 10;
const warmup = tier === "full" ? 2 : 1;
const checkpoints = "0,1,10,50,100,179,180,181,final";
const cwd = process.cwd();
const tools = import.meta.dir;
const envelope = resolve(tools,"../behavior-envelope-v5.json");
const dir = await mkdtemp(join(tmpdir(), "munkbench-report-"));
function run(cmd: string[], allow = [0], base = cwd) {
  const p = Bun.spawnSync(cmd, {cwd:base});
  const text = p.stdout.toString();
  if (!allow.includes(p.exitCode) || p.signalCode) throw new Error(`${cmd.join(" ")}: ${p.stderr.toString().trim() || p.exitCode}`);
  return text;
}
const text = async (path: string) => await readFile(path,"utf8").catch(() => null);
try {
  const revisions = [ref,cand].map(r=>run(["git","rev-parse","--verify","--end-of-options",`${r}^{commit}`]).trim());
  run(["taskset","-c",cpu,"true"]);
  const source: any = {};
  const builds: string[] = [];
  for (const [i, revision] of revisions.entries()) {
    const root = join(dir,names[i]), build = join(root,"build"), archive = join(dir,`${i}.tar`);
    await mkdir(root);
    run(["git","archive","--output",archive,revision]);
    run(["tar","-xf",archive,"-C",root]);
    const flags = ["-DCMAKE_BUILD_TYPE=Release","-DBUILD_DEMOS=OFF","-DBUILD_BENCHMARKS=ON","-DBUILD_SHARED=OFF",
      "-DBUILD_STATIC=ON","-DBUILD_TESTING=OFF","-DMUNK2D_ENABLE_LTO=OFF","-DCMAKE_EXPORT_COMPILE_COMMANDS=ON",
      "-DCMAKE_C_FLAGS=-DCP_USE_DOUBLES=1 -ffp-contract=off"];
    run(["cmake","-S",root,"-B",build,...flags]);
    run(["cmake","--build",build,"--target","munkbench","-j","2"]);
    const exe = join(build,"benchmarks/munkbench"); builds.push(exe);
    source[names[i]] = { revision, build_tree:run(["git","rev-parse",`${revision}^{tree}`]).trim(), cmake_flags:flags,
      compile_commands:await Bun.file(join(build,"compile_commands.json")).json(), binary_sha256:run(["sha256sum",exe]).split(" ")[0] };
  }
  const doc = {report_schema:1, protocol:"munkbench-v5", tier, exploratory:tier!=="full", threshold_pct:5, source,
    environment:{platform:run(["uname","-smr"]).trim(), cpu:run(["lscpu"]).trim(), compiler:run(["cc","--version"]).split("\n")[0], cmake:run(["cmake","--version"]).split("\n")[0], affinity:cpu,
      quota:await text("/sys/fs/cgroup/cpu.max"), load_before:await text("/proc/loadavg"), load_after:null as string|null},
    settings:{precision:"binary64", solver:"baseline", iterations:10, workers:1, helpers:0, hz:60,
      warmup, sample_count:expected, checkpoints, cpu_clock:"clock()", batch:"1", order:"alternating arms, one warmup sequence per sample"},
    order:[] as any[], validation:[] as any[], cells:[] as any[]};
  for (const profile of profiles) {
    const summaries = builds.map((bin,i)=>{
      const args = ["taskset","-c",cpu,bin,"--profile",profile,"--summary-json","--checkpoints",checkpoints];
      if (tier !== "extended" || profile === "smoke") return run(args);
      // Keep the 21 smoke controls; evaluate only the five changed sizes.
      const subset = JSON.parse(run([...args,"-b",...pilot]));
      const controls = doc.validation[0][names[i]];
      const byName = new Map(subset.benchmarks.map((b:any)=>[b.benchmark,b]));
      assert.equal(byName.size,pilot.length);
      return JSON.stringify({...subset,benchmarks:controls.benchmarks.map((b:any)=>byName.get(b.benchmark) ?? b)});
    });
    const paths = names.map(name=>join(dir,`${name}.json`));
    for (const [i, path] of paths.entries()) await Bun.write(path,summaries[i]);
    const compare = (candidate: string) => JSON.parse(run([process.execPath,join(tools,"compare-behavior.ts"),"--baseline",paths[0],
      "--candidate",candidate,"--envelope",envelope],[0,1]));
    const validation = paths.map(compare);
    const docs = summaries.map(s=>JSON.parse(s));
    const maps = docs.map(d=>new Map<string,any>(d.benchmarks.map((b:any)=>[b.benchmark,b])));
    doc.validation.push({profile,control_profile:tier === "extended" && profile !== "smoke" ? "smoke" : profile,reference:docs[0],candidate:docs[1],results:validation});
    assert(maps[0].size === 26,"reference must have the v5 scene registry");
    const selected = tier === "quick" ? quick : tier === "extended" && profile !== "smoke" ? pilot : [...maps[0].keys()];
    for (const name of selected) {
      const [b,a] = maps.map(m=>m.get(name));
      const compatible = a?.size===b.size && a.simulated_steps===b.steps && b.simulated_steps===b.steps;
      const sameWork = compatible && b.checkpoints.length === a.checkpoints.length && b.checkpoints.every((c:any,i:number)=>{
        const d=a.checkpoints[i];
        return ["step","bodies","dynamic_bodies","shapes","constraints","sleeping_bodies","contact_pairs","contact_points"].every(k=>c[k]===d[k]);
      });
      const arms = validation.map((v,i)=>{
        const notes = v.failures.filter((f:any)=>f.benchmark===name).map((f:any)=>`${f.metric}${f.step===undefined?"":`@${f.step}`}`);
        if (i===1 && !compatible) notes.push("missing or unmatched fixture size/steps");
        return {expected,status:i===1&&!compatible?"unsupported":"collected",quality:notes.length?"fail":"pass",quality_notes:notes,
          activity:"1 caller, 0 helpers; baseline contacts",samples:[] as any[],raw:[header]};
      });
      for(let index=1;index<=expected;index++) for(const i of (index%2?[0,1]:[1,0])) {
        const arm=arms[i]; if(arm.status==="unsupported")continue;
        doc.order.push({profile,name,arm:names[i],sample:index});
        try {
          const csv=run(["taskset","-c",cpu,builds[i],"--profile",profile,"-b",name,"--warmup",String(warmup),"--samples","1","--batch","1"]);
          arm.raw.push(...csv.trim().split(/\r?\n/).slice(1));
          const rows=parseRows(csv);
          assert(rows.length===1 && rows[0].name===name && rows[0].size===b.size && rows[0].batch===1 && rows[0].index===1);
          arm.samples.push({...rows[0],index});
        } catch(e) { arm.status="incomplete"; arm.quality_notes.push(`sample ${index}: ${String(e)}`); }
      }
      doc.cells.push({group:"native-synthetic",profile,name,size:b.size,frames:b.steps,mode:"baseline, 1 caller",
        paired:true, physics_steps:b.steps*(name==="AddPair"?4:1),work:sameWork?"matched":compatible?"differs":"unchecked",reference:arms[0],candidate:arms[1]});
    }
  }
  doc.environment.load_after=await text("/proc/loadavg");
  await Bun.write(output,JSON.stringify(doc,null,2)+"\n");
} finally { await rm(dir,{recursive:true,force:true}); }
