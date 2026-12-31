# Independent collision checks (#42)

**No eligible candidate or strict-overlap misses in this panel. Strict geometry does not pass.** Munk2D 2.4.2 and pinned master fix the false callbacks and zero normals reproduced by #53 on 2.4.1. Both still return a wrong centerline circle–capsule normal and a wrong signed distance in reversed direct queries. These are unrelated to missed broad-phase candidates and are not accepted as golden geometry.

## Replay

```sh
bash tests/replay-collision.sh /tmp/collision42-fresh
# On the reference toolchain, excluding the optional experimental role if unavailable:
diff -r --exclude=experimental tests/collision-evidence /tmp/collision42-fresh
bun test benchmarks/tools/{apply-collision-quality,report-regressions}.test.ts
```

The script builds unmodified pinned source trees via `git archive`. Diagnostic binaries link those libraries. GCC 15.2, Linux x86-64, binary64, no contraction or LTO, baseline solver, one caller. Each diagnostic exits 0 on strict pass, 1 on geometry failure, 2 on invalid input/observation. Replay success means the builds ran and the injected faults were detected, **not** that strict geometry passed. The two stock diagnostics are also available as opt-in CMake targets `test_collision_oracle` and `circle_capsule_repro`; run directly to see strict exit status. Two fresh replays matched the checked-in evidence byte for byte.

| Engine pin | Stock Release CTest | Candidate / overlap misses (both indexes) | Spurious callbacks | Strict step / direct API |
| --- | ---: | ---: | ---: | --- |
| 2.4.1 `47e05168` | 28/28 | 0 / 0 | 10 | Fail / fail |
| 2.4.2 `49cbdfbc` | 29/29 | 0 / 0 | 0 | Fail / fail |
| Master `270fea49` | 32/32 | 0 / 0 | 0 | Fail / fail |

Master ASan+UBSan diagnostics had the same geometry outcomes with no sanitizer finding. Per engine: 892 collision passes, 19,371 unordered pair observations and 48 query checks **per index** (BBTree and spatial hash). The index trajectories need not match; the oracle checks each index at its own poses. #53's separated half-turn gives 2 false BBTree callbacks at 1× and 8 at 4× on 2.4.1; the hash did not reproduce that particular stale-cache path. Coincident boxes yield invalid manifolds on both 2.4.1 indexes; the overlap-preserving half-turn is tested too. All #53 cases pass on the later pins. See `collision-evidence/` for the first failing fixture, sample, outer step, substep and pair, with the input definitions in `test_collision_oracle.c`.

## What is checked

- **Timing of the observation.** The single-threaded test temporarily intercepts the dynamic index's `reindexQuery` slot, restores it before real traversal and forwards order and collision IDs. It snapshots body poses after position integration but before collision response, on every discrete pass, including each of four explicit `cpSpaceStep` calls at `dt/4`. It does not instrument HastySpace or production code.
- **Three separate layers.** Enumerate unordered fixture pairs independently, as in #56. Require BBTree/hash callbacks for eligible strict AABB overlaps; permit conservative extra candidates. Then rebuild circle, capsule and rectangular convex-core geometry from fixture poses (pose checks analogous to #41) and compare overlaps with pre-solve manifolds. Filters, same-body and two-inactive pairs, and non-colliding joints are excluded. Sensors and pre-solve vetoes are observed but must not post-solve. This is a finite fixture gate, not a universal proof or a requirement for alternate exact-culling broad phases.
- **Geometry.** Independent support projections over edge normals and vertex directions do not call engine collision or bounds routines. Signed gap > `1e-8` excludes contact; < `−1e-8` requires eligible contact; the band is reported without a tangency requirement. The unit normal is in fixture A→B order; any tied support axis realizing the minimum separating translation is valid. Check finite points, signed distance against the point projection, and deepest penetration within `1e-6`. Point and swept segment query fixtures have independent analytic expectations. These tolerances describe the binary64 panel, not general collision limits.
- **Motion/lifecycle.** Includes #19 endpoints in both orders, grazing, a rotating compound fixture with impulses, reinsert, filters, wake-on-impact, and abrupt reversal. The swept disk crossing from −3 to +3 enters at normalized time 1/3 and leaves at 2/3; neither sample overlaps. Count it separately from discrete omissions. No CCD guarantee.
- **Controls.** `--minimal` checks two unit disks separated by 1.5. `--drop-pair` suppresses the candidate; `--drop-contact` records it but prevents narrow phase. `--invalid-normal` changes only the observed normal to zero. `--spurious-contact` injects a pre-solve record for a cold, geometrically disjoint square pair with overlapping AABBs and uses the ordinary spurious-contact check. The replay verifies each intended failure signature, not just its exit status.
- **Experimental reuse.** The optional C1 adapter reuses the independent geometry header on 10 square-world steps (4 strict overlaps, 2 intentionally predictive manifolds within C1's 0.03 skin). It snapshots before C1's discovery and checks the decision callback separately from solving, which it vetoes. Requires local research object `52a996f61b301c70ef090397b9381de41a0b6b24`; the script verifies the header hash. A clone without that object reports the adapter unavailable. This is not a candidate-coverage or full-path verdict for C1 or C196.

## Applying the #52 gate

```sh
bun benchmarks/tools/apply-collision-quality.ts ROUND.json \
  /tmp/collision42-fresh/241/release /tmp/collision42-fresh/master/release > GATED.json
bun benchmarks/tools/report-regressions.ts GATED.json
```

Use on comparisons that require this collision panel, with trusted replay directories and exact matching revision pins. A strict failure marks the arm `fail`; missing or revision-mismatched evidence is `unchecked`. Neither ranks and pre-existing failed quality cannot be cleared. Replay success, a historical reproduction, and the optional square subset do not qualify a timing result. No MunkBench protocol changed and no benchmark time is reported by #42.

## Remaining defects

1. At `(0,0)` a radius-0.65 disk overlaps the horizontal capsule centered at `(0.35,0)` (half-length 0.75, radius 0.30). Minimum separation is 0.95 vertically. The reported horizontal normal needs 1.35; moving along the reported exit by 0.9501 leaves an overlap. The independent step check and both public argument orders reproduce it on all pins.
2. In all six capsule-first direct queries, `cpShapesCollide` returns positive penetration distances while `dot(pointB-pointA, normal)` is negative. The circle-first values match. At x=0.25, y=0 the normal is correct and the returned distances are −0.95 / +0.95 instead of −0.95 in both orders. The arbiter accessor is not implicated.

See the [original 2.4.1 report](collision-oracle-241-original.md) for diagnostic isolation experiments. Those substitutions are not production fixes. #42 supplies the regression oracle; fixing the two findings is follow-up work.
