# Per-scene benchmark regression reports (#52)

Use these reports to decide what to investigate, not as a substitute for matched physical quality (#41–#43, #46). The collector uses the same stock CSV and behavior checker as `record-results.ts`. It writes a local, self-contained **report bundle v1**, not a new historical record. `record-results.ts`, v5 schemas, profile sizes, and historical timings are unchanged.

## Collect and replay

From the repository root on Linux with Bun, CMake, a C compiler, and `taskset`. Choose an allowed CPU, keep load low, and pin both Git revisions; the wrapper builds each archived tree independently. No dirty working-tree source is compiled. Commands below use CPU 4 as an example.

```sh
bun benchmarks/tools/collect-regressions.ts quick    2.4.1 HEAD /tmp/quick.json    4
bun benchmarks/tools/collect-regressions.ts extended 2.4.1 HEAD /tmp/extended.json 4
bun benchmarks/tools/collect-regressions.ts full     2.4.1 HEAD /tmp/full.json     4
bun benchmarks/tools/report-regressions.ts /tmp/quick.json > /tmp/quick.md
```

| Tier | Native baseline CPU screen |
|---|---|
| Quick | Six smoke sentinels (friction, compound, mixed, pivot, sleep, callbacks), 3 pairs, 1 warmup per sample. |
| Extended | All smoke scenes plus the five #48 sweeps at reference and extended, 4 pairs, 1 warmup per sample. |
| Full | All 26 scenes at each of the three named sizes, 10 pairs, 2 warmups per sample. |

Validation uses untimed v5 summaries covering all 26 scenes. Extended sweeps reuse the 21 unchanged smoke controls, as in #48. Sample arms alternate AB/BA; a fresh process runs each sample so the bundle retains raw CSV and a separate order log. Optional ISA, workers, application scenes, new engine and Box2D are **not collected by the stock wrapper**. Adapt their measured rows as separate mode cells (or explicit unsupported cells), with matching inputs and clocks, independent quality/work checks and observed worker/backend activity. For release evidence, run on the relevant desktop/mobile targets and add the independent physics probes; this native baseline matrix alone is not release qualification. No Python result or full performance CI run is required.

## Bundle v1 and decisions

A bundle contains `report_schema: 1`, tier, matched protocol ID, exploratory flag, threshold, source/build metadata for both arms, environment, settings, sample order and `cells`. Keep the original raw data and quality/fallback evidence with it. Cells have a `group` (`native-synthetic`, `native-application`, `native-many-world`, or `python`), `name`, `profile`, `size`, frames per workload, mode and work status (`matched`, `differs`, `unchecked`). `reference` and `candidate` each carry a status (`collected`, `incomplete`, `unsupported`), quality (`pass`, `fail`, `unchecked`), expected count, sample rows (`index`, `batch`, `setup`, `run`), optional notes and actual activity. Setup/run are total process CPU seconds per batch. Keep different workloads, measurements and modes in different cells. No cross-category aggregate or usage weights.

The report normalizes step CPU by batch and outer frames, and setup CPU by batch. It renders median and observed range. For `paired: true` it pairs by sample index and reports the median and range of percentage changes. The stock collector uses a 5% descriptive screen; archive replay keeps #48's 3% threshold. Beyond the threshold, all paired deltas must agree in direction before flagging a result. Incomplete samples, unsupported modes, quality failures, unchecked or changed work and incompatible batches remain visible but cannot win. For stock runs, “matched” means the checked workload counts agree **at checkpoints**, not that every step performed identical work. For #48 it means matching measured work totals. A checkpoint envelope pass is not equivalent to independent physical validation.

Optional `metrics` hold sample-aligned arrays `wall_us_per_frame`, `rss_kib`, and `p99_frame_us`; these are absent when not measured. `frame_count` is the minimum number of individual frame observations supporting each reported p99 estimate; fewer than 10,000 suppresses p99. Do not supply batch timings as frame tails. Stock CLI `clock()` measures process CPU; the collector does not infer frame wall time or memory from that clock.

## Reproduce the examples

```sh
bun test benchmarks/tools/report-regressions.test.ts
```

The test source is the deterministic fixture: it includes a known +20% CPU regression, a missing sample, a faster invalid result, unsupported cases, and separated result categories. For real data, [PILOT.md](PILOT.md) renders all 15 archived #48 size cells. Regenerate it with a checkout of #48's pinned `32c19f7b6a456f821b3583a2b7ec7c89fbca0f1b` and the archive published there:

```sh
# In the #48 checkout, with a fresh absolute output directory $D:
tar -xzf benchmarks/pilot/evidence.tar.gz -C "$D"
bun benchmarks/pilot/summarize.ts "$D/pilot" > "$D/summary.json"
# Back in this checkout:
bun benchmarks/tools/import-pilot.ts "$D/summary.json" "$D/pilot" > "$D/bundle.json"
bun benchmarks/tools/report-regressions.ts "$D/bundle.json" > "$D/pilot.md"
cmp "$D/pilot.md" benchmarks/reporting/PILOT.md
```
