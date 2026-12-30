/* Convex CCW local vertices about the centroid. A disk has no vertices. */
#define MAXV 8
typedef struct {
    int n;
    Vec v[MAXV];
    double radius, im, ii, mu, bevel;
} Shape;
typedef struct {
    int n;
    Vec v[MAXV], normal[MAXV];
    double radius, bevel;
} Hull;
static inline double cross(Vec u, Vec v) { return u.x * v.y - u.y * v.x; }
static inline Vec unit(Vec v) { return scale2(v, 1 / sqrt(dot2(v, v))); }
static inline Shape disk(double r, double mass, double mu) {
    return (Shape){.radius = r, .im = 1 / mass, .ii = 2 / (mass * r * r), .mu = mu};
}
static inline Shape polygon(const Vec *v, int n, double mass, double mu) {
    Shape s = {0};
    if (n < 3 || n > MAXV || !v)
        return s;
    Vec moment = {0};
    double area = 0, inertia = 0;
    for (int i = 0; i < n; i++) {
        Vec a = v[i], b = v[(i + 1) % n];
        double z = cross(a, b);
        for (int j = 0; j < n; j++)
            if (j != i && j != (i + 1) % n && !(cross(sub2(b, a), sub2(v[j], a)) > 0))
                return (Shape){0};
        area += z;
        moment = add2(moment, scale2(add2(a, b), z));
        inertia += z * (dot2(a, a) + dot2(a, b) + dot2(b, b));
        s.radius = fmax(s.radius, hypot(a.x, a.y));
        s.v[i] = a;
    }
    if (!(area > 0 && hypot(moment.x, moment.y) <= 1e-10 * area * s.radius))
        return (Shape){0};
    s.n = n;
    s.im = 1 / mass;
    s.ii = 6 * area / (mass * inertia);
    s.mu = mu;
    return s;
}
static inline Shape rectShape(double x, double y, double mass, double mu) {
    Vec v[] = {{-x, -y}, {x, -y}, {x, y}, {-x, y}};
    return x > 0 && y > 0 ? polygon(v, 4, mass, mu) : (Shape){0};
}
static inline void orient(Hull *h, const Shape *s, Vec u) {
    h->n = s->n;
    h->radius = s->radius;
    h->bevel = s->bevel;
    for (int i = 0; i < s->n; i++)
        h->v[i] = add2(scale2(u, s->v[i].x), scale2(perp(u), s->v[i].y));
    for (int i = 0; i < s->n; i++)
        h->normal[i] = unit(perp(sub2(h->v[i], h->v[(i + 1) % s->n])));
}
static inline int singlePoint(Manifold *m, Vec n, Vec onB, double g, double skin, int face) {
    if (g > skin)
        return 0;
    m->count = 1;
    m->n = n;
    m->face = face;
    m->gap[0] = g;
    m->point[0] = sub2(onB, scale2(n, .5 * g));
    return 1;
}
static inline int roundPair(const Hull *a, const Hull *b, Vec d, double skin, Manifold *m) {
    if (!a->n && !b->n) {
        double len = hypot(d.x, d.y);
        Vec n = len ? scale2(d, 1 / len) : (Vec){1, 0};
        return singlePoint(m, n, sub2(d, scale2(n, b->radius)), len - a->radius - b->radius, skin, 128);
    }
    int flip = !a->n;
    const Hull *h = flip ? b : a;
    Vec c = flip ? scale2(d, -1) : d;
    double r = flip ? a->radius : b->radius, best = -INFINITY, dist = INFINITY;
    Vec n = {0}, diff = {0};
    int face = 0, feature = 0;
    for (int i = 0; i < h->n; i++) {
        Vec v = h->v[i], e = sub2(h->v[(i + 1) % h->n], v), w = sub2(c, v);
        double gap = dot2(w, h->normal[i]);
        if (gap > best) {
            best = gap;
            n = h->normal[i];
            face = i;
        }
        double t = dot2(e, w) / dot2(e, e);
        Vec z = sub2(w, scale2(e, fmin(1, fmax(0, t))));
        double l = dot2(z, z);
        if (l < dist) {
            dist = l;
            diff = z;
            feature = t <= 0 ? 8 + i : t >= 1 ? 8 + (i + 1) % h->n : i;
        }
    }
    if (best > 0 && dist > 0) {
        n = feature < 8 ? h->normal[feature] : unit(diff);
        best = sqrt(dist);
        face = feature;
    }
    if (!singlePoint(m, n, sub2(c, scale2(n, r)), best - r, skin, 80 + 16 * flip + face))
        return 0;
    if (flip) {
        m->point[0] = add2(d, m->point[0]);
        m->n = scale2(n, -1);
    }
    return 1;
}
#include "projection.h"
#if PROBE
static __attribute__((noinline)) int baseline(const Hull *a, const Hull *b, Vec d, double skin, Manifold *m) {
    if (!a->n || !b->n)
        return roundPair(a, b, d, skin, m);
    double best = -INFINITY;
    int flip = 0, k = 0;
    for (int f = 0; f < 2; f++) {
        const Hull *r = f ? b : a, *s = f ? a : b;
        Vec delta = f ? scale2(d, -1) : d;
        for (int i = 0; i < r->n; i++) {
            Vec n = r->normal[i];
            double lo = INFINITY;
            for (int j = 0; j < s->n; j++)
                lo = fmin(lo, dot2(n, s->v[j]));
            double gap = lo + dot2(n, sub2(delta, r->v[i]));
            if (gap > skin)
                return 0;
            if (gap > best) {
                best = gap;
                flip = f;
                k = i;
            }
        }
    }
    const Hull *r = flip ? b : a, *s = flip ? a : b;
    Vec delta = flip ? scale2(d, -1) : d;
    Vec n = r->normal[k], t = perp(n), v = r->v[k];
    double span = dot2(t, sub2(r->v[(k + 1) % r->n], v));
    int j = 0;
    for (int i = 1; i < s->n; i++)
        if (dot2(n, s->normal[i]) < dot2(n, s->normal[j]))
            j = i;
    Vec start = add2(delta, s->v[(j + 1) % s->n]), edge = sub2(s->v[j], s->v[(j + 1) % s->n]);
    double x = dot2(t, sub2(start, v)), len = dot2(t, edge);
    double lo = 0, hi = 1;
    if (len < 0) {
        start = add2(start, edge);
        edge = scale2(edge, -1);
        x += len;
        len = -len;
    }
    if (len) {
        lo = fmax(0, -x / len);
        hi = fmin(1, (span - x) / len);
    } else if (x < 0 || x > span)
        return 0;
    if (lo > hi)
        return 0;
    m->count = 0;
    m->face = flip ? 8 * j + k : 8 * k + j;
    m->n = flip ? scale2(n, -1) : n;
    for (int l = 0; l < 2; l++) {
        Vec z = add2(start, scale2(edge, (l ^ flip) ? hi : lo));
        double g = dot2(n, sub2(z, v));
        if (g <= skin && (!l || hi > lo)) {
            int i = m->count++;
            m->gap[i] = g;
            Vec p = sub2(z, scale2(n, .5 * g));
            m->point[i] = flip ? add2(p, d) : p;
        }
    }
    return m->count;
}

static inline int candidate(const Hull *a, const Hull *b, Vec d, double skin, Manifold *m) {
    if (!a->n || !b->n)
        return roundPair(a, b, d, skin, m);
    double best = -INFINITY;
    int flip = 0, k = 0;
    for (int f = 0; f < 2; f++) {
        const Hull *r = f ? b : a, *s = f ? a : b;
        Vec delta = f ? scale2(d, -1) : d;
        for (int i = 0; i < r->n; i++) {
            Vec n = r->normal[i];
            double lo = project(n, s);
            double gap = lo + dot2(n, sub2(delta, r->v[i]));
            if (gap > skin)
                return 0;
            if (gap > best) {
                best = gap;
                flip = f;
                k = i;
            }
        }
    }
    const Hull *r = flip ? b : a, *s = flip ? a : b;
    Vec delta = flip ? scale2(d, -1) : d;
    Vec n = r->normal[k], t = perp(n), v = r->v[k];
    double span = dot2(t, sub2(r->v[(k + 1) % r->n], v));
    int j = 0;
    for (int i = 1; i < s->n; i++)
        if (dot2(n, s->normal[i]) < dot2(n, s->normal[j]))
            j = i;
    Vec start = add2(delta, s->v[(j + 1) % s->n]), edge = sub2(s->v[j], s->v[(j + 1) % s->n]);
    double x = dot2(t, sub2(start, v)), len = dot2(t, edge);
    double lo = 0, hi = 1;
    if (len < 0) {
        start = add2(start, edge);
        edge = scale2(edge, -1);
        x += len;
        len = -len;
    }
    if (len) {
        lo = fmax(0, -x / len);
        hi = fmin(1, (span - x) / len);
    } else if (x < 0 || x > span)
        return 0;
    if (lo > hi)
        return 0;
    m->count = 0;
    m->face = flip ? 8 * j + k : 8 * k + j;
    m->n = flip ? scale2(n, -1) : n;
    for (int l = 0; l < 2; l++) {
        Vec z = add2(start, scale2(edge, (l ^ flip) ? hi : lo));
        double g = dot2(n, sub2(z, v));
        if (g <= skin && (!l || hi > lo)) {
            int i = m->count++;
            m->gap[i] = g;
            Vec p = sub2(z, scale2(n, .5 * g));
            m->point[i] = flip ? add2(p, d) : p;
        }
    }
    return m->count;
}

#include "dual.h"
#endif
/* C21-private polygon helpers; only the timing build strips the observer. */
#include <float.h>

_Static_assert(sizeof(double)==8 && DBL_MANT_DIG==53 && FLT_EVAL_METHOD==0,"binary64");
#define FIELDS21(X) X(queries) X(hits) X(points) X(writes) X(evict) X(tests) X(pass) X(testDots) \
  X(savedAxes) X(savedDots) X(axes) X(vertex) X(scores) X(clipDots) X(clips) X(divs) X(low) X(high) \
  X(full) X(guards) X(tries) X(domainFail) X(separated) X(boundFail) X(edgeFail) X(cert) X(flip) \
  X(second) X(proofAxes) X(proofVertex) X(dots) X(clears)
#if PROBE
#define FIELD21(x) uint64_t x;
static struct { FIELDS21(FIELD21) } work21;
#undef FIELD21
static FILE *trace21;
#define ADD21(x,n) ((void)(work21.x+=(n)))
#else
#define ADD21(x,n) ((void)0)
#endif
#ifdef FIXTURE21
static int fault21;
#define FAULT21(n) (fault21==(n))
#else
#define FAULT21(n) 0
#endif
static inline int bounded21(Vec v){return fabs(v.x)<=0x1p20 && fabs(v.y)<=0x1p20;}
static inline int domain21(const Hull *h){
    if(h->n<3 || h->n>8)return 0;
    for(int i=0;i<h->n;i++) if(!bounded21(h->v[i]) || !bounded21(h->normal[i])) return 0;
    return 1;
}
static inline unsigned previous21(uint64_t old,uint64_t key){
    return FAULT21(3) || (old&~UINT64_C(255))==key-(UINT64_C(1)<<32) ? old&255u : 0;
}
static inline double projection21(Vec n,const Hull *s){
#if PROBE
    uint64_t retries=slow;
#endif
    double value=project(n,s);
    ADD21(axes,1);ADD21(vertex,s->n*(1+slow-retries));
    return value;
}
static inline int incident21(Vec n,const Hull *s){
    ADD21(scores,s->n);
    int j=0;
    double best=dot2(n,s->normal[0]);
    for(int l=1;l<s->n;l++){
        double score=dot2(n,s->normal[l]);
        if(score<best){best=score;j=l;}
    }
    return j;
}
static inline void clamps21(int fast,double x,double len,double span,double *lo,double *hi){
    if(fast && x>=0x1p-500 && len<=0x1p500){*lo=0;ADD21(low,1);}
    else {*lo=fmax(0,-x/len);ADD21(divs,1);}
    double rest=span-x;
    if(fast && (rest>=len || FAULT21(2))){*hi=1;ADD21(high,1);}
    else {*hi=fmin(1,rest/len);ADD21(divs,1);}
}
static inline int prove21(const Hull *a,const Hull *b,Vec d,double skin,int f,int k,int j){
    const Hull *r=f?b:a,*s=f?a:b;
    int chosen=k+(f?a->n:0);
    Vec n=r->normal[k];
    double best=projection21(n,s)+dot2(n,sub2(f?scale2(d,-1):d,r->v[k]));
    if(!(best<=skin)){ADD21(separated,1);return 0;}
    for(int side=0;side<2;side++){
        const Hull *p=side?b:a,*q=side?a:b;
        Vec delta=side?scale2(d,-1):d;
        int first=side==f?j:k;
        Vec v=q->v[first],next=q->v[first+1==q->n?0:first+1];
        for(int l=0;l<p->n;l++){
            int index=l+(side?a->n:0);
            if(index==chosen)continue;
            ADD21(axes,1);ADD21(vertex,1);
            Vec normal=p->normal[l];
            double offset=dot2(normal,sub2(delta,p->v[l]));
            int tie=index>chosen || FAULT21(1);
            double upper=dot2(normal,v)+offset;
            if(upper<best || (tie && upper==best))continue;
            ADD21(second,1);ADD21(vertex,1);
            upper=dot2(normal,next)+offset;
            if(!(upper<best || (tie && upper==best))){ADD21(boundFail,1);return 0;}
        }
    }
    if(incident21(n,s)!=j && !FAULT21(4)){ADD21(edgeFail,1);return 0;}
    ADD21(cert,1);ADD21(flip,f);
    return 1;
}
static inline int clip21(unsigned *code,const Hull *r,const Hull *s,Vec d,double skin,Manifold *m,int flip,int k,int j,int fast){
    ADD21(clips,1);ADD21(clipDots,3);
    Vec delta = flip ? scale2(d, -1) : d;
    Vec n = r->normal[k], t = perp(n), v = r->v[k];
    double span = dot2(t, sub2(r->v[(k + 1) % r->n], v));
    Vec start = add2(delta, s->v[(j + 1) % s->n]), edge = sub2(s->v[j], s->v[(j + 1) % s->n]);
    double x = dot2(t, sub2(start, v)), len = dot2(t, edge);
    double lo = 0, hi = 1;
    if (len < 0) {
        start = add2(start, edge);
        edge = scale2(edge, -1);
        x += len;
        len = -len;
    }
    if (len) {
        clamps21(fast,x,len,span,&lo,&hi);
    } else if (x < 0 || x > span)
        return 0;
    if (lo > hi)
        return 0;
    m->count = 0;
    m->face = flip ? 8 * j + k : 8 * k + j;
    m->n = flip ? scale2(n, -1) : n;
    ADD21(clipDots,2);
    for (int l = 0; l < 2; l++) {
        Vec z = add2(start, scale2(edge, (l ^ flip) ? hi : lo));
        double g = dot2(n, sub2(z, v));
        if (g <= skin && (!l || hi > lo)) {
            int i = m->count++;
            m->gap[i] = g;
            Vec p = sub2(z, scale2(n, .5 * g));
            m->point[i] = flip ? add2(p, d) : p;
        }
    }
    if(m->count)*code=128+64*flip+8*k+j;
    return m->count;
}


#include "rounded.h"
static inline int search13(unsigned *face, const Hull *a, const Hull *b, Vec d, double skin, Manifold *m) {
    if (special59(a) || special59(b)) return contact59(a,b,d,skin,m);
    if (!a->n || !b->n)
        return roundPair(a, b, d, skin, m);
    double best = -INFINITY;
    int flip = 0, k = 0;
    for (int f = 0; f < 2; f++) {
        const Hull *r = f ? b : a, *s = f ? a : b;
        Vec delta = f ? scale2(d, -1) : d;
        for (int i = 0; i < r->n; i++) {
            Vec n = r->normal[i];
            double lo = projection21(n, s);
            double gap = lo + dot2(n, sub2(delta, r->v[i]));
            if (gap > skin) { *face = 1u + i + (f ? a->n : 0); return 0; }
            if (gap > best) {
                best = gap;
                flip = f;
                k = i;
            }
        }
    }
    const Hull *r = flip ? b : a, *s = flip ? a : b;
    return clip21(face,r,s,d,skin,m,flip,k,incident21(r->normal[k],s),0);
}

static inline int plane(const Hull *a, double y, double skin, Manifold *m) {
    if (!a->n)
        return singlePoint(m, (Vec){0, 1}, (Vec){0, -a->radius}, y - a->radius, skin, 128);
    int k = 0;
    for (int i = 1; i < a->n; i++)
        if (a->v[i].y < a->v[k].y)
            k = i;
    int next = (k + 1) % a->n, prev = (k + a->n - 1) % a->n;
    int l = a->v[next].y < a->v[prev].y ? next : prev;
    if (a->v[l].x < a->v[k].x) {
        int tmp = k;
        k = l;
        l = tmp;
    }
    m->n = (Vec){0, 1};
    m->face = 8 * k + l;
    m->count = 0;
    for (int i = 0; i < 2; i++) {
        Vec p = a->v[i ? l : k];
        p.y -= a->bevel;
        double g = y + p.y;
        if (g <= skin) {
            int j = m->count++;
            m->gap[j] = g;
            p.y -= .5 * g;
            m->point[j] = p;
        }
    }
    return m->count;
}
