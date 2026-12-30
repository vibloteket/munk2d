#include "core.h"
#include "measure.h"
#define ENTRY scalar58
#define N 1
typedef double Real;
#define LOAD(f) ((f).x[lane])
#define SAVE(f, v) ((f).x[lane] = (v))
#define SPLAT(v) (v)
#define GET(v, j) (v)
static inline double MAX2(double a, double b) { return a > b ? a : b; }
static inline double MIN2(double a, double b) { return a < b ? a : b; }
static inline Real plus84(Real a, Real b) { return b == 0 ? a : a + b; }
static inline Real minus84(Real a, Real b) { return b == 0 ? a : a - b; }
static inline Real gather(Motion *v, int *id, int k) {
  Motion m = v[*id];
  return k == 0 ? m.v.x : k == 1 ? m.v.y : m.w;
}
#include "kernel.inc"
