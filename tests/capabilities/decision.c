/* Public-API controls for #44. Neither assert() nor private solver instrumentation. */
#include <chipmunk/chipmunk.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x)) {                                                                                \
            fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x);                                   \
            exit(2);                                                                               \
        }                                                                                          \
    } while (0)
static int near(cpFloat x, cpFloat y) { return fabs(x - y) < 1e-10; }

typedef enum { STOP, VETO, SENSOR, BOUNCE, BELT, BOX, LEAVE, REMOVE, DEFER } Case;
typedef struct {
    Case test;
    cpShape *moving, *floor;
    int events, backwards, drained;
} Fixture;
typedef struct {
    Fixture *fixture;
    int index;
} Slot;

static void drain(cpSpace *space, void *key, void *data) {
    Fixture *f = data;
    CHECK(key == f && !cpSpaceIsLocked(space) && f->events == 15);
    cpSpaceRemoveShape(space, f->moving);
    CHECK(f->events == 20 && !cpSpaceContainsShape(space, f->moving));
    f->drained++;
}

static void event(cpArbiter *arb, cpSpace *space, Slot *slot, int phase) {
    Fixture *f = slot->fixture;
    int i = slot->index, reversed = i == 1 || i == 3;
    int removal = phase == 3 && f->test != LEAVE;
    CHECK(cpSpaceIsLocked(space) && !!cpArbiterIsRemoval(arb) == removal);
    /* Primitive sorting puts the segment before a polygon but after a circle. */
    int order = (f->test == BOX && i < 4) ? (i ^ 1) : i;
    if (i == 4 && f->test == BOX)
        reversed = 1;
    CHECK(f->events++ == phase * 5 + order);
    CP_ARBITER_GET_SHAPES(arb, a, b);
    CHECK((a == f->moving && b == f->floor) || (a == f->floor && b == f->moving));
    CHECK(near(cpArbiterGetNormal(arb).y, a == f->moving ? -1 : 1));
    if ((a == f->floor) != reversed) {
        CHECK(removal && reversed);
        f->backwards |= 1 << i;
    }
    if (phase != 1 || i != 0)
        return;
    switch (f->test) {
    case VETO:
        cpArbiterSetProcessCollision(arb, cpFalse);
        break;
    case BOUNCE:
        cpArbiterSetRestitution(arb, 1);
        break;
    case BELT:
        cpArbiterSetFriction(arb, 1);
        cpArbiterSetSurfaceVelocity(arb, cpv(.5, 0));
        break;
    case BOX: {
        cpContactPointSet set = cpArbiterGetContactPointSet(arb);
        CHECK(set.count == 2 && near(fabs(set.points[0].pointA.x - set.points[1].pointA.x), 2));
        cpArbiterSetContactPointSet(arb, &set);
        cpContactPointSet after = cpArbiterGetContactPointSet(arb);
        CHECK(after.count == 2);
        for (int j = 0; j < 2; j++) {
            CHECK(near(cpvdist(set.points[j].pointA, after.points[j].pointA), 0));
            CHECK(near(cpvdist(set.points[j].pointB, after.points[j].pointB), 0));
        }
        break;
    }
    case DEFER:
        CHECK(cpSpaceAddPostStepCallback(space, drain, f, f));
        CHECK(!cpSpaceAddPostStepCallback(space, drain, f, f));
        CHECK(cpSpaceContainsShape(space, f->moving));
        break;
    default:
        break;
    }
}
#define PHASE(name, n)                                                                             \
    static void name(cpArbiter *a, cpSpace *s, void *d) { event(a, s, d, n); }
PHASE(begin, 0)
PHASE(pre, 1)
PHASE(post, 2)
PHASE(separate, 3)

static int run(cpContactSolverType solver, Case test) {
    cpSpace *s = cpSpaceNew();
    CHECK(cpSpaceSetContactSolver(s, solver) && cpSpaceGetContactSolver(s) == solver);
    cpBody *b = cpSpaceAddBody(s, cpBodyNew(1, test == BOX ? 1 : INFINITY));
    cpBodySetPosition(b, cpv(0, 1));
    cpBodySetVelocity(b, cpv(0, -1));
    Fixture f = {.test = test};
    f.moving = cpSpaceAddShape(s, test == BOX ? cpBoxShapeNew(b, 2, 2, 0)
                                              : cpCircleShapeNew(b, 1, cpvzero));
    f.floor =
        cpSpaceAddShape(s, cpSegmentShapeNew(cpSpaceGetStaticBody(s), cpv(-5, 0), cpv(5, 0), 0));
    cpShapeSetCollisionType(f.moving, 1);
    cpShapeSetCollisionType(f.floor, 2);
    cpShapeSetSensor(f.moving, test == SENSOR);
    cpCollisionHandler *handlers[] = {
        cpSpaceAddCollisionHandler(s, 1, 2), cpSpaceAddCollisionHandler(s, 2, 1),
        cpSpaceAddWildcardHandler(s, 1), cpSpaceAddWildcardHandler(s, 2),
        cpSpaceAddGlobalCollisionHandler(s)};
    Slot slots[5];
    for (int i = 0; i < 5; i++) {
        slots[i] = (Slot){&f, i};
        cpCollisionHandler *h = handlers[i];
        h->userData = &slots[i];
        h->beginFunc = begin;
        h->preSolveFunc = pre;
        h->postSolveFunc = post;
        if (test >= LEAVE)
            h->separateFunc = separate;
    }
    cpSpaceStep(s, .01);
    cpVect v = cpBodyGetVelocity(b);
    int bypass = test == VETO || test == SENSOR;
    CHECK(near(v.x, test == BELT ? .5 : 0) && near(v.y, bypass ? -1 : test == BOUNCE ? 1 : 0));
    CHECK(near(cpBodyGetAngularVelocity(b), 0));
    CHECK(f.events == (bypass ? 10 : test == DEFER ? 20 : 15));
    CHECK(f.drained == (test == DEFER));
    if (test == LEAVE) {
        cpBodySetPosition(b, cpv(0, 3));
        cpSpaceStep(s, .01);
    }
    if (test != DEFER)
        cpSpaceRemoveShape(s, f.moving);
    if (test >= LEAVE)
        CHECK(f.events == 20);
    if (f.backwards) {
        CHECK(f.backwards == 10);
        printf("FAIL solver=%d %s separate: BA and wildcard B got (1,2) n.y=-1; expected (2,1) "
               "n.y=1\n",
               solver, test == DEFER ? "deferred" : "direct");
    }
    cpSpaceRemoveShape(s, f.floor);
    cpSpaceRemoveBody(s, b);
    cpShapeFree(f.moving);
    cpShapeFree(f.floor);
    cpBodyFree(b);
    cpSpaceFree(s);
    return !!f.backwards;
}
int main(void) {
    int failures = 0;
    for (int solver = 0; solver <= 1; solver++) {
        cpContactSolverType type = solver ? CP_CONTACT_SOLVER_AVX2 : CP_CONTACT_SOLVER_BASELINE;
        if (!cpContactSolverIsAvailable(type))
            continue;
        for (Case c = STOP; c <= DEFER; c++)
            failures += run(type, c);
        printf("solver=%d checked 9 cases: step outcomes, manifold, order, removal and deferred "
               "drain\n",
               type);
    }
    return failures ? 1 : 0;
}
