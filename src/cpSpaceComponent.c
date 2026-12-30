/* Copyright (c) 2025 Victor Blomqvist
 * Copyright (c) 2007-2024 Scott Lembcke and Howling Moon Software
 * 
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 * 
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 * 
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
*/
 
#include <string.h>

#include "chipmunk/chipmunk_private.h"

// A frozen contact is owned by endpoint A, except that a static A never
// enters or leaves sleeping storage. All frozen dynamic endpoints share a root.
static inline cpBool
OwnsSleepingEdge(cpBody *body, cpBody *a)
{
	return body == a || cpBodyGetType(a) == CP_BODY_TYPE_STATIC;
}

// An edit outside discovery must survive the *next* eligibility check, even
// when the sleep threshold is shorter than one timestep.
static inline cpTimestamp
WakeStamp(cpSpace *space)
{
	return space->stamp + !space->sleepCheckPending;
}

static void
WakeIsland(cpSpace *space, cpBody *root)
{
	cpSpaceRemoveBodyFromArray(space->sleepingComponents, root);
	root->sleeping.queued = cpFalse;
	for(cpBody *body = root; body;){
		cpBody *next = body->sleeping.next;
		body->sleeping.root = body->sleeping.next = NULL;
		body->sleeping.idleTime = 0;
		body->sleeping.wakeStamp = WakeStamp(space);
		cpSpacePushBody(space->dynamicBodies, body);

		CP_BODY_FOREACH_SHAPE(body, shape){
			cpSpatialIndexRemove(space->staticShapes, shape, shape->hashid);
			cpShapeCacheBB(shape);
			cpSpatialIndexInsert(space->dynamicShapes, shape, shape->hashid);
		}

		CP_BODY_FOREACH_ARBITER(body, arb){
			if(arb->activeIndex != CP_ARBITER_FROZEN || !OwnsSleepingEdge(body, arb->body_a)) continue;
			int count = arb->count;
			struct cpContact *contacts = arb->contacts;
			arb->contacts = cpContactBufferGetArray(space);
			memcpy(arb->contacts, contacts, count*sizeof(struct cpContact));
			cpSpacePushContacts(space, count);
			cpfree(contacts);

			const cpShape *pair[] = {arb->a, arb->b};
			cpHashValue hash = CP_HASH_PAIR((cpHashValue)pair[0], (cpHashValue)pair[1]);
			cpHashSetInsert(space->cachedArbiters, hash, pair, NULL, arb);
			if(space->refreshOnWake){
				arb->activeIndex = CP_ARBITER_INACTIVE;
				if(!space->wokenArbiters) space->wokenArbiters = cpArrayNew(0);
				cpArrayPush(space->wokenArbiters, arb);
			} else {
				arb->stamp = space->stamp;
				cpSpacePushArbiter(space, arb);
			}
		}

		CP_BODY_FOREACH_CONSTRAINT(body, constraint){
			if(constraint->sleeping && OwnsSleepingEdge(body, constraint->a)){
				constraint->sleeping = cpFalse;
				cpSpacePushConstraint(space, constraint);
			}
		}
		body = next;
	}
}

void
cpSpaceFlushWakes(cpSpace *space)
{
	cpArray *waking = space->rousedBodies;
	for(int i=0; i<waking->num; i++){
		WakeIsland(space, (cpBody *)waking->arr[i]);
		waking->arr[i] = NULL;
	}
	waking->num = 0;
}

static void
RequestWake(cpSpace *space, cpBody *root)
{
	if(space->locked){
		if(root->sleeping.queued) return;
		root->sleeping.queued = cpTrue;
		cpArrayPush(space->rousedBodies, root);
	} else {
		WakeIsland(space, root);
	}
}

void
cpSpaceWakeAll(cpSpace *space)
{
	cpArray *roots = space->sleepingComponents;
	if(space->locked){
		// Use the same swap-order as the unlocked path: first, then last to second.
		if(roots->num) RequestWake(space, (cpBody *)roots->arr[0]);
		for(int i=roots->num-1; i>0; i--) RequestWake(space, (cpBody *)roots->arr[i]);
	} else {
		while(roots->num) RequestWake(space, (cpBody *)roots->arr[0]);
	}
}

static inline cpBool
SleepsWith(cpBody *other, cpBody *root)
{
	return other->sleeping.root == root || cpBodyGetType(other) == CP_BODY_TYPE_STATIC;
}

static void
cpSpaceDeactivateBody(cpSpace *space, cpBody *body)
{
	cpSpaceRemoveBodyFromArray(space->dynamicBodies, body);
	CP_BODY_FOREACH_SHAPE(body, shape){
		cpSpatialIndexRemove(space->dynamicShapes, shape, shape->hashid);
		cpSpatialIndexInsert(space->staticShapes, shape, shape->hashid);
	}

	cpBody *root = body->sleeping.root;
	CP_BODY_FOREACH_ARBITER(body, arb){
		cpBody *other = (arb->body_a == body ? arb->body_b : arb->body_a);
		if(arb->activeIndex == CP_ARBITER_FROZEN || !SleepsWith(other, root)) continue;
		cpSpaceUncacheArbiter(space, arb);
		arb->activeIndex = CP_ARBITER_FROZEN;

		// The active contact ring will be reused while this island sleeps.
		size_t bytes = arb->count*sizeof(struct cpContact);
		struct cpContact *contacts = (struct cpContact *)cpcalloc(1, bytes);
		memcpy(contacts, arb->contacts, bytes);
		arb->contacts = contacts;
	}

	CP_BODY_FOREACH_CONSTRAINT(body, constraint){
		cpBody *other = (constraint->a == body ? constraint->b : constraint->a);
		if(constraint->sleeping || !SleepsWith(other, root)) continue;
		constraint->sleeping = cpTrue;
		cpSpaceRemoveConstraintFromArray(space, constraint);
	}
}

void
cpBodyActivate(cpBody *body)
{
	if(body != NULL && cpBodyGetType(body) == CP_BODY_TYPE_DYNAMIC){
		body->sleeping.idleTime = 0;
		cpSpace *space = body->space;
		if(space){
			body->sleeping.wakeStamp = WakeStamp(space);
			cpBody *root = body->sleeping.root;
			if(root){
				RequestWake(space, root);
				return;
			}
		}

		// Preserve the idle grace period for immediate contact neighbors.
		CP_BODY_FOREACH_ARBITER(body, arb){
			cpBody *other = (arb->body_a == body ? arb->body_b : arb->body_a);
			if(cpBodyGetType(other) == CP_BODY_TYPE_DYNAMIC) other->sleeping.idleTime = 0;
		}
	}
}

void
cpBodyActivateStatic(cpBody *body, cpShape *filter)
{
	cpAssertHard(cpBodyGetType(body) == CP_BODY_TYPE_STATIC, "cpBodyActivateStatic() called on a non-static body.");
	CP_BODY_FOREACH_ARBITER(body, arb){
		if(!filter || filter == arb->a || filter == arb->b){
			cpBodyActivate(arb->body_a == body ? arb->body_b : arb->body_a);
		}
	}
	if(!filter){
		CP_BODY_FOREACH_CONSTRAINT(body, constraint){
			cpBodyActivate(constraint->a == body ? constraint->b : constraint->a);
		}
	}
}

// Explicit sleep preserves the per-body/group API for level initialization.
// A user may temporarily sleep only one endpoint; resolve live crossing edges
// before any integration/solve, not by solving against a dormant dynamic body.
void
cpSpaceCheckManualSleep(cpSpace *space)
{
	if(!space->manualSleepPending) return;
	space->manualSleepPending = cpFalse;
	cpArray *constraints = space->constraints, *arbiters = space->arbiters;
	int nc = constraints->num, na = arbiters->num;
	for(int i=0; i<nc; i++){
		cpConstraint *constraint = (cpConstraint *)constraints->arr[i];
		if(cpBodyIsSleeping(constraint->a)) cpBodyActivate(constraint->a);
		if(cpBodyIsSleeping(constraint->b)) cpBodyActivate(constraint->b);
	}
	for(int i=0; i<na; i++){
		cpArbiter *arb = (cpArbiter *)arbiters->arr[i];
		if(cpBodyIsSleeping(arb->body_a)) cpBodyActivate(arb->body_a);
		if(cpBodyIsSleeping(arb->body_b)) cpBodyActivate(arb->body_b);
	}
}

static inline void
cpBodyPushArbiter(cpBody *body, cpArbiter *arb)
{
	struct cpArbiterThread *thread = cpArbiterThreadForBody(arb, body);
	cpAssertSoft(!thread->next && !thread->prev, "Internal error: Dangling contact graph pointers.");
	cpArbiter *next = body->arbiterList;
	thread->next = next;
	if(next) cpArbiterThreadForBody(next, body)->prev = arb;
	body->arbiterList = arb;
}

static inline void
IslandVisit(cpBody *root, cpBody **tail, cpBody *other)
{
	if(!other->sleeping.root && other->space == root->space && cpBodyGetType(other) == CP_BODY_TYPE_DYNAMIC){
		other->sleeping.root = root;
		(*tail)->sleeping.next = other;
		*tail = other;
	}
}

// Iterative flood fill, with the intrusive member list as the work queue.
// No per-step/recursive scratch; one pass over the island's live edges.
static cpBool
IslandCanSleep(cpSpace *space, cpBody *root)
{
	cpBody *tail = root;
	root->sleeping.root = root;
	cpBool eligible = cpTrue;
	CP_BODY_FOREACH_COMPONENT(root, body){
		if(body->sleeping.idleTime < space->sleepTimeThreshold || body->sleeping.wakeStamp == space->stamp) eligible = cpFalse;
		CP_BODY_FOREACH_ARBITER(body, arb){
			cpBody *other = (arb->body_a == body ? arb->body_b : arb->body_a);
			if(other->space != space && cpBodyGetType(other) != CP_BODY_TYPE_STATIC) eligible = cpFalse;
			IslandVisit(root, &tail, other);
		}
		CP_BODY_FOREACH_CONSTRAINT(body, constraint){
			cpBody *other = (constraint->a == body ? constraint->b : constraint->a);
			if(other->space != space && cpBodyGetType(other) != CP_BODY_TYPE_STATIC) eligible = cpFalse;
			IslandVisit(root, &tail, other);
		}
	}
	return eligible;
}

void
cpSpaceProcessComponents(cpSpace *space, cpFloat dt)
{
	cpArray *arbiters = space->arbiters;
	cpBool sleep = (space->sleepTimeThreshold != INFINITY);
	for(int i=0; i<arbiters->num; i++){
		cpArbiter *arb = (cpArbiter *)arbiters->arr[i];
		cpBody *a = arb->body_a, *b = arb->body_b;
		cpBodyPushArbiter(a, arb);
		cpBodyPushArbiter(b, arb);
		if(sleep){
			if(cpBodyGetType(a) == CP_BODY_TYPE_KINEMATIC) b->sleeping.wakeStamp = space->stamp;
			if(cpBodyGetType(b) == CP_BODY_TYPE_KINEMATIC) a->sleeping.wakeStamp = space->stamp;
		}
	}
	if(!sleep) return;

	cpArray *constraints = space->constraints;
	for(int i=0; i<constraints->num; i++){
		cpConstraint *c = (cpConstraint *)constraints->arr[i];
		if(cpBodyGetType(c->a) == CP_BODY_TYPE_KINEMATIC) c->b->sleeping.wakeStamp = space->stamp;
		if(cpBodyGetType(c->b) == CP_BODY_TYPE_KINEMATIC) c->a->sleeping.wakeStamp = space->stamp;
	}

	cpArray *bodies = space->dynamicBodies;
	cpFloat dv = space->idleSpeedThreshold;
	cpFloat dvsq = (dv ? dv*dv : cpvlengthsq(space->gravity)*dt*dt);
	cpBool anyEligible = cpFalse;
	for(int i=0; i<bodies->num; i++){
		cpBody *body = (cpBody *)bodies->arr[i];
		if(cpBodyGetType(body) != CP_BODY_TYPE_DYNAMIC) continue;
		cpFloat limit = (dvsq ? body->m*dvsq : 0);
		if(body->sleeping.wakeStamp == space->stamp || cpBodyKineticEnergy(body) > limit){
			body->sleeping.idleTime = 0;
		} else {
			body->sleeping.idleTime += dt;
			anyEligible |= body->sleeping.idleTime >= space->sleepTimeThreshold;
		}
	}
	if(!anyEligible) return;

	for(int i=0; i<bodies->num;){
		cpBody *body = (cpBody *)bodies->arr[i];
		if(!body->sleeping.root && cpBodyGetType(body) == CP_BODY_TYPE_DYNAMIC && IslandCanSleep(space, body)){
			CP_BODY_FOREACH_COMPONENT(body, member) cpSpaceDeactivateBody(space, member);
			cpSpacePushBody(space->sleepingComponents, body);
			continue; // Array removal swaps another body into this position.
		}
		i++;
	}
	for(int i=0; i<bodies->num; i++){
		cpBody *body = (cpBody *)bodies->arr[i];
		body->sleeping.root = body->sleeping.next = NULL;
	}
}

void
cpBodySleep(cpBody *body)
{
	cpBodySleepWithGroup(body, NULL);
}

void
cpBodySleepWithGroup(cpBody *body, cpBody *group)
{
	cpAssertHard(cpBodyGetType(body) == CP_BODY_TYPE_DYNAMIC, "Non-dynamic bodies cannot be put to sleep.");
	cpSpace *space = body->space;
	cpAssertHard(space != NULL, "A body must belong to a space to sleep.");
	cpAssertSpaceUnlocked(space);
	cpAssertHard(space->sleepTimeThreshold < INFINITY, "Sleeping is not enabled on the space.");
	cpAssertHard(!group || (group->space == space && cpBodyIsSleeping(group)), "The sleeping group must belong to this space.");
	cpBody *root = group ? group->sleeping.root : body;
	if(cpBodyIsSleeping(body)){
		cpAssertHard(root == body->sleeping.root, "A sleeping body's group cannot be reassigned.");
		return;
	}

	CP_BODY_FOREACH_SHAPE(body, shape) cpShapeCacheBB(shape);
	body->sleeping.root = root;
	body->sleeping.idleTime = 0;
	cpSpaceDeactivateBody(space, body);
	if(group){
		body->sleeping.next = root->sleeping.next;
		root->sleeping.next = body;
	} else {
		cpSpacePushBody(space->sleepingComponents, root);
	}
	space->manualSleepPending = cpTrue;
}
