#pragma once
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
static void populate(World *w, int scene, int groups, cpSpace *s) {
  w->scene = scene;
  w->n = groups * (stack(scene) ? Height : 1);
  w->s = s;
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
