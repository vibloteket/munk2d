/* Native application traces. Compile with -DVERIFY for untimed observations
 * only. */
#define _POSIX_C_SOURCE 200809L
#include "fixture.h"
#ifdef VERIFY
static void observe(World *w, int t) {
  w->awake = 0;
  for (int i = 0; i < w->n; i++) {
    cpBody *b = w->body[i];
    cpVect p = cpBodyGetPosition(b), v = cpBodyGetVelocity(b);
    double omega = cpBodyGetAngularVelocity(b), angle = cpBodyGetAngle(b);
    double state[] = {p.x, p.y, v.x, v.y, angle, omega};
    for (int j = 0; j < 6; j++) {
      REQUIRE(isfinite(state[j]));
      const unsigned char *bytes = (void *)&state[j];
      for (size_t k = 0; k < sizeof(double); k++)
        w->hash = (w->hash ^ bytes[k]) * UINT64_C(1099511628211);
    }
    w->awake += !cpBodyIsSleeping(b);
    w->speed = fmax(w->speed, cpvlength(v));
    w->drift = fmax(w->drift, fabs(p.x - lane(w, i)));
    REQUIRE(p.y > .40 && p.y < 6 && fabs(omega) < 10);
    if (stack(w->scene)) {
      double below = i % Height ? cpBodyGetPosition(w->body[i - 1]).y + .5 : 0;
      REQUIRE(p.y - .5 > below - .10);
    }
    if (w->scene == Level && t == 100)
      REQUIRE(fabs(p.y - .5) < .055);
    if (w->scene == Rotor) {
      REQUIRE(fabs(p.y - 2) < 1e-6);
      if (t == 359 || t == 479)
        REQUIRE(fabs(omega - (t == 359 ? -3 : 3)) < 1e-6);
    }
    if (w->scene == Level && t == 396 && i == 60 % w->n)
      REQUIRE(p.y > .85);
    if (stack(w->scene) && t == 366 && i % Height == 0)
      REQUIRE(p.y > .51);
    if ((t == 359 || t == 479) && w->scene != Rotor && w->scene != Sandbox)
      REQUIRE(fabs(p.y - (stack(w->scene) ? .5 + i % Height : .5)) < .055);
  }
  if (w->scene == Sleep && t >= 240 && t < 360)
    REQUIRE(!w->awake);
  if (w->scene != Sleep || t == 360)
    REQUIRE(w->awake == w->n);
}
static void report(World *w, int window) {
  REQUIRE(w->depth < .10 && w->speed < 7 && w->drift < .05);
  if (w->scene == Rotor || (w->scene == Sleep && window == 1))
    REQUIRE(!w->pairs);
  else
    REQUIRE(w->pairs >= w->n);
  if (w->scene == Heavy && window == 1)
    REQUIRE(w->pairs >= 120 * w->n);
  if (w->scene == Sandbox)
    REQUIRE(w->removed == (window < 2 ? 10 : 40));
  printf("{\"pairs\":%d,\"points\":%d,\"hits\":%d,\"removed\":%d,\"awakeEnd\":%"
         "d,\"peakDepth\":%.9g,\"peakSpeed\":%.9g,\"peakDrift\":%.9g,\"state\":"
         "\"%016llx\"}\n",
         w->pairs, w->points, w->hits, w->removed, w->awake, w->depth, w->speed,
         w->drift, (unsigned long long)w->hash);
}
#else
static double now(void) {
  struct timespec t;
  REQUIRE(clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t) == 0);
  return t.tv_sec + t.tv_nsec * 1e-9;
}
#endif
int main(int argc, char **argv) {
  REQUIRE(argc == 3);
  int scene = atoi(argv[1]), groups = atoi(argv[2]);
  REQUIRE(scene >= Level && scene <= Sandbox && (groups == 4 || groups == 32));
  World w = {0};
#ifndef VERIFY
  double start = now();
#endif
  populate(&w, scene, groups, cpSpaceNew());
#ifndef VERIFY
  double init = now() - start;
#endif
  int end[] = {240, 360, 480};
  for (int j = 0, t = 0; j < 3; j++) {
#ifdef VERIFY
    w.pairs = w.points = w.hits = w.removed = 0;
    w.depth = w.speed = w.drift = 0;
#else
    start = now();
#endif
    for (; t < end[j]; t++) {
      input(&w, t);
      cpSpaceStep(w.s, 1.0 / 120);
#ifdef VERIFY
      observe(&w, t);
#endif
    }
#ifdef VERIFY
    report(&w, j);
#else
    printf("{\"setup\":%.12g,\"run\":%.12g}\n", init, now() - start);
#endif
  }
  for (int i = 0; i < w.n; i++)
    drop(&w, i);
  cpSpaceRemoveShape(w.s, w.floor);
  cpShapeFree(w.floor);
  cpSpaceFree(w.s);
}
