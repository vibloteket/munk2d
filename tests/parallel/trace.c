/* #45 Linux/x86 test only. One synchronous world, never called concurrently. */
#include "../../src/cpContactSolver.h"
#include <chipmunk/cpHastySpace.h>
#include <inttypes.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x)) {                                                                                \
            fprintf(stderr, "line %d, tick %d: %s\n", __LINE__, tick, #x);                         \
            exit(2);                                                                               \
        }                                                                                          \
    } while (0)
static int tick;
static pthread_t caller;
static struct {
    int calls;
    char pad[124];
} work[2];
static int lanes, wide;
static cpContactSolverKernel kernel;
void __real_cpArbiterApplyImpulse(cpArbiter *);
void __wrap_cpArbiterApplyImpulse(cpArbiter *a) {
    int id = !pthread_equal(pthread_self(), caller);
    __real_cpArbiterApplyImpulse(a);
    work[id].calls++;
}
static void countPackets(cpContactSolverContext *s, int iterations) {
    for (int i = 0; i < s->packetCount; i++) {
        int n = s->packets[i].lanes;
        lanes += n * iterations;
        if (n > 1)
            wide += n * iterations;
    }
    kernel(s, iterations);
}
static uint64_t mix(uint64_t h, uint64_t x) { return (h ^ x) * UINT64_C(1099511628211); }
static uint64_t number(uint64_t h, double x) {
    uint64_t u;
    CHECK(isfinite(x));
    memcpy(&u, &x, sizeof(u));
    return mix(h, u);
}
static double maximum(double a, double b) { return a > b ? a : b; }
#define N 96
static cpBody *body[N];
static cpShape *shape[N];
static cpConstraint *joint[N];
static unsigned seed;
static unsigned random32(void) {
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
}
/* #41 square SAT, horizontal floor; the comparison is across all 96 bodies. */
static double depth(void) {
    cpVect axis[N];
    double peak = 0;
    for (int i = 0; i < N; i++) {
        cpBody *b = body[i];
        axis[i] = cpvforangle(b->a);
        CHECK(fabs(b->p.x) < 99);
        peak = maximum(peak, .5 * (fabs(axis[i].x) + fabs(axis[i].y)) - b->p.y);
        for (int j = 0; j < i; j++) {
            cpVect d = cpvsub(b->p, body[j]->p);
            if (fabs(d.x) > 2 || fabs(d.y) > 2)
                continue;
            cpVect u = axis[i], v = axis[j];
            double r = .5 * (1 + fabs(cpvdot(u, v)) + fabs(cpvcross(u, v)));
            double a = maximum(fabs(cpvdot(u, d)), fabs(cpvcross(u, d)));
            double k = maximum(fabs(cpvdot(v, d)), fabs(cpvcross(v, d)));
            peak = maximum(peak, r - maximum(a, k));
        }
    }
    return peak;
}
int main(int argc, char **argv) {
    CHECK(argc == 4);
    const char *names[] = {"tiny", "edge50", "edge51", "chain", "churn", "sleep", "stack"};
    int scene = 0;
    while (scene < 7 && strcmp(argv[1], names[scene]))
        scene++;
    CHECK(scene < 7);
    const char *modes[] = {"scalar", "packet", "avx2", "h1", "h2", "switch"};
    int mode = 0;
    while (mode < 6 && strcmp(argv[2], modes[mode]))
        mode++;
    CHECK(mode < 6);
    seed = atoi(argv[3]);
    CHECK(seed == 45 || seed == 1949);
    int n = scene == 0 ? 3 : scene == 1 ? 50 : scene == 2 ? 51 : scene == 6 ? N : 64;
    int steps = scene < 3 ? 32 : scene == 6 ? 3600 : 240;
    int iterations = scene == 1 || scene == 2 ? 9 : 10;
    int hasty = mode >= 3, pack = mode == 1 || mode == 2;
    caller = pthread_self();
    cpSpace *s = hasty ? cpHastySpaceNew() : cpSpaceNew();
    if (pack) {
        CHECK(cpSpaceSetContactSolver(s, CP_CONTACT_SOLVER_AVX2));
        cpContactSolverContext *ctx = cpContactSolverGet(s);
        kernel = mode == 1 ? cpContactSolverKernelScalar : ctx->kernel;
        ctx->kernel = countPackets;
    }
    cpSpaceSetIterations(s, iterations);
    cpSpaceSetGravity(s, cpv(0, -10));
    cpSpaceSetCollisionSlop(s, .005);
    if (scene == 5)
        cpSpaceSetSleepTimeThreshold(s, 100);
    cpShape *floor = cpSpaceAddShape(
        s, cpSegmentShapeNew(cpSpaceGetStaticBody(s), cpv(-100, 0), cpv(100, 0), 0));
    cpShapeSetFriction(floor, 1);
    cpShapeSetElasticity(floor, 1);
    int nj = 0, offset = random32() % 6;
    for (int i = 0; i < n; i++) {
        int box = scene == 6;
        body[i] = cpSpaceAddBody(s, cpBodyNew(1, box ? cpMomentForBox(1, 1, 1) : 1));
        cpBodySetUserData(body[i], (void *)(uintptr_t)(i + 1));
        cpVect pos =
            box ? cpv(6 * ((i / 16 + offset) % 6) + (i % 2) * 1.1, .6 + (i % 16 / 2) * 1.02)
                : cpv(-64 + 2 * i, .49);
        cpBodySetPosition(body[i], pos);
        if (scene == 3 || scene == 4)
            cpBodySetVelocity(body[i], cpv(((int)(random32() % 101) - 50) * .002, 0));
        shape[i] = cpSpaceAddShape(s, box ? cpBoxShapeNew(body[i], 1, 1, 0)
                                          : cpCircleShapeNew(body[i], .5, cpvzero));
        cpShapeSetFriction(shape[i], .8);
        if (scene == 3 && i) {
            cpBody *a = body[i - 1], *b = body[i];
            cpConstraint *c = i % 3 == 0   ? cpSlideJointNew(a, b, cpvzero, cpvzero, 1.98, 2.02)
                              : i % 3 == 1 ? cpPinJointNew(a, b, cpvzero, cpvzero)
                                           : cpDampedSpringNew(a, b, cpvzero, cpvzero, 2, 30, 2);
            joint[nj++] = cpSpaceAddConstraint(s, c);
        }
    }
    int prev = 0;
    puts("tick,requested,actual,arbiters,joints,asleep,caller,helper,lanes,wide,body,contact,joint,"
         "friction,depth,speed,spin,height");
    for (tick = 1; tick <= steps; tick++) {
        static const int change[] = {1, 2, 4, 1};
        int request = mode == 5 ? change[4 * (tick - 1) / steps] : mode == 4 ? 2 : 1;
        if (hasty && prev != request)
            cpHastySpaceSetThreads(s, request);
        prev = request;
        int actual = hasty ? (int)cpHastySpaceGetThreads(s) : 1;
        CHECK(actual == (request == 4 ? 2 : request));
        if (scene == 4 && tick % 4 == 1) {
            int k = random32() % n;
            cpSpaceRemoveShape(s, shape[k]);
            cpBodySetPosition(body[k], cpv(-64 + 2 * k, .6));
            cpBodySetVelocity(body[k], cpv(0, -.2));
            cpSpaceAddShape(s, shape[k]);
        }
        if (scene == 5 && (tick % 60 == 10 || tick % 60 == 40)) {
            for (int i = 0; i < 32; i++) {
                if (tick % 60 == 10)
                    cpBodySleep(body[i]);
                else
                    cpBodyActivate(body[i]);
            }
        }
        work[0].calls = work[1].calls = lanes = wide = 0;
        if (hasty)
            cpHastySpaceStep(s, 1. / 240);
        else
            cpSpaceStep(s, 1. / 240);
        int na = s->arbiters->num, nc = s->constraints->num;
        int split = hasty && actual > 1 && na + nc > 50;
        int each = na * (split ? (iterations + 1) / 2 : iterations);
        CHECK(work[1].calls == (split ? each : 0));
        CHECK(work[0].calls + lanes == each);
        if (pack)
            CHECK(!!cpContactSolverGet(s)->usedLastStep == (lanes > 0));
        if (scene < 3)
            CHECK(na == n);
        int asleep = 0;
        uint64_t bh = 1, ch = 2, jh = 3;
        double friction = 0, speed = 0, spin = 0, height = 0;
        for (int i = 0; i < n; i++) {
            cpBody *b = body[i];
            int sleep = !!cpBodyIsSleeping(b);
            asleep += sleep;
            bh = mix(bh, sleep);
            double vals[] = {b->p.x, b->p.y,      b->a,        b->v.x,   b->v.y,
                             b->w,   b->v_bias.x, b->v_bias.y, b->w_bias};
            for (int k = 0; k < 9; k++)
                bh = number(bh, vals[k]);
            speed = maximum(speed, cpvlength(b->v));
            spin = maximum(spin, fabs(b->w));
            if (scene == 6)
                height = maximum(height, fabs(b->p.y - (.5 + i % 16 / 2)));
        }
        if (scene == 5)
            CHECK(asleep == ((tick % 60 >= 10 && tick % 60 < 40) ? 32 : 0));
        for (int i = 0; i < na; i++) {
            cpArbiter *a = s->arbiters->arr[i];
            ch = mix(ch, (uintptr_t)cpBodyGetUserData(a->body_a));
            ch = mix(ch, (uintptr_t)cpBodyGetUserData(a->body_b));
            ch = mix(ch, a->count);
            ch = number(number(ch, a->n.x), a->n.y);
            for (int j = 0; j < a->count; j++) {
                struct cpContact *c = &a->contacts[j];
                ch = number(number(number(ch, c->jnAcc), c->jtAcc), c->jBias);
                CHECK(c->jnAcc >= 0);
                double cap = a->u * c->jnAcc;
                friction = maximum(friction, (fabs(c->jtAcc) - cap) / (1 + fabs(cap)));
            }
        }
        for (int i = 0; i < nj; i++)
            jh = number(jh, cpConstraintGetImpulse(joint[i]));
        printf("%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%016" PRIx64 ",%016" PRIx64 ",%016" PRIx64
               ",%.17g,%.17g,%.17g,%.17g,%.17g\n",
               tick, request, actual, na, nc, asleep, work[0].calls, work[1].calls, lanes, wide, bh,
               ch, jh, friction, scene == 6 ? depth() : 0, speed, spin, height);
    }
    for (int i = 0; i < nj; i++) {
        cpSpaceRemoveConstraint(s, joint[i]);
        cpConstraintFree(joint[i]);
    }
    for (int i = 0; i < n; i++) {
        cpSpaceRemoveShape(s, shape[i]);
        cpShapeFree(shape[i]);
        cpSpaceRemoveBody(s, body[i]);
        cpBodyFree(body[i]);
    }
    cpSpaceRemoveShape(s, floor);
    cpShapeFree(floor);
    if (hasty)
        cpHastySpaceFree(s);
    else
        cpSpaceFree(s);
    return ferror(stdout) ? 2 : 0;
}
