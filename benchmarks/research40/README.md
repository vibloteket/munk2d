# #40 — Full MunkBench v5 screen against master

**No general winner.** All 26 stock scenarios are accounted for at all three stock sizes. At the same stock stepping settings, C69 was strongest on the one comparable workload, `SlowExplosion`. C196 accelerated several isolated joint workloads, but took **12.1×** as long on `FallingCircles` and **4.5×** as long on `BigMobile` as current master. Neither build replaces master on this evidence.

## Coverage

78 scene/profile cases per build; the complete outcome and failure reason for each is in `coverage.json` in the [evidence archive](evidence.tar.xz). The original scene constructors and stock iteration/duration schedules are shared. Prototypes use 4,096 slots; C69 was originally timed at 256 on its research fixtures, so this is not a reproduction of historical C69 ratios.

| Build | Qualified | v5 behavior failure | Engine refused a step | Unsupported input or capacity |
|---|---:|---:|---:|---:|
| `master` `58a90929` | 75 | 3 | 0 | 0 |
| C69 `ee771317` | 2 | 4 | 2 | 70 |
| C196 `72379a37` | 27 | 11 | 2 | 38 |

- Master itself missed the sleep-at-frame-50 requirement in extended `SleepWake`, and the gear-error limit in reference and extended `ConstraintMix`. No relaxation or speed claim for those cells.
- `Tumbler`, `Multifixture`, and `FrictionalPyramid` need finite rounded segments, which these prototype pins do not express. `CollisionCallbacks` needs the full handler chain and restitution semantics, and `SurfaceVelocity` and `SleepWake` have corresponding capability gaps. No scene was simplified. `N2` ran but failed the envelope at smoke and refused the first frame at both larger sizes; `AddPair` ran but failed all three sizes. `FallingSquares` had no qualifying prototype result. C196 handles all eight isolated constraint types at smoke and reference, with some extended cases too large. C69 does not implement these joint rows or finite static-body shapes. See individual v5 reports for failures.

## Qualified timings

17 direct contrasts (each eight fresh pairs plus eight same-denominator controls), 544 processes, 400,000 measured frames. One caller on Intel i5-12400T CPU 4, no increase in recorded cgroup throttle events; AVX2 requested on master, including stock fallback. The stock packet path was selected on 1,222/1,300 `FallingCircles` frames; C196 observed wide work there. Neither research build solved contacts in qualified `SlowExplosion`, so that result is **not** an AVX2 solver win. Absolute times are medians of process means; percentages are paired medians. Negative favors the candidate. Asterisk means unsupported tail measurement by the predeclared controls.

| Scenario | Size | Candidate / comparator | Mean µs (comparator → candidate) | Δ wall | Faster pairs | Δ p99 |
|---|---:|---|---:|---:|---:|---:|
| BigMobile | 6 | c196/master | 40.84 → 184.99 | +352.1% | 0/8 | +210.4% |
| DampedRotarySpringConstraints | 1000 | c196/master | 74.42 → 64.31 | -13.1% | 8/8 | -10.3% |
| DampedSpringConstraints | 500 | c196/master | 60.72 → 56.59 | -6.6% | 8/8 | -4.3% |
| DampedSpringConstraints | 2000 | c196/master | 451.56 → 223.64 | -50.6% | 8/8 | -45.6% |
| FallingCircles | 50 | c196/master | 188.40 → 2309.06 | +1108.5% | 0/8 | +812.1% |
| GearConstraints | 1000 | c196/master | 83.28 → 84.27 | +1.9% | 2/8 | +3.2% |
| GrooveConstraints | 500 | c196/master | 67.69 → 83.34 | +22.2% | 0/8 | +21.4% |
| GrooveConstraints | 2000 | c196/master | 454.57 → 331.51 | -27.5% | 8/8 | -27.5% |
| PivotConstraints | 500 | c196/master | 59.56 → 65.32 | +9.8% | 0/8 | +11.7% |
| PivotConstraints | 2000 | c196/master | 419.51 → 261.18 | -38.0% | 8/8 | -37.0% |
| RatchetConstraints | 1000 | c196/master | 57.01 → 32.08 | -42.3% | 8/8 | -16.5% |
| RotaryLimitConstraints | 1000 | c196/master | 54.80 → 29.90 | -45.4% | 8/8 | -17.1% |
| SlideConstraints | 500 | c196/master | 46.99 → 52.26 | +10.5% | 1/8 | +28.4% |
| SlideConstraints | 2000 | c196/master | 295.30 → 208.95 | -28.6% | 8/8 | -20.1%* |
| SlowExplosion | 1000 | c196/c69 | 25.43 → 58.16 | +127.1% | 0/8 | +128.9% |
| SlowExplosion | 1000 | c196/master | 52.42 → 57.45 | +10.5% | 1/8 | -55.7% |
| SlowExplosion | 1000 | c69/master | 52.80 → 25.30 | -52.3% | 8/8 | -80.6% |

CPU broadly tracked wall on this one-caller panel. Full setup/import, CPU, tails, paired controls, raw frame times and peak RSS are in `scorecard.json` and `timing/`. For example, `FallingCircles` peak RSS was 4,434 → 10,390 KiB; the prototype figure includes its fixture shadow and is not an engine-only memory estimate. `GearConstraints` has no supported directional wall finding under the ≥3% and sign rules. `SlowExplosion` shows why wall and tail should stay separate: C196 was slower on mean but had a lower p99 than master, while C69 beat both on mean. Isolated joints sometimes cross over with size, but do not predict mixed-joint or application performance.

**Next:** If the goal is a better shipped engine, profile the direct `FallingCircles` regression first: witness actual candidate pairs, discovery route and fixed-capacity costs on both builds before changing the algorithm. The current panel does not isolate a cause and the C197 lazy hint-shadow result cannot explain a 12× gap on a scene with a polygon floor. Keep the bounded hint-shadow trial separate. For wider prototype coverage, the first useful missing capability is exact finite segments, not a locally simplified `Tumbler` or a claim based on the eight isolated joint cases. No acceptance, #61 reopening, or Box2D ranking follows from this screen.

## Replay / rebuild

From the repository root, `bash benchmarks/research40/verify.sh` checks the archive, classification records, timing fingerprints and regenerates the scorecard without executing archived simulation binaries. The archive has no simulation binaries. See [protocol](protocol.md) for admission, limits and pairing. A fresh run needs the pinned C69 generated headers (from its `benchmarks/c69/build.sh`) and C196's prepared `build/pins/84` inputs (from the C196 evidence package). Use a new directory:

```sh
bash benchmarks/research40/build.sh "$D" "$C69_WORKTREE" "$C196_WORKTREE"
python3 benchmarks/research40/panel.py "$D" qualify
python3 benchmarks/research40/panel.py "$D" time
```
