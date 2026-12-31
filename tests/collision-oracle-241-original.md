# Collision oracle — #42, Munk2D 2.4.1

Archived report for the original test sources at `45494ff1`; run its commands from that revision only. Use `collision-oracle.md` for the completed #42 panel.

**No missed eligible candidate or strict overlap in these sampled worlds. Two independent geometry problems remain.** One concerns the contact normal in the step and direct query paths; the other concerns the sign returned by `cpShapesCollide` when the shape order is reversed. Neither is a failure of the broad phase. This is diagnostic test code only.

## Reproduction

Base `47e051689dcd747ad0cc329669d0768767279101`. Reference environment: Linux x86-64, GCC 15.2, double precision, contraction off, no LTO, baseline contact solver, one caller. Run from the repository root with this test patch applied:

```sh
cmake -S . -B build -DBUILD_DEMOS=OFF -DBUILD_SHARED=OFF -DBUILD_STATIC=ON \
  -DBUILD_TESTING=ON -DBUILD_BENCHMARKS=ON -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_FLAGS=-ffp-contract=off -DMUNK2D_ENABLE_LTO=OFF
cmake --build build -j4
ctest --test-dir build --output-on-failure
cmake --build build -j4 --target test_collision_oracle circle_capsule_repro
bash tests/check-collision.sh build/tests --reference
bash tests/check-collision.sh build/tests --strict
```

The 28 existing tests pass both before and after the patch. The two new executables are opt-in, not counted as CTest passes. Run either directly to see CSV on stdout and diagnostics on stderr. On the pinned release **both strict binaries return 1**. The script defaults to `--strict`, which requires zero failures plus functioning negative controls. `--reference` instead checks the local release's exact counters and specific failure signatures, including both argument orders. It returns 0 for faithful reproduction, not geometric correctness. Keep the two signals separate. Do not use the release snapshot to qualify other platforms, repaired engines or different solver schedules.

## What the oracle measures

1. At entry to the dynamic index's reindex query, after position integration, snapshot body positions, angles and sleeping state. Rebuild world geometry from the original fixture definitions in doubles. Enumerate all active fixture pairs, including shapes with no engine candidate. The test temporarily intercepts the shared spatial-index class's `reindexQuery` slot and restores it before calling the real implementation. This preserves class identity and forwards collision IDs and callback order. **Use only in this isolated single-threaded test process**, never in a running application. No library source is modified.
2. Candidate evidence is a callback delivered by BBTree or the spatial hash before the engine's pair rejection. For different bodies with at least one awake moving-index endpoint, require a candidate when both independent AABB axes overlap by more than `1e-8`, subject to group, mask and noncolliding-joint exclusions. Extra candidates are allowed. This is a conservative AABB contract for these indexes, not a requirement that future exact culling retain disjoint shapes.
3. `oracle_geometry.h` represents each shape as a convex core (point, line or rectangle) plus a disk. It projects onto edge normals, vertex-to-vertex directions and world axes, testing both orientations. The largest signed gap is positive for separation and negative for penetration. The calculation does not call engine bounds, collision, shape-query or distance routines. Require a pre-solve observation for gaps below `−1e-8`, prohibit one above `+1e-8`, and count the intervening band separately. No forced contact convention at tangency. Pre-solve is the observable manifold, not a count of all narrow-phase calls.
4. Orient the observed normal from lower to higher fixture index. Require one or two finite contact points, a unit normal, no positive contact distances beyond tolerance, the deepest contact matching the independent gap, and a projected gap along that normal matching the maximum. Equal minimum-translation directions are accepted. Double tolerance is `1e-6` in world units for gaps and in squared length for the unit check. The float branches are not qualified here. The test does not require the exact same contact features or independently verify every witness position.
5. Sensors and pre-solve rejection must still produce pre-solve evidence but no post-solve callback. Other accepted contacts must reach post-solve once. This verifies participation, not impulse magnitude. The existing `test_capsule_collision.c` also checks dynamic resolution for #19. The new fixtures revisit the y=120/280 endpoint alignments and ±0.001 perturbations with both insertion orders and a reversed segment. The existing BBTree topology, polygon point and segment-radius tests remain unchanged.

Additional fixtures include a 576-case pair grid per index, 240 rotating compound-world steps with impulses, an explicit wake on impact, static removal and reinsertion, and turning a fast disk back into a sampled overlap. A disk crossing from x=−3 to +3 past another disk of combined radius 1 intersects for normalized time [1/3, 2/3] but neither endpoint overlaps. This is **one crossing between samples** per index, not a discrete miss or a CCD guarantee. Point and segment checks use analytic axial distances, gradients, hit fractions and normals at four rotations, including positive sweep radius. They complement rather than replace existing query coverage.

## Results

| Observation | BBTree | Spatial hash |
|---|---:|---:|
| Physics steps | 851 | 851 |
| Unordered shape-pair observations | 19,330 | 19,330 |
| Delivered candidates (including extras) | 5,221 | 10,965 |
| Eligible strict AABB overlaps | 3,417 | 3,418 |
| Eligible strict geometric overlaps | 2,493 | 2,461 |
| Missing required candidate / missing contact | 0 / 0 | 0 / 0 |
| Pre-solve / post-solve | 2,493 / 2,489 | 2,461 / 2,457 |
| Sensor / deliberate veto observations | 2 / 2 | 2 / 2 |
| Excluded geometric overlaps | 728 | 728 |
| Tangency band / between-sample crossings | 1 / 1 | 1 / 1 |
| Point and segment checks | 48 | 48 |
| Wrong normal | 1 | 1 |

`collision-oracle-241.csv` also splits overlap counts by shape class (c = circle, s = segment, p = polygon). The indexes can visit contacts in different orders, so a moving world can follow different trajectories. Each is judged against its own poses, not the other index's counters. Both release runs reproduced identical stdout and stderr on repeat here. This finite set does not establish absence of other bugs, cross-platform determinism or safety of candidate reuse.

### Negative controls

`build/tests/test_collision_oracle --minimal` uses two unit circles at (0,0) and (1.5,0), one 1/60 s step, gap −0.5. The unchanged control returns 0. `--drop-pair` suppresses delivery before recording, `--drop-contact` records the candidate but does not forward it, and `--flip-normal` reverses only the observed normal. Each must return 1 with the expected stage evidence. The checker verifies the stage, not just a nonzero exit.

### Finding A: centerline normal

Grid sample 36: a radius-0.65 circle at (0,0) and a radius-0.30 capsule centered at (0.35,0), with local endpoints (±0.75,0). The core extends from −0.4 to 1.1 along x. Either vertical exit needs 0.95 units. The reported normal `(1,0)` instead requires 1.35 units along that axis. Moving the circle by 0.9501 units in the reported exit direction leaves it overlapping. Both indexes delivered the pair, pre-solve and post-solve. `circle_capsule_repro.c` reproduces this without a space, solver or observer. Moving the capsule center to x=0.25 or shifting the circle vertically by ±0.001 avoids the wrong normal.

`CircleToSegment` in `src/cpCollision.c` normalizes a tiny residual along the segment from reconstructing the closest point. The exact-zero fallback is bypassed. A diagnostic build projecting the interior displacement onto the perpendicular eliminated both order variants in the standalone test and both index errors. This is not a validated general fix for degenerate segments, endpoints or neighbor filtering.

### Finding B: reversed signed distance

The public API documents negative penetration and `dot(pointB - pointA, normal)`. All six capsule-first cases returned positive distances despite negative projections; all six circle-first distances matched. At x=0.25, y=0 the normal is vertical and the projections are −0.95 in both orders, yet the capsule-first distance is +0.95. `cpShapesCollide` in `src/cpShape.c` reverses the returned points and normal when `cpCollide` sorts shape types, but computes distance from the original point order and the **reversed** normal. The step's arbiter accessor uses a consistent orientation. Do not attribute this direct-query sign problem to the solver.

| Diagnostic build | Wrong standalone normals / 12 | Wrong signed distances / 12 | Step oracle errors |
|---|---:|---:|---:|
| Release | 2 | 6 | 2 |
| Interior perpendicular projection only | 0 | 6 | 0 |
| Consistent point/normal order only | 2 | 0 | 2 |
| Both diagnostic substitutions | 0 | 0 | 0 |

These isolation checks linked temporary translation units ahead of the unmodified static library. They establish independent causes for this fixture, not production readiness. No engine fix, limit relaxation or default change is included. Recheck both issues before using direct overlap distances or normals as ground truth for future optimizations.
