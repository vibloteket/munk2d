#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "chipmunk/chipmunk_private.h"
#include "chipmunk/chipmunk_unsafe.h"
#include "chipmunk/cpHastySpace.h"

#define CHECK(x) do { if(!(x)){ fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); exit(1); } } while(0)

static const cpFloat dt = 1.0/120.0;
static cpBool hasty, hash;
static void (*step)(cpSpace *, cpFloat) = cpSpaceStep;
static void (*freeSpace)(cpSpace *) = cpSpaceFree;

static cpSpace *new_space(cpFloat threshold)
{
	cpSpace *s = hasty ? cpHastySpaceNew() : cpSpaceNew();
	if(hash) cpSpaceUseSpatialHash(s, 1, 257);
	cpSpaceSetSleepTimeThreshold(s, threshold);
	cpSpaceSetIdleSpeedThreshold(s, .08);
	cpSpaceSetCollisionSlop(s, .005);
	cpSpaceSetIterations(s, 24);
	return s;
}

static cpBody *body(cpSpace *s, cpFloat x, cpFloat y)
{
	cpBody *b = cpSpaceAddBody(s, cpBodyNew(1, .5));
	cpBodySetPosition(b, cpv(x, y));
	return b;
}

static cpShape *disk(cpSpace *s, cpBody *b, cpFloat r)
{
	return cpSpaceAddShape(s, cpCircleShapeNew(b, r, cpvzero));
}

static void remove_shape(cpSpace *s, cpShape *shape)
{
	cpSpaceRemoveShape(s, shape);
	cpShapeFree(shape);
}

static void remove_body(cpSpace *s, cpBody *b)
{
	cpSpaceRemoveBody(s, b);
	cpBodyFree(b);
}

static void remove_joint(cpSpace *s, cpConstraint *c)
{
	cpSpaceRemoveConstraint(s, c);
	cpConstraintFree(c);
}

static void count_body(cpBody *b, void *count){ (void)b; (*(int *)count)++; }
static void count_arbiter(cpBody *b, cpArbiter *a, void *count)
{
	(void)b;
	CHECK(cpArbiterGetCount(a) > 0);
	(*(int *)count)++;
}

static void iterate_and_wake(cpBody *b, void *count)
{
	(*(int *)count)++;
	cpBodyActivate(b);
}

static void joint_islands(void)
{
	cpSpace *s = new_space(dt);
	cpBody *anchor = cpSpaceAddBody(s, cpBodyNewStatic());
	cpBody *a = body(s, 1, 0), *b = body(s, 2, 0), *c = body(s, -1, 0), *d = body(s, 20, 0);
	cpConstraint *ab = cpSpaceAddConstraint(s, cpPinJointNew(a, b, cpvzero, cpvzero));
	/* Both endpoint orientations are exercised on the static boundary. */
	cpConstraint *as = cpSpaceAddConstraint(s, cpPinJointNew(a, anchor, cpvzero, cpvzero));
	cpConstraint *cs = cpSpaceAddConstraint(s, cpPinJointNew(anchor, c, cpvzero, cpvzero));
	step(s, dt); step(s, dt);
	CHECK(s->sleepingComponents->num == 3 && s->constraints->num == 0);
	CHECK(a->sleeping.root == b->sleeping.root && a->sleeping.root != c->sleeping.root);
	CHECK(cpSpaceContainsConstraint(s, as));
	int count = 0;
	cpSpaceEachBody(s, count_body, &count);
	CHECK(count == 5 && s->dynamicBodies->num == 0);

	cpPinJointSetDist(ab, 1.25);
	CHECK(!cpBodyIsSleeping(a) && !cpBodyIsSleeping(b) && cpBodyIsSleeping(c) && cpBodyIsSleeping(d));
	step(s, dt);
	CHECK(cpConstraintGetImpulse(ab) > 0 && s->constraints->num == 2);
	cpPinJointSetDist(ab, cpvdist(cpBodyGetPosition(a), cpBodyGetPosition(b)));
	cpBodySetVelocity(a, cpvzero); cpBodySetVelocity(b, cpvzero);
	step(s, dt); step(s, dt);
	CHECK(cpBodyIsSleeping(a) && cpBodyIsSleeping(b));
	remove_joint(s, ab);
	CHECK(!cpBodyIsSleeping(a) && !cpBodyIsSleeping(b) && cpBodyIsSleeping(c));
	step(s, dt); step(s, dt);
	CHECK(cpBodyIsSleeping(a) && cpBodyIsSleeping(b) && a->sleeping.root != b->sleeping.root);
	/* Linking two dormant islands first wakes them; the next sleep merges them. */
	ab = cpSpaceAddConstraint(s, cpPinJointNew(a, b, cpvzero, cpvzero));
	CHECK(!cpBodyIsSleeping(a) && !cpBodyIsSleeping(b));
	step(s, dt); step(s, dt);
	CHECK(a->sleeping.root && a->sleeping.root == b->sleeping.root);

	cpBodySetPosition(anchor, cpv(.01, 0));
	CHECK(!cpBodyIsSleeping(a) && !cpBodyIsSleeping(b) && !cpBodyIsSleeping(c) && cpBodyIsSleeping(d));
	/* Changing a dormant dynamic's type must use the old type to wake it. */
	cpBodySetVelocity(a, cpvzero); cpBodySetVelocity(b, cpvzero); cpBodySetVelocity(c, cpvzero);
	cpBodySleepWithGroup(a, NULL); cpBodySleepWithGroup(b, a); cpBodySleep(c);
	cpBodySetType(b, CP_BODY_TYPE_KINEMATIC);
	CHECK(!cpBodyIsSleeping(a) && !cpBodyIsSleeping(b) && cpBodyIsSleeping(c));
	CHECK(s->constraints->num == 2);
	step(s, dt);
	CHECK(!cpBodyIsSleeping(a) && cpBodyIsSleeping(c));
	cpSpaceSetGravity(s, cpv(0, -1));
	CHECK(s->sleepingComponents->num == 0 && !cpBodyIsSleeping(c) && !cpBodyIsSleeping(d));

	cpBodySleep(c); cpBodySleep(d);
	count = 0;
	cpSpaceEachBody(s, iterate_and_wake, &count);
	CHECK(count == 5 && s->sleepingComponents->num == 0);
	cpBodySleep(c); cpBodySleep(d);
	cpSpaceSetSleepTimeThreshold(s, INFINITY);
	CHECK(s->sleepingComponents->num == 0 && s->dynamicBodies->num == 4 && s->constraints->num == 3);
	remove_joint(s, ab); remove_joint(s, as); remove_joint(s, cs);
	remove_body(s, anchor); remove_body(s, a); remove_body(s, b); remove_body(s, c); remove_body(s, d);
	freeSpace(s);
}

static void count_callback(cpArbiter *a, cpSpace *s, void *count)
{
	(void)a; (void)s; (*(int *)count)++;
}

static void force_separate(cpArbiter *a, cpSpace *s, void *count)
{
	CHECK(cpArbiterIsRemoval(a) && cpSpaceIsLocked(s));
	(*(int *)count)++;
}

static void impact_and_support(void)
{
	cpSpace *s = new_space(.15);
	cpSpaceSetGravity(s, cpv(0,-10));
	cpBody *support = cpSpaceAddBody(s, cpBodyNewStatic());
	cpShape *floor = cpSpaceAddShape(s, cpSegmentShapeNew(support, cpv(-2,0), cpv(2,0), 0));
	cpShape *remoteFloor = cpSpaceAddShape(s, cpSegmentShapeNew(cpSpaceGetStaticBody(s), cpv(8,0), cpv(12,0), 0));
	cpBody *bottom = body(s,0,.495), *top = body(s,0,1.49), *remote = body(s,10,.495);
	cpShape *shapes[] = {disk(s,bottom,.5), disk(s,top,.5), disk(s,remote,.5)};
	for(int i=0; i<120; i++) step(s,dt);
	CHECK(cpBodyIsSleeping(bottom) && top->sleeping.root == bottom->sleeping.root && cpBodyIsSleeping(remote));
	cpVect p = cpBodyGetPosition(top);
	CHECK(cpSpacePointQueryNearest(s,p,0,CP_SHAPE_FILTER_ALL,NULL) == shapes[1]);
	CHECK(cpSpaceSegmentQueryFirst(s,cpv(0,3),cpv(0,0),0,CP_SHAPE_FILTER_ALL,NULL) == shapes[1]);
	int count = 0;
	cpBodyEachArbiter(bottom,count_arbiter,&count);
	CHECK(count == 2 && s->arbiters->num == 0);

	/* A fresh accepted impact must solve this step, including restored support contacts. */
	cpBody *striker = body(s,0,2.52);
	cpShape *ball = disk(s,striker,.5);
	int post = 0;
	cpCollisionHandler *handler = cpSpaceAddGlobalCollisionHandler(s);
	handler->postSolveFunc = count_callback;
	handler->userData = &post;
	cpBodySetVelocity(striker,cpv(0,-6));
	CHECK(cpvdist(cpv(0,2.52-6*dt), p) < 1); // Independent circle overlap on the impact step.
	step(s,dt);
	CHECK(!cpBodyIsSleeping(bottom) && !cpBodyIsSleeping(top) && cpBodyIsSleeping(remote));
	CHECK(post == 3 && cpBodyGetVelocity(striker).y > -2);
	handler->postSolveFunc = cpCollisionHandlerDoNothing.postSolveFunc;
	remove_shape(s,ball); remove_body(s,striker);
	for(int i=0; i<120; i++) step(s,dt);
	CHECK(cpBodyIsSleeping(bottom) && cpBodyIsSleeping(top));
	cpShapeSetSurfaceVelocity(floor, cpv(1,0));
	CHECK(!cpBodyIsSleeping(bottom) && !cpBodyIsSleeping(top) && cpBodyIsSleeping(remote));
	for(int i=0; i<120; i++) step(s,dt);
	CHECK(cpBodyIsSleeping(bottom) && cpBodyIsSleeping(top));
	cpBodySetType(support, CP_BODY_TYPE_KINEMATIC);
	cpBodySetVelocity(support, cpv(0,.1));
	step(s,dt);
	CHECK(!cpBodyIsSleeping(bottom) && !cpBodyIsSleeping(top) && cpBodyIsSleeping(remote));
	CHECK(cpBodyGetPosition(support).y > 0);
	cpBodySetType(support, CP_BODY_TYPE_STATIC);
	for(int i=0; i<120; i++) step(s,dt);
	CHECK(cpBodyIsSleeping(top));

	int removed = 0;
	handler->separateFunc = force_separate;
	handler->userData = &removed;
	remove_shape(s,floor);
	CHECK(removed == 1 && !cpBodyIsSleeping(top) && cpBodyIsSleeping(remote));
	handler->separateFunc = cpCollisionHandlerDoNothing.separateFunc;
	step(s,dt);
	CHECK(cpBodyGetVelocity(bottom).y < 0);
	for(int i=0; i<3; i++) remove_shape(s,shapes[i]);
	remove_shape(s,remoteFloor);
	remove_body(s,support); remove_body(s,bottom); remove_body(s,top); remove_body(s,remote);
	freeSpace(s);
}

static void edit_and_manual_boundaries(void)
{
	cpSpace *s = new_space(0);
	cpBody *a = body(s,0,0), *b = body(s,5,0), *anchor = cpSpaceGetStaticBody(s);
	cpShape *sa = disk(s,a,.5), *sb = disk(s,b,.5);
	step(s,dt); step(s,dt);
	CHECK(cpBodyIsSleeping(a) && cpBodyIsSleeping(b));
	cpShape *edit = cpCircleShapeNew(anchor, .5, cpv(-3,0));
	cpShapeSetFilter(edit,CP_SHAPE_FILTER_NONE);
	cpSpaceAddShape(s,edit);
	cpCircleShapeSetOffset(edit,cpv(.95,0));
	cpSpaceReindexShape(s,edit);
	CHECK(cpBodyIsSleeping(a) && cpBodyIsSleeping(b));
	cpShapeSetFilter(edit,CP_SHAPE_FILTER_ALL);
	CHECK(!cpBodyIsSleeping(a) && cpBodyIsSleeping(b));
	step(s,dt);
	CHECK(s->arbiters->num == 1 && !cpBodyIsSleeping(a));
	step(s,dt);
	CHECK(cpBodyIsSleeping(a));
	cpCircleShapeSetRadius(sa,.55);
	CHECK(!cpBodyIsSleeping(a) && cpBodyIsSleeping(b));
	cpCircleShapeSetOffset(edit,cpv(5.95,0));
	cpSpaceReindexStatic(s);
	CHECK(!cpBodyIsSleeping(b));
	step(s,dt);
	int n = 0;
	cpBodyEachArbiter(b,count_arbiter,&n);
	CHECK(n == 1 && s->arbiters->num == 1);
	cpShapeSetSensor(edit,cpTrue);
	step(s,dt); step(s,dt);
	CHECK(cpBodyIsSleeping(b));
	cpShapeSetSensor(edit,cpFalse);
	CHECK(!cpBodyIsSleeping(b));
	step(s,dt);
	CHECK(s->arbiters->num == 1);

	/* A manual sleep on only the B endpoint cannot leave a live joint
	 * referencing a dormant body on the following step. */
	cpConstraint *ab = cpSpaceAddConstraint(s,cpPinJointNew(a,b,cpvzero,cpvzero));
	cpBodySleep(b);
	CHECK(cpBodyIsSleeping(b) && s->constraints->num == 1);
	step(s,dt);
	CHECK(!cpBodyIsSleeping(b) && s->constraints->num == 1);
	remove_joint(s,ab);
	remove_shape(s,edit); remove_shape(s,sa); remove_shape(s,sb);
	remove_body(s,a); remove_body(s,b);
	freeSpace(s);
}

typedef struct {
	cpShape *floor;
	int veto, post;
} RefreshedContact;

static void veto_restored_floor(cpArbiter *arb, cpSpace *space, void *data)
{
	(void)space;
	RefreshedContact *c = (RefreshedContact *)data;
	cpShape *a, *b;
	cpArbiterGetShapes(arb, &a, &b);
	if(a == c->floor || b == c->floor){
		CHECK(!cpArbiterIsFirstContact(arb));
		c->veto++;
		cpArbiterSetProcessCollision(arb, cpFalse);
	}
}

static void no_restored_floor_impulse(cpArbiter *arb, cpSpace *space, void *data)
{
	(void)space;
	RefreshedContact *c = (RefreshedContact *)data;
	cpShape *a, *b;
	cpArbiterGetShapes(arb, &a, &b);
	CHECK(a != c->floor && b != c->floor);
	c->post++;
}

static void refresh_veto(void)
{
	cpSpace *s = new_space(.15);
	cpSpaceSetGravity(s,cpv(0,-10));
	cpShape *floor = cpSpaceAddShape(s,cpSegmentShapeNew(cpSpaceGetStaticBody(s),cpv(-2,0),cpv(2,0),0));
	cpBody *a = body(s,0,.495), *b = body(s,0,1.49);
	cpShape *sa = disk(s,a,.5), *sb = disk(s,b,.5);
	for(int i=0; i<120; i++) step(s,dt);
	CHECK(cpBodyIsSleeping(a) && cpBodyIsSleeping(b));
	RefreshedContact c = {floor, 0, 0};
	cpCollisionHandler *h = cpSpaceAddGlobalCollisionHandler(s);
	h->preSolveFunc = veto_restored_floor;
	h->postSolveFunc = no_restored_floor_impulse;
	h->userData = &c;
	cpBody *striker = body(s,0,2.52);
	cpShape *strikerShape = disk(s,striker,.5);
	cpBodySetVelocity(striker,cpv(0,-6));
	step(s,dt);
	CHECK(c.veto == 1 && c.post == 2 && cpBodyGetVelocity(a).y < -1);
	CHECK(!cpBodyIsSleeping(a) && !cpBodyIsSleeping(b));
	remove_shape(s,floor); remove_shape(s,sa); remove_shape(s,sb); remove_shape(s,strikerShape);
	remove_body(s,a); remove_body(s,b); remove_body(s,striker);
	freeSpace(s);
}

static void large_island(void)
{
	const int n = 20000;
	cpSpace *s = new_space(dt);
	cpBody **b = (cpBody **)calloc(n, sizeof(*b));
	cpConstraint **c = (cpConstraint **)calloc(n-1, sizeof(*c));
	CHECK(b && c);
	for(int i=0; i<n; i++){
		b[i] = body(s,i,0);
		if(i) c[i-1] = cpSpaceAddConstraint(s,cpPinJointNew(b[i-1],b[i],cpvzero,cpvzero));
	}
	for(int cycle=0; cycle<3; cycle++){
		step(s,dt); step(s,dt);
		CHECK(s->sleepingComponents->num == 1 && s->dynamicBodies->num == 0 && s->constraints->num == 0);
		CHECK(b[0]->sleeping.root == b[n-1]->sleeping.root);
		cpBodyActivate(b[n-1]);
		CHECK(s->sleepingComponents->num == 0 && s->dynamicBodies->num == n && s->constraints->num == n-1);
	}
	for(int i=0; i<n-1; i++) remove_joint(s,c[i]);
	for(int i=0; i<n; i++) remove_body(s,b[i]);
	free(c); free(b); freeSpace(s);
}

int main(int argc, char **argv)
{
	CHECK(argc <= 2);
	if(argc == 2){
		hasty = strcmp(argv[1],"--hasty") == 0;
		hash = strcmp(argv[1],"--hash") == 0;
		CHECK(hasty || hash);
	}
	if(hasty){ step = cpHastySpaceStep; freeSpace = cpHastySpaceFree; }
	joint_islands();
	impact_and_support();
	edit_and_manual_boundaries();
	refresh_veto();
	large_island();
	puts("Simulation island lifecycle passed.");
	return 0;
}
