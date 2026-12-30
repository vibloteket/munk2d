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

enum QueryKind59 { BOX59, CAST59, OVERLAP59 };
typedef struct {
    enum QueryKind59 kind;
    Vec a, b; // box min/max, cast start/end, or overlap center (a)
    double radius, angle;
    Shape geometry;
    Filter filter;
    int sensors;
    Id exclude;
} Query59;
typedef struct { Id shape; double fraction; Vec normal, point; } Hit59;

// Cast against the union of the core, offset edges and vertex disks.
// A start inside has no unique entry face: return zero normal and the start.
static int cast59(const Hull *h, Vec start, Vec delta, double radius, Hit59 *hit) {
    if (distance59(h,start)<=radius) return 1;
    double speed=hypot(delta.x,delta.y);
    if (!speed) return 0;
    Vec u={delta.x/speed,delta.y/speed};
    double r=radius+margin59(h), best=INFINITY;
    for (int i=0;i<h->n;i++) {
        Vec n=h->normal[i], p=sub2(start,h->v[i]);
        double vn=dot2(u,n);
        if (vn>=0) continue;
        double t=(r-dot2(p,n))/vn;
        if (!(t>=0 && t<=speed && t<best)) continue;
        Vec edge=sub2(h->v[(i+1)%h->n],h->v[i]);
        double along=dot2(add2(p,scale2(u,t)),edge);
        if (along<0 || along>dot2(edge,edge)) continue;
        best=t; hit->normal=n;
    }
    for (int i=0;i<(h->n?h->n:1);i++) {
        Vec p=sub2(vertex59(h,i),start);
        double lateral=cross(u,p);
        if (fabs(lateral)>r) continue;
        double depth=sqrt((r-fabs(lateral))*(r+fabs(lateral)));
        double t=dot2(u,p)-depth;
        if (!(t>=0 && t<=speed && t<best)) continue;
        best=t;
        hit->normal=r ? add2(scale2(u,-depth/r),scale2(perp(u),-lateral/r)) : scale2(u,-1);
    }
    if (!isfinite(best)) return 0;
    hit->fraction=best/speed;
    return 1;
}

static int box59(const Hull *h, Vec center, Vec lo, Vec hi) {
    Vec min=vertex59(h,0), max=min;
    for (int i=1;i<h->n;i++) {
        min.x=fmin(min.x,h->v[i].x); min.y=fmin(min.y,h->v[i].y);
        max.x=fmax(max.x,h->v[i].x); max.y=fmax(max.y,h->v[i].y);
    }
    double r=margin59(h);
    return center.x+min.x-r<=hi.x && center.y+min.y-r<=hi.y &&
           center.x+max.x+r>=lo.x && center.y+max.y+r>=lo.y;
}

// Returns total hits. Short cast buffers keep nearest hits in entry order.
// Cast normals point out of the target; overlap normals point from probe to target.
static int query59(const Space *s, Query59 q, Hit59 *out, int capacity) {
    if (!s || s->w.locked || capacity<0 || (capacity && !out) || !saneVec(q.a)) return -1;
    Hull probe;
    Vec delta={0};
    switch(q.kind) {
    case BOX59:
        if (!saneVec(q.b) || q.a.x>q.b.x || q.a.y>q.b.y) return -1;
        break;
    case CAST59:
        delta=sub2(q.b,q.a);
        if (!isfinite(hypot(delta.x,delta.y)) || !(q.radius>=0 && isfinite(q.radius))) return -1;
        break;
    case OVERLAP59: {
        Spec54 spec={.geometry=q.geometry};
        if (!validate54(&spec) || !isfinite(q.angle)) return -1;
        orient(&probe,&spec.geometry,(Vec){cos(q.angle),sin(q.angle)});
        break;
    }
    default: return -1;
    }
    int count=0;
    for (int i=1;i<=s->count;i++) {
        const Child *c=&s->child[i];
        Hit59 hit={.shape=id54(s,1,c->slot)};
        if (hit.shape==q.exclude || (!q.sensors && c->sensor) || !allowed54(q.filter,c->filter)) continue;
        const Pose *p=&s->w.pose[s->w.index[c->owner]];
        Vec arm=add2(scale2(p->u,c->local.x),scale2(perp(p->u),c->local.y));
        Vec center=add2(p->p,arm);
        Hull h;
        orient(&h,&s->w.shape[i],p->u);
        if (q.kind==BOX59) {
            if (!box59(&h,center,q.a,q.b)) continue;
        } else if (q.kind==CAST59) {
            if (!cast59(&h,sub2(q.a,center),delta,q.radius,&hit)) continue;
            hit.point=sub2(add2(q.a,scale2(delta,hit.fraction)),scale2(hit.normal,q.radius));
        } else {
            unsigned code=0;
            Manifold m={0};
            if (!search13(&code,&probe,&h,sub2(center,q.a),0,&m)) continue;
            hit.normal=m.n; hit.point=add2(q.a,m.point[0]);
        }
        int j=count<capacity?count:capacity;
        while (j && hit.fraction<out[j-1].fraction) {
            if (j<capacity) out[j]=out[j-1];
            --j;
        }
        if (j<capacity) out[j]=hit;
        count++;
    }
    return count;
}
