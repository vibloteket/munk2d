# #12 — Runtime worker scheduling: no-go for adoption

**Keep shipped `cpSpaceStep` and HastySpace caller-only behavior unchanged.** A research version of `cpSpaceStep` can switch between 1, 2 and 4 participants without changing SIMD policy or the tested physical results. Helpers did real work, but none of the measured configurations passed the adoption screen. The connected pile regressed substantially; the largest independent scalar case showed a possible benefit, but its tail control missed the noise gate. No production source, packaging or public header changes are proposed.

## Design and ownership

The owner calls `s12SetWorkers(space, count)` between unlocked steps. One means the caller and no pool, worker stack or scheduler arena. Two/four include the caller. Requests outside 1–4 or on a locked space return false. A replacement pool starts provisionally; allocation or partial thread-start failure stops and joins the provisional workers and keeps the old configuration. Setting one or freeing the space stops and joins all workers, then releases scratch without dereferencing stale body/contact references. Reconfiguration does not wake bodies or change the requested ISA. `s12GetWorkers` reports configured capacity, not participation; in this experiment participation is measured separately.

The owner performs discovery, sleep/wake, filtering, synchronous collision decisions, pre-step and warm start. Workers run built-in impulse application only; post-solve, unlocked deferred changes and object lifetimes stay on the owner. This is not a concurrent application API: no other thread may read or mutate the live space, and an application must not re-enter step. The schedule and private accumulators are borrowed only until the associated join. No job is published until preparation succeeds.

| Route | Ownership and iteration semantics | Limits |
|---|---|---|
| Scalar, independent islands | Union only endpoints any row can write; shared read-only endpoints do not connect islands. Give each island to one participant for all requested iterations with its original subsequence of contacts then joints. One dispatch/join. | Round-robin island assignment can be imbalanced. A built-in joint may store to a static/kinematic endpoint even with zero inverse mass; treat that endpoint as writable everywhere, including contacts that only read it. |
| Scalar, large connected island | Assign each row one plus the last level touching either writable endpoint. Each level has exclusive endpoints, retains every per-body dependency, and joins before the next level. Iteration boundaries also join. | A star or an unfortunate contact order can serialize the graph. Small levels stay on the caller. The shared static motor fixture deliberately serializes. |
| AVX2 | Reuse stock contact packing and color order. Split each color's packet range, then join before the next color/iteration. Lanes scatter only to their distinct writable rows; shared frozen rows are read-only. Same packet order for dependent rows. | Contact-only in the threaded route. Mixed AVX2 uses the existing caller-only mixed solver. Tiny worlds, unsupported custom joint classes, insufficient packet width/work and failed scratch/packing fall back without any helper touching the scene. AVX2 still uses stock CPU/OS selection. |

A generation under a mutex publishes a batch; worker completion under the same mutex makes all writes visible before owner callbacks or reuse. The owner writes new batch metadata only after the join. Keep warm-start order and the full iteration count per row: splitting iterations across threads traversing the same rows is the exact [#45 race](https://github.com/vibloteket/munk2d/tree/e24cc7bb3d8bf5df332fa03b8025c53ddde5e7c2/tests/parallel), not a viable schedule. See [#57](https://github.com/vibloteket/munk2d/issues/57) for sleep islands; the scalar solver here builds an ephemeral writable-endpoint graph from the active rows. See [#58](https://github.com/vibloteket/munk2d/issues/58) for portable one-caller SIMD; this overlay does not gate NEON or Wasm work.

If revisited, prefer the existing `Space` plus an unlocked execution-policy setting, default one, with backend choice orthogonal. Keep the existing Hasty C functions and Pymunk `Space(threaded=True)` working as they do after [#72](https://github.com/vibloteket/munk2d/issues/72); do not silently map them to helper dispatch. An opt-in application job system could implement synchronous `parallel_for`/join over the same bounded ranges, with immediate caller execution if the runtime cannot admit the batch *before* dispatch. Its contract must cover bounded concurrency across spaces, worker FP environment, no owner callbacks while borrowed rows are live, and no wait-on-self deadlock if the owner is already a job. That adapter, partial runtime failures after job publication and cross-ISA/FP-mode guarantees are not implemented or qualified. The prototype owns its pthread pool, uses the same FP environment throughout, and assumes normal native thread startup/teardown (no external cancellation/fork while live).

## Qualification

Intel x86-64/AVX2, GCC 15.2.0. 200 optimized witness/ASan/UBSan/TSan matrix invocations plus 31 stock/backend/repeat controls. All returned cleanly. The tests compared a digest covering every step against the matching stock policy, not AVX2 against baseline on coupled contacts. Packet-scalar and AVX2 on the same packet schedule matched for disks, connected pile, churn and stack. AVX2-disabled and tiny controls did not use vector work. State equality was checked separately from sanitizer status and ownership. Tests covered startup failure both before worker creation and after one new worker, preservation of a running pool after failure, in-step refusal, scratch refusal, `1→2→4→1`, teardown, sleep/reactivation, mixed joints, shared static motor writes, synchronous veto, contact edits and keyed deferred removal. These are fixture-level guarantees, not proof for arbitrary custom constraints, application races or all schedules.

Witnesses counted assignments at execution, not configuration: four-worker scalar 4,096 disks distributed 2,949,120 row applications to **each** participant over 320 steps. Four-worker scalar 256-box pile recorded 2,031,360 caller and 245,760 on each helper. The AVX2 witnesses report actual wide packet work per participant, and fallback cases do not count as helper scaling. Both policies passed the inherited [#41](https://github.com/vibloteket/munk2d/issues/41)/#45 stack bounds after 15 simulated seconds (peak depth 0.008407 scalar / 0.008339 AVX2 or less, tail at most 0.005, speed <0.000009, spin <0.000002 and height error <0.031). No convergence claim for a new dependency-breaking order.

## Complete-step results

[Protocol](protocol.md); [raw frames, witness/sanitizer outputs and scorecard](evidence.tar.xz). Intel i5-12400T, four distinct physical cores (`0,2,4,6`), four-CPU cgroup, no additional throttling events. 378 fresh matched pairs (756 processes, 193,536 measured frames); 10 of 15 case/policy shams passed **both** prospective limits. Changes below are medians of within-pair changes versus the same binary at one worker; positive is slower/more CPU. Times are medians of each arm's mean, so dividing the two displayed times need not reproduce the paired change. Unqualified tails do not justify promotion.

| Scene | Policy | Participants | Mean µs (1 → N) | Δ mean | Δ p99 | Δ all-thread CPU | Joins / step |
|---|---|---:|---:|---:|---:|---:|---:|
| 256 disks | Scalar | 4 | 59.12 → 68.43 | +17.4% | +14.9% | +103.2% | 1 |
| 1,024 disks | Scalar | 4 | 232.07 → 236.30 | +2.6% | +0.8% | +75.6% | 1 |
| 1,024 disks | AVX2 | 2 | 228.29 → 227.01 | −1.2% | +1.7% | +11.6% | 9 |
| 4,096 disks* | Scalar | 2 | 1,456.12 → 1,224.29 | −16.2% | −15.6% | +8.0% | 1 |
| 4,096 disks* | Scalar | 4 | 1,489.33 → 1,252.92 | −18.0% | −19.1% | +28.1% | 1 |
| 4,096 disks* | AVX2 | 4 | 1,187.49 → 1,218.69 | +0.6% | −0.9% | +20.4% | 9 |
| 256-box connected pile | Scalar | 4 | 548.38 → 2,192.92 | +290.5% | +294.1% | +538.0% | 384 |
| 256-box connected pile | AVX2 | 4 | 322.61 → 604.68 | +80.6% | +69.6% | +201.8% | 72 |
| 1,024 disks with churn | Scalar | 4 | 243.91 → 265.09 | +6.2% | +2.4% | +83.5% | 1 |
| 1,024 disks with churn | AVX2 | 4 | 223.49 → 246.00 | +7.2% | +7.5% | +45.0% | 9 |
| 256-disk mixed-joint chain* | Scalar | 4 | 76.34 → 160.59 | +110.0% | +103.3% | +233.0% | 9 |

\* Sham missed the ±5% p99 gate (4,096 scalar +5.36%, AVX2 +5.13%, chain +5.86%). The 64-disk cases also missed the sham gate; raw wall regressions across both helper counts were +52–57% scalar and +253–342% AVX2. Both 4,096 scalar settings won 6/6 in wall time, consistent across order, but insufficient to establish a qualified crossover. There is no qualified AVX2 crossover at these sizes. Barrier counts show where fine-grained execution occurred; the measurements do not separate barrier time from serial graph/packing, imbalance or cache costs.

- **Tiny / dormant:** 3 disks stayed on the caller. Overlay one vs stock mean −1.5% baseline/−4.7% AVX2-requested fallback (0.6–0.7 µs); tiny shams valid. No supported dormant slowdown here; this is not equivalence. With a pool configured but idle, two participants increased scalar p99 by 9.5% in this small sample; no speedup is possible in that route.
- **Memory / startup:** no pool or arena at one worker; the overlay adds one pointer to each space's allocation-ledger prefix. On 4,096 disks, scalar scheduler heap was 442,776 bytes; AVX2 scheduler heap was 16,792 bytes, excluding existing pack storage. Two/four participants reserve 512 KiB/1.5 MiB of helper stacks, plus OS overhead. Scalar median peak RSS was 8,648→9,200 KiB (2) and 8,684→9,064 KiB (4); startup medians 23/52 µs. RSS is resident, not reserved stack size, and includes the engine, allocator and test harness.
- **Hasty and separate worlds:** current Hasty uses one caller with no active helpers: −0.4%, −1.0%, +0.4% mean vs stock Space on tiny, 1,024 disks and pile, respectively. Do not rank the retired racy mode. [#51](https://github.com/vibloteket/munk2d/blob/e35863e6/benchmarks/worlds/REPORT.md) covers separate caller-owned worlds, not one world's latency; for applications with independent simulations use that pattern instead of assuming this pool improves throughput.

**Decision:** park within-island threading with this barrier policy. Do not enable a supported opt-in or expand threading to collision, preparation or callbacks. If coarse independent-island work merits a future trial, first confirm the largest scalar case with a clean tail control and budget for aggregate CPU and memory. Preserve exact dependency checks and the no-pool baseline; use [#46](https://github.com/vibloteket/munk2d/issues/46) quality controls and [#47](https://github.com/vibloteket/munk2d/issues/47) full-frame attribution rather than a kernel-only comparison. This result is not a comparison with Box2D, a platform-wide conclusion, or a recommendation to ship a threshold.

## Replay

From the repository root, on Linux x86-64 AVX2 with Bash, CMake, GCC, Bun and Python 3, set `D` to a new absolute scratch directory. The script archives the pinned ancestor and patches only that copy. Neither the prototype nor its API are in a normal build.

```sh
mkdir -p "$D"
for m in stock opt witness noavx asan ubsan tsan; do
  bash benchmarks/scheduler12/build.sh "$D/$m" "$m" >"$D/$m-build.log" 2>&1
done
python3 benchmarks/scheduler12/qualify.py "$D"
python3 benchmarks/scheduler12/timing.py "$D" >"$D/summary.json"  # fresh campaign only; ~2 minutes here
```

For offline evidence replay (no simulation binaries in the archive):

```sh
bash benchmarks/scheduler12/replay.sh /absolute/path/to/empty-scratch
```
