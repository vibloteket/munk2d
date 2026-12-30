#include "bridge.h"
#include <assert.h>
#include <chipmunk/chipmunk.h>
#include <stdio.h>
#include <time.h>
static int allow, posts;
static void slide(cpBody *b, cpFloat dt) {
  cpVect p = cpBodyGetPosition(b);
  cpBodySetPosition(b, cpv(p.x + dt, p.y + dt * cpBodyGetVelocity(b).y));
}
static void pre(cpArbiter *a, cpSpace *s, void *u) {
  cpArbiterSetProcessCollision(a, allow);
  cpArbiterSetRestitution(a, .75);
}
static void post(cpArbiter *a, cpSpace *s, void *u) { posts++; }
static World60 *w;
static int decide(Key k) {
  assert(!remove60(w, k) && !step60(w, NULL) && !close60(w));
  return allow;
}
static void compare(void) {
  cpSpace *s = cpSpaceNew();
  cpSpaceSetIterations(s, 8);
  cpCollisionHandler *h = cpSpaceAddGlobalCollisionHandler(s);
  h->preSolveFunc = pre;
  h->postSolveFunc = post;
  cpShape *f = cpSpaceAddShape(
      s, cpSegmentShapeNew(cpSpaceGetStaticBody(s), cpv(-5, 0), cpv(5, 0), 0));
  cpBody *b = cpSpaceAddBody(s, cpBodyNew(1, 1));
  cpBodySetPosition(b, cpv(0, .5));
  cpBodySetVelocity(b, cpv(0, -1));
  cpBodySetPositionUpdateFunc(b, slide);
  cpShape *c = cpSpaceAddShape(s, cpCircleShapeNew(b, .5, cpvzero));
  posts = 0;
  cpSpaceStep(s, 1. / 64);
  assert(posts == allow);
  assert(cpSpacePointQueryNearest(s, cpBodyGetPosition(b), 0,
                                  CP_SHAPE_FILTER_ALL, NULL) == c);
  w = open60();
  Key k = add60(w, 0, .5, 0, -1), event;
  Row r;
  assert(k && step60(w, decide) && read60(w, &r, 1) == 1);
  assert(r.x == 1. / 64 && r.x == cpBodyGetPosition(b).x &&
         cpBodyGetPosition(b).y == .5 - 1. / 64 && r.y == .5 + r.vy / 64 &&
         point60(w, r.x, r.y) == 1);
  assert(fabs(cpBodyGetVelocity(b).y - (allow ? .75 : -1)) < 1e-8);
  printf("allow %d legacy %g new %g\n", allow, cpBodyGetVelocity(b).y, r.vy);
  assert(r.vy == cpBodyGetVelocity(b).y);
  assert(drain60(w, NULL, 0) == posts && drain60(w, &event, 1) == posts &&
         (!posts || event == k));
  assert(remove60(w, k) && !write60(w, &r, 1) && close60(w));
  cpSpaceRemoveShape(s, c);
  cpSpaceRemoveShape(s, f);
  cpSpaceRemoveBody(s, b);
  cpShapeFree(c);
  cpShapeFree(f);
  cpBodyFree(b);
  cpSpaceFree(s);
}
int main(void) {
  compare();
  allow = 1;
  compare();
  w = open60();
  Row rows[64];
  for (int i = 0; i < 64; i++)
    assert(add60(w, i * 3, 5, 0, 0));
  for (int mode = 0; mode < 3; mode++)
    for (int rep = 0; rep < 5; rep++) {
      clock_t start = clock();
      for (int j = 0; j < 2000; j++) {
        assert(step60(w, NULL));
        if (mode) {
          assert(read60(w, rows, 64) == 64);
          int n = mode == 1 ? 1 : 64;
          for (int i = 0; i < 64; i += n)
            assert(write60(w, rows + i, n));
        }
      }
      printf("native CPU us mode %d %.3f\n", mode,
             1e6 * (clock() - start) / CLOCKS_PER_SEC / 2000);
    }
  assert(close60(w));
}
