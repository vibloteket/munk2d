# #44 — What a replacement must let an application do

Frozen reference: [Munk2D 2.4.1](https://github.com/vibloteket/munk2d/tree/47e051689dcd747ad0cc329669d0768767279101) and [Pymunk 7.4.0](https://github.com/viblo/pymunk/tree/55810ebb09ca9cf82f3893af863202953ac626b6) (gitlink to that exact engine). This is a replacement acceptance checklist, **not** approval to adopt the research backend. No production code, defaults or build targets change.

**Reference result:** 28/28 native CTests (including benchmark checks), 312 Python successes and 2 skips out of 314, **three deviations** in the additional probes. Two concern the Pymunk binding, one is visible through both APIs. The original software is not passing the strict checks. These are compatibility requirements for a future implementation, not instructions to reproduce defects.

## Evidence matrix

C names below abbreviate `tests/test_NAME.c`; Python names refer to `pymunk/tests/test_NAME.py`. `decision.c` and `decision.py` here are the only extra simulation probes. **Covered** means the named outcome was exercised for these fixtures, not a complete API guarantee. **Deviation** means a reproducible difference from the desired outcome. **Missing** means there is no replacement or test for a requirement yet. **Untested** means a path may exist but was not established here. **Unsupported** denotes a specific current restriction, not a reason to drop a different working feature.

| Capability | Native and binding evidence | Outcome to preserve / result |
|---|---|---|
| Dynamic, kinematic, static bodies | `basic` kinematic collision; `body` dynamic/kinematic/static, force, impulse, mass from shape, conversions | **Covered**: a moving kinematic body transfers velocity; mass properties and local/world transforms are observable. The skipped type transition test is not evidence. |
| Circles, segments, polygons, compound shapes | `capsule_collision`, `shape_owner_physics` all-pairs/query and mode transitions, `owner_shape_links`; `shape` Circle, Segment, Poly; `transfer()` | **Covered**: multiple fixtures on one body remain distinct and queryable; offsets, neighbors, vertices, radius, reparenting while detached. Not a geometry oracle: #42 separately reports normal and signed-distance defects. |
| Built-in constraints | `contact_solver_mixed` all ten and `basic` force limits; `constraint` joint classes, parameter/copy tests | **Covered**: pin, slide, pivot, groove, gear, ratchet, rotary limit, damped linear/rotary springs, simple motor. Mixed contacts preserve dependent order and finite impulses; comparison is scalar vs SIMD *within the packet policy*. Not a bound on every joint error. |
| Joint hooks, user force laws | `contact_solver_mixed` callback checks; `constraint.test_pre_post_solve_order`, `test_force_func`, `test_torque_func`; `hooks()` | **Covered**: current-step motor rate/force edit produces angular velocity −2 and post-solve impulse 2. Custom spring laws change impulse. Native custom-class fallback is exercised; a stable external plugin ABI is **untested**, not assumed. |
| Custom integration | `body.test_position_func`, reset and reinstall tests; `hooks()` | **Covered**: custom translation and velocity integration, then switch back to default. Joint pre-solve runs before velocity integration; tripling gravity gives vx=3 then ordinary gravity gives 4. Legacy `test_velocity_func` returns before its assertions. |
| Shape and constraint filters, sensors | `constraint_filter`, `shape_owner_physics`; `space.testPointQueryNearestWithShapeFilter`, `testSensorQueries`; `decisions()` | **Covered**: same-body and joint exclusions; mask=0 suppresses the pair. A sensor still reaches pre-solve, never post-solve and does not stop the body. Nearest point and first segment can return sensors. |
| Queries and reindexing | `point_query_limit`, `poly_point_query`, `segment_query_radius`, `bbtree_segment_query`, `owner_query_fastpath`; `space` point/BB/shape/segment, static and reindex tests | **Covered**: return matching identities, nearest geometry, first hits, radius sweeps and updated static placement after reindexing. Nested queries are exercised. `testSpatialHash` alone is a smoke test. Do not infer universal hit ordering. |
| Sleep, grouped wake | `sleep_wake` normal and Hasty, `contact_solver_mixed`; `body.test_sleep`, `test_sleep_with_group` | **Covered**: sleep, activate, queue wake while locked, preserve cached contacts, avoid duplicate active entries. No parallel safety inference. |
| Creation, removal, transfer and GC | `shape_owner_physics`, `constraint_lists`; `space.testAddRemove`, `testDeleteSpaceWithObjects`, `dead_reference`, `transfer()` | **Covered**: detached objects, reject adding a live Python body to a second space, remove joint/shapes before bodies, add graph to new space, verify hits only there. Collect the space while keeping body/shape/joint references usable. No simultaneous cross-space constraint guarantee. |
| Collision decisions and materials | `decision.c`; `arbiter.test_process_collision`, `test_restitution`, `test_friction`; `decisions()` | **Covered**: see first-step outcomes below. Verify conveyor motion explicitly: the old surface-velocity test has no final response assertion. |
| Ordered contacts and removal | `decision.c`, `owner_shape_links`; `space.testCollisionHandlerOrder`, `testSameTypeCollisionHandler`, wildcard/global tests, `lifecycle()` | **Covered** for natural separation; **deviation A** for removal. Check shape order, normal sign, phase order and removal flag, not just callback counts. |
| Structural changes and post-step work | `contact_solver`, `sleep_wake`, `decision.c` DEFER; `space.testRemoveInSeparateWithinStep`, `testRemoveInSeparateWithoutStep`, `lifecycle()` | **Covered**: native post-step runs unlocked once per key. A Python pre-solve add/remove request leaves membership unchanged inside that callback, allows the solve, then delivers removal separation and exposes final membership to post-step. No duplicate separation on the next step. |
| Manifold edits | `decision.c` BOX; `arbiter.test_contact_point_set`; `manifold()` | **Covered** for the native identity edit. **Deviation B** for Python with two points. The existing one-point setter test does not exercise index 1. |
| Batch reads, writes and borrowing | Pymunk CFFI `extensions.c`; `batch`, `batch_layout` all-subset tests, `test_get_arbiter_sensor` | **Covered**: body read/write including offset centers, contact reads and sensor IDs with zero contacts, integer/float layout and views, borrowed-buffer resize rejection. Do not freeze the internal storage or pointer-shaped IDs. |
| Copy and restore | `space.testCopyMethods`, `testPickleCachedArbiters`, `test_each_phase_keeps_its_data`, `test_shared_data_references_are_copied_together`, `test_solver_mode_copy_pickle`; `restore()` | **Covered** for graph/data sharing, policy selection and admitted-contact continuation here. **Deviation C** for an active veto. Legacy cached-arbiter test compares positions after unequal step counts; `restore()` compares equal counts. |
| Execution modes | `contact_solver`, `contact_solver_mixed`; `space.test_solver_mode_asserts`, `testThreaded`; both new probes | **Covered** for baseline and selected AVX2 in the focused runs. **Unsupported**: changing Pymunk solver mode on a threaded space. **Untested**: actual worker participation, races and wide SIMD use for these small contacts; see #45. |
| Replacement-specific requirements | No new engine or public API in this patch | **Missing**: handle-generation/stale-ID checks, new snapshot format, and replacement C/Python implementations of these scenarios. **Untested**: portability, exact arbitrary continuation, GPU/other ISA, simultaneous world access and optional UI dependencies. |

## Experimental coverage and replacement gate

These columns separate the [#59 native matrix](https://github.com/vibloteket/munk2d/tree/64d52d1e6b9cf6b55e773554edf8e767595b9c0a/benchmarks/capabilities59) from the [#60 C/Python bridge](https://github.com/vibloteket/munk2d/tree/d463e40639d11b426a6615586e058d3fe14a3c48/benchmarks/api60). A passing native fixture does not establish that the binding can express it.

| Capability | #59 native evidence and expected result | #60 bridge status |
|---|---|---|
| Shapes, compound bodies, filters, sensors, queries | `geometry.c`, `query.c`, `audit.c`: distinct rotated children on one owner, signed distance and nearest cast, filter exclusions and sensors without impulses | **Covered**: disk/floor and explicit-disk occupancy. **Missing**: compound construction, general filters, sensors and identity-bearing query results. A count is not a substitute for returning the matching shape. |
| Constraints, joint hooks, custom integration | `joints.c`, `migration.c`, `continuation.c`: ten joints, limits and spring laws, locked pre/post order, one-step force and position updates | **Covered**: fixed slide integrator. **Missing**: general custom integration callbacks, joints and joint hooks. |
| Contact decisions, materials and manifold | `material.c`, `contact.c`: both body orders, one/two points, restitution override and spin from an edited lever arm | **Covered**: synchronous veto and fixed bounce. **Missing**: general material/manifold edits and oriented callback chain. **Deviation**: accepted position differs (below). |
| Lifecycle, transfer, sleep and wake | `deferred.c`, `migration.c`, `wake.c`: reject locked mutation; ordered begin/pre/post/removal; transferred compound survives source close; wake propagates along the pivot | **Covered**: add/drop by key after step. **Missing**: general separation reasons/events, graph transfer and sleep/wake bindings. |
| State access and Python lifetime | `batch.c`, `arbiters.c`, `lifetime.py`: stale keys fail, owned rows survive disposal, contact IDs and impulses are observable | **Covered**: copy position/velocity rows, write by key, reject foreign/stale keys and recover from callback exceptions. **Missing**: general contact/body data and Python object graph support. **Untested**: lifetime/GC behavior of a full proxy binding. |
| Copy and restore | `continuation.c`: same-process warm replay of a motor and load with a pending sensor event, remapping keys and rebinding app data | **Covered**: cold recreation from logical labels and copied rows. **Missing**: warm continuation and full scene copy. **Unsupported**: loading historical pickles directly in the prototype; export from the old loader instead. |

Before accepting a replacement, require a runnable equivalent in **each supported interface** for every released behavior in the evidence matrix, including same-step application control. Match observable outcomes, or explicitly review and approve deviations; an untested or missing path does not count. Neither a particular batch layout nor a throughput target is required here.

### Changed interface: objects to world-scoped keys

The #60 executables (`examples.c` and `examples.py`, run with `bash run.sh` in the pinned checkout) replace a body/shape pair with a key owned by a world. The decision still runs inside the step: return accept/reject before solving, copy rows out, then drain solved-contact notifications and apply deferred removal. Persist logical labels and scene data, never keys. The tests verify stale-key rejection and the Python exception path as well as the physical result.

At 64 Hz both APIs advance x by `0.015625`. Veto leaves `vy = -1`, `y = 0.484375`, and no solved-contact notice. Acceptance gives `vy = +0.75` and one solved-contact notice, but **legacy y is 0.484375 and prototype y is 0.51171875**. Legacy integrates the incoming velocity; the prototype uses the outgoing velocity. This reproduces the [#61 review finding](https://github.com/vibloteket/munk2d/issues/61#issuecomment-8231147968): matching rejection and rebound velocity is not trajectory parity. The disk/floor sample does not establish general joint, manifold-edit, Python lifetime or restore parity.

## Executable policy adapter on the released API

`decision.py` runs the same policy with both handler orientations. Instead of handing application code a borrowed mutable arbiter, `adapter()` copies collision types, oriented normal and vertical velocity into a `Contact` tuple. `policy(contact, behavior)` returns a `Decision` tuple. The adapter applies it inside `pre_solve` before contact admission. No arbiter escapes. Example: the policy returns `Decision(False)` for a downward mover with the veto behavior. A candidate API could accept this policy directly. This small example does **not** replace arbitrary application callbacks, access to other bodies, or per-point edits. Retain an equivalent synchronous path for each, even if common decisions become declarative. Value notifications are sufficient only for observers.

One step of 0.01 s, unit circle starting at y=1 over a horizontal segment, initial velocity (0,−1), fixed rotation. Python checks both orders with oriented surface velocity. C exercises the same physical controls except the filter and zero-friction contrast. Numeric C checks use absolute error <1e−10; Python uses exact fixture values except position tolerances of 1e−12 where noted in code.

| Policy | Final (vx, vy) | Python pre / post |
|---|---|---|
| ordinary stop | (0, 0) | yes / yes |
| veto in pre-solve | (0, −1) | yes / no |
| sensor | (0, −1) | yes / no |
| mask excludes pair | (0, −1) | no / no |
| restitution 1 | (0, 1) | yes / yes |
| belt, friction 1 | (0.5, 0) | yes / yes |
| same belt, friction 0 | (0, 0) | yes / yes |
| post-solve observer only | (0, 0) | no / yes |

## Deviations and isolation

**A — Munk2D removal orientation.** With circle type 1, segment type 2, register AB, BA, wildcard A, wildcard B and global. Moving apart delivers the expected order and orientation. Removing the circle directly or via deferred work calls all five handlers, but BA and wildcard B see `(1,2)` and normal y=−1 instead of `(2,1)` and +1. This conflicts with `cpArbiterGetShapes` and `cpCollisionHandler.typeA/typeB`. `cachedArbitersFilter` in `src/cpSpace.c` calls every separation handler without the odd-slot orientation changes used by `cpSpaceArbiterSetFilter` in `src/cpSpaceStep.c`. The error also reaches Python. Do not generalize this fixture's primitive sorting into an application-wide order guarantee.

**B — Pymunk two-point write.** A centered 2×2 box, unit mass and moment, starts in the same drop. Reading and assigning the unchanged point set should be neutral. C retains both points and stops without spin. Python's `Arbiter.contact_point_set` setter reads `point_set.points[0]` on every iteration, replacing x=−1 with a second x=+1. The body keeps vy=−0.5 and gains spin +0.5 instead of both being zero. The untouched Python box stops normally.

**C — Pymunk active decision lost.** Set `process_collision=False` once at begin, copy and pickle the still-overlapping space after the first step, then advance source and both restored worlds three more equal steps. No second begin occurs. Source pre-solve still sees false and vy stays −1. Both restores see true and stop on the first resumed step. `_arbiter_to_dict` / `_arbiter_from_dict` in `pymunk/arbiter.py` preserve state but not `processCollision`, initialized true in `cpArbiterInit`. The space documentation warns about incomplete cache restoration. Treat this as a **continuation limitation**: a logical decision changes, not merely rounding. Explicitly document snapshot guarantees. Post-step callbacks are not part of today's copy contract; copied sleeping bodies wake. Cross-version pickle is **unsupported** by the version check.

| Diagnostic substitution (temporary sources only) | Remaining Python deviations in each mode |
|---|---|
| None | A, B, C |
| Orient removal like natural separation | B, C |
| Use each point's own index | A, C |
| Save and restore admission bit | A, B |
| All three | None |

The native probe reports only A and passes with the orientation change. The substitutions isolate causes, not proposed production patches. They do not address legacy pickle migration, all possible handler combinations or other edge cases. No default test is marked expected-failure.

## Reproduction

Use Linux x86-64 with AVX2 for the frozen reference. From the repository root, copy these tests into a disposable 2.4.1 worktree before building; do not compare current `master` to the 2.4.1 golden trace:

```bash
git worktree add --detach "$REF" 47e051689dcd747ad0cc329669d0768767279101
cp -R tests/capabilities "$REF/tests/"
cd "$REF"
```

Set `REF` and `P` to absolute paths. `P` is a separate clean checkout of the Pymunk commit above with its pinned `Munk2D` submodule populated. Use an isolated Python environment, no installed Pymunk wheel, and no Python optimization. The original run used GCC 15.2, CPython 3.12.16 and CFFI 2.1.1. A fresh replay with GCC 15.2, CPython 3.13.18 and CFFI 2.1.1 again passed 28/28 native tests, ran 314 Python tests (2 skips), matched `reference.txt`, passed `--isolate`, and returned 1 for `--strict` as expected. The same replay passed #59 `ISA=x86 bash verify.sh` and #60 `bash run.sh` with the pinned Pymunk source build on `PYTHONPATH`. No timing comparison was taken from these runs.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS=-ffp-contract=off \
  -DBUILD_DEMOS=OFF -DBUILD_SHARED=OFF -DBUILD_STATIC=ON -DBUILD_TESTING=ON \
  -DBUILD_BENCHMARKS=ON -DMUNK2D_ENABLE_LTO=OFF
cmake --build build -j4
ctest --test-dir build --output-on-failure
PY="$P/.venv/bin/python"
python3 -m venv "$P/.venv"
"$PY" -m pip install cffi==2.1.1 packaging==26.4 pycparser==3.12 setuptools==84.2.1 wheel==0.48.0
(cd "$P" && "$PY" setup.py build_ext --inplace && "$PY" -m pymunk.tests)
bash tests/capabilities/check.sh --reference "$P" "$PY"
bash tests/capabilities/check.sh --isolate "$P" "$PY"
bash tests/capabilities/check.sh --strict "$P" "$PY"  # intentionally exits 1 on these releases
```

`--strict` runs both probes, not the reference comparison. `--reference` requires exact `reference.txt` including selected solver IDs, observed signatures and both nonzero statuses. It does not certify correctness. `--isolate` first checks the reference, then links a temporary native object and rebuilds a temporary Python extension, checking each variant against exactly the remaining signatures. The probes reject unexpected traces and callback errors separately from known deviations. Backend selection is not evidence of lane occupancy. Native Release and Python's normal extension build use their own compiler settings, not a timing protocol.

Python suite skips: `test_body_type_update` (marked no longer supported) and `testDebugDrawZeroLengthSpring` (platform-dependent). No optional pygame, pyglet or matplotlib tests. For future candidates, port the behavior checks and require strict outcomes, or explicitly review any capability gap before acceptance. Do not gate a new implementation on matching private layouts, incidental order or these three known failures.
