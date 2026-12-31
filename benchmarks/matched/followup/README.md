# #46: current release and experimental comparison

**Box2D was faster in every qualifying ordinary released-engine comparison on both hosts, and on all three directly compared experimental x86 workloads.** Keep the experimental engine research-only. This is native C, not a feature-parity or general performance claim.

## Released Munk2D 2.4.2 versus Box2D 3.2.0

The archived matched-v1 2.4.1 campaign is separate. The new campaign pins the [2.4.2 tag](https://github.com/vibloteket/munk2d/tree/49cbdfbcecb4efd7d2afdba6049011e47476c0c3) and reruns the same sweep on pinned desktop x86 and the Galaxy S22. Use the same frozen inputs, ordinary/strict budgets and independent endpoint SAT and shifted drift controls; see [protocol](../protocol.md) for limitations. No limits changed. Both hosts produced 57/104 ordinary and 29/104 strict passing cells. No Box strict qualifier; neither engine qualified for ordinary friction8. Scalar and SIMD are reported separately; they do not imply identical trajectories. The exact failed metrics, CPU, tails, RSS, sampled wall ranges and actual backend counts are in the archive.

Ordinary fastest qualifying Munk/Box median wall ratio (higher means Munk took longer):

| Scene | x86 scalar | x86 SIMD | S22 scalar | S22 SIMD |
|---|---:|---:|---:|---:|
| Stack (16) | 1.41 | 1.85 | 1.21 | 1.81 |
| Pile (210) | 1.78 | 3.22 | 1.42 | 2.71 |
| Four piles (220) | 3.12 | 4.47 | 2.78 | 4.02 |
| Friction pyramid (36) | unmatched | unmatched | unmatched | unmatched |

## Three-way comparison on awake discrete workloads

Experimental **U** is the rebuilt one-pass C196 research arm from [#56's frozen evidence](https://github.com/vibloteket/munk2d/tree/a9619bc9504c04bdc1c47c2ff6a736319e0bf1fb) (source freeze `4ef9a1669e473159b38c09b5357fe50618eef91a` plus the generated adapter in that archive), not the rejected persistent grid, nor the later #59 feature branch. Compare directly with **V**, production 2.4.2, and **B**, Box2D 3.2.0 `178495ba`. All three use a single caller on Intel CPU 4; U/V double with AVX2 and Box float SIMD. Same 768 frames at 64 Hz, geometry, mass/inertia, gravity, friction and mutations. No CCD, sleep, user callbacks or joints. Timings include all simulation and 752 replacements in F, exclude setup and teardown. No per-frame readback inside the step clock; loop CPU includes fingerprints and clock overhead. Each run's 768 state fingerprints match its prequalified arm, not those of the other engines. Refer to the published #56 archive for independent geometry grading and actual measured wide lanes, including fallback counts. This reuses admitted presets, **not** an exhaustive sweep of U or a claim that these are optimal.

Median step wall ms per simulated second (six balanced rounds; ranges, errors, per-run samples and p99 in `direct.json`):

| Task | U | V | B | U vs V throughput | U extra wall vs B |
|---|---:|---:|---:|---:|---:|
| Mixed landings (126 bodies) | 1.373 | 2.476 | 0.843 | 1.80× | 63% |
| Moving pile (126) | 3.436 | 4.507 | 2.421 | 1.31× | 42% |
| Sliders with replacement (128) | 1.114 | 2.451 | 0.751 | 2.20× | 48% |

The allocation census compares peak requested heap, not process RSS: U ~1.15 MB in all three, V 0.57–0.89 MB, Box 0.32–0.51 MB. Treat p99 (eight tail frames per process), medians and ranges as descriptive. The initial local timing check had obvious descheduling and is retained as a diagnostic, not pooled. No cgroup throttling increment in the six recorded rounds.

**Unmatched:** experimental scalar/ARM on this three-way fixture adapter, and all multi-worker comparisons. Box can request workers, but there is no matched, qualified Munk worker implementation for these fixtures; no worker scaling ratio. No general claim about compound geometry, joint semantics, queries, native hooks or cross-step swept coverage. #42/#43/#44/#45 remain separate qualification work. Keep native application workload expansion in #38/#49; these results neither change solver defaults nor reopen the #61 shipping decision.

## Reproduction

Use `bash benchmarks/matched/followup/release.sh /path/to/box2d /fresh/dir host` (or `arm` with `NDK` set) for the current release sweep. For the direct panel, extract and verify the source and build materials from the #56 evidence, rebuild via its instructions (or use the exact archived local x86 timing binaries, if trusted), then run `bun benchmarks/matched/followup/c195.ts /path/to/verified/extraction > direct.json`. The script requires the frozen hashes when using the original binaries; newly compiled binaries need a new validation and manifest, not relabelled old evidence.

Replay the release reports without executing simulation binaries:

```sh
D=benchmarks/matched
A=$(mktemp -d)
tar -xzf "$D/followup/evidence.tar.gz" -C "$A"
(cd "$A" && sha256sum --quiet -c SHA256SUMS)
for v in 241 242; do
  bun "$D/report.ts" "$A/$v/data" "$A/$v/replay"
  cmp "$A/$v/replay/RESULTS.md" "$A/$v/results/RESULTS.md"
  cmp "$A/$v/replay/cells.csv" "$A/$v/results/cells.csv"
  bun "$D/test-report.ts" "$A/$v/data"
done
```
