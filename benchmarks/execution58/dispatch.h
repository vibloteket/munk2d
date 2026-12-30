static unsigned long long histogram[5], vectors, lanes58;
unsigned long long stores58;
static int enabled;
static const char *select58(int request) {
  enabled = 0;
#if defined(AVX58)
  if (request && __builtin_cpu_supports("avx2")) {
    enabled = 4;
    return "avx2";
  }
#elif defined(NEON58)
  if (request && (getauxval(AT_HWCAP) & HWCAP_ASIMD)) {
    enabled = 2;
    return "neon";
  }
#endif
  return "scalar";
}
static void solve58(Space *s, double dt, int iterations) {
  World *w = &s->w;
  Bank *bank = &w->bank[w->epoch & 1];
  for (int r = 0; r <= iterations; r++) {
    for (int i = 0; i < bank->size; i++) {
      Block *p = &bank->blocks[i];
      if (p->sleeping) {
        int live=p->used-__builtin_popcount(p->sleeping);
        if (live) { lanes58+=live; scalar58(w->vel,p,!r); }
        continue;
      }
      if (!r)
        histogram[p->used]++;
#if defined(AVX58) || defined(NEON58)
      if (enabled && !(p->used % enabled)) {
        vectors += p->used / enabled;
        native58(w->vel, p, !r);
        continue;
      }
#endif
      lanes58 += p->used;
      scalar58(w->vel, p, !r);
    }
    if (s->pivots && s->pivots->count)
      sweep73(s, dt, !r);
  }
}
