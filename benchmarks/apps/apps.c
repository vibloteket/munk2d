/* Native application traces. Compile with -DVERIFY for untimed observations
 * only. */
#define _POSIX_C_SOURCE 200809L
#include "chipmunk/chipmunk.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#define REQUIRE(x)                                                             \
  do {                                                                         \
    if (!(x)) {                                                                \
      fprintf(stderr, "apps:%d: %s\n", __LINE__, #x);                          \
      exit(1);                                                                 \
    }                                                                          \
  } while (0)
enum { Level, Sleep, Heavy, Rotor, Sandbox, Height = 6, Max = 32 * Height };
typedef struct {
  cpSpace *s;
  int scene, n;
  cpBody *body[Max];
  cpShape *shape[Max], *second[Max], *floor;
  cpConstraint *pivot[Max], *motor[Max];
#ifdef VERIFY
  int pairs, points, hits, removed, awake;
  double depth, speed, drift;
  uint64_t hash;
#endif
} World;
static int stack(int scene) { return scene == Sleep || scene == Heavy; }
static double lane(World *w, int i) {
  return 4 * (stack(w->scene) ? i / Height : i);
}
static void spawn(World *w, int i, double y) {
  int rotor = w->scene == Rotor;
  cpBody *b = w->body[i] = cpSpaceAddBody(
      w->s, cpBodyNew(1, rotor ? cpMomentForCircle(1, 0, .25, cpv(.6, 0)) : 1));
  cpBodySetPosition(b, cpv(lane(w, i), y));
  if (rotor) {
    cpBody *a = cpSpaceGetStaticBody(w->s);
    w->shape[i] = cpSpaceAddShape(w->s, cpCircleShapeNew(b, .25, cpv(.6, 0)));
    w->second[i] = cpSpaceAddShape(w->s, cpCircleShapeNew(b, .25, cpv(-.6, 0)));
    w->pivot[i] =
        cpSpaceAddConstraint(w->s, cpPivotJointNew(a, b, cpBodyGetPosition(b)));
    w->motor[i] = cpSpaceAddConstraint(w->s, cpSimpleMotorNew(a, b, 3));
    cpConstraintSetMaxForce(w->motor[i], 30);
  } else {
    w->shape[i] = cpSpaceAddShape(w->s, stack(w->scene)
                                            ? cpBoxShapeNew(b, 1, 1, 0)
                                            : cpCircleShapeNew(b, .5, cpvzero));
    cpShapeSetFriction(w->shape[i], .7);
  }
}
static void drop(World *w, int i) {
  if (w->scene == Rotor) {
    cpSpaceRemoveConstraint(w->s, w->motor[i]);
    cpConstraintFree(w->motor[i]);
    cpSpaceRemoveConstraint(w->s, w->pivot[i]);
    cpConstraintFree(w->pivot[i]);
    cpSpaceRemoveShape(w->s, w->second[i]);
    cpShapeFree(w->second[i]);
  }
  cpSpaceRemoveShape(w->s, w->shape[i]);
  cpShapeFree(w->shape[i]);
  cpSpaceRemoveBody(w->s, w->body[i]);
  cpBodyFree(w->body[i]);
}
// Application behavior: cancel bounce on landing, including after a jump.
static void land(cpArbiter *a, cpSpace *s, void *data) {
  (void)s;
  (void)data;
  cpArbiterSetRestitution(a, 0);
}
#ifdef VERIFY
static void post(cpArbiter *a, cpSpace *s, void *data) {
  (void)s;
  World *w = data;
  w->pairs++;
  if (w->scene == Level)
    REQUIRE(cpArbiterGetRestitution(a) == 0);
  int count = cpArbiterGetCount(a);
  REQUIRE(count > 0);
  w->points += count;
  for (int i = 0; i < count; i++) {
    double d = cpArbiterGetDepth(a, i);
    REQUIRE(isfinite(d));
    w->depth = fmax(w->depth, fabs(d));
  }
}
static void separate(cpArbiter *a, cpSpace *s, void *data) {
  (void)s;
  if (cpArbiterIsRemoval(a))
    ((World *)data)->removed++;
}
#endif
static void setup(World *w, int scene, int groups) {
  w->scene = scene;
  w->n = groups * (stack(scene) ? Height : 1);
  cpSpace *s = w->s = cpSpaceNew();
  cpSpaceSetGravity(s, cpv(0, -10));
  cpSpaceSetCollisionSlop(s, .005);
  cpSpaceSetIterations(s, 30);
  if (scene == Sleep) {
    cpSpaceSetSleepTimeThreshold(s, .4);
    cpSpaceSetIdleSpeedThreshold(s, .01);
  }
  w->floor =
      cpSpaceAddShape(s, cpSegmentShapeNew(cpSpaceGetStaticBody(s), cpv(-2, 0),
                                           cpv(groups * 4, 0), 0));
  for (int i = 0; i < w->n; i++)
    spawn(w, i, stack(scene) ? .5 + i % Height : 2);
  if (scene == Level) {
    cpShapeSetElasticity(w->floor, 1);
    for (int i = 0; i < w->n; i++)
      cpShapeSetElasticity(w->shape[i], 1);
    cpSpaceAddGlobalCollisionHandler(s)->preSolveFunc = land;
  }
#ifdef VERIFY
  cpCollisionHandler *h = cpSpaceAddGlobalCollisionHandler(s);
  h->postSolveFunc = post;
  h->separateFunc = separate;
  h->userData = w;
#endif
}
static void input(World *w, int t) {
  if (w->scene == Level) {
    int i = (t / 6) % w->n;
    double x = lane(w, i);
    cpShape *hit = cpSpaceSegmentQueryFirst(w->s, cpv(x, 4), cpv(x, 0), 0,
                                            CP_SHAPE_FILTER_ALL, NULL);
#ifdef VERIFY
    REQUIRE(hit == w->shape[i]);
    w->hits++;
#endif
    if (hit && t == 360)
      cpBodyApplyImpulseAtLocalPoint(cpShapeGetBody(hit), cpv(0, 3), cpvzero);
  } else if (w->scene == Sandbox) {
    int period = t >= 360 ? 3 : 12;
    if (t >= 120 && t % period == 0) {
      int i = (t < 360 ? (t - 120) / 12 : 20 + (t - 360) / 3) % w->n;
      drop(w, i);
      spawn(w, i, .505 + ((17 * t + 49) % 7) * .005);
    }
  } else if (t == 360) {
    if (w->scene == Rotor) {
      for (int i = 0; i < w->n; i++)
        cpSimpleMotorSetRate(w->motor[i], -3);
    } else
      for (int i = 0; i < w->n; i += Height)
        cpBodyApplyImpulseAtLocalPoint(w->body[i], cpv(0, 6), cpvzero);
  }
}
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
  setup(&w, scene, groups);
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
