# #45 — HastySpace worker safety and replay

**Do not qualify two-participant HastySpace on the tested x86 pins.** A public-API-only reproduction on Linux x86-64 reports a data race in the impulse solver. This concerns the release `cpHastySpaceStep`, not ordinary `cpSpaceStep`, independent worlds, or the experimental color/island schedulers. Use one participant for HastySpace until worker safety is established. No engine changes here.

## Smallest test in this study

From the patched tree at release `47e051689dcd747ad0cc329669d0768767279101`, GCC 15.2, pthreads, GNU ld, double precision, no LTO:

```bash
bash tests/parallel/build.sh thread
export TSAN_OPTIONS=halt_on_error=1:exitcode=66
build/thread/boundary 51 1  # control: 51 circles, caller only
build/thread/boundary 50 2  # control: helper configured but not dispatched
build/thread/boundary 51 2  # data race, exit 66 here
```

`boundary.c` uses no hooks, private headers, application threads or callbacks. It requests 32 steps at 240 Hz and the default ten iterations. Each of the 51 separated circles touches a shared static segment. The two controls exited 0 without a report. On 51/2 the helper read angular bias velocity in `cpArbiterApplyImpulseStatic` (`src/cpArbiter.c:458`); the caller wrote the same eight bytes via `apply_bias_impulse` (`include/chipmunk/chipmunk_private.h:228`). The allocation stack points to a dynamic body. Both stacks originate at `Solver` (`src/cpHastySpace.c:509`). No suppressions. The first reported access may vary. A clean run alone cannot prove safety.

`RunWorkers` wakes a helper and calls the same solver on the caller. `Solver` divides the **iteration count**, rounding up, but each participant traverses every active arbiter and joint. The join follows both loops. There is no partition of writable bodies or synchronization between iterations. Even when every disk is independent, both threads update the same disk. For #12 require exclusive ownership of mutable rows/endpoints or a proven equivalent protocol, explicit iteration semantics and safe teardown before comparing performance. Do not equate numerically acceptable output with race freedom.

## Measured paths

See [protocol.md](protocol.md) for the frozen repeatability and quality requirements. The extra trace executable uses test-only private state, one synchronous world per process, no concurrent application calls. `caller` and `helper` count completed scalar arbiter applications using GNU ld wrapping and thread identity. Separate counters are read after the step. `lanes` counts active manifold lanes times iterations at packet kernel entry, `wide` only packets with >1 lane. This identifies vector work for AVX2, but the scalar packet control processes the same lanes one by one. Neither metric counts joint work. Instrumentation may change interleavings. No timings.

| Path | Observed behavior |
|---|---|
| `scalar` | Default `cpSpaceStep`, one participant. |
| `packet` / `avx2` | One participant, identical packet schedule; test substitutes the scalar kernel for `packet`. Under four arbiters the original path runs. `tiny` recorded 960 caller applications and zero packet lanes per run. In `stack` seed 45 run 1 AVX2 had 3,566 wide steps, 34 empty steps, 3,412,440 active wide lane-iterations. |
| `h1` / `h2` | HastySpace scalar on x86. Helper eligible only when active arbiters + constraints >50. At 50/2: 14,400 caller, zero helper applications in 32 steps. At 51/2: 8,160 each. With 9 requested iterations each executes 5 sweeps, **10 in aggregate, not 9**. This changed work is separate from the race. |
| `switch` | Request 1→2→4→1 between quarters of each trace; read back 1→2→2→1. For stack seed 45 run 1: 1,800 helper-active steps, 864,000 helper applications. A request for four is not four-thread coverage. |
| Unavailable / untested | No four-participant solver or threaded AVX2 path in this x86 release. No claims for ARM, WebAssembly, other runtimes or research schedulers. The Hasty ARM path is separate from packet NEON. |

## Replay results

Two seeds × seven scenes × six paths × three release repetitions = 252 traces, 158,976 ticks. Each ASan and UBSan build separately completed another 84 traces (52,992 ticks) plus all three unwrapped boundary cases without reports. TSan ran the three unwrapped boundary cases only. All 28 standard release CTests passed, including mixed constraints, failed allocations, sleep/wake and quality. No guarantee that the release CTests themselves exercise every backend.

* 112/112 release repeat comparisons matched for scalar, packet scalar, AVX2 and Hasty-1 combined. The checker uses repetition 1 as reference for repetitions 2 and 3. Across the three builds, within each build: 70/70 packet-scalar vs AVX2, 70/70 ordinary scalar vs Hasty-1 and 10/10 tiny ordinary vs AVX2 fallback matched exactly. No cross-build equality requirement.
* Hasty-2 diverged in 12/28 release repeats and switching in 14/28. No divergence preceded first helper work. In `chain-h2-1949`, repetition 2 differed from repetition 1 at tick 1 in body, contact and joint hashes and differed on all 240 ticks. Yet all four fixed Hasty-2 `edge51` repeat comparisons matched. These are sample counts, not failure probabilities or unique random worlds.
* All 60 replicated stack traces met the predeclared #41 ordinary screen. Worst peak depth 0.008422 or less, tail depth ≤0.005001, speed ≤0.000006557, spin ≤0.000001167 and final height error ≤0.030629. The last 480 ticks form the tail. This covers the stacks only. All traces also checked finite recorded state, nonnegative normal impulses and friction. This does **not** override TSan.

`chain` connects 64 bodies via 63 pin/slide/spring constraints. `churn` removes, moves and reinserts a seeded shape every four ticks. `sleep` repeatedly sleeps and activates 32 of 64 bodies, crossing the helper threshold. `stack` uses 96 boxes in six copies of the #41 fixture, with independent square SAT and floor checks; seeds change insertion placement. Seeds change initial velocities for chain/churn and churn selection, not the fixed tiny, boundary or sleep fixtures. `edge50` and `edge51` are nine-iteration diagnostic counterparts, not the ten-iteration TSan reproducer.

CSV contains one row per tick. Hashes cover creation-ordered pose, velocities, bias velocities and sleep state; active arbiter order, body IDs, point counts, normals and accumulated impulses; and creation-ordered joint impulses. Hashes can collide and omit unobserved internals. `comparisons` in the summary retains first differing tick (`0` for none), differing fields there and differing tick count. `vs-h1` excludes configuration and work counters. `requiredUntil` is the last required exact tick; after helper participation, later serial steps can inherit earlier differences. The checker still applies physical screens. Its `race` flag is separate from trace `violations`.

## Reproduce the full diagnostic matrix

Use a new build directory for each campaign. Linux AVX2 host, Bash, CMake, GCC, GNU coreutils and Bun (reference 1.4.5). Build scripts run from repository root. The trace matrix requires the AVX2 backend; unavailable instrumentation, nonzero exit, timeout, malformed rows and sanitizer startup errors are not passes.

```bash
set -euo pipefail
D=tests/parallel; E=build/evidence; mkdir -p "$E"
export TSAN_OPTIONS=halt_on_error=1:exitcode=66 ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1
for m in release thread address undefined; do
  bash "$D/build.sh" "$m" >"$E/$m-build.log" 2>&1
  if [[ $m == release ]]; then
    ctest --test-dir build/release --output-on-failure >"$E/ctest.log"
  else
    for pair in '51 1' '50 2' '51 2'; do
      log="$E/$m-${pair/ /-}.log"; rc=0
      timeout 20 "build/$m/boundary" $pair >"$log" 2>&1 || rc=$?
      echo "exit=$rc" >>"$log"
    done
  fi
  if [[ $m != thread ]]; then bash "$D/collect.sh" "$m"; fi
done
bun "$D/check.ts" "$E" --reference >build/summary.json
bash "$D/negative.sh" "$E"
bun "$D/check.ts" "$E" --strict >build/strict.json  # exits 1 on saved release data
```

`--reference` requires the observed TSan solver race with both worker and caller stacks and clean controls, not exact addresses, timing or the same divergence counts. `--strict` instead requires clean sanitizer outcomes. Neither option allows physical or mandatory replay failures. Review raw logs, particularly if TSan cannot start or reports a different location. `negative.sh` verifies strict rejection and nine altered evidence cases in a temporary copy. No fixes, scheduler changes or default changes are included.

## Current-master cross-check and disposition

**Validation complete; helper-active HastySpace is not qualified.** The same unwrapped 51-body race reproduced on 2.4.1 (`47e05168`), 2.4.2 (`49cbdfbc`) and current master (`e35863e6`). Caller-only 51/1 and below-threshold 50/2 exited cleanly on all three. No claim about worker safety on other platforms. Use `cpHastySpaceSetThreads(space, 1)` on HastySpace if an application had opted into multiple participants. This investigation changes neither the implementation nor its defaults.

The full matrix was independently rebuilt on master: 252 optimized, 84 ASan and 84 UBSan traces (264,960 total ticks), plus nine unwrapped boundary outcomes across three sanitizers. 32/32 stock tests passed. All mandatory comparisons matched (112 repeats, 70 same-order scalar-packet/AVX2, 70 original scalar/Hasty-1, 10 tiny fallback); all replicated stack rows met the frozen limits. Hasty-2 diverged in 13/28 repeats; switching in 14/28. The first active tick in `chain-h2-45-2` already differed in body, contact and joint fingerprints. In contrast all four 51-contact Hasty-2 repeats matched; TSan still rejects that path. The odd-iteration boundary recorded 8,160 caller and 8,160 helper applications at 51 contacts, versus 14,400 caller and zero helper at 50. The four-participant request still reads back two. No threaded packet-SIMD mode, true four-participant scheduler, cross-ISA result or performance rank is supported by this matrix.

[Evidence archive](evidence.tar.xz) contains CSVs, first-difference summaries, manifests, build/test and sanitizer logs (no executables). Replay offline with `bash tests/parallel/verify.sh`. For a **new run**, overlay only this `tests/parallel` directory on the pinned engine tree and run the campaign above; on master add `e35863e6` to the checker/negative commands, e.g. `bun tests/parallel/check.ts build/evidence --reference e35863e6`. For 2.4.2 only the TSan boundary was run. Stack traces and digests can vary with interleavings/toolchain. An unsupported or failed TSan startup is not a pass. Existing scheduler mitigation is separate; #12 must show nonzero helper work and race-free mutable-row ownership before ranking schedules.
