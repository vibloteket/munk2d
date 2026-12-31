# #43: precision and stability qualification

The [15 s and 300 s precision suite](../../tests/precision-v1.md) passed for the 20 ordinary cases on the pinned master, with all rounding controls detected. **Neither historical benchmark failure can be cleared as a precision artifact.** Keep both original limits and both unqualified cells.

## Replay

```sh
# Fetch immutable evidence history if not already present.
git fetch origin research/41-equal-duration research/46-matched research/48-coverage-pilot
# BOX is a clean Box2D v3.2.0 checkout at 178495ba35695aefe9c321e569d2277f06db3b90.
bash tests/replay-precision.sh /tmp/precision43
bash benchmarks/precision/triage.sh "$BOX" /tmp/triage43
mkdir /tmp/recorded43
tar -xzf benchmarks/precision/evidence.tar.gz -C /tmp/recorded43
(cd /tmp/recorded43 && sha256sum --quiet -c SHA256SUMS)
diff -r /tmp/recorded43/precision /tmp/precision43
diff -r /tmp/recorded43/triage /tmp/triage43
```

The archive records Linux x86-64, GCC 15.2, Bun 1.5.0 and fixed source pins. Reproduction requires that toolchain for byte comparison. All stock checkpoint summaries for ConstraintMix and 26 host friction8 rows (both modes) matched the earlier archives byte for byte with the same build settings. Diagnostic variants are not admissions, timing measurements, or cross-platform results. Raw CSV/JSON preserves per-scene failures, frame IDs and worst checkpoints. The #43 precision matrix preserved the exact #41 replay and scalar-vs-packet-schedule checks. CTest 32/32 with AVX2 available and 32/32 with it compiled out; ten malformed or false-pass controls rejected. The independent stock triage was rebuilt twice with identical output.

## ConstraintMix — #48, stock Munk2D 2.4.1

600 outer frames at 60 Hz (10 s), original fixture, 10 iterations, double, baseline contact solver, wake event on outer frame 180. The unmodified v5 limits apply at frame 600. The diagnostic reads the very same constructors, events and error functions. It retains each kind's peak and, for the worst final joint, the first peak frame, sleep history, body type and final arbiter counts. Shorter steps are complete engine steps within one outer frame; these are not a pure solver convergence comparison. Removing sleep also removes the conditional wake impulse, so that comparison cannot isolate sleep alone.

| Size | Stock failures (actual / original limit) |
|---|---|
| 100 | None |
| 500 | Gear 0.00143155 / 0.00001 |
| 2,000 | Slide 0.10353 / 0.1; groove 0.11216 / 0.1; gear 0.02261 / 0.00001; rotary limit 0.10095 / 0.05; pin 0.200607 / 0.2 |

- At 500, using 2 or 4 full steps per frame with 10 iterations each cleared the limits in this diagnostic. At 2,000, 4×10 improved gear error to 0.00697 but still failed gear, groove and spring. At stock step size, 20/40 iterations did not consistently help: size 500's gear drops to 0.0000774 at 20, then rises to 0.01337 at 40 (a different joint, asleep at the end). Treat iteration effects as coupled to contact, trajectories and sleep, not monotonic convergence.
- Translating along x by 10⁶ or 10⁹ changes the worst offenders and does not produce a monotonic error trend. The original failures already occur at ordinary coordinates. Disabling sleep did not clear either larger size. Starting transforms already violate some constraints, including the gear (original peak ≈0.716 rad), so peak vs final are different questions.
- The worst stock final gear joints (IDs 53 and 1823) each join a kinematic endpoint to an awake dynamic body with three final arbiters. Neither has a recorded sleeping frame in the stock run. At size 2,000 the worst pin (1728) has no final arbiters; that is not evidence that it never collided. A heavily coupled scene and a stringent final residual are consistent with the results. This diagnostic does not establish a missed or stale contact under #42, or isolate an engine defect in the joint solver.

## friction8 — #46, Munk2D 2.4.2 and Box2D 3.2.0

Same 36 squares, gravity −100, 900 frames at 60 Hz, last 120 for settled metrics, native scalar and SIMD, sleeping off. Use original matched-v1 independent square SAT and floor depths, normalized by side. Keep ordinary peak limit 0.03 and strict 0.01 (and every other v1 limit). Box2D uses internal substeps; a Munk2D pass is a full step. The extra rows change only x origin, full steps/internal substeps, or Munk2D iterations; they are outside the original comparison roster.

| Scalar control | Peak | Rest | Final height error |
|---|---:|---:|---:|
| Munk 1×10 | 0.20989 | 0.00556 | 0.03749 |
| Munk 1×40 | 0.22654 | 0.00556 | 0.04444 |
| Munk 4×10 | 0.06080 | 0.00556 | 0.04028 |
| Munk 8×10 | 0.03354 | 0.00556 | 0.04016 |
| Box 1 substep | 0.33183 | 0.23592 | 0.96997 |
| Box 4 substeps | 0.19214 | 0.02064 | 0.07986 |
| Box 8 substeps | 0.19015 | 0.02134 | 0.08158 |

Every stock row fails peak; no diagnostic row qualifies either. At 1×10, moving x by 10⁶ changes the Munk peak by less than 2×10⁻¹³. Box peak stays near 0.33 but shifts in time and its rest depth changes; the untranslated run already fails badly. The Munk maximum is a body pair at frame 12 (IDs 35 and 34, zero-based scene insertion order), not the floor or settled jitter. Box's one-substep peak is also a body pair (33/30 at frame 14). The startup drop and pile loading dominate these probes. More complete Munk steps reduced the failure; more iterations alone did not. Box internal substeps improved settled overlap but did not make startup peak qualify. Pose overlap alone cannot decide whether any contributing pair had a missed, late, or valid-but-deep contact. The offset checks do not prove equivalence of the trajectories.

## Follow-up

For ConstraintMix, isolate the two worst gear pairs with scripted contact loads and use #42 to grade contacts during the offending windows; keep no-contact and no-sleep controls. For friction8, trace the witnessed pairs at each collision refresh during startup before considering a different integration/refresh mode or a separately named benchmark fixture. Until then neither case ranks. Nothing here changes engine defaults, precision, benchmark weights, or error thresholds.
