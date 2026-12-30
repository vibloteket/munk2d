#pragma once
#include "../execution58/space.h"

// Signed distance to a disk or convex polygon in translated world axes.
static double distance59(const Hull *h, Vec q) {
    if (!h->n) return hypot(q.x, q.y) - h->radius;
    double best = INFINITY;
    int inside = 1;
    for (int i = 0; i < h->n; ++i) {
        Vec r = sub2(q, h->v[i]);
        Vec e = sub2(h->v[(i+1)%h->n], h->v[i]);
        if (dot2(r, h->normal[i]) > 0) inside = 0;
        double t = fmax(0, fmin(1, dot2(r,e)/dot2(e,e)));
        Vec d = sub2(r, scale2(e,t));
        best = fmin(best, hypot(d.x,d.y));
    }
    return (inside && h->n>2 ? -best : best) - h->bevel;
}

typedef struct { Id shape; double distance; } PointHit59;
// Unlocked, explicit children only. Return total matches even for short buffers.
static int points59(const Space *s, Vec point, double limit, Filter filter,
                    int sensors, PointHit59 *out, int capacity) {
    if (!s || s->w.locked || !saneVec(point) || isnan(limit) || capacity < 0 ||
        (capacity && !out)) return -1;
    int count = 0;
    for (int i = 1; i <= s->count; ++i) {
        const Child *c = &s->child[i];
        if ((!sensors && c->sensor) || !allowed54(filter,c->filter)) continue;
        const Pose *p = &s->w.pose[s->w.index[c->owner]];
        Vec arm = add2(scale2(p->u,c->local.x), scale2(perp(p->u),c->local.y));
        Hull h;
        orient(&h, &s->w.shape[i], p->u);
        double d = distance59(&h, sub2(sub2(point,p->p),arm));
        if (d > limit) continue;
        if (count < capacity) out[count] = (PointHit59){id54(s,1,c->slot),d};
        ++count;
    }
    return count;
}
