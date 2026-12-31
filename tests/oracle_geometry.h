/* Independent 2D reference for convex cores dilated by a disk. No engine geometry. */
#ifndef ORACLE_GEOMETRY_H
#define ORACLE_GEOMETRY_H
#include <math.h>

typedef struct {
    double x, y;
} Vec;
typedef struct {
    int n;
    Vec v[4];
    double r;
} Hull;
static Vec xy(double x, double y) {
    Vec v = {x, y};
    return v;
}
static Vec sub(Vec a, Vec b) { return xy(a.x - b.x, a.y - b.y); }
static Vec neg(Vec a) { return xy(-a.x, -a.y); }
static double dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y; }
static Vec unit(Vec a) {
    double d = sqrt(dot(a, a));
    return xy(a.x / d, a.y / d);
}
static Vec transform(Vec v, Vec p, double angle) {
    double c = cos(angle), s = sin(angle);
    return xy(p.x + c * v.x - s * v.y, p.y + s * v.x + c * v.y);
}
static double support(const Hull *h, Vec u) {
    double best = dot(h->v[0], u);
    for (int i = 1; i < h->n; i++)
        best = fmax(best, dot(h->v[i], u));
    return best + h->r;
}
/* Positive iff these projections are disjoint with A to the left of B. */
static double gap(const Hull *a, const Hull *b, Vec u) {
    return -support(b, neg(u)) - support(a, u);
}
static void axis(const Hull *a, const Hull *b, Vec d, double *best) {
    if (dot(d, d) == 0)
        return;
    Vec u = unit(d);
    *best = fmax(*best, fmax(gap(a, b, u), gap(a, b, neg(u))));
}
/* The closest features of disjoint cores are vertex-vertex or vertex-edge
 * (including parallel edges). For intersecting cores test the edge normals.
 * Disk dilation shifts every unit-axis interval by the same radius. */
static double separation(const Hull *a, const Hull *b) {
    double best = -INFINITY;
    axis(a, b, xy(1, 0), &best);
    axis(a, b, xy(0, 1), &best);
    for (int k = 0; k < 2; k++) {
        const Hull *h = k ? b : a;
        for (int i = 0; i < h->n; i++) {
            Vec e = sub(h->v[(i + 1) % h->n], h->v[i]);
            axis(a, b, xy(-e.y, e.x), &best);
        }
    }
    for (int i = 0; i < a->n; i++)
        for (int j = 0; j < b->n; j++)
            axis(a, b, sub(b->v[j], a->v[i]), &best);
    return best;
}
#endif
