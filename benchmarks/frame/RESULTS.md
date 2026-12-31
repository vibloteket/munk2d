# #47 — frame-v1, Munk2D 2.4.1 on x86-64

One caller, doubles, CPU 4. Each backend is checked against its own unmodified reference. Four balanced measurements per condition. Values below are medians, not forecasts. The first four configurations reuse #46; the v5 rows are diagnostic, not cross-engine rankings. See README for interpretations and limits.

## Whole run and middle window

Whole wall and process CPU are µs per outer frame over the entire run (setup excluded). Middle window: stock wall µs/frame; coarse collision, original or packet iterations, graph + pack and residual as % of coarse wall; paired instrumentation changes vs stock. Graph + pack is a simultaneous sum, not a separate priority test.

| Case | Mode | Whole wall | CPU | Middle wall | Collision % | Iteration % | Graph + pack % | Residual % | On Δ% | Detail Δ% | ≥15% all four |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| stack 1×8 | scalar | 9.30 | 9.29 | 9.36 | 39.42 | 48.78 | 0.00 | 0.36 | 2.27 | 24.82 | query, original |
| stack 1×8 | AVX2 | 7.42 | 7.42 | 7.42 | 48.96 | 29.88 | 5.23 | 0.48 | 2.62 | 30.96 | query, packet |
| pile20 1×8 | scalar | 256.71 | 256.69 | 256.38 | 35.95 | 54.60 | 0.00 | 0.02 | 0.16 | 20.42 | query, original |
| pile20 1×8 | AVX2 | 191.21 | 191.17 | 190.54 | 51.85 | 27.76 | 6.25 | 0.04 | 0.79 | 29.56 | query, packet |
| many4 1×8 | scalar | 258.50 | 258.44 | 258.37 | 35.32 | 55.57 | 0.00 | 0.02 | 0.87 | 20.66 | query, original |
| many4 1×8 | AVX2 | 178.88 | 178.87 | 178.71 | 52.47 | 27.46 | 5.69 | 0.04 | -0.30 | 30.95 | query, packet |
| stack 4×10 | scalar | 41.07 | 41.06 | 41.48 | 35.09 | 54.54 | 0.00 | 0.23 | 1.81 | 22.71 | query, original |
| stack 4×10 | AVX2 | 31.26 | 31.26 | 31.51 | 45.09 | 35.08 | 4.88 | 0.40 | 2.44 | 29.40 | query, packet |
| Tumbler 1×10 | scalar | 346.62 | 346.61 | 356.42 | 55.91 | 34.90 | 0.00 | 0.06 | -0.06 | 22.06 | query, original |
| Tumbler 1×10 | AVX2 | 323.74 | 323.72 | 332.23 | 61.50 | 20.55 | 6.98 | 0.07 | 0.45 | 24.91 | query, packet |
| CollisionCallbacks 1×10 | scalar | 33.04 | 33.04 | 34.76 | 36.05 | 49.18 | 0.00 | 0.12 | 0.47 | 30.70 | query, original |
| CollisionCallbacks 1×10 | AVX2 | 28.24 | 28.23 | 29.78 | 42.93 | 30.47 | 7.51 | 0.15 | 0.49 | 35.60 | query, packet |
| SleepWake 1×10 | scalar | 6.19 | 6.19 | 7.11 | 37.38 | 45.02 | 0.00 | 0.63 | 1.93 | 25.08 | query, original |
| SleepWake 1×10 | AVX2 | 5.28 | 5.28 | 5.98 | 45.87 | 25.39 | 5.72 | 0.75 | 3.87 | 31.91 | query, packet |
| ConstraintMix 1×10 | scalar | 61.16 | 61.14 | 62.90 | 32.59 | 37.01 | 0.00 | 0.10 | 1.26 | 24.21 | query, original |
| ConstraintMix 1×10 | AVX2 | 59.06 | 59.05 | 60.51 | 34.79 | 17.54 | 8.47 | 0.10 | 1.59 | 24.20 | query, packet |
| AddPair 4×10 | scalar | 351.78 | 351.76 | 258.57 | 82.46 | 1.18 | 0.00 | 0.05 | -1.37 | 121.50 | query |
| AddPair 4×10 | AVX2 | 349.29 | 349.27 | 258.44 | 82.26 | 0.86 | 0.33 | 0.06 | -1.15 | 122.50 | query |

Bias flags (absolute paired median coarse change >10%): SleepWake 1×10 scalar last 380.95%; SleepWake 1×10 AVX2 last 431.86%.

## Stock frame tails and separate memory census

First frame, median µs/frame by window, median of middle-window p99s, maximum frame observed across all rounds (µs); retained and peak requested live bytes in KiB. See times.csv for every window and range.

| Case | Mode | Frame 1 | First 60 | Middle | Last 120 | Mid p99 | Max | End KiB | Peak KiB |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| stack 1×8 | scalar | 10.61 | 8.65 | 9.36 | 9.25 | 11.46 | 30.28 | 370.39 | 370.44 |
| stack 1×8 | AVX2 | 10.79 | 7.62 | 7.42 | 7.32 | 8.51 | 25.94 | 446.05 | 446.10 |
| pile20 1×8 | scalar | 398.38 | 266.65 | 256.38 | 254.06 | 280.96 | 416.11 | 970.30 | 970.30 |
| pile20 1×8 | AVX2 | 349.85 | 203.02 | 190.54 | 189.36 | 206.60 | 373.46 | 1314.46 | 1314.46 |
| many4 1×8 | scalar | 385.01 | 263.74 | 258.37 | 255.45 | 283.30 | 416.27 | 946.55 | 946.55 |
| many4 1×8 | AVX2 | 341.46 | 188.63 | 178.71 | 174.59 | 197.81 | 348.13 | 1290.71 | 1290.71 |
| stack 4×10 | scalar | 35.43 | 35.11 | 41.48 | 41.52 | 47.08 | 59.68 | 370.39 | 370.44 |
| stack 4×10 | AVX2 | 35.39 | 27.58 | 31.51 | 31.63 | 33.26 | 42.98 | 446.05 | 446.10 |
| Tumbler 1×10 | scalar | 12.90 | 72.08 | 356.42 | 376.11 | 485.41 | 541.97 | 1168.61 | 1168.61 |
| Tumbler 1×10 | AVX2 | 13.26 | 70.68 | 332.23 | 356.92 | 444.84 | 495.12 | 1813.77 | 1940.77 |
| CollisionCallbacks 1×10 | scalar | 10.94 | 19.69 | 34.76 | 33.72 | 42.26 | 53.80 | 433.03 | 433.37 |
| CollisionCallbacks 1×10 | AVX2 | 11.19 | 16.96 | 29.78 | 28.33 | 37.15 | 85.16 | 511.77 | 514.24 |
| SleepWake 1×10 | scalar | 36.52 | 14.73 | 7.11 | 0.05 | 50.93 | 57.13 | 417.73 | 417.73 |
| SleepWake 1×10 | AVX2 | 53.26 | 12.85 | 5.98 | 0.05 | 40.90 | 54.12 | 496.23 | 496.23 |
| ConstraintMix 1×10 | scalar | 25.15 | 38.39 | 62.90 | 66.46 | 80.96 | 100.31 | 523.47 | 525.44 |
| ConstraintMix 1×10 | AVX2 | 25.86 | 40.92 | 60.51 | 63.23 | 79.59 | 89.63 | 624.88 | 688.33 |
| AddPair 4×10 | scalar | 1170.36 | 2093.28 | 258.57 | 119.31 | 1108.71 | 6198.30 | 4822.41 | 4822.41 |
| AddPair 4×10 | AVX2 | 1039.81 | 2051.17 | 258.44 | 118.32 | 1112.29 | 5900.99 | 5234.58 | 5234.58 |

## Independent CPU sample check (middle window)

Flat interrupted program counters, six processes per row. Counts and % of all samples (including unmapped). Not a call tree; dispatch includes inlined filter and persistence code. Not a split of the coarse wall timer.

| Case | Mode | n | Geometry | Tree | Dispatch | Contact iteration | Other |
|---|---|---:|---:|---:|---:|---:|---:|
| pile20 | scalar | 273 | 82 (30.04%) | 0 (0.00%) | 3 (1.10%) | 149 (54.58%) | 39 (14.29%) |
| pile20 | AVX2 | 201 | 75 (37.31%) | 2 (1.00%) | 1 (0.50%) | 71 (35.32%) | 52 (25.87%) |
| many4 | scalar | 276 | 81 (29.35%) | 4 (1.45%) | 7 (2.54%) | 150 (54.35%) | 34 (12.32%) |
| many4 | AVX2 | 186 | 71 (38.17%) | 3 (1.61%) | 5 (2.69%) | 52 (27.96%) | 55 (29.57%) |
| Tumbler | scalar | 700 | 228 (32.57%) | 80 (11.43%) | 26 (3.71%) | 254 (36.29%) | 112 (16.00%) |
| Tumbler | AVX2 | 652 | 260 (39.88%) | 93 (14.26%) | 27 (4.14%) | 129 (19.79%) | 143 (21.93%) |
| AddPair | scalar | 312 | 0 (0.00%) | 197 (63.14%) | 60 (19.23%) | 1 (0.32%) | 54 (17.31%) |
| AddPair | AVX2 | 313 | 2 (0.64%) | 186 (59.42%) | 65 (20.77%) | 1 (0.32%) | 59 (18.85%) |

## Middle-window activity

Counts over the window; pass = reached contact generation; hit = nonempty geometry; active pairs = solver manifolds accumulated across ticks. Wide = manifold-lane applications, not points.

| Case | Mode | Ticks | Candidates | Pass | Hit | First collision | Active pairs | Linked constraints | Wide | Scalar fallback or original |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| stack 1×8 | scalar | 720 | 27360 | 11520 | 11520 | 0 | 11520 | 0 | 0 | 92160 |
| stack 1×8 | AVX2 | 720 | 27360 | 11520 | 11520 | 0 | 11520 | 0 | 92160 | 0 |
| pile20 1×8 | scalar | 720 | 424800 | 418813 | 373892 | 749 | 373892 | 0 | 0 | 2991136 |
| pile20 1×8 | AVX2 | 720 | 424800 | 414886 | 395347 | 470 | 395347 | 0 | 3140696 | 0 |
| many4 1×8 | scalar | 720 | 417600 | 411113 | 383040 | 0 | 383040 | 0 | 0 | 3064320 |
| many4 1×8 | AVX2 | 720 | 417600 | 404640 | 382382 | 9 | 382382 | 0 | 3035768 | 0 |
| stack 4×10 | scalar | 2880 | 109440 | 46080 | 46080 | 0 | 46080 | 0 | 0 | 460800 |
| stack 4×10 | AVX2 | 2880 | 109440 | 46080 | 46080 | 0 | 46080 | 0 | 460800 | 0 |
| Tumbler 1×10 | scalar | 1320 | 2118818 | 1076638 | 642350 | 19811 | 642350 | 2640 | 0 | 6423500 |
| Tumbler 1×10 | AVX2 | 1320 | 2118818 | 1076638 | 642350 | 19811 | 642350 | 2640 | 5924780 | 0 |
| CollisionCallbacks 1×10 | scalar | 420 | 69710 | 43252 | 37513 | 649 | 37270 | 0 | 0 | 372700 |
| CollisionCallbacks 1×10 | AVX2 | 420 | 70210 | 43829 | 37719 | 654 | 37452 | 0 | 351380 | 0 |
| SleepWake 1×10 | scalar | 240 | 7751 | 3137 | 2599 | 89 | 2560 | 0 | 0 | 25600 |
| SleepWake 1×10 | AVX2 | 240 | 8545 | 3280 | 2759 | 82 | 2723 | 0 | 25640 | 0 |
| ConstraintMix 1×10 | scalar | 420 | 80441 | 61721 | 52992 | 337 | 52982 | 36497 | 0 | 529820 |
| ConstraintMix 1×10 | AVX2 | 420 | 80441 | 61721 | 52992 | 337 | 52982 | 36497 | 514430 | 0 |
| AddPair 4×10 | scalar | 3280 | 9822555 | 47116 | 20948 | 38 | 20948 | 0 | 0 | 209480 |
| AddPair 4×10 | AVX2 | 3280 | 9762064 | 47990 | 22461 | 41 | 22461 | 0 | 217170 | 0 |
