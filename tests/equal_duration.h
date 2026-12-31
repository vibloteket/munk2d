/* Optional diagnostics for test_contact_solver_quality.c. No engine queries,
 * contact data or broad phase are used to reconstruct fixture geometry. */
static int substeps; /* zero retains the original regression test */
static int tailSteps = 240;
static struct {
    int boxes, packetSteps;
    double floorY, overlap, settled, joint, spin;
} probe;

/* Separating-axis penetration of two unit squares. In each square's local
 * basis the other's two projected half extents are equal. */
static double squareDepth(cpVect d, cpVect a, cpVect b)
{
    double radius = 0.5 * (1 + fabs(cpvdot(a, b)) + fabs(cpvcross(a, b)));
    double alongA = max(fabs(cpvdot(a, d)), fabs(cpvcross(a, d)));
    double alongB = max(fabs(cpvdot(b, d)), fabs(cpvcross(b, d)));
    return max(0, radius - max(alongA, alongB));
}

static double overlap(const World *w)
{
    cpVect axis[MAX];
    double depth = 0;
    for (int i = 0; i < w->nb; i++) {
        const cpBody *b = w->body[i];
        if (probe.boxes) {
            axis[i] = cpvforangle(b->a);
            double half = 0.5 * (fabs(axis[i].x) + fabs(axis[i].y));
            /* These fixtures have a horizontal floor spanning +/-100 sides. */
            depth = max(depth, half - (b->p.y - probe.floorY) / w->scale);
        }
        for (int j = 0; j < i; j++) {
            cpVect d = cpvmult(cpvsub(b->p, w->body[j]->p), 1 / w->scale);
            if (fabs(d.x) > 2 || fabs(d.y) > 2) continue;
            double p = probe.boxes ? squareDepth(d, axis[i], axis[j]) : 1 - cpvlength(d);
            depth = max(depth, p);
        }
    }
    return depth;
}

static void observe(World *w)
{
    const cpContactSolverContext *ctx = cpContactSolverGet(w->space);
    if (ctx && ctx->usedLastStep) probe.packetSteps++;
    double p = overlap(w);
    probe.overlap = max(probe.overlap, p);
    if (w->step >= w->steps - tailSteps) {
        probe.settled = max(probe.settled, p);
        for (int i = 0; i < w->nb; ++i)
            probe.spin = max(probe.spin, fabs(w->body[i]->w));
    }
    /* Both local anchors in the pin-stack fixture are at body centers. */
    for (int i = 0; i < w->nj; ++i) {
        cpConstraint *j = w->joint[i];
        double length = cpvdist(cpConstraintGetBodyA(j)->p, cpConstraintGetBodyB(j)->p);
        probe.joint = max(probe.joint, fabs(length - cpPinJointGetDist(j)) / w->scale);
    }
    /* Cumulative maxima sampled every substep; aligned half-second checkpoints. */
    int tick = w->step + 1;
    if (tick % (30 * substeps) == 0)
        printf("checkpoint,%d,%d,%d,%d,%d,%.17g,%.17g,%.17g\n", qualityMode, substeps,
               qualityIterations, qualityIndex, tick / substeps, probe.overlap, probe.joint, w->maxPen);
}

static void report(const World *w, const char *name, double position, double velocity,
                   double energy, double momentum)
{
    printf("probe,%d,%d,%d,%d,%s,%.17g,%d,%ld,%d,%d,%.17g,%.17g,%.17g,%.17g,"
           "%.17g,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g\n",
           qualityMode, substeps, qualityIterations, qualityIndex++, name, w->scale,
           w->steps, w->contacts, probe.packetSteps, w->invalid, probe.overlap, probe.settled,
           w->maxPen, w->tailPen, w->tailSpeed, probe.spin, probe.joint, w->jointError,
           w->frictionExcess, position, velocity, energy, momentum);
}
