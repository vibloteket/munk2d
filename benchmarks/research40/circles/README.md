# FallingCircles: C196's uniform grid sends far too many pairs to narrow phase

**The stock polygon floor sets C196's cell width to 200.12 units**, because the grid uses the largest shape radius in the world. The 750 circles have radii from 0.25 to about 1.42. Many circles that cannot touch end up in the same or neighboring cells. Master uses a bounding-box tree, not this grid. The stock floor, all circles, 1,300 frames at 60 Hz and 10 iterations were unchanged.

| Work over the run | Master (`58a90929`) | C196 |
|---|---:|---:|
| Spatial-index collision callbacks | 2,725,005 | — |
| Queries entering narrow phase | 639,437 | 283,487,825 |
| Of which disk/disk | — | 282,792,624 |
| Narrow-phase hits | 428,211 | 424,599 |

That is **443× as many narrow-phase queries for roughly the same number of hits**, not 443× as many solved contacts. The engines take different trajectories and count predictive contacts differently; these are workload counts, not pair-by-pair parity between engines. C196 entered and completed the staged one-pass route on all 1,300 frames, with no overflow restart. The query workload is not explained by callbacks, sleeping, or the solver iteration count. All disk/disk and disk/floor queries bypass the polygon/polygon hint policy; the unconditional copies still occur, but lazy hint initialization does not address the candidate explosion.

## Matched intervention

A diagnostic variant keeps the grid, hit order, solver, floor, and hint copies, but checks disk/disk axial separation against radii + native skin + 0.001 before calling narrow phase. It skips **282,241,560** queries, or **99.8% of disk/disk queries**. The audited version ran the original kernel for every skip and found zero hits. The witness hashes matched across all recorded frames for poses, velocities, ordered solver rows and accumulated impulses. Timing builds also matched the original final aggregate fingerprints. This establishes that the huge query count includes avoidable work; it does not qualify the diagnostic for arbitrary scenes.

**Timing observations, not qualified effect estimates:** The original MunkBench campaign measured 12.1× longer wall time with clean controls. The new plain diagnostic binaries observed roughly 191 µs master and 2,202 µs C196 per frame. C196 phase instrumentation put roughly 2,120 µs/frame in staging (about 96%), 41 µs in contact consumption, and 39 µs in solve plus pose integration; the phase boundaries differ from master's. The bounds-check contrast observed 2,154 → 966 µs/frame and −55.2% paired median wall and CPU time, faster in every pair. **The new timing campaign failed the predeclared controls**: cgroup throttle events occurred and some processes fell below the .97 CPU/wall floor. The full contrasts, including controls, remain in the record. No retry, exclusion, qualified speedup or component-cost claim. Sibling CPU activity was logged at pair boundaries; this was not an isolated host. Hardware counters were unavailable.

**Next:** If this architecture gets another performance trial, address the oversized static shape separately in discovery (e.g. a separate exact static index or oversized-shape list plus a size-appropriate grid). The diagnostic bounds check still walks the same neighbors, so it cannot remove the quadratic candidate scan. Require independent no-missed-contact checks, order/warm-start parity where applicable, mixed-size and moving-shape controls, memory/CPU/p99 guardrails, and a quiet-host matched run before ranking any change. Keep the existing no-go and the standalone C197 hint trial separate.

## Reproduction

`bash benchmarks/research40/circles/build.sh "$D" "$PRIOR_PANEL_BUILD" "$C196_WORKTREE"` builds disposable variants. `python3 benchmarks/research40/circles/collect.py "$D"` starts a fresh campaign. For offline replay of this campaign, extract [evidence.tar.xz](evidence.tar.xz) under a fresh directory, verify `sha256sum -c SHA256SUMS` there, and run `python3 benchmarks/research40/circles/collect.py "$D" --replay` to reproduce `result.json`. No simulation binaries in the archive. See [protocol](protocol.md) for phase clocks and gates.
