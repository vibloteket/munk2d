#define _GNU_SOURCE
#define main original_main
#include "apps.c"
#undef main
#include <string.h>
#ifdef EXACT
#include "exact.h"
#endif
#ifdef HEAP
#include "heap.h"
#endif
#ifdef SAMPLE
#include "sample.h"
#else
#define active64 dummy64
static int dummy64;
#endif
static uint64_t ns(clockid_t id) {
  struct timespec ts;
  REQUIRE(!clock_gettime(id, &ts));
  return ts.tv_sec * UINT64_C(1000000000) + ts.tv_nsec;
}
int main(int argc, char **argv) {
  REQUIRE(argc == 3);
  int scene = atoi(argv[1]), lanes = atoi(argv[2]);
  REQUIRE(scene >= 0 && scene <= 5 && (lanes == 4 || lanes == 32));
  World w = {0};
  populate(&w, scene, lanes, cpSpaceNew());
  if (scene == 5) {
    for (int i = 0; i < w.n; i++)
      drop(&w, i);
    w.scene = Heavy;
    w.n = 0;
    for (int j = 0; j < 8; j++)
      for (int k = 0; k < 17 - j; k++) {
        int i = w.n++;
        spawn(&w, i, .5 + j + (j + 1) / 320.);
        cpBodySetPosition(w.body[i], cpv(24 + (k - (16 - j) * .5) * 263 / 256.,
                                         .5 + j + (j + 1) / 320.));
        cpBodySetVelocity(w.body[i], cpv(k % 2 ? -.036 : .036, 0));
        cpBodySetAngularVelocity(w.body[i], j % 2 ? -.011 : .011);
      }
  }
  uint64_t frame[480];
  for (int j = 0, t = 0; j < 3; j++) {
#ifdef VERIFY
    w.pairs = w.points = w.hits = w.removed = 0;
    w.depth = w.speed = w.drift = 0;
#endif
    int first = t;
    uint64_t cpu = ns(CLOCK_THREAD_CPUTIME_ID);
    for (; t < 240 + 120 * j; t++) {
      if (scene != 5)
        input(&w, t);
      uint64_t a = ns(CLOCK_MONOTONIC_RAW);
      active64 = j + 1;
#ifdef HEAP
      stepping64 = 1;
#endif
      cpSpaceStep(w.s, 1. / 120);
      active64 = 0;
#ifdef EXACT
      exact64(&w, t);
#endif
#ifdef HEAP
      stepping64 = 0;
#endif
      frame[t] = ns(CLOCK_MONOTONIC_RAW) - a;
#ifdef VERIFY
      if (scene != 5)
        observe(&w, t);
      else
        for (int i = 0; i < w.n; i++) {
          cpBody *b = w.body[i];
          cpVect p = cpBodyGetPosition(b), v = cpBodyGetVelocity(b);
          double z[] = {p.x,
                        p.y,
                        v.x,
                        v.y,
                        cpBodyGetAngle(b),
                        cpBodyGetAngularVelocity(b)};
          REQUIRE(p.y > .39 && p.y < 9 && fabs(p.x - 24) < 15 &&
                  cpvlength(v) < 7);
          for (int k = 0; k < 6; k++)
            REQUIRE(isfinite(z[k]));
          for (size_t k = 0; k < sizeof z; k++)
            w.hash =
                (w.hash ^ ((unsigned char *)z)[k]) * UINT64_C(1099511628211);
        }
#endif
    }
    cpu = ns(CLOCK_THREAD_CPUTIME_ID) - cpu;
#ifdef HEAP
    fprintf(stderr, "%zu %zu\n", peak64, calls64);
    calls64 = 0;
    peak64 = live64;
#endif
#ifdef VERIFY
    if (scene == 5) {
      REQUIRE(w.pairs > 0 && w.depth < .1);
      printf(
          "{\"pairs\":%d,\"points\":%d,\"depth\":%.9g,\"state\":\"%016lx\"}\n",
          w.pairs, w.points, w.depth, w.hash);
    } else
      report(&w, j);
#else
    printf("%lu", cpu);
    for (int k = first; k < t; k++)
      printf(" %lu", frame[k]);
    puts("");
#endif
  }
  for (int i = 0; i < w.n; i++)
    drop(&w, i);
  cpSpaceRemoveShape(w.s, w.floor);
  cpShapeFree(w.floor);
  cpSpaceFree(w.s);
#ifdef HEAP
  REQUIRE(!live64);
#endif
}
