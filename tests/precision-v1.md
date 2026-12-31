# Precision and long runs v1 — #43

All 20 ordinary cases met the declared limits at 15 and 300 simulated seconds in each of the three x86 modes. The 21st case is a required failure. There is measurable drift even in double precision; preserving the ability to model small local motion matters more than the name of the storage type. These are diagnostic results, not timings or evidence that arbitrary scenes are stable.

## Reproduction

Engine pin: master `cc2905137d07a5c0e55ac6cce9236bfbc760fe37`; apply this test-only patch. Reference: Linux x86-64, GCC 15.2, Bun 1.5.0, doubles. From the repository root:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS=-ffp-contract=off \
  -DBUILD_DEMOS=OFF -DBUILD_SHARED=OFF -DBUILD_STATIC=ON -DBUILD_TESTING=ON \
  -DBUILD_BENCHMARKS=ON -DMUNK2D_ENABLE_LTO=OFF
cmake --build build -j4
ctest --test-dir build --output-on-failure
exe=build/tests/chipmunk_contact_solver_quality_tests
"$exe" --precision-short > build/short.csv
"$exe" --precision-long > build/long.csv
bun tests/check-precision.ts build/short.csv build/long.csv > build/summary.json
bun tests/test-precision-checker.ts build/short.csv build/long.csv
"$exe" --equal-duration > build/quality.csv
bun tests/check-quality.ts build/quality.csv --reference > build/quality.json
```

For a quick screen pass only the short CSV to the checker. For a scalar-only x86 build use a fresh directory and add `-DMUNK2D_ENABLE_AVX2_CONTACT_SOLVER=OFF`; omit the mutation test which requires three modes. The test binary produces measurements; the checker enforces the budgets. It exits nonzero on invalid data, missing control failure or a budget violation in any ordinary case. The combined check also requires the first 15 s window of each long run to reproduce its independent short run exactly. This is a local repeatability check, not a portable bitwise requirement.

## Protocol and limits

Each run starts from fresh state, uses 240 complete steps/s, ten iterations per step, no sleeping, and 3,600 or 72,000 steps. All diagnostics run on the calling thread. Modes 0/1/2 mean original scalar, scalar kernel with packet schedule, and AVX2 here. The last two must match recorded data exactly on this build. Packet counts measure schedule use, not vector lane occupancy. Free motion and the rotor have no contact work. Impacts used one packet step per run; there is no inference about sustained SIMD performance.

`precision-v1.json` lists `(scale s, origin o, common x velocity b)` per variant and the provisional upper bounds, fixed before the saved runs. Compare with the same physical reference after subtracting `(o + b t, o)` from position and `(b,0)` from velocity, then dividing by s. The moving x origin is evaluated in `long double` where available; the engine remains double. The reference does not integrate a second trajectory. Normalization uses length units per fixture, seconds, and radians. Relative kinetic energy is translational in the pair COM frame: the reduced mass cancels in the ratio of squared relative speeds. It is not world-frame energy or angular energy.

| Fixture | Independent expectation and variants | Maximum accepted error |
|---|---|---|
| Drift | One free body at 0.0024 lengths/s, or 0.00001 per step. s=1, 0.01, 100; also s=1 at o=10⁹. | Position error / expected travel ≤0.01; speed error ≤10⁻¹⁰. Absolute position error also recorded. |
| Rotor | Two equal masses joined at centers by a length-2 pin. Ideal positions ±(cos(t/2), sin(t/2)); velocities are their derivatives. Three scales, plus o=10⁶ or b=10³ at unit scale. | Position 0.1, velocity 0.025, relative energy 0.005, pin gap 0.001. |
| Impact | Eight independent elastic pairs of diameter 1, masses 1 and 10⁶. Starts at x=±1 with speeds ∓2, meeting at 0.25 s. Three scales plus o=10⁹, b=10⁵ or b=10⁸, separately. | Position 0.04, velocity 0.0001, relative energy 0.0001, overlap 0.02. |
| Stack | #41's 16 boxes, two columns under gravity −10; height target 0.5 + row. Three scales and o=10⁹. | Rest height 0.05, peak/rest overlap 0.01/0.006, rest speed and spin 10⁻⁵ each. |
| Pin | Same unit scene, center pins, height target 0.5 + 1.02 × row. | Rest height 0.2, peak/rest overlap 0.007/0.003, speed and spin 10⁻⁵ each, peak/rest pin gap 0.002/10⁻⁶. |

For impacts, after contact the x velocities are `2 − 8×10⁶/1000001` and `−2 + 8/1000001`. Compare positions to the two straight segments meeting at the analytical collision time; omit only steps 60 and 61 from velocity comparisons because discrete detection may occur on either. The position allowance includes about 8/240 of a diameter from one step of collision timing error. Impact error is therefore not pure floating-point error. Stack heights are engineering targets, not exact static equilibria. For both stacks the rest measurements cover the last two seconds of **every** 15 s window. Depth uses #41's independent floor and square SAT or circle geometry; pin gap is absolute center distance minus rest length in magnitude. Body state and contact impulses are checked for nonfinite values, with the original contact friction bound of 10⁻⁶.

**Negative control:** repeat the translated drift, but round only x to binary32 after every step. This deliberately discards tiny increments at 10⁹. Require travel error fraction 1 and displacement error equal to the full expected distance in every window. This is not a float engine build or an argument against local-coordinate storage. Ten additional corruptions of saved data test the checker, including a missing control, an over-budget result and mismatched packet data.

## What the long run exposed

| Quantity | At 15 s (peak) | Through 300 s (peak) |
|---|---:|---:|
| Unit drift, origin 0, position error | 1.10×10⁻¹⁵ | 6.42×10⁻¹³ |
| Unit drift, origin 10⁹, position error | 0.00004889 | 0.00097778 |
| Same with deliberate rounding | 0.036 | 0.72 |
| Unit rotor, position error | 0.001236 | 0.024913 |
| Impact, boost 10⁸, position error | 0.033333 | 0.033824 |

Original scalar values. At 10⁹ each 10⁻⁵ increment rounds to 84 binary64 spacings of 2⁻²³, giving the observed 0.1358% travel error. The rotor's position error grew roughly twentyfold despite its unit-scale energy ratio remaining near 0.99983419 at both endpoints. Across rotor variants peak pin gap stayed below 0.000167. The largest boosted impact position error occurred at tick 10,307 (42.946 s), not at the end. Across modes, unpinned stack rest speed peaked below 2.83×10⁻⁶ and the pinned stack's peak pin error was 0.001310 or less. These limits characterize this time horizon, not indefinite phase accuracy.

## Data layout and verification

Header: protocol, Hz, iterations, seconds, modes. Each row: mode, scene, scale, origin, boost, quantize flag, ending tick, cumulative post-solve count, cumulative packet steps, end-of-window mean pair energy ratio, then `(peak, first tick attaining peak)` for position, velocity, absolute relative energy error, pin gap, depth, rest speed, rest spin, rest depth, rest pin gap and travel error fraction. Ticks are absolute and one-based. An unused metric is `(0,0)`. Peaks reset every 3,600 ticks. The JSON summary retains per-case worst ticks and first/final window energy ratios. Raw rows preserve intermediate trends.

Reference checks: 63 short and 1,260 long windows, including all six negative-control runs. All 441 packet-scalar rows matched AVX2 apart from mode. The AVX2-disabled build reproduced all 441 original-scalar rows. The pre-existing #41 equal-duration CSV and summary were unchanged byte for byte; all 32 CTests passed in each build. The ten checker mutations were rejected. No mobile, worker, alternate timestep or performance claims follow from these runs.

The [failure triage](../benchmarks/precision/README.md) is a separate untimed replay of the original #48 and #46 pins and limits. It does not change the v1 precision matrix. Fresh short/long CSVs and checker output are archived with the triage; `bash tests/replay-precision.sh NEW_OUTPUT_DIR` reproduces the suite, including a byte-identical check against #41's archived equal-duration run (requires the #41 evidence commit).
