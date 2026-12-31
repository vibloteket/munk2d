/* Optional C1 square-only adapter. Compile against the pinned core.h. */
#include "core.h"
/* Keep the reference independent of the experimental core's Vec type. */
#define Vec OracleVec
#define axis oracleAxis
#include "oracle_geometry.h"
#undef Vec
#undef axis
#include <stdio.h>
#include <assert.h>

static Hull poses[3];
static int seen[3][3], roles, overlaps, predictive;
static void snapshot(World *w) {
    const Hull box = {4, {{-1,-1},{1,-1},{1,1},{-1,1}}, 0};
    for (int i = 0; i < 3; i++) {
        Pose p = w->pose[i + 1];
        poses[i] = box;
        for (int k = 0; k < 4; k++)
            poses[i].v[k] = transform(box.v[k], xy(p.p.x, p.p.y), p.angle);
    }
}
static int contact(void *data, Id a, Id b, const Manifold *m, double *mu) {
    (void)mu;
    int i = locate(data, a) - 1, j = locate(data, b) - 1;
    assert(i >= 0 && i < j && j < 3);
    assert(++seen[i][j] == 1);
    double d = separation(poses+i, poses+j);
    assert(m->count >= 1 && m->count <= 2);
    OracleVec n = xy(m->n.x, m->n.y);
    assert(fabs(dot(n,n)-1) < 1e-8 && fabs(gap(poses+i,poses+j,n)-d) < 1e-8);
    double deepest = INFINITY;
    for (int k = 0; k < m->count; k++) {
        assert(isfinite(m->point[k].x) && isfinite(m->point[k].y) && isfinite(m->gap[k]));
        deepest = fmin(deepest, m->gap[k]);
    }
    assert(fabs(deepest-d) < 1e-8);
    if (d > 1e-8) {
        assert(d <= .03 + 1e-8 && deepest > 0);
        predictive++;
    }
    /* Observe delivery; do not solve (C1 policy callback veto). */
    return 0;
}
int main(void) {
    for (int axis = 0; axis < 2; axis++)
        for (int k = 0; k < 5; k++) {
            static const double offset[] = {1.5, 1.99, 2.01, 2.04, 5};
            World *w = createWorld(2, 0, 0, 0, 0);
            assert(w);
            assert(insertBody(w, (Vec){0,0}, 0, (Motion){0}));
            assert(insertBody(w, (Vec){axis?0:offset[k],axis?offset[k]:0}, 0, (Motion){0}));
            assert(insertBody(w, (Vec){10,10}, .2, (Motion){0}));
            w->decide = contact;
            w->user = w;
            memset(seen,0,sizeof seen);
            snapshot(w); /* C1 discovers before integration; each step is sampled. */
            assert(advance(w, 1./60, 10));
            for (int i = 0; i < 3; i++)
                for (int j = i + 1; j < 3; j++) {
                    double d = separation(poses+i, poses+j);
                    if (d < -1e-8) { assert(seen[i][j]); overlaps++; }
                    if (d > .03 + 1e-8) assert(!seen[i][j]);
                }
            roles++;
            free(w);
        }
    assert(roles==10 && overlaps==4 && predictive==2);
    printf("C1: %d steps, %d strict overlaps, %d permitted predictive manifolds\n", roles,overlaps,predictive);
}
