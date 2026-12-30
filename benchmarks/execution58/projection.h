/* Only the inner SAT reduction changes. Fall back on ambiguous ties at zero
 * and on nonfinite products/sums; no NaN assumption, FMA or padded reads. */
#if PACKED
#include <immintrin.h>
_Static_assert(sizeof(Vec) == 2 * sizeof(double), "interleaved xy");
#endif
#if PROBE
static uint64_t axes, groups, slow, queries, polygons, hits[3];
#define COUNT(x) (++(x))
#else
#define COUNT(x) ((void)0)
#endif
static __attribute__((noinline)) double originalFold(Vec n, const Hull *s) {
  double lo = INFINITY;
  for (int j = 0; j < s->n; j++)
    lo = fmin(lo, dot2(n, s->v[j]));
  return lo;
}
static inline double project(Vec n, const Hull *s) {
  COUNT(axes);
  int j = 0;
  double lo = INFINITY;
#if PACKED
  for (; j + 4 <= s->n; j += 4) {
    COUNT(groups);
    __m256d a, b;
    memcpy(&a, s->v + j, sizeof a);
    memcpy(&b, s->v + j + 2, sizeof b);
    // Both components are in 0,2,1,3 order. Only a nonzero finite
    // minimum can use this reduction, so equal minima are identical.
    __m256d x = _mm256_unpacklo_pd(a, b), y = _mm256_unpackhi_pd(a, b);
    __m256d q = _mm256_add_pd(_mm256_mul_pd(x, _mm256_set1_pd(n.x)),
                              _mm256_mul_pd(y, _mm256_set1_pd(n.y)));
    __m256d absq = _mm256_andnot_pd(_mm256_set1_pd(-0.), q);
    if (_mm256_movemask_pd(
            _mm256_cmp_pd(absq, _mm256_set1_pd(INFINITY), _CMP_LT_OQ)) != 15)
      goto retry;
    __m128d t =
        _mm_min_pd(_mm256_castpd256_pd128(q), _mm256_extractf128_pd(q, 1));
    double v = _mm_cvtsd_f64(_mm_min_sd(t, _mm_unpackhi_pd(t, t)));
    lo = v < lo ? v : lo;
  }
#endif
  for (; j < s->n; j++) {
    double v = dot2(n, s->v[j]);
    if (!isfinite(v))
      goto retry;
    lo = v < lo ? v : lo;
  }
  if (lo != 0)
    return lo;
retry:
  COUNT(slow);
  return originalFold(n, s);
}
