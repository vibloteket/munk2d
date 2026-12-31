# Equal-duration physical reference v1 — #41

This opt-in experiment reuses the 21 fixtures in `test_contact_solver_quality.c`.
The no-argument CTest still runs its original fixed-step checks and limits.
No code in the simulation library or MunkBench protocol changes. This is a
quality experiment, not a timed run or a Box2D comparison.

## Reproduction

Base: Munk2D 2.4.1 `47e051689dcd747ad0cc329669d0768767279101` plus these test files.
On Linux x86-64, GCC 15.2, Bun 1.4.5, from the project root:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS=-ffp-contract=off \
  -DBUILD_DEMOS=OFF -DBUILD_SHARED=OFF -DBUILD_STATIC=ON -DBUILD_TESTING=ON \
  -DBUILD_BENCHMARKS=ON -DMUNK2D_ENABLE_LTO=OFF
cmake --build build -j 3
ctest --test-dir build --output-on-failure
build/tests/chipmunk_contact_solver_quality_tests --equal-duration > build/quality.csv
bun tests/check-quality.ts build/quality.csv --reference > build/summary.json
```

Double precision only. Repeat in another build directory with
`-DMUNK2D_ENABLE_AVX2_CONTACT_SOLVER=OFF` to exercise the one-mode path on x86.
`--reference` requires both positive controls (1×10 ordinary and 4×10 strict)
and the failed unit stack height check in the intentionally weak 1×1 control.
Without that option, the checker validates data integrity and reports both
levels for every configuration rather than requiring candidates to reproduce
a known failure. Check `ordinary`, `strict` and `failures` in the output;
a zero exit status alone is not qualification of every configuration.

## What the numbers mean

- One outer frame is 1/60 s. N×I means N complete steps of 1/(60N) s with I
  iterations each. All inputs are initialized at time zero. Stacks run 15 s,
  slides 5 s, and impacts 1.5 s in every configuration. Sleeping is disabled.
  Record cumulative peaks every 0.5 s and sample geometry after **every** step.
  Tail metrics are maxima during the last 2 s (whole run for impacts, which
  have no resting criteria). Peak metrics can depend on sampling phase.
- Field `mode`: 0 original scalar; 1 scalar kernel with the packet schedule;
  2 optional SIMD backend (AVX2 in this reference). Modes 1 and 2 require exact
  equality of recorded metrics and counts, not equivalence to mode 0. Packet
  step counts verify the path was used, not lane utilization. No worker pool.
- IDs 0–5, 6–11 and 12–17 repeat at length scales 0.01, 1 and 100: stack,
  center-pinned stack, slide, elastic collision, elastic collision with 10^6
  mass ratio, restitution 0.5. IDs 18–20 add a 10^9 stack offset and two
  common-velocity boosts. `position` is absolute error from expected stack
  heights (including 1.02 pin spacing) or analytical slide distance 1.6.
- Distances are in side lengths or diameters, speeds in those lengths per
  second, spin in rad/s. Pin errors measure absolute deviation from rest
  length. Impact velocity errors are measured against analytical final x
  velocities. Energy error uses the center-of-mass frame and expected e²
  retention, divided by initial relative energy. Momentum error uses the
  initial relative speed times total mass. Friction excess uses the original
  impulse cone diagnostic.
- Independent depth: check every body pair with circle distance or a four-axis
  separating-axis calculation for equal squares, plus vertical support against
  the flat floor under the boxes. This uses body poses and known fixture sizes,
  not engine-reported contact pairs. The floor is treated as an infinite plane
  within the intended fixture domain. This is not a continuous collision test;
  entirely missed between-step crossings remain a separate concern (#42).

CSV header: `quality-v1,modeCount`. Following rows:

```text
checkpoint,mode,N,I,id,outerFrame,depth,pin,reported
probe,mode,N,I,id,label,scale,steps,contactCallbacks,packetSteps,invalid,depth,tailDepth,reported,tailReported,tailSpeed,tailSpin,pin,tailPin,frictionExcess,position,velocity,energy,momentum
```

`reported` refers to solver contacts; `depth` is independently reconstructed.
Unused output fields are zero; only applicable criteria are listed in
`quality-v1.json`. The checker checks row order, step counts, increasing
checkpoint maxima, finite metrics, actual contacts, packet use and controls.

## Interpreting the reference

The two sets of limits were calibrated using a release diagnostic sweep before
ranking performance, not chosen independently of the release data. They are
provisional regression budgets for these fixtures, not a universal definition
of physics quality. They retain separate tolerances for ordinary and demanding
use. Do not silently relax one to promote a faster variant. Review the raw errors
as well as the classifications and version any policy change.

`quality-v1-reference.csv` records the release probe results for the two
reference configurations in all three modes (probe rows only; not checker input).
The raw sweep with checkpoints is retained separately. Compare the fastest
qualifying settings only after broader collision, precision and feature testing.

## Release sweep results

These are worst observed original-scalar errors over the applicable fixtures.
All three modes gave the same pass/fail verdicts, not necessarily the same
errors. Depth, pin error and slide distance error are in fixture lengths;
late speed is in fixture lengths per second.

| Steps × iterations | Stack peak depth | Stack late speed | Peak pin error | Slide distance error | Ordinary / strict |
|---|---:|---:|---:|---:|---|
| 1×10 | 0.02155 | 0.01560 | 0.005590 | 0.03473 | Pass / fail |
| 2×5 | 0.02206 | 0.003371 | 0.005210 | 0.01698 | Pass / fail |
| 2×10 | 0.02222 | 0.001073 | 0.002945 | 0.01702 | Pass / fail |
| 4×2 | 0.008305 | 0.2805 | 0.004268 | 0.008362 | Fail / fail |
| 4×5 | 0.008349 | 0.0003770 | 0.002252 | 0.008412 | Pass / fail |
| 4×10 | 0.008421 | 0.000002826 | 0.001309 | 0.008421 | Pass / pass |
| 1×1 | 0.2484 | 1.458 | 0.09027 | 0.01680 | Fail / fail |

At 4×2 penetration was lower than at 1×10, but residual motion failed the
ordinary limit (0.025 lengths/s). At 1×1 the unit stack missed its expected
height by about seven side lengths. Peak impact overlap dropped from 0.06667
at 1×10 to 0.01667 at 4×10, while normalized scalar impact energy and momentum
errors were below 5e-16 and 6e-17 in both. The near-zero overlap at 2× is
sampling-phase dependent, not evidence that coarser steps converge faster.

Replay the raw sweeps and summaries from [quality-v1-evidence.tar.gz](quality-v1-evidence.tar.gz):

```sh
archive_dir=$(mktemp -d)
tar -xzf tests/quality-v1-evidence.tar.gz -C "$archive_dir"
(cd "$archive_dir" && sha256sum --quiet -c SHA256SUMS)
bun tests/check-quality.ts "$archive_dir/quality.csv" --reference > "$archive_dir/replay.json"
cmp "$archive_dir/replay.json" "$archive_dir/summary.json"
bun tests/check-quality.ts "$archive_dir/disabled.csv" --reference > "$archive_dir/replay-scalar.json"
cmp "$archive_dir/replay-scalar.json" "$archive_dir/disabled.json"
```
