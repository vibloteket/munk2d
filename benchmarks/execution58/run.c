#ifdef NEON58
#include <asm/hwcap.h>
#include <sys/auxv.h>
#endif
#include "space.h"
#include <fenv.h>
static uint64_t ns(clockid_t id) {
  struct timespec t;
  CHECK(!clock_gettime(id, &t));
  return t.tv_sec * 1000000000ULL + t.tv_nsec;
}
static uint64_t hash = 14695981039346656037ULL;
static void mix(uint64_t a) {
#ifdef EXACT58
  CHECK(fwrite(&a, sizeof a, 1, stdout)==1);
#endif
  hash = (hash ^ a) * 1099511628211ULL; }
static void real(double x) {
  uint64_t u;
  CHECK(isfinite(x));
  memcpy(&u, &x, 8);
  mix(u);
}
static int cmp(const void *a, const void *b) {
  uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
  return (x > y) - (x < y);
}
int main(int argc, char **argv) {
  CHECK(argc == 5 && fegetround() == FE_TONEAREST);
  const char *kernel = select58(atoi(argv[1]));
  char scene = *argv[2];
  int steps = atoi(argv[3]), hz = atoi(argv[4]);
  CHECK(steps > 0 && hz > 0);
  uint64_t *samples = calloc(steps, sizeof *samples);
  CHECK(samples);
  Space *s = new54(-10, 1);
  CHECK(s && track59(s, (Hooks59){0}));
  int cols = scene == 't'   ? 1
             : scene == 'p' ? 14
                            : 31,
      rows = scene == 'p'   ? 8
             : scene == 't' ? 1
                            : 3;
  double offset = scene == 'l' ? 1e6 : 0;
  Id prev = 0;
  for (int i = 0; i < cols; i++)
    for (int j = 0; j < rows; j++) {
      int diskOnly = scene == 'd';
      double x = offset + i * (scene == 'p' ? 1.005 : 3.) +
                 (scene == 'p' ? .018 * (j % 2) : 0);
      Id id = body54(s, (Vec){x, .5 + j + .001}, 0,
                     (Motion){{scene == 'p' ? .05 : 0, 0}, 0}, 1,
                     diskOnly ? .125 : 1. / 6);
      CHECK(id);
      Shape g = diskOnly ? disk(.5, 1, .5) : rectShape(.5, .5, 1, .5);
      CHECK(attach54(s, id, (Spec54){g, {0}, everyone, 0}));
      if (scene == 'j' && j)
        CHECK(
            pivot73(s, prev, id, (PivotSpec73){{0, .5}, {0, -.5}, .2, .25, 10})
                .value);
      prev = id;
    }
  unsigned long long warm = 0, sum = 0, cpu = 0;
  double depth = 0;
  for (int t = 0; t < steps; t++) {
    uint64_t c = ns(CLOCK_THREAD_CPUTIME_ID), a = ns(CLOCK_MONOTONIC);
    int ok = step84(s, 1. / hz, 6);
    samples[t] = ns(CLOCK_MONOTONIC) - a;
    cpu += ns(CLOCK_THREAD_CPUTIME_ID) - c;
    sum += samples[t];
    CHECK(ok && !s->w.locked);
    warm += s->stats.warm;
    mix(s->stats.warm);
    if (s->pivots)
      for (int q = 1; q <= s->pivots->count; q++) {
        Vec z = s->pivots->dense[q].impulse;
        real(z.x);
        real(z.y);
      }
    World *w = &s->w;
    Bank *bank = &w->bank[w->epoch & 1];
    mix(bank->size);
    for (int i = 1; i <= w->count; i++) {
      Pose p = w->pose[i];
      Motion v = w->vel[i];
      real(p.p.x);
      real(p.p.y);
      real(p.angle);
      real(v.v.x);
      real(v.v.y);
      real(v.w);
      depth =
          fmax(depth,
               (scene == 'd' ? .5 : .5 * (fabs(p.u.x) + fabs(p.u.y))) - p.p.y);
    }
    for (int i = 0; i < bank->size; i++) {
      Block *p = &bank->blocks[i];
      CHECK(p->used >= 1 && p->used <= 4);
      mix(p->used);
      for (int j = 0; j < p->used; j++) {
        for (int k = 0; k < j; k++) {
          if (p->ia.x[j])
            CHECK(p->a[j] != p->a[k] && p->a[j] != p->b[k]);
          if (p->ib.x[j])
            CHECK(p->b[j] != p->a[k] && p->b[j] != p->b[k]);
        }
        mix(p->a[j]);
        mix(p->b[j]);
        mix(p->face[j]);
        real(p->nx.x[j]);
        real(p->ny.x[j]);
        real(p->jt.x[j]);
        real(p->row[0].lambda.x[j]);
        real(p->row[1].lambda.x[j]);
      }
    }
    if (getenv("TRACE58"))
      printf("%d %016lx\n", t, (unsigned long)hash);
  }
  CHECK(warm && depth < .05);
  qsort(samples, steps, sizeof *samples, cmp);
  struct rusage ru;
  CHECK(!getrusage(RUSAGE_SELF, &ru));
#ifndef EXACT58
  printf("%c,%d,%d,%s,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%016lx,%.9g,%llu,%llu,"
         "%lu,%lu,%llu,%lu,%zu\n",
         scene, steps, hz, vectors ? kernel : "scalar", vectors, lanes58,
         histogram[1], histogram[2], histogram[3], histogram[4], warm,
         (unsigned long)hash, depth, sum, cpu,
         (unsigned long)samples[(99 * steps - 1) / 100],
         (unsigned long)packTime, stores58, (unsigned long)ru.ru_maxrss,
         sizeof *s + sizeof *s->life + (s->pivots ? sizeof *s->pivots : 0));
#endif
  free(samples);
  CHECK(close54(s));
}
