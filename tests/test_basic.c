#include <math.h>
#include <stdio.h>
#include <string.h>

#include "chipmunk/chipmunk.h"

static int failures = 0;

static void
fail(const char *message)
{
  ++failures;
  fprintf(stderr, "FAIL: %s\n", message);
}

static void
assert_true(cpBool condition, const char *message)
{
  if(!condition) fail(message);
}

static void
assert_near(cpFloat actual, cpFloat expected, cpFloat tolerance, const char *message)
{
  if(cpfabs(actual - expected) > tolerance) {
    char buffer[512];
    snprintf(
      buffer,
      sizeof(buffer),
      "%s (expected %.17g, got %.17g, tolerance %.17g)",
      message,
      (double)expected,
      (double)actual,
      (double)tolerance
    );
    fail(buffer);
  }
}

static void
assert_vect_near(cpVect actual, cpVect expected, cpFloat tolerance, const char *message)
{
  if(cpvdist(actual, expected) > tolerance) {
    char buffer[512];
    snprintf(
      buffer,
      sizeof(buffer),
      "%s (expected {%.17g, %.17g}, got {%.17g, %.17g})",
      message,
      (double)expected.x,
      (double)expected.y,
      (double)actual.x,
      (double)actual.y
    );
    fail(buffer);
  }
}

static void
test_cpvslerp(void)
{
  cpVect a = cpvmult(cpvforangle(0.0), 1.0);
  cpVect b = cpvmult(cpvforangle(1.0), 1.0);
  cpVect halfway = cpvslerp(a, b, 0.5);
  cpVect expected = cpvmult(cpvforangle(0.5), 1.0);

  assert_vect_near(cpvslerp(a, b, 0.0), a, 1e-9, "cpvslerp returns the start vector at t=0");
  assert_vect_near(cpvslerp(a, b, 1.0), b, 1e-9, "cpvslerp returns the end vector at t=1");
  assert_vect_near(halfway, expected, 1e-9, "cpvslerp returns the expected midpoint");
}

static void
test_cpbbsegmentquery(void)
{
  cpBB bb = cpBBNew(-1, -1, 1, 1);
  cpFloat miss = cpBBSegmentQuery(bb, cpv(2, -2), cpv(0, -2));

  assert_near(
    cpBBSegmentQuery(bb, cpv(-2, 0), cpv(0, 0)),
    0.5,
    1e-9,
    "cpBBSegmentQuery hits the left edge halfway"
  );
  assert_near(
    cpBBSegmentQuery(bb, cpv(-2, -2), cpv(0, 0)),
    0.5,
    1e-9,
    "cpBBSegmentQuery hits a diagonal corner halfway"
  );
  assert_true(
    miss > 1.0,
    "cpBBSegmentQuery returns a no-hit result for a miss"
  );
}

static void
test_center_of_gravity_preserves_origin(void)
{
  const cpFloat tolerance = CP_USE_DOUBLES ? 1e-9 : 1e-5;
  const cpVect origin = cpv(12, 8);
  const cpVect local_point = cpv(3, -9);
  const cpVect offsets[] = {cpv(2, 3), cpv(-4, 1), cpvzero};
  cpSpace *space = cpSpaceNew();
  cpBody *bodies[] = {cpBodyNew(1, 1), cpBodyNewKinematic(), cpBodyNewStatic()};

  for(size_t i = 0; i < sizeof(bodies)/sizeof(bodies[0]); ++i) {
    cpBody *body = cpSpaceAddBody(space, bodies[i]);
    cpBodySetAngle(body, 0.4);
    cpBodySetPosition(body, origin);
    cpVect world_point = cpBodyLocalToWorld(body, local_point);

    for(size_t j = 0; j < sizeof(offsets)/sizeof(offsets[0]); ++j) {
      cpBodySetCenterOfGravity(body, offsets[j]);
      assert_vect_near(cpBodyGetCenterOfGravity(body), offsets[j], 0, "setter stores the local center of gravity");
      assert_vect_near(cpBodyGetPosition(body), origin, tolerance, "setting the center of gravity preserves the origin immediately");

      if(cpBodyGetType(body) == CP_BODY_TYPE_STATIC) {
        // Static bodies aren't integrated. Rebuild the transform without changing the angle.
        cpBodySetAngle(body, cpBodyGetAngle(body));
      } else {
        cpSpaceStep(space, 1.0/60.0);
      }

      assert_vect_near(cpBodyGetPosition(body), origin, tolerance, "the origin stays fixed after rebuilding the transform");
      assert_vect_near(cpBodyLocalToWorld(body, local_point), world_point, tolerance, "local geometry stays fixed after rebuilding the transform");
    }

    cpSpaceRemoveBody(space, body);
    cpBodyFree(body);
  }
  cpSpaceFree(space);
}

static void
test_kinematic_collision_velocity(void)
{
  cpSpace *space = cpSpaceNew();
  cpSpaceSetGravity(space, cpvzero);

  cpBody *kinematic = cpBodyNewKinematic();
  cpBodySetVelocity(kinematic, cpv(5.0, 0.0));
  cpBodySetPosition(kinematic, cpv(-1.0, 0.0));
  cpShape *kinematic_shape = cpCircleShapeNew(kinematic, 1.0, cpvzero);
  cpSpaceAddBody(space, kinematic);
  cpSpaceAddShape(space, kinematic_shape);

  cpBody *dynamic = cpBodyNew(1.0, cpMomentForCircle(1.0, 0.0, 1.0, cpvzero));
  cpBodySetPosition(dynamic, cpv(1.0, 0.0));
  cpShape *dynamic_shape = cpCircleShapeNew(dynamic, 1.0, cpvzero);
  cpSpaceAddBody(space, dynamic);
  cpSpaceAddShape(space, dynamic_shape);

  cpSpaceStep(space, 1.0/60.0);
  assert_vect_near(cpBodyGetVelocity(kinematic), cpv(5.0, 0.0), 0.0, "collision impulses do not modify kinematic velocity");
  assert_true(cpBodyGetVelocity(dynamic).x > 0.0, "kinematic velocity contributes to the dynamic body's collision response");

  cpSpaceFree(space);
  cpShapeFree(kinematic_shape);
  cpShapeFree(dynamic_shape);
  cpBodyFree(kinematic);
  cpBodyFree(dynamic);
}

static void
test_finite_constraint_force_limits(void)
{
  cpSpace *space = cpSpaceNew();
  cpSpaceSetGravity(space, cpvzero);

  cpBody *a = cpSpaceAddBody(space, cpBodyNew(1.0, 1.0));
  cpBody *b = cpSpaceAddBody(space, cpBodyNew(1.0, 1.0));
  cpBodySetPosition(b, cpv(2.0, 1.0));

  cpConstraint *pivot = cpSpaceAddConstraint(space, cpPivotJointNew2(a, b, cpvzero, cpvzero));
  cpConstraintSetMaxForce(pivot, 0.25);
  cpConstraint *groove = cpSpaceAddConstraint(space, cpGrooveJointNew(a, b, cpv(-1.0, 0.0), cpv(1.0, 0.0), cpvzero));
  cpConstraintSetMaxForce(groove, 0.5);

  cpFloat dt = 1.0/60.0;
  cpSpaceStep(space, dt);
  assert_true(cpConstraintGetImpulse(pivot) <= 0.25*dt + 1e-12, "pivot joint honors finite max force");
  assert_true(cpConstraintGetImpulse(groove) <= 0.5*dt + 1e-12, "groove joint honors finite max force");

  cpSpaceRemoveConstraint(space, pivot);
  cpSpaceRemoveConstraint(space, groove);
  cpSpaceRemoveBody(space, a);
  cpSpaceRemoveBody(space, b);
  cpConstraintFree(pivot);
  cpConstraintFree(groove);
  cpBodyFree(a);
  cpBodyFree(b);
  cpSpaceFree(space);
}

static void
check_contact_distances(cpContactPointSet set, cpFloat expected, const char *context)
{
  assert_true(set.count > 0, context);
  for(int i=0; i<set.count; i++) {
    cpFloat distance = set.points[i].distance;
    cpFloat projected = cpvdot(cpvsub(set.points[i].pointB, set.points[i].pointA), set.normal);
    assert_true(distance < 0, context);
    assert_near(distance, projected, 1e-6, context);
    assert_near(distance, expected, 1e-6, context);
  }
}

struct ContactQuery {
  cpShape *other;
  int count;
};

static void
check_shape_query(cpShape *other, cpContactPointSet *set, void *data)
{
  struct ContactQuery *query = (struct ContactQuery *)data;
  assert_true(other == query->other, "shape query returns the other shape");
  query->count++;
  check_contact_distances(*set, -.5, "shape query reports negative penetration");
}

static void
check_swapped_arbiter(cpArbiter *arb, cpSpace *space, cpDataPointer data)
{
  (void)space;
  struct ContactQuery *context = (struct ContactQuery *)data;
  cpShape *a, *b;
  cpArbiterGetShapes(arb, &a, &b);
  assert_true(a == context->other && a != b, "arbiter uses capsule-first handler order");
  context->count++;
  check_contact_distances(cpArbiterGetContactPointSet(arb), -.5, "arbiter reports negative penetration");
}

static void
test_swapped_contact_distances(void)
{
  cpSpace *space = cpSpaceNew();
  cpBody *body = cpSpaceAddBody(space, cpBodyNew(1, 1));
  cpBodySetPosition(body, cpv(0, .5));
  cpBody *ground = cpSpaceGetStaticBody(space);
  cpShape *circle = cpSpaceAddShape(space, cpCircleShapeNew(body, .75, cpvzero));
  cpShape *capsule = cpSpaceAddShape(space, cpSegmentShapeNew(ground, cpv(-1, 0), cpv(1, 0), .25));
  cpShape *box = cpBoxShapeNew2(ground, cpBBNew(-2, -.625, 2, -.125), 0);
  cpShapeCacheBB(box);

  const struct { cpShape *a, *b; cpFloat distance; const char *name; } pairs[] = {
    {circle, capsule, -.5, "circle/capsule signed distance"},
    {circle, box, -.125, "circle/polygon signed distance"},
    {capsule, box, -.125, "capsule/polygon signed distance"},
  };
  for(size_t i=0; i<sizeof(pairs)/sizeof(pairs[0]); i++) {
    cpContactPointSet ab = cpShapesCollide(pairs[i].a, pairs[i].b);
    cpContactPointSet ba = cpShapesCollide(pairs[i].b, pairs[i].a);
    check_contact_distances(ab, pairs[i].distance, pairs[i].name);
    check_contact_distances(ba, pairs[i].distance, pairs[i].name);
    assert_true(ab.count == ba.count, "swapping shapes preserves contact count");
    assert_vect_near(ab.normal, cpvneg(ba.normal), 1e-6, "swapping shapes reverses the normal");
    for(int j=0; j<ab.count && j<ba.count; j++) {
      assert_vect_near(ab.points[j].pointA, ba.points[j].pointB, 1e-6, "swapping shapes exchanges point A");
      assert_vect_near(ab.points[j].pointB, ba.points[j].pointA, 1e-6, "swapping shapes exchanges point B");
    }
  }
  cpShapeFree(box);

  struct ContactQuery query = {circle, 0};
  assert_true(cpSpaceShapeQuery(space, capsule, check_shape_query, &query), "capsule-first space query hits");
  assert_true(query.count == 1, "capsule-first query produces one callback");
  query.other = capsule;
  query.count = 0;
  assert_true(cpSpaceShapeQuery(space, circle, check_shape_query, &query), "circle-first space query hits");
  assert_true(query.count == 1, "circle-first query produces one callback");

  cpShapeSetCollisionType(capsule, 1);
  cpShapeSetCollisionType(circle, 2);
  struct ContactQuery arbiter = {capsule, 0};
  cpCollisionHandler *handler = cpSpaceAddCollisionHandler(space, 1, 2);
  handler->preSolveFunc = check_swapped_arbiter;
  handler->userData = &arbiter;
  cpSpaceStep(space, 1.0/60.0);
  assert_true(arbiter.count == 1, "capsule-first pre-solve runs once");

  cpSpaceRemoveShape(space, circle);
  cpSpaceRemoveShape(space, capsule);
  cpSpaceRemoveBody(space, body);
  cpShapeFree(circle);
  cpShapeFree(capsule);
  cpBodyFree(body);
  cpSpaceFree(space);
}

static void
test_core_library_functions(void)
{
  assert_true(cpVersionString != NULL, "cpVersionString is exposed");
  assert_true(strlen(cpVersionString) > 0u, "cpVersionString is not empty");

  assert_near(
    cpAreaForCircle(0.0, 2.0),
    4.0*CP_PI,
    1e-9,
    "cpAreaForCircle matches the area of a radius-2 circle"
  );
  assert_near(
    cpMomentForCircle(3.0, 0.0, 2.0, cpvzero),
    6.0,
    1e-9,
    "cpMomentForCircle matches the solid circle moment of inertia"
  );
}

int
main(void)
{
  test_cpvslerp();
  test_cpbbsegmentquery();
  test_center_of_gravity_preserves_origin();
  test_kinematic_collision_velocity();
  test_finite_constraint_force_limits();
  test_core_library_functions();
  test_swapped_contact_distances();

  if(failures != 0) {
    fprintf(stderr, "%d test assertion(s) failed.\n", failures);
    return 1;
  }

  printf("All basic chipmunk tests passed.\n");
  return 0;
}
