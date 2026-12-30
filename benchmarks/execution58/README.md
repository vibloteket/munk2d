# #58 — experimental execution decision

Retain portable scalar as the reference. Offer explicit AVX2 and AArch64 NEON for further research. No production change, default switch, new C69 baseline, or comparison against released backends or Box2D. This is #56's corrected C84+C192 control (C69 replay lineage, mixed joints), not the stopped grid. Included sources derived from the [#56 evidence](https://github.com/vibloteket/munk2d/tree/a9619bc9504c04bdc1c47c2ff6a736319e0bf1fb) pin `build/pins/84` and generated `spaceV84.h`. The experimental space is awake-only. The #57 release-engine lifecycle is not transplanted.

## Implementation

`prepare54` packs directly into alternating fixed-capacity banks. Lowest free of 32 colors for dynamic endpoints, then one/two-point kind, blocks in creation order, four logical lanes of binary64 fields. Static/kinematic endpoints may repeat and are never written. Warm lookup uses shape generations, face and normal alignment. `solve58` runs warm then six iterations, each followed by the same scalar pivot sweep. Motion is dense x/y/angular AoS; impulses stay in bank, velocity writes scatter immediately. No separate bulk writeback. Scalar walks live lanes only. Native accepts 4 (AVX2) or 2/4 (NEON halves); other blocks entirely scalar. No dummy reads. Both use identical per-lane active sets with sequential fallback for ill-conditioned pairs; no packed speculative active-set fast path. Preserve old signed zero on zero increments, comparison ties select second operand. Use standard nearest, gradual underflow, no contraction or fast math. Geometry domain checks are scalar in all modes.

Request 0 means scalar; 1 checks CPU/OS AVX2 via compiler builtin or Linux/Android HWCAP ASIMD, otherwise scalar. Separate objects, no LTO. Counters at dispatch report actual vector chunks and scalar lanes including tails and warm pass. No optional solver allocations: same bank for both. Mandatory allocation failure refuses creation, optional tracking failure leaves untracked stepping available; capacity errors are reported, not silently retried after callbacks. `allocation.c` denies calloc and tests these allocation paths and native omission. Wasm SIMD **deferred**: the two-lane model fits f64x2 but needs independent timing and replay. Ship separate baseline and simd128 modules if pursued; validate a SIMD probe before instantiating the latter, fall back to baseline on unsupported engines. A runtime branch inside a SIMD module cannot prevent load-time rejection.

## Evidence

Intel i5-12400T CPU4 GCC 15.2 and Galaxy S22 SM-S901B CPU7 Android NDK r27d API28. One caller only; no helpers, 2/4 participants, transitions, TSan or worker safety claim (#12/#45). See [prospective gates](protocol.md) in scalar commit cacf3db9. Whole step from discovery through integration including packing and solver counters, not setup or observation. CPU includes inner clock reads. Six pairs each, 768 steps per process. Median process means in µs scalar → requested; paired median changes in %, negative faster. Wins count faster pairs.

|Host|Scene|µs|Wall|CPU|p99|Wins|
|---|---|---:|---:|---:|---:|---:|
|x86|tiny|0.303 → 0.313|+2.23|+1.67|+6.12|2|
|x86|disk|17.627 → 14.635|−17.81|−17.63|−17.14|6|
|x86|pile|99.405 → 92.009|−7.34|−7.32|−6.68|6|
|x86|pivot|32.340 → 30.406|−6.14|−6.11|−6.25|6|
|x86|translated|25.995 → 24.135|−7.05|−6.99|−9.98|6|
|ARM|tiny|0.539 → 0.660|+2.09|+1.87|0|2|
|ARM|disk|35.935 → 30.278|−15.02|−14.98|−10.19|5|
|ARM|pile|225.778 → 209.388|−7.88|−7.90|−2.24|6|
|ARM|pivot|53.387 → 51.255|−3.72|−3.77|−0.35|5|
|ARM|translated|45.356 → 42.757|−5.38|−5.37|−6.63|6|

Only six-win non-tiny rows clear the mean gate. Flag x86 tiny p99; both paths actually scalar there. ARM frequency and scheduling uncontrolled. Separate single diagnostic runs: pile contact preparation (including coloring and lookup) 11.47 → 11.44 µs x86, 20.60 → 28.53 ARM; velocity scatter regions 29.39 → 10.21 and 87.98 → 49.72 respectively. Timers per contact/chunk heavily perturb these numbers, especially scalar with more calls; not additive or causal estimates. Space + tracking 1,153,904 B, with pivots 1,221,496 B, same both modes. Median process peak RSS across scene/mode cells 2220–2516 KiB x86, 2842–3256 ARM.

#41/#43/#45 focused controls: `exact.sh` byte-compared ordered observed words every frame of 4 s at 64 and 128 Hz on both hosts (`*.words` lengths and hashes), including pose/velocity, pivot impulses, warm counts, packet order, endpoints, faces, normals and impulses. Not all private bytes. Rolling hashes matched repeated runs, profile and 300 s translated runs within host. Max independent floor penetration 0.004184, limit 0.05. No cross-host identity or convergence claim. Host ASan+UBSan and scalar-only builds passed all five 256-step cases. No general accuracy or scalability result.

## Replay here

```
python3 verify.py
bash build.sh /tmp/base scalar
SOURCE=allocation.c bash build.sh /tmp/alloc scalar && /tmp/alloc/run
SAN=1 bash build.sh /tmp/san x86
for s in t d p j l; do /tmp/san/run 1 $s 256 64; /tmp/base/run 1 $s 256 64; done
arch=x86 # for ARM set arch=arm and export CC pointing to NDK aarch64-linux-android28-clang
D=/tmp/test58-$arch
bash build.sh "$D" "$arch"
PROFILE=1 bash build.sh "$D-p" "$arch" && cp "$D-p/run" "$D/profile"
SOURCE=exact.c bash build.sh "$D-e" "$arch" && cp "$D-e/run" "$D/exact"
# x86
taskset -c 4 sh exact.sh "$D"
taskset -c 4 sh collect.sh "$D"
# Android after ARM build
adb push "$D" /data/local/tmp/test58
adb push exact.sh collect.sh /data/local/tmp/test58/
adb shell 'cd /data/local/tmp/test58 && taskset 80 sh exact.sh . && taskset 80 sh collect.sh .'
```

CSV: role/pair, request, scene (t/d/p/j/l in table order), frames, Hz, actual ISA, vector chunks, scalar lanes, block counts at occupancy 1–4, warm hits, rolling digest, maximum depth, summed wall ns, thread ns, p99 ns, preparation ns, scatter ns, RSS KiB, model bytes. `verify.py` prints wall means, paired wall/CPU/p99 percentages, wins, preparation and scatter µs and RSS. Use `TRACE58=1` to locate first divergent frame. `*.words` are summaries, regenerate raw streams with `exact`.
