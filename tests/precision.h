/* #43: optional double-precision diagnostics. Use the same factories, contact
 * callback, SAT and solver modes as the equal-duration tests. */
enum Scene { DRIFT, ROTOR, IMPACT, STACK, PIN };
typedef struct {
    enum Scene scene;
    double scale, origin, boost;
    int quantize;
} Trial;
static const Trial matrix[] = {
    {DRIFT, 1, 0, 0, 0},    {DRIFT, .01, 0, 0, 0},  {DRIFT, 100, 0, 0, 0},  {DRIFT, 1, 1e9, 0, 0},
    {DRIFT, 1, 1e9, 0, 1},  {ROTOR, 1, 0, 0, 0},    {ROTOR, .01, 0, 0, 0},  {ROTOR, 100, 0, 0, 0},
    {ROTOR, 1, 1e6, 0, 0},  {ROTOR, 1, 0, 1e3, 0},  {IMPACT, 1, 0, 0, 0},   {IMPACT, .01, 0, 0, 0},
    {IMPACT, 100, 0, 0, 0}, {IMPACT, 1, 1e9, 0, 0}, {IMPACT, 1, 0, 1e5, 0}, {IMPACT, 1, 0, 1e8, 0},
    {STACK, 1, 0, 0, 0},    {STACK, .01, 0, 0, 0},  {STACK, 100, 0, 0, 0},  {STACK, 1, 1e9, 0, 0},
    {PIN, 1, 0, 0, 0}};
static const char *sceneName[] = {"drift", "rotor", "impact", "stack", "pin"};
enum Metric {
    POSITION,
    VELOCITY,
    ENERGY,
    GAP,
    DEPTH,
    REST_SPEED,
    REST_SPIN,
    REST_DEPTH,
    REST_PIN,
    TRAVEL,
    NM
};
typedef struct {
    double value;
    int tick;
} Peak;
static void record(Peak *peaks, int m, double value, int tick) {
    if (!isfinite(value) || value < 0) {
        fprintf(stderr, "invalid metric %d tick %d\n", m, tick);
        exit(1);
    }
    if (!peaks[m].tick || value > peaks[m].value) {
        peaks[m].value = value;
        peaks[m].tick = tick;
    }
}
static void setupTrial(World *w, Trial c) {
    double s = c.scale, o = c.origin;
    init(w, s, c.scene >= STACK ? -10 : 0);
    if (c.scene == DRIFT) {
        cpBodySetVelocity(body(w, 1, 1, cpv(o, o)), cpv(.0024 * s, 0));
    } else if (c.scene == ROTOR) {
        /* Two free unit masses one radius either side of the moving COM. */
        cpBody *a = body(w, 1, 1, cpv(o - s, o)), *b = body(w, 1, 1, cpv(o + s, o));
        cpBodySetVelocity(a, cpv(c.boost, -.5 * s));
        cpBodySetVelocity(b, cpv(c.boost, .5 * s));
        w->joint[w->nj++] = cpSpaceAddConstraint(w->space, cpPinJointNew(a, b, cpvzero, cpvzero));
    } else if (c.scene == IMPACT) {
        impactBodies(w, s, 1, 1e6, c.boost + 2 * s, c.boost - 2 * s, 1);
        if (o)
            for (int i = 0; i < w->nb; i++)
                cpBodySetPosition(w->body[i], cpvadd(w->body[i]->p, cpv(o, o)));
    } else {
        floorShape(w, o);
        stackBodies(w, s, o, c.scene == PIN);
    }
}
static void trial(Trial c, int seconds) {
    const int hz = 240, window = 15 * hz;
    World world, *w = &world;
    setupTrial(w, c);
    w->steps = seconds * hz;
    Peak peaks[NM] = {0};
    double s = c.scale, o = c.origin, boost = c.boost, energy = 0;
    int packets = 0;
    for (int tick = 1; tick <= w->steps; tick++) {
        w->step = tick - 1;
        cpSpaceStep(w->space, qualityDt);
        if (c.quantize) {
            volatile float rounded = (float)w->body[0]->p.x;
            cpBodySetPosition(w->body[0], cpv(rounded, w->body[0]->p.y));
        }
        const cpContactSolverContext *ctx = cpContactSolverGet(w->space);
        if (ctx && ctx->usedLastStep)
            packets++;
        double t = (double)tick / hz;
        int rest = (tick - 1) % window >= window - 2 * hz;
        if (w->invalid || !isfinite(w->frictionExcess) || w->frictionExcess > 1e-6) {
            fprintf(stderr, "invalid contact: %s step %d\n", sceneName[c.scene], tick);
            exit(1);
        }
        for (int i = 0; i < w->nb; i++) {
            cpBody *b = w->body[i];
            if (!(isfinite(b->p.x) && isfinite(b->p.y) && isfinite(b->v.x) && isfinite(b->v.y) &&
                  isfinite(b->a) && isfinite(b->w))) {
                fprintf(stderr, "nonfinite %s tick %d body %d\n", sceneName[c.scene], tick, i);
                exit(1);
            }
            double x = (double)(((long double)b->p.x - o - (long double)boost * tick / hz) / s);
            double y = (b->p.y - o) / s, vx = (b->v.x - boost) / s, vy = b->v.y / s;
            if (c.scene == DRIFT) {
                double d = hypot(x - .0024 * t, y);
                record(peaks, POSITION, d, tick);
                record(peaks, TRAVEL, d / (.0024 * t), tick);
                record(peaks, VELOCITY, hypot(vx - .0024, vy), tick);
            } else if (c.scene == ROTOR) {
                double sign = i ? 1 : -1, ex = sign * cos(.5 * t), ey = sign * sin(.5 * t);
                record(peaks, POSITION, hypot(x - ex, y - ey), tick);
                record(peaks, VELOCITY, hypot(vx + .5 * ey, vy - .5 * ex), tick);
            } else if (c.scene == IMPACT) {
                /* Elastic 1:10^6 pair. Position is continuous at exact t=.25.
                 * Avoid comparing velocities during the discrete impact window. */
                double start = i % 2 ? 1 : -1, u = -2 * start,
                       v = u + (i % 2 ? 8 : -8e6) / 1000001.;
                double expected = start + u * fmin(t, .25) + v * fmax(0, t - .25);
                record(peaks, POSITION, hypot(x - expected, y - 3 * (i / 2)), tick);
                if (tick < 60 || tick > 61)
                    record(peaks, VELOCITY, hypot(vx - (tick < 60 ? u : v), vy), tick);
            } else if (rest) {
                record(peaks, POSITION, fabs(y - (.5 + (i / 2) * (c.scene == PIN ? 1.02 : 1.0))),
                       tick);
                record(peaks, REST_SPEED, hypot(vx, vy), tick);
                record(peaks, REST_SPIN, fabs(b->w), tick);
            }
        }
        if (c.scene == ROTOR || c.scene == IMPACT) {
            /* In the COM frame the reduced mass cancels in K/K0. */
            double initial = c.scene == ROTOR ? 1 : 16;
            energy = 0;
            for (int i = 0; i < w->nb; i += 2) {
                cpVect dv = cpvsub(w->body[i]->v, w->body[i + 1]->v);
                double ratio = cpvlengthsq(dv) / (s * s * initial);
                record(peaks, ENERGY, fabs(ratio - 1), tick);
                energy += ratio / (w->nb / 2);
            }
        }
        for (int i = 0; i < w->nj; i++) {
            cpConstraint *j = w->joint[i];
            double d = fabs(cpvdist(j->a->p, j->b->p) - cpPinJointGetDist(j)) / s;
            record(peaks, GAP, d, tick);
            if (rest && c.scene == PIN)
                record(peaks, REST_PIN, d, tick);
        }
        if (c.scene >= IMPACT) {
            double depth = overlap(w);
            record(peaks, DEPTH, depth, tick);
            if (rest && c.scene >= STACK)
                record(peaks, REST_DEPTH, depth, tick);
        }
        if (tick % window == 0) {
            printf("%d,%s,%.17g,%.17g,%.17g,%d,%d,%ld,%d,%.17g", qualityMode, sceneName[c.scene], s,
                   o, boost, c.quantize, tick, w->contacts, packets, energy);
            for (int m = 0; m < NM; m++)
                printf(",%.17g,%d", peaks[m].value, peaks[m].tick);
            puts("");
            memset(peaks, 0, sizeof(peaks));
        }
    }
    destroy(w);
}
static int precision(int seconds) {
    qualityIterations = 10;
    qualityDt = 1. / 240;
    tailSteps = 480;
    int modes = cpContactSolverIsAvailable(TEST_CONTACT_SOLVER) ? 3 : 1;
    printf("precision-v1,240,10,%d,%d\n", seconds, modes);
    for (qualityMode = 0; qualityMode < modes; qualityMode++)
        for (size_t i = 0; i < sizeof(matrix) / sizeof(matrix[0]); i++)
            trial(matrix[i], seconds);
    return ferror(stdout) ? 1 : 0;
}
