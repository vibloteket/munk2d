# Munk2D #56 — do not advance the exact-cell persistent grid

The prototype **preserved tested behavior but did not make discovery enough faster**. Stop this design. C69 stays the retained research baseline; corrected C84+C192 (A) and rebuilt one-pass C196 (U) stay as experimental controls. No production change, default switch or adoption. This result is not a rejection of a dynamic AABB tree, per-proxy pair invalidation, or persistent contacts generally.

## What was tested

G retains a sorted coarse-grid candidate list, not manifolds or eligibility decisions. It checks every shape center against the current cell scale; a cell crossing updates the buckets and regenerates the entire ordered list. A shape replaced in the same row/cell is evaluated using its current owner, identity, geometry and filter. The 16N pair cap refuses the whole cache to rebuilt U; invalid coordinates and solid-record exhaustion retain the existing failure/restart paths. A dynamic AABB tree was deferred to isolate persistence from pair inflation, different traversal and ordering costs. It was not benchmarked. See `protocol.md` for the frozen decision rules and `persist.h` for the implementation.

254 fresh optimized and ASan/UBSan roles qualified, including independent exhaustive enumeration of the grid relation and order, optimized/sanitized state equality, independent physical checks, and exact tested callback/sensor records, hints, warm-start and fallback traces. Probes include rotation, teleport, invalid cells, count/world/radius changes, filters, compounds, slot reuse, and ownership changes across static/kinematic fixtures; this prototype does not implement a general live body-type transfer or sleep/wake API. It does not claim general CCD, cross-ISA, multicore or Pymunk parity. The 104-shape capacity probe had 5,356 candidates against a 4,096 cap; on consecutive over-cap steps U delivered full discovery. No additional step allocation was observed. G adds **13,328 bytes** over U at 256 slots and **213,008 bytes** at 4,096 (total scratch 87,112 and 1,392,712 bytes). Wrapped native peak requested heap was unchanged per fixture (e.g. 1,153,904 bytes on P; 16,993,904 bytes on L); static scratch is separate.

## Whole-step results

12 adjacent pairs and 12 same-denominator controls per comparison; 42 comparisons, 2,016 fresh timing processes and 1,324,032 frames. One pinned caller, Intel i5-12400T, double AVX2 prototypes, no throttling increment. Percentages are paired changes; negative is less time. `*` means unsupported, not a pass. CPU includes the enclosing loop and readback; see the full scorecard for frame counts, baseline values, slow frames, all splits and raw data.

| Fixture | G/U wall | G/U p99 | G/U CPU | G/A wall |
| --- | ---: | ---: | ---: | ---: |
| Moving pile | −3.38% | −1.99%* | −3.34% | −33.40% |
| Larger piles | −1.78% | +10.98%* | −1.76% | −16.79% |
| Sparse motion | −4.01% | +12.33%* | −3.88% | +32.96% |
| Mixed-size motion | −5.76% | **+9.73%** | −4.72% | +28.37%* |
| Very small (bypass) | +1.11%* | +6.38%* | +0.72%* | +11.14%* |
| Tiny (bypass) | −1.06% | −2.31%* | −0.35% | +1.98% |
| Churn | −6.53% | −11.54%* | −6.54% | −8.88% |
| Churn including edits | −6.93% | −5.58%* | −6.88% | −9.07% |
| Disks | −8.68% | −9.36%* | −8.21% | +1.49% |
| Sliding | −8.26% | **+7.93%** | −7.87% | +0.89% |
| Rich mixed callbacks | −5.62% | −2.77%* | −5.74% | −9.30% |
| Persistent word overflow | −3.53% | −4.86%* | −3.33% | −54.20%* |
| Sensor word overflow | −3.76% | −4.16% | −3.69% | −55.08% |
| Intermittent word overflow | −3.88% | +2.28% | −3.81% | −56.31% |
| Forced solid restart | −6.03% | −3.43%* | −5.72% | −8.21% |

Mandatory misses: pile wall gained **3.38% vs the required 10%** against U (12/12 faster; descriptive bootstrap saving 2.44–4.74%); mixed-size and sliding p99 missed the +5% limit. Twelve mandatory measures remained unsupported. Passing G/A's pile criterion is not a general pass. In particular, sparse motion lost 32.96% against A and churn did not reach a 10% gain against A.

P retained the candidate list on 767/768 frames and still evaluated 571,392 eligible pairs. The small gain is therefore not a cache-hit problem on this fixture. In sparse and mixed-size motion, rebuilding followed 455 and 407 frames with changed cells. Separate observer-instrumented G runs attributed about 16.11 µs of the P step to staging (with fresh geometry) and 8.05 µs to consume; proxy checks took 0.35 µs. Mixed-size list rebuild cost averaged about 1.04 µs across frames. The mixed-size observer/control whole-step ratio was 0.916 in that one pair, so phase readings are indicative, not a full A/U/G attribution or proof that rebuilding caused the measured p99 misses. Do not recover the gap by omitting fresh collision work or relaxing quality or tails.

## Matched-quality external comparisons

All fifteen frozen engine/workload selections passed independent output checks. Same translated fixtures and quality limits as C195, not an iteration search. These are direct pairs within #56, not ratios chained from C195. One caller; awake discrete tasks at 64 Hz, SIMD; Box2D float with its own substeps, other arms double. No application callbacks. Replacement operations included in sliding time. Release columns show throughput (higher is better); Box2D column shows extra time (lower is better). All listed wall comparisons supported.

| Task | vs Munk2D 2.4.1 | vs Munk2D 2.4.2 | Extra time vs Box2D 3.2.0 |
| --- | ---: | ---: | ---: |
| Three-body landings | 1.95× | 1.97× | +48.48% |
| Connected pile | 1.35× | 1.33× | +37.00% |
| Sliding with replacement | 2.36× | 2.38× | +35.56% |

G also took 50.80%, 47.29% and 37.62% more p99 time than Box2D respectively on this panel. That is not parity or a general replacement result. For a future discovery proposal, require a reason it can materially reduce remaining candidate/geometry/admission work, not just reuse enumeration on steady cells. Keep #47 open for fuller attribution. Do not start a follow-up prototype based on this closure.

## Reproduction

The experimental source freeze is `4ef9a1669e473159b38c09b5357fe50618eef91a`, based on `aa24a0b6` (C197). The published evidence bundle includes the relevant source subset, exact pinned inputs, generated C sources, timing executables for integrity checking, qualified raw observations, all clocks and host controls, plus `build/run/{admission,score,phases}.json`. `benchmarks/issue56/protocol.md` is unchanged since before timing. `SHA256SUMS` covers the archive. From the extracted root run:

```sh
bash benchmarks/issue56/verify.sh
```

This only compiles and runs the independent geometry reader and tests the retained evidence. None of the archived simulation executables runs. GNU coreutils, Bash, GCC and Python 3 are required; x86-64 little-endian for native records. For a **new** experimental run (not bit-identical timing reproduction), in a fresh writable extraction move the archived `build/run` directory aside and recreate `build/run`. Use `bash benchmarks/issue56/build.sh build/run/bin`, then `bash benchmarks/issue56/external.sh build/run/ext build/run/bin/gen` (also needs CMake/C++). Use `python3 benchmarks/issue56/run.py collect`, then `grade`, `time`, `score` and, separately, `profile`. The benchmark runners require AVX2 and affinity to CPU 4; reserve a quiet host, including its SMT sibling. Do not combine reruns with archived pairs.
