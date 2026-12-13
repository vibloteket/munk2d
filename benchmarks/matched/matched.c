/* matched-v1. One process, one world. No engine modifications. */
#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <time.h>
#define CHECK(x)                                                                                             \
    do {                                                                                                     \
        if (!(x)) {                                                                                          \
            fprintf(stderr, "%d: %s\n", __LINE__, #x);                                                       \
            exit(2);                                                                                         \
        }                                                                                                    \
    } while (0)
#define NEAR(a, b) CHECK(fabs((double)(a) - (double)(b)) <= 1e-5)
enum { CAP = 220, FRAMES = 900, TAIL = 120 };
static const float dt = 1.0f / 60;
static int count, steps, iterations, stock, drift, rect;
static float side = 1, gravity = -10, span = 100, mu = .6f, floorMu = .6f;
static double top;
typedef struct {
    float x, y;
    int row;
} Input;
static Input inputs[CAP];
typedef struct {
    double x, y, c, s, vx, vy, w;
    int asleep;
} State;
static State states[CAP];
static void add(float x, float y, int row) {
    CHECK(count < CAP);
    inputs[count++] = (Input){x, y, row};
    top = fmax(top, y);
}
static void scene(const char *name) {
    if (!strcmp(name, "drift")) {
        drift = 1;
        gravity = 0;
        add(1e9f, 0, 0);
    } else if (!strcmp(name, "stack")) {
        mu = .64f;
        floorMu = 1;
        for (int i = 0; i < 16; i++)
            add(1.1 * (i % 2), .6 + 1.02 * (i / 2), i / 2);
    } else if (!strcmp(name, "pile20")) {
        rect = 1;
        for (int r = 0; r < 20; r++)
            for (int j = 0; j < 20 - r; j++)
                add(j + .5 * r - 9.5, r + .5, r);
    } else if (!strcmp(name, "many4")) {
        span = 22;
        for (int k = 0; k < 4; k++)
            for (int r = 0; r < 10; r++)
                for (int j = 0; j < 10 - r; j++)
                    add(-21 + 11 * k + j + .5 * r, r + .5, r);
    } else if (!strcmp(name, "friction8")) {
        side = .9f;
        gravity = -100;
        span = 50;
        mu = floorMu = .64f;
        for (int r = 0; r < 8; r++)
            for (int j = 0; j < 8 - r; j++)
                add(j + .5 * r - 4, .55 + 1.05 * r, r);
    } else
        CHECK(0);
}
static const float driftV = .0024f;
#if PROBE
static uint64_t lanes, wide, scalar;
static int width, activeFrames, wideFrames;
#endif
#if MUNK
#include <chipmunk/chipmunk.h>
#define ENGINE "munk"
_Static_assert(sizeof(cpFloat) == 8, "double");
#if defined(__aarch64__)
#define SOLVER CP_CONTACT_SOLVER_NEON
#else
#define SOLVER CP_CONTACT_SOLVER_AVX2
#endif
static cpSpace *space;
static cpBody *b[CAP];
static cpShape *sh[CAP], *floorShape;
#if PROBE
#include "../../src/cpContactSolver.h"
void __real_cpArbiterApplyImpulse(cpArbiter *a);
void __wrap_cpArbiterApplyImpulse(cpArbiter *a) {
    __real_cpArbiterApplyImpulse(a);
    scalar++;
}
static cpContactSolverKernel kernel;
static void packets(cpContactSolverContext *ctx, int it) {
    CHECK(it == iterations);
    width = CP_CONTACT_SOLVER_LANES;
    for (int i = 0; i < ctx->packetCount; i++) {
        int n = ctx->packets[i].lanes;
        CHECK(n > 0 && n <= width);
        lanes += it * n;
#if defined(__aarch64__)
        // NEON solves pairs; any odd tail goes through solveScalarPacket.
        wide += it * (n & ~1);
#else
        if (n > 1)
            wide += it * n;
#endif
    }
    kernel(ctx, it);
}
static void increment(cpBody *body, void *data) {
    (void)body;
    (*(int *)data)++;
}
#endif
static void setup(void) {
    space = cpSpaceNew();
    cpSpaceSetGravity(space, cpv(0, gravity));
    cpSpaceSetIterations(space, iterations);
    if (!stock)
        cpSpaceSetCollisionSlop(space, .005);
    if (VECTOR)
        CHECK(cpSpaceSetContactSolver(space, SOLVER));
    CHECK(cpSpaceGetContactSolver(space) == (VECTOR ? SOLVER : CP_CONTACT_SOLVER_BASELINE));
#if PROBE
    if (VECTOR) {
        cpContactSolverContext *ctx = cpContactSolverGet(space);
        kernel = ctx->kernel;
        CHECK(kernel && kernel != cpContactSolverKernelScalar);
        ctx->kernel = packets;
    }
#endif
    if (!drift) {
        cpBody *ground = cpSpaceGetStaticBody(space);
        floorShape = rect ? cpBoxShapeNew2(ground, cpBBNew(-span, -2, span, 0), 0)
                          : cpSegmentShapeNew(ground, cpv(-span, 0), cpv(span, 0), 0);
        cpShapeSetFriction(floorShape, sqrt(floorMu));
        cpSpaceAddShape(space, floorShape);
    }
    for (int i = 0; i < count; i++) {
        b[i] = cpSpaceAddBody(space, cpBodyNew(0, 0));
        cpBodySetPosition(b[i], cpv(inputs[i].x, inputs[i].y));
        if (drift)
            cpBodySetVelocity(b[i], cpv(driftV, 0));
        sh[i] = cpBoxShapeNew(b[i], side, side, 0);
        cpShapeSetDensity(sh[i], 1);
        cpShapeSetFriction(sh[i], sqrt(mu));
        cpSpaceAddShape(space, sh[i]);
    }
}
static void step(void) {
    for (int k = 0; k < steps; k++)
        cpSpaceStep(space, (double)dt / steps);
}
static State readBody(int i) {
    cpVect p = cpBodyGetPosition(b[i]), v = cpBodyGetVelocity(b[i]), q = cpBodyGetRotation(b[i]);
    return (State){p.x, p.y, q.x, q.y, v.x, v.y, cpBodyGetAngularVelocity(b[i]), cpBodyIsSleeping(b[i])};
}
static void finish(void) {
    for (int i = 0; i < count; i++) {
        cpSpaceRemoveShape(space, sh[i]);
        cpShapeFree(sh[i]);
        cpSpaceRemoveBody(space, b[i]);
        cpBodyFree(b[i]);
    }
    if (floorShape) {
        cpSpaceRemoveShape(space, floorShape);
        cpShapeFree(floorShape);
    }
    cpSpaceFree(space);
}
#else
#include <box2d/box2d.h>
#define ENGINE "box"
_Static_assert(sizeof(b2Pos) == 8, "float world");
static b2WorldId world;
static b2BodyId b[CAP];
static b2ShapeId sh[CAP];
#if PROBE
#include "constraint_graph.h"
#include "solver.h"
/* block indices are local to the graph color. Do not count padded lanes. */
static void blockWork(b2SolverBlock block, b2StepContext *ctx, int w) {
    CHECK(!width || width == w);
    width = w;
    int countInColor = ctx->graph->colors[block.colorIndex].contactSims.count;
    for (int i = block.startIndex; i < block.startIndex + block.count; i++) {
        int n = countInColor - w * i;
        CHECK(n > 0);
        if (n > w)
            n = w;
        lanes += n;
        if (n > 1 && VECTOR)
            wide += n;
    }
}
#define WRAP(w)                                                                                              \
    void __real_b2SolveContacts_WideW##w(b2SolverBlock, b2StepContext *);                                    \
    void __wrap_b2SolveContacts_WideW##w(b2SolverBlock block, b2StepContext *ctx) {                          \
        blockWork(block, ctx, w);                                                                            \
        __real_b2SolveContacts_WideW##w(block, ctx);                                                         \
    }
WRAP(4)
#ifdef B2_SIMD_HAS_WIDTH_8
WRAP(8)
#endif
#if VECTOR && defined(B2_SIMD_NONE)
#error Expected a vector kernel
#endif
#endif
static void setup(void) {
    b2WorldDef wd = b2DefaultWorldDef();
    wd.gravity = (b2Vec2){0, gravity};
    wd.enableSleep = false;
    wd.enableContinuous = false;
    wd.workerCount = 1;
    world = b2CreateWorld(&wd);
    b2BodyDef bd = b2DefaultBodyDef();
    b2ShapeDef sd = b2DefaultShapeDef();
    sd.density = 1;
    sd.material.friction = floorMu;
    if (!drift) {
        bd.position.y = rect ? -1 : 0;
        b2BodyId ground = b2CreateBody(world, &bd);
        if (rect) {
            b2Polygon g = b2MakeBox(span, 1);
            b2CreatePolygonShape(ground, &sd, &g);
        } else {
            b2Segment g = {{-span, 0}, {span, 0}};
            b2CreateSegmentShape(ground, &sd, &g);
        }
    }
    bd.type = b2_dynamicBody;
    sd.material.friction = mu;
    b2Polygon p = b2MakeSquare(side * .5f);
    if (drift)
        bd.linearVelocity.x = driftV;
    for (int i = 0; i < count; i++) {
        bd.position = (b2Pos){inputs[i].x, inputs[i].y};
        b[i] = b2CreateBody(world, &bd);
        sh[i] = b2CreatePolygonShape(b[i], &sd, &p);
    }
}
static void step(void) { b2World_Step(world, dt, steps); }
static State readBody(int i) {
    b2Pos p = b2Body_GetPosition(b[i]);
    b2Vec2 v = b2Body_GetLinearVelocity(b[i]);
    b2Rot q = b2Body_GetRotation(b[i]);
    return (State){p.x, p.y, q.c, q.s, v.x, v.y, b2Body_GetAngularVelocity(b[i]), !b2Body_IsAwake(b[i])};
}
static void finish(void) { b2DestroyWorld(world); }
#endif
static uint64_t snapshot(void) {
    uint64_t hash = UINT64_C(14695981039346656037);
    for (int i = 0; i < count; i++) {
        State z = states[i] = readBody(i);
        double values[] = {z.x, z.y, z.c, z.s, z.vx, z.vy, z.w, z.asleep};
        for (int j = 0; j < 8; j++) {
            uint64_t bits;
            CHECK(isfinite(values[j]));
            memcpy(&bits, &values[j], 8);
            hash = (hash ^ bits) * UINT64_C(1099511628211);
        }
    }
    return hash;
}
#if PROBE
static void initial(void) {
    snapshot();
#if MUNK
    int n = 0;
    cpSpaceEachBody(space, increment, &n);
    CHECK(n == count);
    NEAR(cpSpaceGetGravity(space).y, gravity);
    NEAR(cpSpaceGetGravity(space).x, 0);
    NEAR(cpSpaceGetCollisionSlop(space), stock ? .1 : .005);
    CHECK(cpSpaceGetIterations(space) == iterations);
#else
    CHECK(b2World_GetWorkerCount(world) == 1);
    CHECK(b2World_GetCounters(world).bodyCount == count + !drift);
    NEAR(b2World_GetGravity(world).y, gravity);
    NEAR(b2World_GetGravity(world).x, 0);
#endif
    for (int i = 0; i < count; i++) {
        State z = states[i];
        NEAR(z.x, inputs[i].x);
        NEAR(z.y, inputs[i].y);
        NEAR(z.vx, drift ? driftV : 0);
        NEAR(z.vy, 0);
        NEAR(z.w, 0);
        NEAR(z.c, 1);
        NEAR(z.s, 0);
        CHECK(!z.asleep);
        double m = (double)side * side;
#if MUNK
        NEAR(cpBodyGetMass(b[i]), m);
        NEAR(cpBodyGetMoment(b[i]), m * m / 6);
        NEAR(cpShapeGetFriction(sh[i]), sqrt(mu));
        CHECK(cpPolyShapeGetCount(sh[i]) == 4);
#else
        NEAR(b2Body_GetMass(b[i]), m);
        NEAR(b2Body_GetRotationalInertia(b[i]), m * m / 6);
        NEAR(b2Shape_GetFriction(sh[i]), mu);
        b2Polygon poly = b2Shape_GetPolygon(sh[i]);
        CHECK(poly.count == 4);
#endif
        int corners = 0;
        for (int j = 0; j < 4; j++) {
#if MUNK
            cpVect v = cpPolyShapeGetVert(sh[i], j);
#else
            b2Vec2 v = poly.vertices[j];
#endif
            NEAR(fabs(v.x), side * .5);
            NEAR(fabs(v.y), side * .5);
            corners |= 1 << ((v.x > 0) + 2 * (v.y > 0));
        }
        CHECK(corners == 15);
    }
}
/* Four separating axes. Square half-projection on either body's axes
 * is half-side times the sum of absolute relative sine and cosine. */
static double overlap(State a, State z) {
    double x = z.x - a.x, y = z.y - a.y;
    if (fabs(x) > 1.415 * side || fabs(y) > 1.415 * side)
        return 0;
    double radius = .5 * side * (1 + fabs(a.c * z.c + a.s * z.s) + fabs(a.c * z.s - a.s * z.c));
    double u = fmax(fabs(x * a.c + y * a.s), fabs(y * a.c - x * a.s));
    double v = fmax(fabs(x * z.c + y * z.s), fabs(y * z.c - x * z.s));
    return fmax(0, radius - fmax(u, v));
}
static void selftest(void) {
    State a = {.c = 1}, z = {.c = 1, .x = .75};
    NEAR(overlap(a, z), .25);
    z.x = 1.01;
    NEAR(overlap(a, z), 0);
    z.c = z.s = sqrt(.5);
    z.x = 1;
    NEAR(overlap(z, a), sqrt(.5) - .5);
    z.y = 1;
    NEAR(overlap(a, z), 0);
    puts("SAT controls passed");
}
static double peak, rest, speed, spin, height;
static int escaped, slept, peakTick;
static void observe(int tick) {
    double depth = 0;
    for (int i = 0; i < count; i++) {
        State a = states[i];
        slept += a.asleep;
        CHECK(fabs(a.c * a.c + a.s * a.s - 1) < 1e-4);
        if (drift)
            continue;
        escaped += fabs(a.x) > span || a.y < 0 || a.y > top + side;
        depth = fmax(depth, .5 * side * (fabs(a.c) + fabs(a.s)) - a.y);
        for (int j = 0; j < i; j++)
            depth = fmax(depth, overlap(a, states[j]));
        if (tick > FRAMES - TAIL) {
            speed = fmax(speed, hypot(a.vx, a.vy) / side);
            spin = fmax(spin, fabs(a.w));
        }
        if (tick == FRAMES)
            height = fmax(height, fabs(a.y / side - (inputs[i].row + .5)));
    }
    depth /= side;
    if (depth > peak) {
        peakTick = tick;
        peak = depth;
    }
    if (tick > FRAMES - TAIL)
        rest = fmax(rest, depth);
}
#else
static uint64_t now(clockid_t id) {
    struct timespec t;
    CHECK(!clock_gettime(id, &t));
    return UINT64_C(1000000000) * t.tv_sec + t.tv_nsec;
}
#define WALL() now(CLOCK_MONOTONIC)
#define CPU() now(CLOCK_PROCESS_CPUTIME_ID)
static int cmp(const void *a, const void *b) {
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return (x > y) - (x < y);
}
#endif
int main(int argc, char **argv) {
#if PROBE
    if (argc == 2 && !strcmp(argv[1], "test")) {
        selftest();
        return 0;
    }
#endif
    CHECK(argc == 5);
    scene(argv[1]);
    steps = atoi(argv[2]);
    iterations = atoi(argv[3]);
    stock = atoi(argv[4]);
    CHECK(steps == 1 || steps == 2 || steps == 4);
#if MUNK
    CHECK(iterations > 0 && iterations <= 10);
    CHECK(!stock || (stock == 1 && steps == 1 && iterations == 10));
#else
    CHECK(!iterations && !stock);
#endif
    uint64_t hash;
#if PROBE
    setup();
    initial();
    for (int tick = 1; tick <= FRAMES; tick++) {
        uint64_t prev = lanes + scalar, old = wide;
        step();
        activeFrames += lanes + scalar > prev;
        wideFrames += wide > old;
        hash = snapshot();
        observe(tick);
    }
    finish();
    double travel = drift ? states[0].x - 1e9 : 0;
    printf("{\"peak\":%.17g,\"peakTick\":%d,\"rest\":%.17g,\"speed\":%.17g,\"spin\":%.17g,\"height\":%.17g,"
           "\"escaped\":%d,\"slept\":%d,\"travel\":%.17g,\"width\":%d,\"scalar\":%" PRIu64
           ",\"lanes\":%" PRIu64 ",\"wide\":%" PRIu64 ",\"activeFrames\":%d,\"wideFrames\":%d,",
           peak, peakTick, rest, speed, spin, height, escaped, slept, travel, width, scalar, lanes, wide,
           activeFrames, wideFrames);
#else
    CHECK(!drift);
    uint64_t frames[FRAMES] = {0}, start = WALL();
    setup();
    uint64_t init = WALL() - start;
    uint64_t cpu = CPU(), t0 = WALL(), last = t0;
    for (int i = 0; i < FRAMES; i++) {
        step();
        uint64_t t = WALL();
        frames[i] = t - last;
        last = t;
    }
    cpu = CPU() - cpu;
    hash = snapshot();
    start = WALL();
    finish();
    uint64_t destroy = WALL() - start;
    struct rusage ru;
    CHECK(!getrusage(RUSAGE_SELF, &ru));
    uint64_t phase[3] = {0}, first = frames[0];
    for (int i = 0; i < FRAMES; i++)
        phase[i < 60 ? 0 : i < 780 ? 1 : 2] += frames[i];
    qsort(frames, FRAMES, sizeof(*frames), cmp);
    printf("{\"init\":%" PRIu64 ",\"destroy\":%" PRIu64 ",\"wall\":%" PRIu64 ",\"cpu\":%" PRIu64
           ",\"first\":%" PRIu64 ",\"p99\":%" PRIu64 ",\"worst\":%" PRIu64 ",\"startup\":%" PRIu64
           ",\"middle\":%" PRIu64 ",\"tail\":%" PRIu64 ",\"rssKiB\":%ld,",
           init, destroy, last - t0, cpu, first, frames[890], frames[899], phase[0], phase[1], phase[2],
           ru.ru_maxrss);
#endif
    printf("\"engine\":\"%s\",\"vector\":%d,\"scene\":\"%s\",\"steps\":%d,\"iterations\":%d,\"stock\":%d,"
           "\"count\":%d,\"frames\":%d,\"hash\":\"%016" PRIx64 "\"}\n",
           ENGINE, VECTOR, argv[1], steps, iterations, stock, count, FRAMES, hash);
    return ferror(stdout) ? 1 : 0;
}
