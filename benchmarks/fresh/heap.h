// Untimed only. Track requested heap, not allocator overhead or RSS.
static struct {
  void *p;
  size_t n;
} slots64[8192];
static size_t live64, peak64, calls64;
static int stepping64;
void *__real_malloc(size_t);
void *__real_calloc(size_t, size_t);
void *__real_realloc(void *, size_t);
void __real_free(void *);
static void forget64(void *p) {
  if (!p)
    return;
  for (int i = 0; i < 8192; i++)
    if (slots64[i].p == p) {
      live64 -= slots64[i].n;
      slots64[i].p = NULL;
      return;
    }
  abort();
}
static void *track64(void *p, size_t n) {
  REQUIRE(p);
  calls64 += stepping64;
  live64 += n;
  if (live64 > peak64)
    peak64 = live64;
  for (int i = 0; i < 8192; i++)
    if (!slots64[i].p) {
      slots64[i].p = p;
      slots64[i].n = n;
      return p;
    }
  abort();
}
void *__wrap_malloc(size_t n) { return track64(__real_malloc(n), n); }
void *__wrap_calloc(size_t n, size_t m) {
  return track64(__real_calloc(n, m), n * m);
}
void *__wrap_realloc(void *p, size_t n) {
  forget64(p);
  return track64(__real_realloc(p, n), n);
}
void __wrap_free(void *p) {
  forget64(p);
  __real_free(p);
}
