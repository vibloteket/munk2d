/* Test-only observer for a single-threaded cpSpaceStep. No changes to the engine. */
#include "chipmunk/chipmunk_private.h"
#include "oracle_geometry.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x)) {                                                                                \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x);                                \
            exit(2);                                                                               \
        }                                                                                          \
    } while (0)
enum { LIMIT = 20, NORMAL = 0, DROP_PAIR, DROP_CONTACT, INVALID_NORMAL, SPURIOUS };
static const double eps = CP_USE_DOUBLES ? 1e-8 : 1e-4;
static const double tolerance = CP_USE_DOUBLES ? 1e-6 : 5e-4;
typedef struct {
    cpBody *body;
    cpShape *shape;
    Hull local, world;
    cpShapeFilter filter;
    int active, still, sensor, veto;
} Fixture;
typedef struct {
    int candidate, pre, post;
    cpContactPointSet set;
} Pair;
typedef struct {
    cpSpace *space;
    const char *name;
    int count, nb, frame, hash, observed, sample, substep;
    cpBody *bodies[LIMIT];
    Fixture f[LIMIT];
    Pair pairs[LIMIT][LIMIT];
    cpConstraint *block;
} World;
typedef struct {
    int steps, pairs, candidates, required, overlaps, boundary, pre, post, blocked, sensors, veto,
        crossings, queries, missedCandidates, missedContacts, spurious, errors;
    int kinds[3][3];
} Stats;
static World w;
static Stats stats;
static int inject;
static Vec vec(cpVect v) { return xy(v.x, v.y); }
static cpVect point(Vec v) { return cpv((cpFloat)v.x, (cpFloat)v.y); }
static int indexOf(cpShape *s) {
    for (int i = 0; i < w.count; i++)
        if (w.f[i].shape == s) {
            CHECK(w.f[i].active);
            return i;
        }
    CHECK(0);
    return -1;
}
static Pair *pairAt(int i, int j) {
    CHECK(i != j);
    return i < j ? &w.pairs[i][j] : &w.pairs[j][i];
}
static void beforeSolve(cpArbiter *arb, cpSpace *space, void *data) {
    (void)data;
    CHECK(space == w.space);
    cpShape *a, *b;
    cpArbiterGetShapes(arb, &a, &b);
    int i = indexOf(a), j = indexOf(b);
    Pair *p = pairAt(i, j);
    p->pre++;
    p->set = cpArbiterGetContactPointSet(arb);
    /* Normalize to fixture order; the injection changes only the observation. */
    if (i > j) {
        p->set.normal = cpvneg(p->set.normal);
        for (int k = 0; k < p->set.count; k++) {
            cpVect aPoint = p->set.points[k].pointA;
            p->set.points[k].pointA = p->set.points[k].pointB;
            p->set.points[k].pointB = aPoint;
        }
    }
    if (inject == INVALID_NORMAL)
        p->set.normal = cpvzero;
    if (w.f[i].veto || w.f[j].veto)
        cpArbiterSetProcessCollision(arb, cpFalse);
}
static void afterSolve(cpArbiter *arb, cpSpace *space, void *data) {
    (void)data;
    CHECK(space == w.space);
    cpShape *a, *b;
    cpArbiterGetShapes(arb, &a, &b);
    pairAt(indexOf(a), indexOf(b))->post++;
}
static void start(const char *name, int hash) {
    memset(&w, 0, sizeof(w));
    w.name = name;
    w.hash = hash;
    w.space = cpSpaceNew();
    if (hash)
        cpSpaceUseSpatialHash(w.space, 2, 127);
    cpCollisionHandler *h = cpSpaceAddGlobalCollisionHandler(w.space);
    h->preSolveFunc = beforeSolve;
    h->postSolveFunc = afterSolve;
}
static cpBody *body(double x, double y, double angle) {
    CHECK(w.nb < LIMIT);
    cpBody *b = cpSpaceAddBody(w.space, cpBodyNew(1, 1));
    w.bodies[w.nb++] = b;
    cpBodySetPosition(b, cpv(x, y));
    cpBodySetAngle(b, angle);
    return b;
}
static Fixture *add(cpBody *b, Hull h) {
    CHECK(w.count < LIMIT);
    Fixture *f = &w.f[w.count++];
    f->body = b;
    f->local = h;
    f->filter = CP_SHAPE_FILTER_ALL;
    f->active = 1;
    if (h.n == 1)
        f->shape = cpCircleShapeNew(b, h.r, point(h.v[0]));
    else if (h.n == 2)
        f->shape = cpSegmentShapeNew(b, point(h.v[0]), point(h.v[1]), h.r);
    else {
        cpVect vertices[4];
        for (int i = 0; i < h.n; i++)
            vertices[i] = point(h.v[i]);
        f->shape = cpPolyShapeNewRaw(b, h.n, vertices, h.r);
    }
    cpSpaceAddShape(w.space, f->shape);
    return f;
}
static Hull disk(double x, double y, double r) {
    Hull h = {1, {{x, y}}, r};
    return h;
}
static Hull line(double half, double r) {
    Hull h = {2, {{-half, 0}, {half, 0}}, r};
    return h;
}
static Hull box(double x, double y, double r) {
    Hull h = {4, {{-x, -y}, {x, -y}, {x, y}, {-x, y}}, r};
    return h;
}
static void finish(void) {
    if (w.block) {
        cpSpaceRemoveConstraint(w.space, w.block);
        cpConstraintFree(w.block);
    }
    for (int i = 0; i < w.count; i++) {
        Fixture *f = &w.f[i];
        if (f->active)
            cpSpaceRemoveShape(w.space, f->shape);
        cpShapeFree(f->shape);
    }
    for (int i = 0; i < w.nb; i++) {
        cpSpaceRemoveBody(w.space, w.bodies[i]);
        cpBodyFree(w.bodies[i]);
    }
    cpSpaceFree(w.space);
}
/* Save original class entry, not a copied vtable: BBTree checks class identity.
 * Restore before entering the real implementation. This process owns one space. */
static cpSpatialIndexReindexQueryImpl reindex;
static cpSpatialIndexQueryFunc deliver;
static cpCollisionID candidate(void *a, void *b, cpCollisionID id, void *data) {
    CHECK(data == w.space);
    int i = indexOf((cpShape *)a), j = indexOf((cpShape *)b);
    if (inject == DROP_PAIR)
        return id;
    pairAt(i, j)->candidate++;
    /* Keep candidate evidence, but suppress narrow phase in the negative control. */
    if (inject == DROP_CONTACT)
        return id;
    return deliver(a, b, id, data);
}
static void observe(cpSpatialIndex *idx, cpSpatialIndexQueryFunc fn, void *data) {
    idx->klass->reindexQuery = reindex;
    CHECK(idx == w.space->dynamicShapes && data == w.space);
    w.observed++;
    for (int i = 0; i < w.count; i++) {
        Fixture *f = &w.f[i];
        if (!f->active)
            continue;
        Vec p = vec(cpBodyGetPosition(f->body));
        double angle = cpBodyGetAngle(f->body);
        CHECK(isfinite(p.x) && isfinite(p.y) && isfinite(angle));
        f->still = cpBodyGetType(f->body) == CP_BODY_TYPE_STATIC || cpBodyIsSleeping(f->body);
        f->world = f->local;
        for (int k = 0; k < f->world.n; k++)
            f->world.v[k] = transform(f->local.v[k], p, angle);
    }
    deliver = fn;
    reindex(idx, candidate, data);
}
static int excluded(const Fixture *a, const Fixture *b) {
    cpShapeFilter x = a->filter, y = b->filter;
    return a->body == b->body || (a->still && b->still) || (x.group && x.group == y.group) ||
           !(x.mask & y.categories) || !(x.categories & y.mask) ||
           (w.block && ((a->body == w.block->a && b->body == w.block->b) ||
                        (a->body == w.block->b && b->body == w.block->a)));
}
static void error(int i, int j, double d, const char *reason) {
    Pair *p = pairAt(i, j);
    stats.errors++;
    fprintf(stderr,
            "%s/%s sample=%d step=%d substep=%d pair=%d:%d gap=%.10g candidate=%d pre=%d post=%d %s\n",
            w.hash ? "hash" : "tree", w.name, w.sample, w.frame, w.substep, i, j, d,
            p->candidate, p->pre, p->post, reason);
}
static int kind(int n) { return n > 2 ? 2 : n - 1; }
static void inspect(int i, int j) {
    Fixture *a = &w.f[i], *b = &w.f[j];
    Pair *p = pairAt(i, j);
    if (!a->active || !b->active)
        return;
    Hull *x = &a->world, *y = &b->world;
    double d = separation(x, y);
    CHECK(isfinite(d));
    stats.pairs++;
    stats.candidates += p->candidate;
    stats.pre += p->pre;
    stats.post += p->post;
    if (p->candidate > 1 || p->pre > 1 || p->post > 1)
        error(i, j, d, "duplicate");
    if (inject == SPURIOUS && d > eps && p->candidate && !p->pre) {
        /* Fabricate an observation, then run the ordinary checker below. */
        p->pre = 1;
        p->set.count = 1;
        p->set.normal = cpv(1, 0);
        p->set.points[0].pointA = p->set.points[0].pointB = cpvzero;
        p->set.points[0].distance = 0;
    }
    if (excluded(a, b)) {
        if (d < -eps)
            stats.blocked++;
        if (p->pre || p->post)
            error(i, j, d, "excluded pair generated contact");
        return;
    }
    /* Require a candidate for strict AABB overlap, even for disjoint shapes. */
    Vec u = xy(1, 0), v = xy(0, 1);
    double bb = fmax(fmax(gap(x, y, u), gap(x, y, neg(u))), fmax(gap(x, y, v), gap(x, y, neg(v))));
    if (bb < -eps) {
        stats.required++;
        if (!p->candidate) {
            stats.missedCandidates++;
            error(i, j, d, "missing candidate");
        }
    }
    if (d < -eps) {
        stats.overlaps++;
        int k = kind(x->n), l = kind(y->n);
        stats.kinds[k < l ? k : l][k < l ? l : k]++;
        if (!p->pre) {
            stats.missedContacts++;
            error(i, j, d, "missing contact");
        }
    } else if (d > eps) {
        if (p->pre) {
            stats.spurious++;
            error(i, j, d, "spurious contact");
        }
    } else
        stats.boundary++;
    if (p->pre && !p->candidate)
        error(i, j, d, "unobserved candidate");
    int sensor = a->sensor || b->sensor, veto = a->veto || b->veto;
    if (p->pre && sensor)
        stats.sensors++;
    if (p->pre && veto)
        stats.veto++;
    if (p->post != (p->pre && !sensor && !veto))
        error(i, j, d, "post-solve policy");
    if (!p->pre)
        return;
    cpContactPointSet *s = &p->set;
    Vec n = vec(s->normal);
    if (!(fabs(dot(n, n) - 1) < tolerance) || s->count < 1 || s->count > 2) {
        error(i, j, d, "invalid manifold");
        return;
    }
    /* The reported A->B direction must realize a separating translation.
     * Comparing support gaps, not vectors, admits tied minimum axes. */
    if (!(fabs(gap(x, y, n) - d) < tolerance)) {
        error(i, j, d, "wrong normal");
        fprintf(stderr, "normal=(%.10g,%.10g) projected_gap=%.10g\n", n.x, n.y, gap(x, y, n));
    }
    double deepest = INFINITY;
    for (int k = 0; k < s->count; k++) {
        double z = s->points[k].distance;
        Vec pa = vec(s->points[k].pointA), pb = vec(s->points[k].pointB);
        if (!isfinite(z) || !isfinite(pa.x) || !isfinite(pa.y) || !isfinite(pb.x) ||
            !isfinite(pb.y) || z > tolerance || fabs(z - dot(sub(pb, pa), n)) > tolerance)
            error(i, j, d, "invalid point");
        deepest = fmin(deepest, z);
    }
    if (!(fabs(deepest - d) < tolerance))
        error(i, j, d, "wrong depth");
}
static void step(double dt) {
    memset(w.pairs, 0, sizeof(w.pairs));
    w.observed = 0;
    cpSpatialIndexClass *klass = w.space->dynamicShapes->klass;
    reindex = klass->reindexQuery;
    klass->reindexQuery = observe;
    cpSpaceStep(w.space, dt);
    CHECK(w.observed == 1 && klass->reindexQuery == reindex);
    for (int i = 0; i < w.count; i++)
        for (int j = i + 1; j < w.count; j++)
            inspect(i, j);
    stats.steps++;
}
static void outerStep(double dt, int passes) {
    for (w.substep = 0; w.substep < passes; w.substep++)
        step(dt / passes);
    w.frame++;
}
static void minimal(int hash) {
    start("two-disks", hash);
    add(body(0, 0, 0), disk(0, 0, 1));
    add(body(1.5, 0, 0), disk(0, 0, 1));
    outerStep(1. / 60, 1);
    finish();
}
/* Historical #53 fixture preserves cpBoxShapeNew vertex numbering. */
static void rotation(int hash, int overlap, int passes) {
    start("issue53-half-turn", hash);
    w.sample = (passes == 4 ? 2 : 0) + overlap;
    Hull square = {4, {{1, -1}, {1, 1}, {-1, 1}, {-1, -1}}, 0};
    add(body(32, 32, CP_PI / 4), square);
    Fixture *b = add(body(33.375, 33.375, CP_PI / 4), square);
    b->sensor = 1;
    cpShapeSetSensor(b->shape, cpTrue);
    if (inject == SPURIOUS) {
        cpBodySetPosition(b->body, cpv(33.5, 33.5));
        outerStep(1. / 60, 1);
        finish();
        return;
    }
    for (int i = 0; i < 4; i++) {
        if (i == 2) {
            if (!overlap)
                cpBodySetPosition(b->body, cpv(33.5, 33.5));
            cpBodySetAngle(b->body, CP_PI / 4 + CP_PI);
        }
        outerStep(1. / 60, passes);
    }
    finish();
}
static void coincident(int hash) {
    start("issue53-coincident", hash);
    add(body(0, 0, 0), box(1, 1, 0));
    add(body(0, 0, 0), box(1, 1, 0));
    outerStep(1. / 60, 1);
    finish();
}
static void endpoints(int hash) {
    const double ys[] = {120, 280, 120.001, 279.999, 119.999, 280.001};
    for (int i = 0; i < 6; i++)
        for (int rev = 0; rev < 2; rev++) {
            start("issue19", hash);
            w.sample = 2 * i + rev;
            cpBody *a = body(200, 200, CP_PI / 2), *b = body(400, ys[i], 0);
            add(rev ? b : a, line(80, 80));
            add(rev ? a : b, line(rev ? -80 : 80, 80));
            outerStep(.02, 1);
            finish();
        }
    /* Outside / exact tangent / inside, along a capsule's axis. */
    for (int i = -1; i <= 1; i++) {
        start("grazing", hash);
        w.sample = i + 1;
        add(body(0, 0, 0), line(1, .25));
        add(body(1.75 + i * .001, 0, 0), disk(0, 0, .5));
        outerStep(1. / 60, 1);
        finish();
    }
}
static void policies(int hash) {
    for (int k = 0; k < 6; k++) {
        start("policy", hash);
        w.sample = k;
        Fixture *a = add(body(0, 0, 0), disk(0, 0, 1)), *b = add(body(1.5, 0, 0), disk(0, 0, 1));
        if (k == 0)
            a->filter = b->filter = cpShapeFilterNew(7, 1, 1);
        if (k == 1)
            a->filter = cpShapeFilterNew(0, 1, 0);
        if (k == 2)
            b->filter = cpShapeFilterNew(0, 0, 1);
        if (k == 3) {
            w.block =
                cpSpaceAddConstraint(w.space, cpPinJointNew(a->body, b->body, cpvzero, cpvzero));
            cpConstraintSetCollideBodies(w.block, cpFalse);
        }
        if (k == 4) {
            a->sensor = 1;
            cpShapeSetSensor(a->shape, cpTrue);
        }
        if (k == 5)
            b->veto = 1;
        cpShapeSetFilter(a->shape, a->filter);
        cpShapeSetFilter(b->shape, b->filter);
        outerStep(1. / 60, 1);
        outerStep(1. / 60, 1);
        finish();
    }
}
static void moving(int hash) {
    start("crossing", hash);
    add(cpSpaceGetStaticBody(w.space), disk(0, 0, .5));
    cpBody *fast = body(-3, 0, 0);
    add(fast, disk(0, 0, .5));
    cpBodySetVelocity(fast, cpv(360, 0));
    outerStep(1. / 60, 1);
    /* x = -3 + 6t; distance <= 1 on [1/3,2/3], neither sample inside. */
    CHECK(fabs(cpBodyGetPosition(fast).x - 3) < eps && !w.pairs[0][1].pre);
    stats.crossings++;
    cpBodySetVelocity(fast, cpv(-150, 0));
    outerStep(1. / 60, 1);
    CHECK(fabs(cpBodyGetPosition(fast).x - .5) < eps);
    finish();
    start("wake", hash);
    cpSpaceSetSleepTimeThreshold(w.space, 10);
    cpBody *asleep = body(0, 0, 0);
    add(asleep, disk(0, 0, 1));
    cpBody *incoming = body(-3, 0, 0);
    add(incoming, disk(0, 0, 1));
    cpBodySleep(asleep);
    CHECK(cpBodyIsSleeping(asleep));
    cpBodySetVelocity(incoming, cpv(90, 0));
    outerStep(1. / 60, 1);
    CHECK(!cpBodyIsSleeping(asleep));
    outerStep(1. / 60, 1);
    finish();
    start("reinsert", hash);
    Fixture *f = add(cpSpaceGetStaticBody(w.space), disk(0, 0, 1));
    add(body(1.5, 0, 0), disk(0, 0, 1));
    outerStep(1. / 60, 1);
    cpSpaceRemoveShape(w.space, f->shape);
    f->active = 0;
    outerStep(1. / 60, 1);
    cpSpaceAddShape(w.space, f->shape);
    f->active = 1;
    outerStep(1. / 60, 1);
    CHECK(w.pairs[0][1].pre);
    finish();
}
static void mixed(int hash) {
    start("compound", hash);
    cpBody *floor = cpSpaceGetStaticBody(w.space);
    add(floor, line(8, .15));
    cpSpaceSetGravity(w.space, cpv(0, -5));
    for (int i = 0; i < 9; i++) {
        cpBody *b = body((i % 3 - 1) * 1.3, 1 + (i / 3) * 1.4, .11 * i);
        cpBodySetAngularVelocity(b, (i - 4) * .43);
        cpBodySetVelocity(b, cpv((i % 2 ? .5 : -.5), -.7));
        if (i % 3 == 0) {
            add(b, disk(0, 0, .65));
            add(b, disk(.48, 0, .35));
        }
        if (i % 3 == 1)
            add(b, line(.65, .25));
        if (i % 3 == 2)
            add(b, box(.6, .5, .05));
    }
    for (int t = 0; t < 240; t++) {
        if (t == 65 || t == 135)
            cpBodyApplyImpulseAtWorldPoint(w.bodies[4], cpv(t == 65 ? 4 : -6, 2),
                                           cpBodyGetPosition(w.bodies[4]));
        outerStep(1. / 120, 1);
    }
    finish();
}
static void grid(int hash) {
    /* Deliberate visiting order and rotations; new space for every sample. */
    Hull shapes[] = {disk(0, 0, .65), line(.75, .3), box(.65, .45, 0), box(.65, .45, .12)};
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            for (int k = 0; k < 36; k++) {
                start("grid", hash);
                w.sample = (i * 4 + j) * 36 + k;
                double phi = k * .73, r = .35 + .055 * k;
                add(body(0, 0, .37 + .12 * k), shapes[i]);
                add(body(r * cos(phi), r * sin(phi), -.13 * k), shapes[j]);
                outerStep(1. / 60, 1);
                finish();
            }
}
static void queries(int hash) {
    Hull shapes[] = {disk(0, 0, .5), line(.75, .25), box(.75, .5, .125)};
    const double extent[] = {.5, 1, .875};
    for (int k = 0; k < 3; k++)
        for (int i = 0; i < 4; i++) {
            start("queries", hash);
            cpBody *b = body(1, -2, .45 * i);
            Fixture *f = add(b, shapes[k]);
            Vec n = xy(cos(.45 * i), sin(.45 * i));
            Vec c = xy(1, -2);
            for (int m = 0; m < 2; m++) {
                double dist = m ? -.1 : .4;
                cpVect p = point(transform(xy(extent[k] + dist, 0), c, .45 * i));
                cpPointQueryInfo info;
                CHECK(cpSpacePointQueryNearest(w.space, p, 1, CP_SHAPE_FILTER_ALL, &info) ==
                      f->shape);
                CHECK(fabs(info.distance - dist) < tolerance &&
                      dot(vec(info.gradient), n) > 1 - tolerance);
                stats.queries++;
                double radius = m ? .125 : 0;
                cpSegmentQueryInfo hit;
                cpVect startPoint = point(transform(xy(2, 0), c, .45 * i));
                CHECK(cpSpaceSegmentQueryFirst(w.space, startPoint, point(c), radius,
                                               CP_SHAPE_FILTER_ALL, &hit) == f->shape);
                CHECK(fabs(hit.alpha - (2 - extent[k] - radius) / 2) < tolerance &&
                      dot(vec(hit.normal), n) > 1 - tolerance);
                stats.queries++;
            }
            finish();
        }
}
int main(int argc, char **argv) {
    if (argc == 2) {
        if (!strcmp(argv[1], "--minimal"))
            inject = NORMAL;
        else if (!strcmp(argv[1], "--drop-pair"))
            inject = DROP_PAIR;
        else if (!strcmp(argv[1], "--drop-contact"))
            inject = DROP_CONTACT;
        else if (!strcmp(argv[1], "--invalid-normal"))
            inject = INVALID_NORMAL;
        else if (!strcmp(argv[1], "--spurious-contact"))
            inject = SPURIOUS;
        else
            return 2;
        if (inject == SPURIOUS)
            rotation(0, 0, 1);
        else
            minimal(0);
        if (!inject)
            CHECK(stats.required == 1 && stats.overlaps == 1 && stats.pre == 1 && stats.post == 1);
        return stats.errors ? 1 : 0;
    }
    if (argc != 1)
        return 2;
    int errors = 0;
    puts("index,steps,pairs,candidates,required_aabb,overlaps,boundary,pre,post,blocked,sensors,"
         "veto,crossings,queries,cc,cs,cp,ss,sp,pp,missed_candidates,missed_contacts,spurious,errors");
    for (int hash = 0; hash < 2; hash++) {
        memset(&stats, 0, sizeof(stats));
        minimal(hash);
        endpoints(hash);
        policies(hash);
        coincident(hash);
        for (int passes = 1; passes <= 4; passes *= 4)
            for (int overlap = 0; overlap < 2; overlap++)
                rotation(hash, overlap, passes);
        moving(hash);
        queries(hash);
        grid(hash);
        mixed(hash);
        for (int i = 0; i < 3; i++)
            for (int j = i; j < 3; j++)
                CHECK(stats.kinds[i][j] > 0);
        CHECK(stats.blocked >= 8 && stats.veto == 2 && stats.sensors >= 32 && stats.boundary > 0 &&
              stats.crossings == 1 && stats.queries == 48);
        printf("%s,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",
               hash ? "hash" : "tree", stats.steps, stats.pairs, stats.candidates, stats.required,
               stats.overlaps, stats.boundary, stats.pre, stats.post, stats.blocked, stats.sensors,
               stats.veto, stats.crossings, stats.queries, stats.kinds[0][0], stats.kinds[0][1],
               stats.kinds[0][2], stats.kinds[1][1], stats.kinds[1][2], stats.kinds[2][2],
               stats.missedCandidates, stats.missedContacts, stats.spurious, stats.errors);
        errors += stats.errors;
    }
    return errors ? 1 : 0;
}
