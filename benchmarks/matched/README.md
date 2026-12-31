# #46 — Munk2D 2.4.1 vs Box2D 3.2.0 at matched contact requirements

See the [published follow-up](followup/README.md) for the Munk2D 2.4.2 sweep, three-way experimental panel and replay archive for both release campaigns.

**Box2D used less wall time in all 12 ordinary comparisons where both engines qualified. No tested Box2D setting qualified for the strict comparison.** This pilot measures four small, discrete, always-awake scenes, not engine-wide parity. The [protocol](protocol.md) and [limits](v1.json) were committed at `8075109` before the pilot ran. No limits changed. See the accompanying `results/RESULTS.md` for measured costs, ranges, CPU, slow frames and physical errors, and `results/cells.csv` for every rejection and timing.

## What the gap means

Ratio of the lowest qualifying median Munk wall time to the lowest qualifying median Box time per nominal simulated second, five rounds, one caller. Lower is better for Munk. Munk × notation is full steps per frame × iterations per step; Box uses internal subdivisions.

| Ordinary gate | x86 scalar | x86 AVX2 | S22 scalar | S22 NEON |
|---|---:|---:|---:|---:|
| Two stacks (16) | 1.40× | 1.83× | 1.20× | 1.71× |
| One pyramid (210) | 1.78× | 3.19× | 1.42× | 2.68× |
| Four pyramids (220) | 3.10× | 4.41× | 2.87× | 4.02× |
| Friction pyramid (36) | neither | neither | neither | neither |

* The fastest qualifying Munk settings all used **one full collision pass per outer frame**: 1×8 on x86; 1×8 or 1×10 on the phone, slop .005. Box used four subdivisions on stack and pile20, two on many4. All 60 paired observations for the selected settings favored Box. These are selected minima, not independent confirmatory tests. The S22 scalar stack Munk range was 0.871–1.434 ms/s. Do not rank close configurations from these samples. This is not a speedup over the earlier, unmatched full-size comparison; workloads, duration, builds and timing boundaries differ.
* `many4` is the strongest target for #47. At similar body counts, x86 SIMD Munk went from 11.544 ms/s on pile20 to 10.726 on many4; Box went from 3.622 to 2.434. The widening ratio is not evidence that Munk got slower or that scheduling caused it. **Reusing broad-phase candidates across subdivisions cannot help these winning one-step Munk settings.** Profile one-step and high-quality multi-step paths separately before investing in reuse.
* Equal limits are not equal achieved errors. On x86 SIMD many4, Munk peak overlap was .00430 sides vs .00693 for Box, tail speed about 1e−14 vs .0000138 sides/s. On stack, Box peak was .00861 vs .0250 for Munk. Munk's default-slop (.1) 1×10 control passed ordinary only on many4. Do not change defaults on this evidence.
* Each platform produced 57/104 ordinary passes (17 stack, 18 pile20, 22 many4) and 29/104 strict passes (2, 9, 18 respectively). All 104 cells had identical rejection reasons across platforms, not necessarily identical states. Strict Munk minima on both hosts: stack 4×10; pile20 scalar 2×10, SIMD 1×10; many4 1×8. The scalar 1×10 pile20 tail speed .00001736 exceeded .00001 while SIMD .00000175 passed. These use different solver orders. Box's four-subdivision stack missed strict on speed alone (.00001195); four-subdivision pile20 and many4 missed on speed and spin. This is specific to the tested settings and limits, not an engine ceiling. No strict ratio.
* `friction8` failed even the ordinary .03 peak limit. Best peaks, both at frame 10: .05634 Munk scalar 4×2, .18369 Box scalar two subdivisions (also tied by SIMD if equal). The Munk SIMD 1×1 control recorded 823 out-of-bounds body-frame observations. Keep the failures and timings for diagnosis only. This modified floor is not the historical v5 fixture.
* Separate drift at x=1e9: Munk double moved .036048889 against .036 intended (0.1358% error), all 20 controls per host within 1%. Box float moved zero in all six per host. This deliberately exceeds Box float's intended coordinate range; it demonstrates a missing capability for this requirement, not a bug. Optional double world positions were not tested. No large-world performance comparison.

## Coverage and audit

The 260 validation runs include 52 drift controls. Each measured world ran 900 outer frames, nominally 15 s, with `1.0f/60` as the common outer dt. All 1,040 fresh timing runs (936,000 frames) matched their same-host probe's final 64-bit hash of creation-ordered centers, orientation vectors, linear/angular velocity and sleep flags. This detects some instrumentation effects, not all intermediate differences or hidden state. Independent SAT is sampled at outer endpoints, not continuous. Each probe checks construction and all public endpoints. A physical pass does not resolve #42, #44 or #45.

Linux i5-12400T CPU 4, GCC 15.2, cgroup 400000/100000; SM-S901B Android 16 CPU 7, NDK r27d Clang 18.0.4 API 28. Each ran one process at a time; the two hosts collected concurrently. S22 battery temperature at timing boundaries rose from 25.6 to 28.8 °C; not junction temperature or evidence of fixed clocks. Some `dumpsys battery` writers reported broken pipes after `grep -m1` got its line; both boundary readings exist each round. No frequency or device policy changes. CMake Release `-O3 -DNDEBUG -ffp-contract=off`, static engine libraries, no LTO. No compiler auto-vectorization prohibition. An initial Android link required adding liblog before validation. NDK warnings about an unrecognized warning-suppression flag in the release build were nonfatal.

* Munk baseline or explicit AVX2/NEON, Box `BOX2D_DISABLE_SIMD` ON or OFF. Probes wrap Munk scalar impulse calls and the actual packet kernel; Box probes wrap W4/W8 solve entries and count valid color lanes, not padding or overflow rows. Box scalar uses W4 scalar math; vector widths 8 x86 / 4 ARM. Munk logical width 4; NEON executes pairs, not odd tails. `lanes` counts packet lane applications, `wide` excludes scalar work, `scalar` counts wrapped Munk non-packet calls. Counts are diagnostic, not equivalent work units. Every vector contact cell exercised multi-lane work. No instrumentation wrappers in timing executables.
* **Scalar multithreaded: unmatched**, unsafe HastySpace (#45). **SIMD multithreaded: unmatched**, no paired qualified implementation. No Box worker timing or claims about experimental parallel schedulers. No sleep, CCD, callbacks, user integration, joint or compound comparison. Preserving Munk functionality is separate from these costs.
* `0.jsonl` is validation, `1..5.jsonl` are timings (ns except RSS in KiB). `*.sh` is exact command order, forward/reverse alternating. No discarded samples. `cells.csv` key: mode engine scene steps iterations stockSlop; iterations zero for Box. `ordinary`/`strict` list failed quantities or pass. `min,max` are wall ms/s. Other time columns are separate medians; worst is the median of per-run maxima; p99 is rank 891/900. The phase means cover 60/720/120 frames. Wall includes the first frame and consecutive clock reads, not construction, final hash or teardown. CPU brackets stepping, peak RSS is whole-process high water, not engine allocation. Timer bias is not subtracted.

## Reproduction

Use Linux x86-64 AVX2 and a connected authorized arm64 device with the indicated CPUs, Bash, GNU tools, CMake ≥3.22, Bun 1.4.5, adb and NDK r27d. From a fresh checkout, place the benchmark files by applying both supplied patches in order; no other research patch required. For saved data only, use the bundle README instead. `build.sh` resolves the Box path from the Munk checkout. For one host only, use its build/collection commands and `verify.ts`; the combined report expects both.

```bash
set -euo pipefail
git clone https://github.com/erincatto/box2d.git box2d
git -C box2d checkout --detach 178495ba35695aefe9c321e569d2277f06db3b90
git clone https://github.com/vibloteket/munk2d.git munk2d
cd munk2d
git checkout --detach 47e051689dcd747ad0cc329669d0768767279101
git apply /path/to/01-protocol.patch
git apply /path/to/02-matched.patch
D=benchmarks/matched
export NDK=/path/to/android-ndk-r27d
for p in host arm; do "$D/build.sh" ../box2d "$p"; done
for exe in build/host/*/*-q; do "$exe" test; done
collect_pair(){
  "$D/collect.sh" host "$1" & h=$!
  "$D/collect.sh" arm "$1" & a=$!
  wait "$h"; wait "$a"
}
collect_pair 0
for p in host arm; do
  d=build/data/$p
  sha256sum --quiet -c "$d/inputs.sha256"
  bun "$D/verify.ts" build/data "$p" >"$d/quality.json"
  sha256sum "$d"/{inputs.sha256,0.*,quality.json} "$D/verify.ts" >"$d/verified.sha256"
done
# Review the frozen diagnostics before timing. Use new directories for new campaigns.
for r in 1 2 3 4 5; do collect_pair "$r"; done
bun "$D/report.ts" build/data build/results
bun "$D/test-report.ts" build/data
```

The original timing collectors ran the five rounds independently on each platform without waiting for the other platform between rounds. For that cadence replace the timing loop by two concurrent `for r in 1 2 3 4 5` loops, one per host. Mutation tests target the saved fixtures; new runs with different hardware may need different checks. No executable hashes are expected to be portable.
