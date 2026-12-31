#!/usr/bin/env bun
// SCRIPT_JDOC: Apply required #42 strict replay evidence to both arms of a #52 report bundle.
import { join } from "node:path";

async function text(dir: string, file: string) {
  return (await Bun.file(join(dir, file)).text()).trim();
}

export async function collisionQuality(dir: string, revision: string) {
  try {
    if (!/^[a-f0-9]{40}$/.test(revision) || await text(dir, "../revision.txt") !== revision)
      return "unchecked";
    const [step, direct, minimal, ...faults] = await Promise.all(
      ["step", "public", "minimal", "drop-pair", "drop-contact", "spurious-contact", "invalid-normal"]
        .map(name => text(dir, `${name}.exit`)));
    if (![step, direct].every(x => x === "0" || x === "1") || minimal !== "0" || faults.some(x => x !== "1"))
      return "unchecked";
    if (step === "1" || direct === "1") return "fail";
    if (await text(dir, "step.stderr") || await text(dir, "public.stderr")) return "unchecked";
    const [header, ...rows] = (await text(dir, "step.csv")).split("\n");
    const col = header.split(",");
    if (col[0] !== "index" || col.at(-1) !== "errors" || rows.length !== 2 || !rows.every((row, i) => {
      const [index, ...counts] = row.split(",");
      return index === ["tree", "hash"][i] && counts.length === col.length - 1 &&
        counts.every(x => /^\d+$/.test(x)) && +counts[0] > 0 && counts.at(-1) === "0";
    })) return "unchecked";
    const publicRows = (await text(dir, "public.csv")).split("\n");
    if (publicRows.length !== 13 || !publicRows.slice(1).every(row => row.endsWith(",0,1,1"))) return "unchecked";
    return "pass";
  } catch {
    return "unchecked";
  }
}

export async function requireCollisionQuality(bundle: any, ref: string, candidate: string) {
  for (const [arm, dir] of [["reference", ref], ["candidate", candidate]]) {
    const result = await collisionQuality(dir, bundle.source[arm].revision);
    for (const cell of bundle.cells) {
      const a = cell[arm];
      if (a.quality !== "fail" && result !== "pass") a.quality = result;
      (a.quality_notes ??= []).push(`#42 strict collision: ${result}`);
    }
  }
  return bundle;
}

if (import.meta.main) {
  const [, , bundle, ref, candidate] = Bun.argv;
  if (Bun.argv.length !== 5) throw Error("usage: apply-collision-quality.ts BUNDLE.json REF/release CANDIDATE/release");
  console.log(JSON.stringify(await requireCollisionQuality(await Bun.file(bundle).json(), ref, candidate), null, 2));
}
