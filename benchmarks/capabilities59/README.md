# Native simulation capability matrix — #59

Research branch based on #58 (`f34bd2a2`). The implementation lives in
[execution58](../execution58/space.h) plus the headers here. This changes
neither the shipped engine nor the Python distribution. Use the #58 commit,
not this modified tree, to reproduce the original #58 timings.

## Replay

From this directory on x86-64 Linux, with git history and tags, GCC, CMake,
Bash and Python 3 (no Python packages):

```sh
ISA=x86 bash verify.sh       # AVX2 required for the native material assertion
# or bash verify.sh          # scalar only
cd ../execution58
SOURCE=../capabilities59/cost.c bash build.sh /tmp/cost59 scalar
taskset -c 4 /tmp/cost59/run # substitute an available CPU
# Example individual sanitizer run:
SOURCE=../capabilities59/geometry.c SAN=1 bash build.sh /tmp/check59 scalar
/tmp/check59/run
```

The verifier rebuilds both historical tags in temporary directories, tests
15 experimental programs plus the Python ownership example, checks the
physical limits and compares committed deterministic outputs byte for byte.
Different compilers/libm may change last digits; inspect numerical differences
rather than assuming such a mismatch is harmless. Timings are not golden files.

## Provenance and migration

R = behavior available in [Munk2D 2.4.1](https://github.com/vibloteket/munk2d/tree/47e051689dcd747ad0cc329669d0768767279101/tests)
or its [Pymunk 7.4.0 interface](https://github.com/viblo/pymunk/tree/55810ebb09ca9cf82f3893af863202953ac626b6/pymunk/tests).
F = corrected behavior in 2.4.2 (49cbdfbc). N = new experimental interface or
implementation choice, not a released feature claim. Python filenames below
refer to that historical suite, not a claim that the suite runs unmodified.
All rows have executable native tests or migration examples in this directory.

|Reference / capability|Runnable check and expected outcome|Migration / boundary|
|---|---|---|
|R `test_shape.py`, `test_shape_filter.py`: circles, convex polygons, segments, capsules, rounded faces, compound bodies|[geometry.c](geometry.c), [query.c](query.c): 56,260 independent spine-distance samples and eight landings; rotated children share an owner|N use `segment59` with half-axis and midpoint offset; `rounded59` adds bevel. Use CCW centroid-local hulls, up to 8 vertices; decompose larger/concave shapes into children. Body inertia supplied separately.|
|R `test_space.py`: spatial queries and masks|[query.c](query.c): signed interior and corner distances, group/mask exclusion, bounded nearest cast, tangent and endpoint, box and rotated overlap|[query.h](query.h) scans explicit children, not implicit floor; nearest point via minimum distance. Cast normals outward, initial containment returns zero normal.|
|R contacts, filters, sensor events, rejection and fast motion|[audit.c](audit.c), [historical.c](historical.c), [wake.c](wake.c): distinguish eligible candidates, geometric hits, sensor begins and accepted impulses; reject leaves incoming velocity intact|Use `budget55` and `drain54` for events. Discrete stepping, not CCD: use swept queries or bounded substeps. See independent checks below.|
|F #53 `test_gjk.c`, #54 `test_body.py` center restoration|[fixes.c](fixes.c): separated half-turn emits end, overlap persists in control; coincident and touching boxes have unit normals; three body kinds preserve origin and motion|SAT instead of GJK. Use `frame59` / `center59`; internal pose is mass center, not origin.|
|R `test_arbiter.py`: friction, restitution, surface motion, pre-solve edits|[material.c](material.c): both body orders, one/two points, scalar and AVX2; incoming −4 rebounds at 2 or overridden 3. [contact.c](contact.c): edited lever generates expected spin|Set `productFriction=1` for released coefficient product, otherwise geometric mean. Relative surface is B minus A. Edit unit normal, gaps and midpoints without changing count.|
|R `test_constraint.py`: pivot, pin, slide, groove, motor, rotary limit, gear, ratchet, linear and rotary spring|[joints.c](joints.c): bounded impulses, motor sign, phase, limits, spring decay and locked pre/post order|Use typed constructors, stable joint keys and `bind79` for force caps and spring laws. Drop links before owners.|
|R `test_body.py`: force, torque, custom velocity and position integration|[continuation.c](continuation.c), [migration.c](migration.c), [fixes.c](fixes.c): wind plus one-step load, lifted origin, reset and local torque|`velocity70` and `position59` take values. N position runs after solve; use an explicit unlocked frame update before stepping for pre-discovery repositioning.|
|R `test_space.py`, `test_arbiter.py`: safe creation/removal, transfer and separation|[deferred.c](deferred.c): begin → pre → post → removal/end, reject locked mutation; [migration.c](migration.c): staged compound in second world survives source close|Queue IDs in application context and apply after success. Transfer by re-creating owned specs, not sharing native pointers; rebind callbacks and recreate links.|
|R sleep/wake, N packet lane masking|[islands.c](islands.c), [wake.c](wake.c): idle lanes omitted, incoming dynamic and support removal wake, pivot propagates, remote body stays asleep|Opt into `sleepPolicy59`. Discovery continues; static edits conservatively wake all. Kinematic boundaries, active motors and custom drivers inhibit sleep.|
|R copy/restore, N in-process continuation|[continuation.c](continuation.c): snapshot of warm state with pending sensor event, motor and load; independent replay after snapshot disposal, matching poses and velocities|`fork59` copies solver storage, not borrowed contexts; remap IDs and rebind external data. Not a file format or historical pickle reader.|
|R `test_batch.py`, `test_dead_reference.py`|[batch.c](batch.c): owned body rows, offset pose, prevalidated writes and stale generation rejection. [arbiters.c](arbiters.c): ordered IDs, first-contact flag, points, impulse, finite energy, sensor zero response. [lifetime.py](lifetime.py): detached handles refused and views survive collection|Use caller-owned rows, not borrowed dense arrays. Capture during callbacks, discard failed attempts. Sensor observation is preflight, not a committed event. Impulse on B; manifold relative to A (B for floor). Python ctypes example only.|

## Independent contact evidence (#42)

[historical.sh](historical.sh) inserts a counter after QueryReject without
changing decisions. [Results](historical.txt): each historical version and rate
has 384 samples, 216 eligible pairs, 144 actual overlaps and 48 post-solves.
The experimental audit uses the same analytic local corner/face placements
at eight angles. Depth .001 vs clearance .03 (outside .015 predictive skin);
normal A→B dot expected > .999999. Conservative extra candidates are allowed.
Erasing the observed candidate bit must trip the missing-pair predicate.
A separate disk crosses the line between disjoint samples: one step misses,
cast entry fraction .375 and 16 slices stop it. This is not a general bound on
safe speed. Endpoint/tangent fixtures use representable binary distances.

## Physical and precision evidence (#41, #43)

[Inputs](quality.c), [limits](limits.py) and [2.4.1 results](release.csv)
were pinned in 90c21490 before evaluating [candidate results](experimental.csv).
Each case is four simulated seconds, 64/128 Hz crossed with 8/16 iterations.
Unit boxes, gravity −10, slide speed 4, friction .5 (analytic stop 1.6).
Peak and final-second tail are center-based vertical deficits in world units
(not oriented contact depths); jitter is peak linear speed in that second.
Error is slide distance, top height or impact velocity error. Impact energy
is normalized by initial relative energy, momentum by twice total mass.
The 1:1 and 1:10⁶ impacts cover e=.5 or 1 and a 10⁵ boost. Both engines fail
the 16 Hz, one-iteration negative control. Candidate 64/8 slide distance error
.03116; stack peak .004014 and tail .001601. These limits are screens, not
a solver ranking. A tilted segment contact initially failed the tail limit;
retaining both incident vertices fixed it without relaxing the limit.

[Precision](precision.c) / [raw checkpoints](precision.csv): binary64, 4 and
300 seconds. A rotor starts at unit angular speed with matching tangential
velocity. Translation 10⁹, boost 10⁵ and scales .01 and 100 are separate runs.
Record maximum normalized anchor drift (<.002), phase error (<.001 rad),
relative energy error (<.02), normalized tracer displacement error (<10⁻⁵)
and tracer horizontal velocity error (<10⁻⁹), worst steps and final energy.
At 10⁹ the 300 s anchor maximum drops from .00031024 or less to .00013811
or less. Binary32 loses the first translated 128 Hz tracer increment.

## Whole-step costs

[Harness](cost.c) / [72 samples](cost.csv). Intel i5-12400T CPU 4, GCC 15.2,
Linux, scalar one caller, 32 independent disk/segment stations. One second
warmup, eight measured, six rotating mode orders. Median of run means / median
of run p99, µs per step. Includes `step84`, callbacks and indicated reads;
excludes construction, snapshotting, compilation and event draining. Modes
are cumulative. Sleeping mode measures settled stations, not moving piles.

|Mode|64 Hz × 8|128 Hz × 16|
|---|---:|---:|
|0 contacts|8.50 / 9.66|12.38 / 14.30|
|1 + tracking and material callbacks|9.81 / 10.89|13.58 / 15.31|
|2 + compound sensors|11.54 / 12.82|15.37 / 17.89|
|3 + pin joints|14.50 / 16.61|20.40 / 23.45|
|4 + body batch and point query|16.49 / 18.95|22.43 / 26.00|
|5 + sleeping|10.83 / 12.23|11.08 / 12.90|

## Explicit limits and blockers for replacement

This is native experimental coverage, not approval to replace Space. Unsupported:
historical binary/pickle loading, automatic CCD, drop-in Python ABI and general
unbounded allocation. Use the old loader and export owned descriptions for
legacy data. Missing for production: packaged bindings, dynamic growth beyond
fixed slots/contact banks and workload-specific performance qualification.
Untested here: cross-platform deterministic restore, concurrent stepping,
Wasm and ARM feature timings. None of those should be inferred from x86 tests.
