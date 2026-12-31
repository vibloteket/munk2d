# #57 island lifecycle: native single-caller evidence

**Decision:** retain the implementation on the existing engine. This fixes wake
correctness and large-island lifecycle cost, not general awake throughput. The
released control (2.4.2, `49cbdfbcecb4efd7d2afdba6049011e47476c0c3`) already
sleeps, so most of the settled saving below is **sleep on vs off**, not a new
speedup over 2.4.2. No Box2D, browser, ARM, worker, or end-to-end Python
performance claim. See [graph, wake and #12 scheduling semantics](../../docs/simulation-islands.md).

## Timing and memory (#38)

Linux x86-64, Core i5-12400T, GCC 15.2, CPU 2 (SMT sibling not reserved), double
precision, baseline solver, BBTree, 120 Hz, 30 iterations, slop 0.005. Five
fresh-process pairs, alternating base/candidate order per trial. Each process
captures 36 startup steps, advances another 720 steps, measures 600 settled
steps, then measures twelve `impulse + one step` samples (four simulated seconds
between disturbances). The awake controls use the exact same step/quality
settings, either with infinite sleep threshold (disabled) or with an unreachable
finite threshold. When sleeping is enabled use threshold 0.4 s, idle speed
0.01. Assertions check numerical bounds, number of sleepers, and that each
disturbance wakes the targeted group and leaves unrelated groups alone. Startup
includes first-step buffer allocation, not world construction.

Median of five per-process medians in µs (whole step, except as noted):

| Fixture | Awake, disabled: 2.4.2 → #57 | #57 awake, timer enabled | #57 startup, sleep enabled | Settled asleep: 2.4.2 → #57 | Wake + step: 2.4.2 → #57 |
|---|---:|---:|---:|---:|---:|
| Tiny, one disk | 0.598 → 0.620 | 0.607 | 0.610 | 0.057 → 0.059 | 0.207 → 0.208 |
| 24 stacks × 6 boxes | 191.121 → 191.068 | 191.992 | 191.978 | 0.057 → 0.059 | 8.946 → 8.997 |
| 24 pinned mechanisms × 12 links | 116.980 → 116.867 | 118.872 | 119.125 | 0.059 → 0.062 | 5.025 → 5.163 |
| 256 disks, one disturbance at a time | 101.142 → 102.226 | 103.110 | 102.656 | 0.057 → 0.059 | 1.103 → 1.083 |

Candidate process CPU µs/sample (median of means), and peak process RSS in KiB
(median of observed high-water marks). Sleep RSS is *not* resident memory
allocated specifically for sleeping; it includes startup, retained pools,
program, allocator and measurement overhead.

| Fixture | CPU awake / asleep / wake | RSS awake / asleep (candidate) | RSS awake / asleep (2.4.2) | Candidate awake p99 / worst wake (µs) |
|---|---:|---:|---:|---:|
| Tiny | 0.660 / 0.076 / 0.499 | 2784 / 2796 | 2808 / 2832 | 0.695 / 0.907 |
| Stacks | 195.040 / 0.076 / 9.579 | 2876 / 3040 | 2816 / 3032 | 233.013 / 12.231 |
| Mechanisms | 118.292 / 0.079 / 5.452 | 2724 / 2728 | 2812 / 2832 | 133.489 / 6.523 |
| Sparse | 104.326 / 0.076 / 1.267 | 3060 / 2984 | 3068 / 3036 | 126.629 / 1.226 |

The tiny awake median costs another 22 ns; sparse median +1.1%, sparse p99
+11.0% and stack p99 +7.0% on this host. One candidate awake stack sample
reached 3.834 ms; keep the raw tail rather than attributing that single spike
without a profile. Quiet-step numbers are close to clock overhead (not
subtracted). The settled all-dormant screen gives the favorable bound, not a
mixed-world scaling claim. Wake timings are a sparse external impulse, not a
collision-triggered mass wake; wake-step spike relative to the settled median
is visible in the table. The focused regression separately exercises in-step
collision wakes. Exact struct sizes on this host, base → candidate: body
272 → 288 B, space 568 → 592 B (includes embedded static body), arbiter 184 B,
constraint 104 B, contact 96 B (last three unchanged). Discovery refresh uses a
lazy pointer array whose high-water capacity follows the number of restored
contacts; locked wake queue occupancy is one pointer per island.

The existing shape-free manual lifecycle harness measures bookkeeping in
isolation. At 1k / 10k / 20k bodies, median work per group of five parks was
0.225 / 16.220 / 62.038 ms on 2.4.2, versus 0.041 / 0.654 / 1.318 ms on #57;
order hashes match. This does not measure total collision or solver work.
The 20k-member connected automatic-sleep test executes three full sleep/wake
cycles without stack recursion.

## Correctness and repeatability

- **#41 and #43:** all 5,733 equal-duration checkpoints and 441 probe rows,
  plus 63 short and 1,260 long precision rows (15 s and 300 s), match the
  released comparator byte for byte with sleeping disabled. Ordinary/strict
  positive controls and deliberately under-resolved/quantized controls retain
  their expected outcomes. Original scalar, packet scalar and AVX2 were run;
  packet scalar/AVX2 agree within their common schedule. No convergence claim
  for a different worker schedule.
- **Sleep enabled:** all five trials reproduced their checkpoint digests per
  scene/mode/window within each build. Both always-awake modes also match
  across the builds. The stacks/mechanisms repeat at origin and at coordinates
  translated by 10⁹: 300 simulated seconds dormant, then twelve wake/recovery
  cycles. Repeat traces match per origin/configuration, not across translations.
  Independent floor support depth after wake stayed below 0.000753 lengths;
  maximum pin error stayed below 0.001764 lengths. All bodies returned to sleep
  in four seconds or less per disturbance. The harness independently checks
  plane support and anchor distance from poses; the native impact test also
  checks circle overlap independently of contact reporting. Stack and mechanism
  sleep-enabled digests need not match 2.4.2: component traversal/order and
  the anti-resleep grace interval intentionally differ.
- **#42:** pinned oracle plus dropped-pair, dropped-contact and flipped-normal
  controls. Base and candidate outputs are byte-identical (851 steps and
  19,330 pair checks per index). Strict mode still fails the pre-existing
  off-center capsule/circle normal and the swapped distance fixture; this is
  **no new deviation**, not a strict geometry pass or CCD claim. New BBTree
  and spatial hash cases check existing/new support neighborhoods, kinematic
  motion, filter/sensor edits, queries and same-step impact propagation.
- **#44:** native decision probe passes nine cases in each solver mode;
  fixes reversed removal `separate` orientation. Pymunk 7.4.0 rebuilt with
  this engine: 238 tests, 2 skips. Its focused Python probe still finds the
  two known binding problems (two-point writes and begin veto lost on
  copy/pickle); no new binding API/serialization promise. Nested queries,
  wake during pre/post-solve, cache restoration, same-step veto on a
  restored contact, and deferred work are covered in native tests.
- Release: 32 CTests including benchmark smoke tests. Debug ASan/UBSan:
  27 CTests; Release without AVX2: 27 CTests. HastySpace lifecycle exercised
  with one thread; worker scheduling belongs to #12.

## Reproduction

`windows.csv`, `recovery.csv` and `lifecycle.csv` retain per-trial aggregate
samples (not histograms of individual steps). To repeat locally:

```bash
git worktree add --detach /tmp/munk57-base 49cbdfbcecb4efd7d2afdba6049011e47476c0c3
for src in /tmp/munk57-base "$PWD"; do
  cmake -S "$src" -B "$src/build-57" -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_FLAGS='-ffp-contract=off -march=x86-64 -mtune=generic' \
    -DBUILD_DEMOS=OFF -DBUILD_TESTING=ON -DBUILD_BENCHMARKS=ON \
    -DBUILD_SHARED=OFF -DFORCE_CLANG_BLOCKS=OFF -DMUNK2D_ENABLE_LTO=OFF
  cmake --build "$src/build-57" -j4
  ctest --test-dir "$src/build-57" --output-on-failure
  cc -O3 -DNDEBUG -I"$src/include" benchmarks/tools/sleep-wake-lifecycle.c \
    "$src/build-57/src/libchipmunk.a" -lm -pthread -o /tmp/munk57-lifecycle
  for n in 1000 10000 20000; do
    for rep in 1 2 3; do taskset -c 2 /tmp/munk57-lifecycle sleep "$n" 5; done
  done
done
ISLAND_CPU=2 bash benchmarks/tools/run-island-windows.sh \
  /tmp/munk57-base /tmp/munk57-base/build-57 "$PWD" "$PWD/build-57" /tmp/island-windows
bash benchmarks/islands-57/run-controls.sh \
  /tmp/munk57-base /tmp/munk57-base/build-57 "$PWD" "$PWD/build-57" /tmp/island-controls
```

The controls use Bun for the original checkers and x86 AVX2. The small
`control-inputs.tar.gz` archive contains unmodified test inputs from the local
#41/#43 (`38e0a12b58299af560e285bc918dce0647789932`), #42
(`45494ff1a35ea501bdce2456de8ad6c7529c7105`) and #44
(`5c70c1a1ec86c366a33fe2e596c58c8ca4c8a34c`) research commits, so the replay
doesn't depend on those branches being published. `run-controls.sh` leaves
raw traces and the verdicts in the output directory. With a disposable checkout
of Pymunk at `55810ebb09ca9cf82f3893af863202953ac626b6`, replace its `Munk2D`
`include` and `src` with this candidate, use `python setup.py build_ext --inplace`,
then `python -m unittest discover -s pymunk/tests`. Set `PYMUNK_DIR` and `PYTHON`
for the optional #44 binding probe. Use a virtual environment with CFFI and
setuptools; tested with CPython 3.13.18 and CFFI 2.1.1.
