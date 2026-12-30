#include "core.h"
#include "measure.h"
#define ENTRY native58
#define GET(v, j) ((v)[j])
#ifdef AVX58
#include <immintrin.h>
typedef __m256d Real;
#define N 4
#define LOAD(f) _mm256_loadu_pd((f).x + lane)
#define SAVE(f, v) _mm256_storeu_pd((f).x + lane, v)
#define SPLAT(v) _mm256_set1_pd(v)
#define MIN2 _mm256_min_pd
#define MAX2 _mm256_max_pd
static inline Real keep(Real a, Real b, Real c) {
  return _mm256_blendv_pd(c, a, _mm256_cmp_pd(b, SPLAT(0.), _CMP_EQ_OQ));
}
#else
#include <arm_neon.h>
typedef float64x2_t Real;
#define N 2
#define LOAD(f) vld1q_f64((f).x + lane)
#define SAVE(f, v) vst1q_f64((f).x + lane, v)
#define SPLAT(v) vdupq_n_f64(v)
static inline Real MIN2(Real a, Real b) {
  return vbslq_f64(vcltq_f64(a, b), a, b);
}
static inline Real MAX2(Real a, Real b) {
  return vbslq_f64(vcgtq_f64(a, b), a, b);
}
static inline Real keep(Real a, Real b, Real c) {
  return vbslq_f64(vceqzq_f64(b), a, c);
}
#endif
static inline Real plus84(Real a, Real b) { return keep(a, b, a + b); }
static inline Real minus84(Real a, Real b) { return keep(a, b, a - b); }
static inline Real gather(Motion *v, int *id, int k) {
  Real r;
  for (int j = 0; j < N; j++) {
    Motion m = v[id[j]];
    r[j] = k == 0 ? m.v.x : k == 1 ? m.v.y : m.w;
  }
  return r;
}
#include "kernel.inc"
