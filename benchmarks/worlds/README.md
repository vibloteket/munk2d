# Independent native worlds (#51)

[Median results and ranges](REPORT.md) · [110 raw trials](raw.csv) · [Driver](worlds.c)

At **16 worlds**, four owners versus serial delivered **3.48×** median aggregate
throughput for Level and **2.11×** for Heavy. Heavy went from 215 to 409 to
455 simulated seconds/s with 1/2/4 owners. The last two owners bought little
extra throughput here: median service time rose from 19.38 to 34.01 ms/world
and process CPU from 309 to 449 ms/batch. Four-owner results were noisy
(Heavy 220–565, Level 3370–16752 sim s/s). This is a shared-host screen,
not a recommendation for a thread count or a single-world speedup.

## Reproduce the historical run

Use the benchmark as shipped in `e35863e6` (merge of #71). Current HastySpace
no longer creates idle helpers (#72), so current builds cannot reproduce those
control rows. Run these commands from the historical checkout:

```sh
# Linux/glibc, GNU ld, CMake, GCC, Bun. Choose four allowed, distinct physical cores.
lscpu -e=CPU,CORE
taskset -pc $$
benchmarks/worlds/run.sh 0 2 4 6 > /tmp/worlds.csv
bun benchmarks/worlds/report.ts /tmp/worlds.csv
bun benchmarks/worlds/report.ts benchmarks/worlds/raw.csv | cmp - benchmarks/worlds/REPORT.md
```

Engine `6451cd0720407adca76d42aa138207ebf3a515c2`, Linux 6.12.117+deb13-amd64
x86-64, GCC 15.2, Release scalar binary64, no LTO or FP contraction. i5-12400T
(6 cores/12 logical, cgroup cpu.max 400000 100000). Budget four physical
cores, logical CPUs 0,2,4,6 in that order. Each active owner is pinned to one
CPU and runs an equal contiguous slice of worlds, one episode at a time.
No simulation oversubscription. The timing thread shares CPU 0 and waits at
barriers; no exclusive host reservation. Five trials per mode, reversing mode
order each trial. Report columns are independent medians, ranges are observed
extremes. Do not combine scenes or include Python costs.

## Work and checks

Use the [#49 fixtures](../apps/README.md) with four lanes (Level: queries and
landing callback; Heavy: 24 awake boxes). Seeds 0 through N−1 give the last
body initial vertical velocity `0.01 * (seed + 1)`. Same 30 iterations, 480
frames at 120 Hz, including input and the frame-360 disturbance, for every
world. No render, bindings or per-frame timers. Use a fresh isolated cpSpace
trajectory for each of the 16 seeds per scene. Before each timed batch replay
all slots concurrently as A/B/A (B shifts the seed by one modulo 16), fully
destroying and rebuilding each space on the same thread between passes.
Compare every frame's arbiter count and all dynamic positions, angles and
linear/angular velocities bit for bit; reject nonfinite values. Also compare
the final timed state outside the clock. This checks slot reuse, not an
in-place engine reset, and is not race certification (#45).

**Within-world control:** ordinary cpSpace has no worker setting. Rows with
idle helpers actually use cpHastySpace with two threads per space (one owner,
one helper inheriting its affinity), at most two such worlds. Every replay
checks zero constraints and ≤50 arbiters after each step; the pinned
[solver](https://github.com/vibloteket/munk2d/blob/6451cd0720407adca76d42aa138207ebf3a515c2/src/cpHastySpace.c) only dispatches above 50. Thus zero helpers
solve, even though setup/reset pays for creation and joining. No claim about
active within-world scaling: forcing dispatch would change the workload or
engine. Larger Hasty workloads, other backends and worker safety belong to
#12/#45. No hybrid active-helper mode on these fixtures.

## Units

- Throughput = `4 × worlds / batch wall seconds`. Monotonic wall and process
  CPU cover release through completion barriers, excluding owner launch,
  setup, validation and reset. Latency is mean wall service per four-second
  episode, not queue time, batch time divided by N or a frame percentile.
- Setup and reset are mean owner wall µs/world with warmed allocators. Setup
  builds a fresh world; reset destroys a stepped world and rebuilds it.
- Heap is live glibc usable bytes per world after the third replay; static
  engine calloc/realloc/free calls are wrapped throughout. Check for zero
  tracked bytes after teardown. Excludes harness, stacks, pthread internals,
  allocator overhead and retained arenas; not RSS or a peak estimate.
