# MunkBench v5 coverage audit and size pilot — #48

**Keep three sizes and verify actual work before comparing backends.** Of 15 timed scene/size combinations, only the small frictional pyramid and small mixed-constraint scene showed a provisional AVX2 benefit with matching work counters and passing scenario checks. The larger cases do not establish a general speedup or a crossover. [Measured tables](TABLES.md) cover all 26 smoke scenarios, every timing pair's range, setup cost and work counts. [Protocol](protocol.md) was fixed before collection.

## Findings and caveats

- FrictionalPyramid at size 8: 34.68 → 22.89 µs/frame, −34.1% paired median. At 16 the nominal −28.1% accompanied 1,125 vs 576 new pair observations (AVX2 vs baseline). At 45 the v5 bounds and aggregate tolerances failed. Neither larger result establishes the same-work gain.
- Multifixture changes topology with size: the largest active dynamic component grows from 1 to 20 to 100. At sizes 25 and 100, only **3 of 500 steps** used a multi-lane packet, versus 476 at size 5. Under 0.01% of contact iterations were wide at those two larger sizes. The release contact-only `prepare()` in `src/cpContactSolver.c` allows just 12 colors. Each active manifold needs at least one dynamic endpoint here, so even the optimistic capacity is 12 × dynamic body count per step. At size 25 we observed a peak of 771 manifolds against capacity 300; at 100 the peak was 1,897 against 1,200. **At those peaks the current schedule cannot fit.** This does not identify the reason for every fallback. Measure conflicts per body and test partial fallback before optimizing AVX2 arithmetic here.
- MostlyStaticSingleBody changes contact work between modes at all sizes. At 200, constructing the world costs about 49 ms, versus 59 ms of baseline stepping across 400 frames. Keep setup visible for short runs. PivotConstraints is a useful negative control: no contacts or contact SIMD in any size.
- ConstraintMix at size 100: 61.28 → 59.33 µs/frame, −3.4% paired median. All three sizes have byte-identical stock checkpoint summaries between modes. Yet **the scalar release itself** exceeds the absolute v5 final gear-error limit of 0.00001 at 500 (0.001432) and 2,000 (0.02261). At 2,000 the slide, groove, rotary-limit and pin limits also fail. Do not blame the backend, exempt these cases, or loosen limits automatically. Reproduce the worst constraints and inspect loading, sleep and final vs peak errors first.
- Baseline smoke passes v5. AVX2 smoke differs from baseline in FallingSquares (3 failed bounds checks) and AddPair (12). The extended substitutions add FrictionalPyramid (15) and MostlyStaticSingleBody (1) differences beyond the shared ConstraintMix failures. These are counts of failed checks, not independent bugs or proof of lower accuracy. The unchanged checker requires all scenarios, so reference/extended reports include **21 unchanged smoke controls**, not full profile sweeps. Do not count repeat failures in those controls as new experiments.

## What the suite exercises

The 26 scenes are synthetic. None times explicit application spatial queries, Python traffic or multiple worlds running concurrently. Only CollisionCallbacks registers application collision handlers: it rejects every eleventh pre-solve and edits friction every third; baseline smoke recorded 2,322 pre-solve, 2,111 post-solve and 13,936 wildcard calls. Other scenes do not measure user collision callback costs. Only SleepWake and ConstraintMix enable finite sleeping thresholds: SleepWake baseline had 20 asleep at step 179, 18 at 180 and 14 at 181; ConstraintMix recorded the requested wake transition at all tested sizes. Sleeping bodies are excluded from active components and solver work.

| Fixture group | What size changes and what it does not establish |
|---|---|
| FallingSquares, FallingCircles | 15 columns of falling bodies, shape and contact mix differ. Finite ground, not a guarantee of stack retention. |
| Tumbler, AddPair | Progressive insertion in a motor/pin container; fast box through circles with four physics steps per frame, respectively. Neither measures arbitrary remove/reinsert cycles. |
| MildN2, N2, Multifixture | Overlapping compounds, dense circles and bodies with many shapes. MildN2 smoke had contacts but no multi-lane work. |
| MostlyStaticSingleBody, MostlyStaticMultiBody, Diagonal, MixedStaticDynamic | Static ownership, rotated geometry and moving circles; static grid area can grow quadratically. Diagonal smoke had zero active contact pairs. |
| BigMobile, SlowExplosion | Binary pin tree vs outward-moving circles. Both smoke runs had no active contacts. BigMobile size is tree depth, not body count. |
| FrictionalPyramid, SurfaceVelocity, SleepWake, CollisionCallbacks | Stack friction, conveyor, scripted wake and same-step policies. None substitutes for Python callbacks. |
| Eight isolated constraint scenes | Slide, pivot, groove, gear, ratchet, rotary limit and two spring types. Independent dynamic pairs, no shapes. Not evidence about connected mechanisms. |
| ConstraintMix | All ten built-in kinds, static/kinematic/dynamic endpoints, contacts and wake. Not a calibrated robotics workload. |

See TABLES.md for measured topology, density and churn rather than inferring them from names. `newPairs` counts entries into the active solver list relative to the preceding physics step, not broad-phase changes, feature changes or lifetime-unique pairs. Largest component includes isolated bodies. Peaks may occur on different steps. Candidate counts, time in each phase, memory, race safety, long-term application behaviour and latency percentiles remain unknown here.

## Recommended test tiers

| Tier | Scope | Initial planning budget on this host, warm build |
|---|---|---|
| Quick — each change | CTest plus short diagnostic checks of small friction, mixed, callbacks, sleep, compound and pivot controls. Check actual participation, not timings as a CI gate. | ~5–15 s; CTest alone measured 2.65 s. |
| Extended — completed experiment | All 26 smoke summaries, the five three-size sweeps here, and #41 quality probes. Preserve failures, startup and all per-scene deltas. | ~2–4 min; this pilot alone took 107 s including validation and warmups. |
| Full — architecture or release | All scenes at smoke and reference, targeted extended and intermediate sizes, paired confirmations, independent physics checks, stress/sanitizer runs, x86 and ARM. Add scalar/SIMD and worker combinations as implemented. | Reserve 30–120 min per host initially, excluding builds; unmeasured estimate, recalibrate after first full run. |

Priorities: (1) investigate the baseline ConstraintMix failures and divergent contact workloads with independent geometry/quality checks (#41–43); (2) add query-heavy small levels, active churn/removal, sustained stacks with disturbances and connected mechanisms (#49); (3) measure native independent-world throughput (#51). Keep the optional Pymunk sanity check (#50) separate from the native comparison. Automate failed-cell and fallback reporting (#52). Do not assign user weights from this pilot.

## Reproduction

From the repository root at 2.4.1 plus this pilot directory, Linux x86-64 AVX2, GCC 15.2, Bun 1.4.5, jq, taskset. Use a fresh output directory for each campaign. To replay the archived campaign without compiling or timing, run the following from the repository root (use a fresh directory to avoid overwriting a local campaign):

```sh
archive_dir=$(mktemp -d)
tar -xzf benchmarks/pilot/evidence.tar.gz -C "$archive_dir"
bun benchmarks/pilot/summarize.ts "$archive_dir/pilot" > "$archive_dir/summary.json"
bun benchmarks/pilot/tables.ts "$archive_dir/summary.json" > "$archive_dir/tables.md"
cmp "$archive_dir/tables.md" benchmarks/pilot/TABLES.md
```

The generated `summary.json` retains all paired deltas. To collect fresh timings instead, use the commands below. The six `.envelope` files retain individual v5 violations. `frozen.sha256` records this host's binaries and measured sources; executables are not distributed.

```sh
cmake -S . -B build -DBUILD_DEMOS=OFF -DBUILD_SHARED=OFF -DBUILD_STATIC=ON \
  -DBUILD_TESTING=ON -DBUILD_BENCHMARKS=ON -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_FLAGS=-ffp-contract=off -DMUNK2D_ENABLE_LTO=OFF
cmake --build build -j 3
ctest --test-dir build --output-on-failure
bash benchmarks/pilot/build.sh
CPU=4 bash benchmarks/pilot/collect.sh build/pilot
bun benchmarks/pilot/summarize.ts build/pilot > build/summary.json
bun benchmarks/pilot/tables.ts build/summary.json > build/tables.md
cmp build/tables.md benchmarks/pilot/TABLES.md # archived data only; new timings will vary
```

The stock CLI times process CPU (`clock()`), not wall time. One caller pinned to CPU 4 on a shared i5-12400T. Four alternating pairs per size; 120 timed batches, 196,000 measured outer frames at 60 Hz excluding warmups. Only 14 of 26 smoke scenarios exercised multi-lane packets at all. Initialization excludes teardown. The diagnostic companion only runs outside timing. It temporarily labels active body slots between steps, tracks shape IDs and observes kernel lanes. All 72 diagnostic summaries matched corresponding stock CLI summaries byte for byte at the requested checkpoints. The diagnostics covered 53,840 physics steps. This does not prove full state equality. "Work differs" conservatively withholds attribution on *any* difference in total pair, point, joint, awake-body or new-pair counts, even if v5 passes; matching totals do not guarantee identical work. A provisional signal is not a release claim. No benchmark protocol, engine default or quality limit changed.
