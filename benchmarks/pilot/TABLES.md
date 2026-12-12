# MunkBench v5 — measured coverage and size tables

## All 26 smoke scenarios

B/D/S = final bodies enumerated by the space / dynamic bodies / shapes (the embedded static body is not enumerated). Pairs/active = summed active shape-pair contacts divided by summed awake dynamic bodies, not candidate pairs or graph degree. New % = observed shape pairs absent at the previous physics step divided by pair observations after the first step; includes reactivation. Peak component = largest connected set of awake dynamic bodies via active contacts or joints, including singletons. Static and kinematic endpoints do not join sets. J/Sleep = peak active constraints / peak sleeping bodies. These are baseline observations; Wide is AVX2 steps with at least one multi-lane packet / all physics steps. AddPair uses four physics steps per frame, the others one. See README for callbacks, queries and limitations.

| Scenario | Size | B/D/S | Pairs/active | New % | Peak component | J/Sleep | Wide |
|---|---:|---:|---:|---:|---:|---:|---:|
| FallingSquares | 10 | 150/150/151 | 1.15 | 1.8 | 146 | 0/0 | 1300/1300 |
| FallingCircles | 10 | 150/150/151 | 0.82 | 1.0 | 129 | 0/0 | 1222/1300 |
| Tumbler | 50 | 51/51/54 | 1.86 | 2.7 | 51 | 2/0 | 1496/1500 |
| AddPair | 100 | 101/101/101 | 0.06 | 2.1 | 76 | 0/0 | 534/4000 |
| MildN2 | 10 | 20/20/51 | 8.02 | 2.1 | 10 | 0/0 | 0/100 |
| N2 | 25 | 25/25/25 | 2.15 | 0.1 | 25 | 0/0 | 92/100 |
| Multifixture | 5 | 5/5/741 | 2.25 | 0.2 | 1 | 0/0 | 476/500 |
| MostlyStaticSingleBody | 10 | 10/10/52 | 0.35 | 1.2 | 10 | 0/0 | 90/400 |
| MostlyStaticMultiBody | 10 | 52/10/52 | 0.35 | 1.4 | 10 | 0/0 | 87/400 |
| Diagonal | 2 | 122/120/122 | 0.00 | — | 1 | 0/0 | 0/1000 |
| MixedStaticDynamic | 100 | 100/100/8527 | 0.53 | 5.1 | 11 | 0/0 | 393/400 |
| BigMobile | 1 | 3/3/4 | 0.00 | — | 3 | 3/0 | 0/1000 |
| SlowExplosion | 100 | 100/100/100 | 0.00 | — | 1 | 0/0 | 0/1000 |
| FrictionalPyramid | 8 | 36/36/37 | 1.77 | 0.1 | 36 | 0/0 | 900/900 |
| CollisionCallbacks | 24 | 24/24/25 | 0.95 | 1.9 | 2 | 0/0 | 584/600 |
| SleepWake | 20 | 20/20/21 | 1.02 | 6.0 | 8 | 0/20 | 49/420 |
| SurfaceVelocity | 24 | 24/24/25 | 0.79 | 0.5 | 24 | 0/0 | 339/600 |
| SlideConstraints | 50 | 100/100/0 | 0.00 | — | 2 | 50/0 | 0/600 |
| PivotConstraints | 50 | 100/100/0 | 0.00 | — | 2 | 50/0 | 0/600 |
| GrooveConstraints | 50 | 100/100/0 | 0.00 | — | 2 | 50/0 | 0/600 |
| GearConstraints | 100 | 200/200/0 | 0.00 | — | 2 | 100/0 | 0/600 |
| RatchetConstraints | 100 | 200/200/0 | 0.00 | — | 2 | 100/0 | 0/600 |
| RotaryLimitConstraints | 100 | 200/200/0 | 0.00 | — | 2 | 100/0 | 0/600 |
| DampedSpringConstraints | 50 | 100/100/0 | 0.00 | — | 2 | 50/0 | 0/600 |
| DampedRotarySpringConstraints | 100 | 200/200/0 | 0.00 | — | 2 | 100/0 | 0/600 |
| ConstraintMix | 100 | 200/134/201 | 1.02 | 0.8 | 16 | 100/26 | 588/600 |

## Timing pilot

B/A = baseline / AVX2 request. CPU µs per outer frame and per world construction, independent medians. Delta = median paired (A/B − 1) × 100 for frame time, with observed min and max. Wide % counts manifold-iterations in packets with 2–4 lanes divided by ten times active manifold observations in the AVX2 run. It is not SIMD time or hardware utilization. A dash means no contacts. Status is per cell, not a pass for the entire profile.

| Scenario | Profile (size) | Frame µs B/A | Setup µs B/A | Delta % [min, max] | Wide steps | Wide % | Interpretation |
|---|---|---:|---:|---:|---:|---:|---|
| Multifixture | smoke (5) | 28.32/27.92 | 807.25/806.75 | -1.6 [-2.6, 2.8] | 476/500 | 66.61 | unresolved |
| Multifixture | reference (25) | 602.15/602.78 | 5533.50/5518.00 | 0.5 [-0.5, 1.3] | 3/500 | 0.006789 | unresolved |
| Multifixture | extended (100) | 2366.09/2363.78 | 16361.00/16281.50 | 0.0 [-1.3, 1.0] | 3/500 | 0.002031 | unresolved |
| MostlyStaticSingleBody | smoke (10) | 1.24/1.26 | 16.08/17.92 | 2.3 [-2.6, 8.3] | 90/400 | 39.15 | work differs |
| MostlyStaticSingleBody | reference (50) | 13.38/12.53 | 747.75/763.50 | -6.3 [-8.4, 0.8] | 377/400 | 94.01 | work differs |
| MostlyStaticSingleBody | extended (200) | 147.69/146.40 | 48660.50/48482.00 | -0.9 [-1.8, -0.7] | 400/400 | 98.77 | outside v5 |
| FrictionalPyramid | smoke (8) | 34.68/22.89 | 18.50/19.50 | -34.1 [-34.2, -33.5] | 900/900 | 98.41 | faster (pilot) |
| FrictionalPyramid | reference (16) | 147.10/105.68 | 62.00/63.00 | -28.1 [-28.5, -28.0] | 900/900 | 98.61 | work differs |
| FrictionalPyramid | extended (45) | 1720.15/1316.72 | 571.00/573.50 | -23.5 [-24.1, -22.7] | 850/900 | 93.13 | outside v5 |
| PivotConstraints | smoke (50) | 5.04/5.00 | 9.21/10.08 | -0.4 [-10.5, 0.8] | 0/600 | — | no wide work |
| PivotConstraints | reference (500) | 58.99/58.96 | 93.50/93.75 | -0.1 [-0.4, 3.4] | 0/600 | — | no wide work |
| PivotConstraints | extended (2000) | 411.46/412.42 | 505.00/503.50 | -0.5 [-3.4, 4.1] | 0/600 | — | no wide work |
| ConstraintMix | smoke (100) | 61.28/59.33 | 87.33/89.67 | -3.4 [-4.7, -3.1] | 588/600 | 97.06 | faster (pilot) |
| ConstraintMix | reference (500) | 385.91/389.05 | 470.50/462.00 | 1.3 [0.5, 2.6] | 588/600 | 98.66 | outside v5 |
| ConstraintMix | extended (2000) | 2038.21/2045.13 | 2591.50/2551.00 | 0.3 [-0.6, 1.3] | 588/600 | 99.69 | outside v5 |

## Work behind the timing pairs

Counts are summed over the run, except final bodies and shapes and peak dynamic component. B/A as above. Failures are counts of individual v5 violations for this scenario only: baseline vs itself / AVX2 vs baseline. The baseline self-check can fail absolute rules.

| Scenario | Size | B/D/S baseline | Pairs B/A | Points B/A | New B/A | Peak component B/A | Failures B/A |
|---|---:|---:|---:|---:|---:|---:|---:|
| Multifixture | 5 | 5/5/741 | 5630/5630 | 11260/11260 | 10/10 | 1/1 | 0/0 |
| MostlyStaticSingleBody | 10 | 10/10/52 | 1413/1420 | 1413/1420 | 17/19 | 10/10 | 0/0 |
| FrictionalPyramid | 8 | 36/36/37 | 57278/57278 | 114556/114556 | 56/56 | 36/36 | 0/0 |
| PivotConstraints | 50 | 100/100/0 | 0/0 | 0/0 | 0/0 | 2/2 | 0/0 |
| ConstraintMix | 100 | 200/134/201 | 72938/72938 | 86856/86856 | 577/577 | 16/16 | 0/0 |
| FrictionalPyramid | 16 | 136/136/137 | 230665/240472 | 451056/458188 | 576/1125 | 136/136 | 0/0 |
| Multifixture | 25 | 25/25/3321 | 176745/176745 | 341629/341629 | 6300/6300 | 20/20 | 0/0 |
| MostlyStaticSingleBody | 50 | 50/50/2212 | 9975/9092 | 9975/9092 | 487/465 | 50/50 | 0/0 |
| PivotConstraints | 500 | 1000/1000/0 | 0/0 | 0/0 | 0/0 | 2/2 | 0/0 |
| ConstraintMix | 500 | 1000/667/1001 | 328272/328272 | 368731/368731 | 7020/7020 | 409/409 | 1/1 |
| FrictionalPyramid | 45 | 1035/1035/1036 | 2168856/2148598 | 3714039/3593986 | 16428/16362 | 1035/1035 | 0/15 |
| Multifixture | 100 | 100/100/7653 | 590834/590834 | 1071728/1071728 | 56490/56490 | 100/100 | 0/0 |
| MostlyStaticSingleBody | 200 | 200/200/38812 | 51383/57975 | 51383/57975 | 4498/4514 | 200/200 | 0/1 |
| PivotConstraints | 2000 | 4000/4000/0 | 0/0 | 0/0 | 0/0 | 2/2 | 0/0 |
| ConstraintMix | 2000 | 4000/2667/4001 | 981186/981186 | 1078983/1078983 | 32797/32797 | 569/569 | 5/5 |
