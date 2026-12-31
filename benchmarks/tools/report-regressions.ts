#!/usr/bin/env bun
// SCRIPT_JDOC: Replay versioned benchmark bundles and render per-scene regression reports.
import assert from "node:assert/strict";

export const groups = ["native-synthetic", "native-application", "native-many-world", "python"];
export const header = "version,benchmark,size,sample,batch,init_time,run_time";
export function parseRows(csv: string) {
  const [head, ...lines] = csv.trim().split(/\r?\n/);
  assert.equal(head, header, "not MunkBench v5 CSV");
  return lines.map(line => {
    const [version, name, size, index, batch, setup, run, extra] = line.split(",");
    assert(version && name && extra === undefined && [size, index, batch].every(x => /^\d+$/.test(x)));
    assert([setup, run].every(x => /^\d+(\.\d+)?$/.test(x)));
    const row = { version, name, size: +size, index: +index, batch: +batch, setup: +setup, run: +run };
    assert([row.size, row.index, row.batch].every(x => Number.isSafeInteger(x) && x > 0));
    assert(Number.isFinite(row.setup + row.run) && row.run > 0);
    return row;
  });
}

const fmt = (n: number) => n.toPrecision(4);
const esc = (x: unknown) => String(x).replaceAll("|", "\\|").replace(/[\r\n]/g, " ");
const median = (ns: number[]) => {
  const s = [...ns].sort((a,b) => a-b);
  return (s[Math.floor((s.length-1)/2)] + s[Math.floor(s.length/2)]) / 2;
};
const series = (xs: number[]) => xs.length ? `${fmt(median(xs))} [${fmt(Math.min(...xs))}, ${fmt(Math.max(...xs))}]` : "—";
const side = (a: any, b: any) => `${a} / ${b}`;
function optionalMetric(arm: any, key: string, n: number, enough = true) {
  const xs = arm.metrics?.[key];
  if (!xs) return "—";
  assert(Array.isArray(xs) && xs.length === n && xs.every(x => Number.isFinite(x) && x >= 0), key);
  return enough ? series(xs) : "withheld (<10000 frames)";
}

export function render(doc: any) {
  assert.equal(doc.report_schema, 1);
  assert(["quick", "extended", "full", "archived"].includes(doc.tier));
  assert(typeof doc.exploratory === "boolean" && Array.isArray(doc.cells) && doc.cells.length);
  assert(doc.source && doc.environment && Array.isArray(doc.order));
  assert(Number.isFinite(doc.threshold_pct) && doc.threshold_pct >= 0);
  const out = [`# Benchmark comparison — ${doc.tier}${doc.exploratory ? " (exploratory)" : ""}`, "",
    `Protocol: ${esc(doc.protocol)}. Threshold: ${doc.threshold_pct}%. Reference / candidate throughout.`,
    `Source: ${esc(doc.source.reference.revision)} / ${esc(doc.source.candidate.revision)}. Platform: ${esc(doc.environment.platform)}.`,
    "Values are medians [min, max] of independent batch means, not frame percentiles. Signed change uses paired medians when declared, otherwise a ratio of medians. These are descriptive estimates, not significance tests. Only qualifying cells may receive a result. No cross-category aggregate.", ""];
  const seen = new Set<string>();
  const results = doc.cells.map((c: any) => {
    assert(groups.includes(c.group) && typeof c.name === "string" && typeof c.profile === "string");
    assert(Number.isSafeInteger(c.size) && c.size > 0 && Number.isSafeInteger(c.frames) && c.frames > 0);
    const key = JSON.stringify([c.group,c.profile,c.name,c.size,c.mode]);
    assert(!seen.has(key), `duplicate cell ${key}`); seen.add(key);
    const sides = [c.reference,c.candidate].map(a => {
      assert(["collected", "incomplete", "unsupported"].includes(a.status));
      assert(["pass", "fail", "unchecked"].includes(a.quality));
      assert(Number.isSafeInteger(a.expected) && a.expected > 0);
      assert(Array.isArray(a.samples));
      const indices = new Set();
      for (const [i,r] of a.samples.entries()) {
        assert(Number.isSafeInteger(r.index) && r.index > 0 && r.index <= a.expected && !indices.has(r.index)); indices.add(r.index);
        assert(Number.isSafeInteger(r.batch) && r.batch > 0 && Number.isFinite(r.run) && r.run > 0 && Number.isFinite(r.setup) && r.setup >= 0);
        assert(i === 0 || r.batch === a.samples[0].batch, "batch changed within cell");
      }
      const cpus = a.samples.map(r=>1e6*r.run/r.batch/c.frames);
      const n = cpus.length;
      return { a, cpus, n, complete: n === a.expected && a.status === "collected", values: [series(cpus),
        series(a.samples.map(r=>1e6*r.setup/r.batch)), optionalMetric(a,"wall_us_per_frame",n),
        optionalMetric(a,"rss_kib",n), optionalMetric(a,"p99_frame_us",n,Number.isSafeInteger(a.metrics?.frame_count) && a.metrics.frame_count >= 10000)] };
    });
    const [b,a] = sides;
    assert(["matched", "differs", "unchecked"].includes(c.work));
    const incompatible = b.n && a.n && b.a.samples[0].batch !== a.a.samples[0].batch;
    const incompletePairs = c.paired && b.a.expected !== a.a.expected;
    const pairs = c.paired ? a.a.samples.flatMap((r: any, i: number) => {
      const j = b.a.samples.findIndex((q: any) => q.index === r.index);
      return j < 0 ? [] : [100 * (a.cpus[i] / b.cpus[j] - 1)];
    }) : [];
    const change = c.paired ? (pairs.length ? median(pairs) : null) : a.n && b.n ? 100 * (median(a.cpus) / median(b.cpus) - 1) : null;
    const gates = [sides.some(x=>x.a.status === "unsupported") && "unsupported",
      sides.some(x=>!x.complete && x.a.status !== "unsupported") && "incomplete",
      sides.some(x=>x.a.quality === "fail") && "failed quality",
      sides.some(x=>x.a.quality === "unchecked") && "unchecked quality",
      c.work === "differs" && "work differs", c.work === "unchecked" && "work unchecked",
      incompatible && "batch mismatch", incompletePairs && "pair count mismatch", c.notComparable].filter(Boolean);
    const mixedDirection = pairs.length > 1 && !pairs.every((d: number) => d > 0) && !pairs.every((d: number) => d < 0);
    const verdict = gates.length ? `not ranked: ${gates.join(", ")}` : mixedDirection && Math.abs(change!) > doc.threshold_pct ? "mixed paired direction" : change! > doc.threshold_pct ? "regression" : change! < -doc.threshold_pct ? "improvement" : "within threshold";
    const notes = sides.flatMap(x=>[x.a.note, ...(x.a.quality_notes ?? [])]).filter(Boolean);
    return {group:c.group, row:[`${c.name} (${c.size}, ${c.profile}, ${c.mode})`, side(`${b.n}/${b.a.expected}`,`${a.n}/${a.a.expected}`),
      side(b.a.quality,a.a.quality), ...b.values.map((v,i)=>side(v,a.values[i])),
      side(b.a.activity ?? "unknown", a.a.activity ?? "unknown"), change === null ? "—" : c.paired ? series(pairs) : fmt(change), verdict, notes.join("; ")].map(esc)};
  });
  for(const g of groups) {
    const rows = results.filter(r=>r.group===g);
    if (!rows.length) continue;
    out.push(`## ${g}`, "", "| Scene | Samples | Quality | CPU µs/frame | Setup CPU µs/world | Wall µs/frame | RSS KiB | Frame p99 µs | Actual activity | Δ CPU % | Result | Notes |",
      "|---|---|---|---|---|---|---|---|---|---|---|---|", ...rows.map(r=>`| ${r.row.join(" | ")} |`), "");
  }
  return out.join("\n").trimEnd();
}
if (import.meta.main) {
  if (Bun.argv.length !== 3) throw new Error("usage: bun benchmarks/tools/report-regressions.ts BUNDLE.json");
  console.log(render(await Bun.file(Bun.argv[2]).json()));
}
