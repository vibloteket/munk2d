# Matched-v1 results

Fastest qualifying **median wall ms per simulated second** [min, max], five rounds. Ratio = Munk / Box medians; paired range uses the same selected settings in each round. A dash means no qualifier, not zero time. All single-caller. See `cells.csv` for every rejection and observed error.

## Intel i5-12400T

104 cells, 57 ordinary and 29 strict passes; 520 final-state matches.

| Gate | Scene | Mode | Munk2D | Box2D | Ratio | Paired range |
|---|---|---|---|---|---:|---|
| ordinary | stack | scalar | 1×8: 0.559 [0.555, 0.567] | 4 sub: 0.398 [0.396, 0.403] | 1.41× | 1.38–1.43 |
| ordinary | stack | SIMD | 1×8: 0.448 [0.443, 0.451] | 4 sub: 0.243 [0.241, 0.244] | 1.85× | 1.83–1.85 |
| ordinary | pile20 | scalar | 1×8: 15.702 [15.500, 17.591] | 4 sub: 8.837 [8.746, 9.064] | 1.78× | 1.75–1.99 |
| ordinary | pile20 | SIMD | 1×8: 11.688 [11.573, 11.870] | 4 sub: 3.631 [3.629, 3.772] | 3.22× | 3.09–3.26 |
| ordinary | many4 | scalar | 1×8: 15.607 [15.576, 15.749] | 2 sub: 5.004 [4.977, 5.426] | 3.12× | 2.88–3.15 |
| ordinary | many4 | SIMD | 1×8: 10.876 [10.762, 10.984] | 2 sub: 2.431 [2.421, 2.939] | 4.47× | 3.70–4.52 |
| ordinary | friction8 | scalar | — | — | — | — |
| ordinary | friction8 | SIMD | — | — | — | — |
| strict | stack | scalar | 4×10: 2.511 [2.476, 2.595] | — | — | — |
| strict | stack | SIMD | 4×10: 1.875 [1.866, 1.897] | — | — | — |
| strict | pile20 | scalar | 2×10: 35.139 [35.084, 35.568] | — | — | — |
| strict | pile20 | SIMD | 1×10: 12.156 [12.022, 15.805] | — | — | — |
| strict | many4 | scalar | 1×8: 15.607 [15.576, 15.749] | — | — | — |
| strict | many4 | SIMD | 1×8: 10.876 [10.762, 10.984] | — | — | — |
| strict | friction8 | scalar | — | — | — | — |
| strict | friction8 | SIMD | — | — | — | — |

### Errors at selected settings

Depth, height and speed normalized by side. Speed and spin are maxima over the last 120 frames. CPU in ms per simulated second, p99 in µs/frame.

|Gate|Mode|Engine / scene / setting|Peak|Rest|Speed|Spin|Height|CPU|p99|
|---|---|---|---:|---:|---:|---:|---:|---:|---:|
|ordinary|scalar|munk / stack / 1×8|0.025000|0.0050000|0.0053436|0.00095303|0.039757|0.559|11.228|
|ordinary|scalar|box / stack / 4 sub|0.0086107|0.0049394|0.000011946|0.0000013683|0.020394|0.398|8.004|
|ordinary|SIMD|munk / stack / 1×8|0.025000|0.0049999|0.0063640|0.0011344|0.039689|0.447|9.632|
|ordinary|SIMD|box / stack / 4 sub|0.0086107|0.0049394|0.000011946|0.0000013683|0.020394|0.243|5.413|
|ordinary|scalar|munk / pile20 / 1×8|0.0087257|0.0050000|0.00013201|0.0000092317|0.049194|15.697|325.023|
|ordinary|scalar|box / pile20 / 4 sub|0.0036554|0.0036529|0.000048675|0.000043195|0.029839|8.836|177.099|
|ordinary|SIMD|munk / pile20 / 1×8|0.010553|0.0050062|0.00016400|0.000012225|0.050395|11.686|226.749|
|ordinary|SIMD|box / pile20 / 4 sub|0.0036554|0.0036529|0.000048675|0.000043195|0.029839|3.630|68.755|
|ordinary|scalar|munk / many4 / 1×8|0.0034187|0.0030790|1.0376e-14|1.2475e-15|0.0093789|15.606|288.315|
|ordinary|scalar|box / many4 / 2 sub|0.0069294|0.0069294|0.000013799|0.0000094040|0.030626|5.004|98.368|
|ordinary|SIMD|munk / many4 / 1×8|0.0042954|0.0039128|1.0172e-14|1.2953e-15|0.012306|10.872|211.123|
|ordinary|SIMD|box / many4 / 2 sub|0.0069294|0.0069294|0.000013799|0.0000094040|0.030626|2.431|47.744|
|strict|scalar|munk / stack / 4×10|0.0081664|0.0050000|0.0000028096|4.9997e-7|0.030578|2.510|51.418|
|strict|SIMD|munk / stack / 4×10|0.0081110|0.0050000|0.0000022771|4.0522e-7|0.030352|1.875|36.096|
|strict|scalar|munk / pile20 / 2×10|0.0020224|0.0017365|6.9981e-10|4.7489e-11|0.0094337|35.137|661.299|
|strict|SIMD|munk / pile20 / 1×10|0.0079692|0.0050000|0.0000017543|1.2096e-7|0.038375|12.155|234.093|
|strict|scalar|munk / many4 / 1×8|0.0034187|0.0030790|1.0376e-14|1.2475e-15|0.0093789|15.606|288.315|
|strict|SIMD|munk / many4 / 1×8|0.0042954|0.0039128|1.0172e-14|1.2953e-15|0.012306|10.872|211.123|

### Separate shifted drift control

- munk: 20/20 passed; maximum travel error 0.1358%.
- box: 0/6 passed; maximum travel error 100.0000%.

## Galaxy S22

104 cells, 57 ordinary and 29 strict passes; 520 final-state matches.

| Gate | Scene | Mode | Munk2D | Box2D | Ratio | Paired range |
|---|---|---|---|---|---:|---|
| ordinary | stack | scalar | 1×10: 0.890 [0.860, 1.361] | 4 sub: 0.736 [0.699, 0.787] | 1.21× | 1.18–1.76 |
| ordinary | stack | SIMD | 1×10: 0.965 [0.846, 1.072] | 4 sub: 0.534 [0.423, 0.539] | 1.81× | 1.58–2.51 |
| ordinary | pile20 | scalar | 1×10: 23.520 [23.408, 28.729] | 4 sub: 16.565 [16.536, 16.571] | 1.42× | 1.41–1.73 |
| ordinary | pile20 | SIMD | 1×8: 22.454 [22.404, 22.469] | 4 sub: 8.297 [8.256, 8.429] | 2.71× | 2.66–2.72 |
| ordinary | many4 | scalar | 1×8: 25.770 [25.670, 26.146] | 2 sub: 9.277 [9.216, 9.345] | 2.78× | 2.76–2.83 |
| ordinary | many4 | SIMD | 1×8: 21.205 [21.121, 21.300] | 2 sub: 5.274 [5.244, 5.299] | 4.02× | 4.00–4.04 |
| ordinary | friction8 | scalar | — | — | — | — |
| ordinary | friction8 | SIMD | — | — | — | — |
| strict | stack | scalar | 4×10: 4.419 [4.006, 4.647] | — | — | — |
| strict | stack | SIMD | 4×10: 3.392 [3.214, 3.595] | — | — | — |
| strict | pile20 | scalar | 2×10: 57.355 [57.130, 57.514] | — | — | — |
| strict | pile20 | SIMD | 1×10: 23.534 [23.461, 23.625] | — | — | — |
| strict | many4 | scalar | 1×8: 25.770 [25.670, 26.146] | — | — | — |
| strict | many4 | SIMD | 1×8: 21.205 [21.121, 21.300] | — | — | — |
| strict | friction8 | scalar | — | — | — | — |
| strict | friction8 | SIMD | — | — | — | — |

### Errors at selected settings

Depth, height and speed normalized by side. Speed and spin are maxima over the last 120 frames. CPU in ms per simulated second, p99 in µs/frame.

|Gate|Mode|Engine / scene / setting|Peak|Rest|Speed|Spin|Height|CPU|p99|
|---|---|---|---:|---:|---:|---:|---:|---:|---:|
|ordinary|scalar|munk / stack / 1×10|0.025554|0.0050000|0.0025947|0.00046263|0.039865|0.886|24.883|
|ordinary|scalar|box / stack / 4 sub|0.0086107|0.0049394|0.000011946|0.0000013683|0.020394|0.722|12.578|
|ordinary|SIMD|munk / stack / 1×10|0.025794|0.0050000|0.0029371|0.00052338|0.039832|0.951|29.023|
|ordinary|SIMD|box / stack / 4 sub|0.0086107|0.0049394|0.000011946|0.0000013683|0.020394|0.526|9.219|
|ordinary|scalar|munk / pile20 / 1×10|0.0075708|0.0049754|0.000017362|0.0000011909|0.037590|23.313|577.109|
|ordinary|scalar|box / pile20 / 4 sub|0.0036554|0.0036529|0.000048675|0.000043195|0.029839|16.484|289.922|
|ordinary|SIMD|munk / pile20 / 1×8|0.010553|0.0050062|0.00016400|0.000012225|0.050395|22.325|404.922|
|ordinary|SIMD|box / pile20 / 4 sub|0.0036554|0.0036529|0.000048675|0.000043195|0.029839|8.267|153.321|
|ordinary|scalar|munk / many4 / 1×8|0.0034187|0.0030790|1.0440e-14|1.2679e-15|0.0093789|25.691|449.843|
|ordinary|scalar|box / many4 / 2 sub|0.0069294|0.0069294|0.000013799|0.0000094040|0.030626|9.240|169.609|
|ordinary|SIMD|munk / many4 / 1×8|0.0042954|0.0039128|1.0149e-14|1.2719e-15|0.012306|21.105|383.828|
|ordinary|SIMD|box / many4 / 2 sub|0.0069294|0.0069294|0.000013799|0.0000094040|0.030626|5.246|101.132|
|strict|scalar|munk / stack / 4×10|0.0081664|0.0050000|0.0000028096|4.9997e-7|0.030578|4.375|123.164|
|strict|SIMD|munk / stack / 4×10|0.0081110|0.0050000|0.0000022771|4.0522e-7|0.030352|3.350|96.680|
|strict|scalar|munk / pile20 / 2×10|0.0020224|0.0017365|6.9981e-10|4.7489e-11|0.0094337|57.153|999.218|
|strict|SIMD|munk / pile20 / 1×10|0.0079692|0.0050000|0.0000017543|1.2096e-7|0.038375|23.428|423.711|
|strict|scalar|munk / many4 / 1×8|0.0034187|0.0030790|1.0440e-14|1.2679e-15|0.0093789|25.691|449.843|
|strict|SIMD|munk / many4 / 1×8|0.0042954|0.0039128|1.0149e-14|1.2719e-15|0.012306|21.105|383.828|

### Separate shifted drift control

- munk: 20/20 passed; maximum travel error 0.1358%.
- box: 0/6 passed; maximum travel error 100.0000%.
