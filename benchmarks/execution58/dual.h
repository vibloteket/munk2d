static int sameDouble(double a, double b) { return !memcmp(&a, &b, sizeof a); }
static int sameVec(Vec a, Vec b) {
  return sameDouble(a.x, b.x) && sameDouble(a.y, b.y);
}
static inline int sameManifold(int x, const Manifold *a, int y, const Manifold *b) {
  if (x != y || x < 0 || x > 2)
    return 0;
  if (!x)
    return 1;
  if (a->count != x || b->count != y || a->face != b->face ||
      !sameVec(a->n, b->n))
    return 0;
  for (int i = 0; i < x; i++)
    if (!sameDouble(a->gap[i], b->gap[i]) || !sameVec(a->point[i], b->point[i]))
      return 0;
  return 1;
}
static inline int collide(const Hull *a, const Hull *b, Vec d, double skin,
                          Manifold *m) {
  Manifold check = {0};
  int ref = baseline(a, b, d, skin, &check);
#if BASE
  int actual = ref;
  *m = check;
#else
  int actual = candidate(a, b, d, skin, m);
  CHECK(sameManifold(ref, &check, actual, m));
#endif
  CHECK(actual >= 0 && actual <= 2);
  queries++;
  polygons += a->n && b->n;
  hits[actual]++;
  return actual;
}
