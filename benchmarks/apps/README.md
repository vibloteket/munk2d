# Application windows (#49)

[Full CPU report](REPORT.md) · [Raw #52 bundle, counts and checks](full.json) · [Executable traces](apps.c)

These synthetic native scenes isolate combinations of operations, not typical use frequencies. Keep all 26 v5 baselines: `SleepWake` already disturbs sleeping bodies, `CollisionCallbacks` exercises handlers, and `Multifixture` and `ConstraintMix` stress compound shapes and joints. Here the six-box fixture from [#57](../tools/island-windows.c) gives matched sleeping and always-awake controls. The other traces add picking with a same-step decision, compound motor reversal, and live removal/replacement (#48). No engine changes, rendering, Python or cross-scene score.

## Replay on Linux

From the repository root with both commits available, choose an allowed CPU (here 4):

```sh
bun benchmarks/apps/collect.ts quick 4 /tmp/quick49.json
bun benchmarks/apps/collect.ts full 4 /tmp/full49.json
bun benchmarks/tools/report-regressions.ts /tmp/full49.json
bun benchmarks/tools/report-regressions.ts benchmarks/apps/full.json | cmp - benchmarks/apps/REPORT.md
bun test benchmarks/apps/replay.test.ts benchmarks/tools/report-regressions.test.ts
```

Quick: all five traces with **4 lanes**, three pairs each. Full: **4 and 32 lanes**, ten pairs each. The collector builds git archives of release **2.4.2 (49cbdfbc)** and **master (cbda14ef)** against the same local driver. See bundle for full hashes, build flags and host. No experimental arm. Only scalar binary64, one caller, no helpers; optional ISA, workers, alternative engines and bindings are untested. All required features are supported on both pins. Missing APIs fail the build; do not strip a behavior to obtain a time. A failed verification marks the entire trace incomplete and exits nonzero after saving the bundle.

One fresh world per process, one discarded run per arm and size per trace, then alternating AB/BA. Process CPU includes input and stepping; setup is recorded once and repeated across the three rows, not additive. No teardown, printing, validation callbacks or per-frame clocks in the windows. Very short idle runs are sensitive to clock overhead and noise. These are exploratory means, not tails or release qualification.

## Input traces and expected events

Zero-based frames at 120 Hz, inputs before stepping. Startup 0–239, sustained 240–359, disturbance 360–479. Lanes at x = 4i over a flat segment, unit masses initially at rest, gravity (0,−10), 30 iterations, slop .005. No PRNG; only the sandbox uses a fixed phase (49). Lane spacing isolates independent copies; scale measures the cost of more bodies in one space, not denser packing.

| Trace | Initial state and script | Required observations |
|---|---|---|
| Level | Radius .5 disks at y=2. Each frame cast from y=4 down to 0 in lane floor(t/6) mod lanes. Elastic surfaces; pre-solve sets restitution to zero. At 360 jump the picked body with impulse (0,3). | Correct shape on 240/120/120 picks, zero post-solve restitution, landed by 100, jump above .85 at 396 and settled by 479. |
| Sleep | Six unit boxes per lane at y=.5 through 5.5. Sleep after .4 s idle below .01. At 360 give each bottom box impulse (0,6). | All asleep throughout sustained with no solved pairs, all awake after first disturbed step, bases above .51 at 366, final heights within .055. |
| Heavy | Same trace without sleep. | All awake; at least six solved pairs per lane per sustained frame on average. #64 contact-heavy control. |
| Rotor | Pivot at y=2, two radius .25 disks offset ±.6 on each shaft. Motor rate 3, max torque 30; reverse at 360. | Body angular speed signed −3 then +3 within 1e−6 at 359/479, vertical anchor error below 1e−6, no contacts. #64 low-contact control, not a matched subtraction from Heavy. |
| Sandbox | Level disks without bounce or picking. Remove shape then body, free and respawn round-robin starting lane 0 at frames 120:12:348 and 360:3:477 (inclusive). New y=.505+.005×((17t+49) mod 7). | Exactly 10/10/40 separation-on-removal events. Replacement is between steps, not inside a locked callback. |

## Interpretation

Two fresh `-DVERIFY` processes per arm must agree. Each checks finite transforms and velocities every frame, speed <7, absolute angular speed <10, lateral drift <.05, absolute reported contact depth <.10 and independent vertical box spacing, plus the events above. These are local short-run #41–43 checks, not a long-run precision or collision completeness proof. #44 coverage is limited to the required controls above. `pairs` counts post-solve deliveries, `points` their manifold points. `state` is a cumulative byte fingerprint of ordered body states, not portable across ABIs. The #52 gate compares the entire validation record including that fingerprint; equality does not prove identical internal work.

All 30 cells passed both builds. **28 matched**. Sleep disturbance did not: at four lanes, 2.4.2 delivered 2,080 solved pairs versus 2,720 on master, with different trajectories; at 32 lanes, 16,640 versus 21,760. Neither timing is ranked. Heavy sustained on master delivered 5,760/46,080 points at 4/32 lanes versus zero for Rotor. The four-lane idle Sleep screen flagged +14.59% (median CPU 62.56 → 71.41 ns/frame); 32 lanes had mixed signs. Repeat over longer idle intervals before attributing a cost. No other matched cell crossed the 5% screen with consistent direction.
