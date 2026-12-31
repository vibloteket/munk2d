#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include "chipmunk/chipmunk.h"
#include "chipmunk/cpHastySpace.h"

#define CHECK(expr) do { \
	if(!(expr)){ fprintf(stderr, "line %d: %s\n", __LINE__, #expr); exit(1); } \
} while(0)

#define MAX_BODIES 51

typedef struct Fixture {
	cpSpace *space;
	cpShape *floor, *shapes[MAX_BODIES];
	cpBody *bodies[MAX_BODIES];
	int contacts;
} Fixture;

static void
count_contacts(cpArbiter *arb, cpSpace *space, cpDataPointer userData)
{
	Fixture *f = (Fixture *)userData;
	CHECK(space == f->space);
	f->contacts += cpArbiterGetCount(arb);
}

static void
init(Fixture *f, int count)
{
	cpSpace *space = f->space = cpHastySpaceNew();
	CHECK(cpHastySpaceGetThreads(space) == 1);
	cpSpaceSetGravity(space, cpv(0, -10));
	cpSpaceSetIterations(space, 9); // The old two-participant path rounded this up.
	cpCollisionHandler *handler = cpSpaceAddGlobalCollisionHandler(space);
	handler->userData = f;
	handler->postSolveFunc = count_contacts;
	f->floor = cpSpaceAddShape(space, cpSegmentShapeNew(cpSpaceGetStaticBody(space), cpv(-2, 0), cpv(110, 0), 0));
	cpShapeSetFriction(f->floor, 1);
	for(int i=0; i<count; i++){
		cpBody *body = f->bodies[i] = cpSpaceAddBody(space, cpBodyNew(1, 1));
		cpBodySetPosition(body, cpv(2*i, .49));
		cpBodySetVelocity(body, cpv(.1, -.2));
		f->shapes[i] = cpSpaceAddShape(space, cpCircleShapeNew(body, .5, cpvzero));
		cpShapeSetFriction(f->shapes[i], 1);
	}
}

static void
cleanup(Fixture *f, int count)
{
	for(int i=0; i<count; i++){
		cpSpaceRemoveShape(f->space, f->shapes[i]);
		cpShapeFree(f->shapes[i]);
		cpSpaceRemoveBody(f->space, f->bodies[i]);
		cpBodyFree(f->bodies[i]);
	}
	cpSpaceRemoveShape(f->space, f->floor);
	cpShapeFree(f->floor);
	cpHastySpaceFree(f->space);
}

static void
run_boundary(int count)
{
	Fixture reference, switched;
	init(&reference, count);
	init(&switched, count);
	cpHastySpaceSetThreads(reference.space, 1);

	// Change requests between steps, and free after another multithread request.
	const unsigned long requests[] = {2, 2, 4, 1, 0, ULONG_MAX};
	for(size_t r=0; r<sizeof(requests)/sizeof(requests[0]); r++){
		cpHastySpaceSetThreads(switched.space, requests[r]);
		CHECK(cpHastySpaceGetThreads(switched.space) == 1);
		for(int tick=0; tick<8; tick++){
			reference.contacts = switched.contacts = 0;
			cpHastySpaceStep(reference.space, 1.0/240);
			cpHastySpaceStep(switched.space, 1.0/240);
			// Each separated circle contributes one arbiter with one contact.
			CHECK(reference.contacts == count && switched.contacts == count);
			for(int i=0; i<count; i++){
				cpBody *a = reference.bodies[i], *b = switched.bodies[i];
				CHECK(cpveql(cpBodyGetPosition(a), cpBodyGetPosition(b)));
				CHECK(cpveql(cpBodyGetVelocity(a), cpBodyGetVelocity(b)));
				CHECK(cpBodyGetAngle(a) == cpBodyGetAngle(b));
				CHECK(cpBodyGetAngularVelocity(a) == cpBodyGetAngularVelocity(b));
				CHECK(cpfabs(cpBodyGetVelocity(b).y) < .001);
			}
		}
		CHECK(cpHastySpaceGetThreads(switched.space) == 1);
	}
	cleanup(&switched, count);
	cleanup(&reference, count);
}

int
main(void)
{
	run_boundary(50);
	run_boundary(51);
	return 0;
}
