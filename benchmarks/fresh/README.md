# #64 — Stop the four-vertex support shortcut

On this x86 desktop the guarded scalar path missed both sustained whole-step targets. **Keep the general implementation.** This is a research branch, not a proposed engine change. [Frozen rules (2c94ea5e)](https://github.com/vibloteket/munk2d/blob/2c94ea5ef729089c8ab1c19548035338c10fab96/benchmarks/fresh/protocol.md) · [phase and decision tables](score.md) · [#52 report](report.md) · [raw screen](screen.json) · [profile histograms and paired wall totals](profiles.json).

| Sustained window | Step wall | Thread CPU | Wall wins | Required |
|---|---:|---:|---:|---|
| Moving pile | −0.36% | −1.41% | 8/16 | Both ≤−3%, ≥13 wins |
| Heavy | −2.83% | −2.83% | 12/16 | Same |

Sandbox startup missed +2% wall and CPU (+2.83%, +2.79%); sustained wall missed (+2.28%). This disk control never takes the shortcut. Noise or code layout could explain small differences. Neither an isolated win nor a regression on this short screen proves causation. No per-window p99 screen crossed +5%; #52 correctly withholds qualified tails (<10k frames/cell/arm). The decision doesn't require a tail claim. Peak requested heap and allocation counts matched in every window. No persistent scratch added.

## What the profiles show

- On master `e35863e6` with the scalar solver, sustained pile and Heavy spent roughly 82% and 77% respectively in impulse solving, versus 9% and 15% in fresh geometry. For the connected pile, even eliminating every sample attributed to support-index or polygon-edge selection would cover at most 225/10,135 ticks across all windows, before allowing for sampling error. The [patch](quad.patch) unrolls just the four-vertex projection loop with original strict comparisons and wraps adjacent edge indices with masks. Other counts retain the original loops and modulo. No changed contact policy or reused result.
- Rebuilt C196 uses a different SAT path with existing hinted proofs and fallback. On P, geometry was ~31%, preparation ~22%, scan ~8%; on C, ~21%, ~16%, ~8%, plus ~16% dispatch/lifecycle. **Neither churn trace looks traversal-bound.** On B the ordinary bypass did no pair queries; transforms and grid overhead dominate. P and C took the admitted route every frame. P processed 571,392 neighbor queries and 155,791 solved contacts (155,578 warm); C 48,384 and 41,472 (41,316 warm). The C196 panel reports 73,784 B static scratch and 1,153,904 B peak requested heap, no new step requests. An independent future C196 experiment could target proof and clipping together, not port the GJK shortcut. No current evidence justifies advancing this patch to SIMD.
- P/C/B are #56 moving pile, churn and eight separated bodies, 256 slots, binary64 AVX2 build with wide work on P/C only, four iterations. `work` stores panel header, hash of ordered frame records, sums in panel order (shapes, neighbors, self, filtered, queries, hits, sensed, solved, warm, wide, begin, end), route set. Every plain and sampled run matched the qualification frame records including callback and body fingerprints. Master and U **are not matched comparisons**. Master uses 30 iterations, 120 Hz, #49 settings and inputs (Level 4 lanes; Heavy, Rotor, Sandbox 32), plus an awake 108-box connected moving pile seeded like P but on the app floor. Frame ranges 0–239 / 240–359 / 360–479; pile continues without a kick. Sleep is validation only. No timing ratios between engines, no transfer of #47's historical budget.

## Measurement limits

Linux i5-12400T, CPU 4, GCC, single caller; flags in scripts. No `perf` permission. A periodic 71 µs real-time signal captured interrupted PCs only within the step; `addr2line` supplies inline chains, **not dynamic callers**. See `phase()` for exclusive heuristic labels. Geometry includes manifold clipping. Prep includes arbiter/hash maintenance, staging and cached impulses. Dispatch includes handler checks, C196 finish/lifecycle and fixture work, not just user code. Scan includes rejection, grid setup and residual staging; C196 solve includes integration. Transform covers shape/pose updates, not a count of individual memory loads. The indexed owner-pose lookup and hull orientation run once per staged shape (82,944 on P, 41,472 on C); master updates cached shape data before traversal. No cache miss or locality inference from sampled PCs; shared-library and unresolved ticks remain unknown. Small bins and tiny controls are especially uncertain. Sampled vs plain paired step wall changed −0.8% to +5.4% across windows. No per-candidate clocks, no subtraction of probe overhead. All decision timings are **unsampled**.

[Protocol](protocol.md) defines the 160 measured processes / 76,800 steps. `screen.json` retains per-step wall ns, window CPU seconds (including input), work records, host and order. #52 setup zero is a placeholder, not measured. Its CPU threshold is descriptive; the separate paired decision uses the frozen rules. Heap wrappers count malloc/calloc/realloc requests inside steps in separate validation builds; peak live bytes include setup in startup and edits in later windows, not RSS. Validation callbacks are outside timing. No host isolation guarantee, ARM, worker, alternate ISA, mixed-size/sliding advancement panel or #46 comparison. These were not required to reject the candidate. No claim about overall Box2D parity or all polygon optimizations.

## Correctness

- Release CTest 27/27 on each scalar build. Identical #41 equal-duration CSV (147 probes, ordinary 1×10 and strict 4×10 controls pass, 1×1 negative detected); identical #43 short/long CSV (15/300 s, zero checker failures). Fallback compares support indices and edge endpoints for 3–12 vertices × 625 directions including ties. No claim of general qualification.
- #42 fault controls and both strict diagnostics identical. [Step](step.csv): zero missing candidates, missing overlaps or spurious contacts, but **strict fails** for both indexes at grid sample 36 (#66 centerline normal). [Direct API](public.csv): #67 reversed penetration sign also remains. Neither is a candidate delta. `pass` in #52 means local trace validation only.
- Before timing, repeated app validation, cumulative state fingerprints, event counts and physical bounds agreed. After timing, [byte comparison](exact.txt) also matched every frame's ordered active arbiter identities, state, normals, contact hashes, offsets, accumulated impulses and body pose/velocity/sleep status (Level, Sleep, Heavy, Rotor, Sandbox, Pile in order). This covers removal, wake and same-step bounce override alongside #42 sensor/veto controls. It does not check every internal cache or all #44 capabilities.

## Reproduction

Run from this research branch root. Requires Python 3.10+, Bun; rebuilding also requires Linux x86-64 AVX2, CPU 4 available, GCC, CMake, binutils, patch, GNU tar/xz, and git history including the #56 evidence branch. Use a fresh checkout without `build/64`. The archived prototype is regenerated from pinned sources, not executed from archived binaries.

```sh
D=benchmarks/fresh
bash "$D/verify.sh"                         # offline, retained data
# Fresh measurements, separate from retained evidence:
git fetch origin master research/56-evidence
bash "$D/build.sh"
python3 "$D/profile.py"
bash "$D/candidate.sh"
bash "$D/qualify.sh"
bash "$D/exact.sh" >build/64/exact.txt
cmp build/64/exact.txt "$D/exact.txt"       # same toolchain/ABI
python3 -B "$D/screen.py"
python3 "$D/replay.py" build/64
bun benchmarks/tools/report-regressions.ts build/64/screen.json
```
