#include "common.h"
/* C2 internal API. Slot zero is the fixed floor. No heap operation during step. */
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#ifndef VECTOR
#define VECTOR 0
#endif
#ifndef PROBE
#define PROBE 0
#endif
#ifndef SLOTS
#define SLOTS 256
#endif
_Static_assert(SLOTS >= 256 && (SLOTS & (SLOTS - 1)) == 0, "power-of-two capacity");
enum {
    LIMIT = SLOTS,
    CONTACTS = LIMIT * 8,
    COLORS = 32,
    BINS = LIMIT * 4,
    WIDTH = 4,
    BLOCKS = CONTACTS / WIDTH + 2 * COLORS
};
typedef struct {
    double x, y;
} Vec;
static inline Vec add2(Vec a, Vec b) { return (Vec){a.x + b.x, a.y + b.y}; }
static inline Vec sub2(Vec a, Vec b) { return (Vec){a.x - b.x, a.y - b.y}; }
static inline Vec scale2(Vec a, double k) { return (Vec){a.x * k, a.y * k}; }
static inline double dot2(Vec a, Vec b) { return a.x * b.x + a.y * b.y; }
static inline Vec perp(Vec a) { return (Vec){-a.y, a.x}; }
typedef uint64_t Id;
typedef struct {
    Vec p, u;
    double angle;
    int id;
} Pose;
typedef struct {
    Vec v;
    double w;
} Motion;
typedef struct {
    Vec n;
    Vec point[2];
    double gap[2];
    int count, face;
} Manifold;
/* Point coordinates relative to A; for the floor relative to B. Positive gap = predictive only. */
#include "shapes.h"
typedef int (*Decision)(void *, Id, Id, const Manifold *, double *);
typedef struct {
    double x[WIDTH];
} Field;
typedef struct {
    Field a, b, inv, target, lambda;
} Normal;
typedef struct {
    Field nx, ny, mu, ta, tb, tm, jt, surface, elasticity, ia, ib, ka, kb;
    Normal row[2];
    int a[WIDTH], b[WIDTH], face[WIDTH], used; unsigned sleeping;
} Block;
typedef struct {
    /* Direct buckets by B's stable slot, collision chains by A. Offsets index this bank only. */
    int head[LIMIT], other[BLOCKS * WIDTH], link[BLOCKS * WIDTH];
    uint32_t generation[LIMIT];
    Block blocks[BLOCKS];
    int size;
} Bank;
typedef struct {
    Pose pose[LIMIT];
    Motion vel[LIMIT];
    int index[LIMIT];
    uint32_t gen[LIMIT];
    int count;
    double side, gravity, mu, floorMu, invI;
    int floorOn, locked;
    Decision decide;
    void *user;
    int grid[BINS], gx[LIMIT], gy[LIMIT], next[LIMIT];
    unsigned mask[LIMIT];
    Shape shape[LIMIT];
    Hull hull[LIMIT];
    int mixed, freeHead, freeNext[LIMIT];
    double radius;
    uint32_t epoch;
    Bank bank[2];
    int tail[COLORS * 2];
#if PROBE
    uint64_t work, wide, reused;
#endif
    uint64_t hints[16*LIMIT];
    unsigned erased14; /* Erase already emptied this table since last discovery. */
} World;
#include "cache.h"
static inline Id handle(World *w, int i) {
    unsigned id = w->pose[i].id;
    return ((Id)w->gen[id] << 32) | id;
}
static inline int locate(World *w, Id key) {
    unsigned id = (unsigned)key;
    return id && id < LIMIT && (key >> 32) == w->gen[id] ? w->index[id] : 0;
}
static inline World *createWorld(double side, double gravity, double mu, double floorMu, int floorOn) {
    World *w = calloc(1, sizeof *w);
    if (!w)
        return NULL;
    w->side = side;
    w->gravity = gravity;
    w->mu = mu;
    w->floorMu = floorMu;
    w->floorOn = floorOn;
    w->invI = 6 / (side * side);
    w->radius = side * sqrt(.5);
    w->freeHead = 1;
    for (int i = 1; i < LIMIT - 1; i++)
        w->freeNext[i] = i + 1;
    w->epoch = 1;
    return w;
}
static inline Id insertBody(World *w, Vec p, double angle, Motion v) {
    if (w->locked || w->count == LIMIT - 1)
        return 0;
    int k = w->freeHead;
    if (!k)
        return 0;
    w->freeHead = w->freeNext[k];
    int i = ++w->count;
    w->gen[k]++;
    w->index[k] = i;
    w->pose[i] = (Pose){p, {cos(angle), sin(angle)}, angle, k};
    w->vel[i] = v;
    w->shape[i] = rectShape(.5 * w->side, .5 * w->side, w->side * w->side, w->mu);
    return handle(w, i);
}
static inline void flush(World *w) {
    invalidate13(w);
    for (int i = 0; i < 2; i++)
        memset(w->bank[i].head, 0, sizeof w->bank[i].head);
}
/* The first explicit shape selects physical mass units for all subsequent steps. */
static inline Id insertShape(World *w, Shape shape, Vec p, double angle, Motion v) {
    if (!(shape.n >= 0 && shape.n <= MAXV && shape.radius > 0 && shape.im > 0 && shape.ii > 0 &&
          shape.mu >= 0 && isfinite(shape.radius + shape.im + shape.ii + shape.mu)))
        return 0;
    Id id = insertBody(w, p, angle, v);
    if (!id)
        return 0;
    if (!w->mixed) {
        flush(w);
        w->mixed = 1;
    }
    w->shape[w->count] = shape;
    w->radius = fmax(w->radius, shape.radius);
    return id;
}
static inline int eraseBody(World *w, Id key) {
    int i = locate(w, key);
    if (w->locked || !i)
        return 0;
    if (!w->erased14) {
        invalidate13(w);
        w->erased14 = 1;
    }
    int last = w->count--;
    w->pose[i] = w->pose[last];
    w->vel[i] = w->vel[last];
    w->shape[i] = w->shape[last];
    w->index[w->pose[i].id] = i;
    w->index[(unsigned)key] = 0;
    unsigned k = (unsigned)key;
    if (w->gen[k] != UINT32_MAX) {
        w->freeNext[k] = w->freeHead;
        w->freeHead = k;
    }
    return 1;
}
static inline Vec axis(Vec u, int k) { return k ? perp(u) : u; }
/* Choose reference face using all four axes. Clip the incident edge against both side planes. */
static inline int detect(const Pose *a, const Pose *b, double h, double skin, Manifold *m) {
    Vec d = sub2(b->p, a->p);
    double bound = 2.83 * h + 2 * skin;
    if (fabs(d.x) > bound || fabs(d.y) > bound)
        return 0;
    double r = h * (1 + fabs(dot2(a->u, b->u)) + fabs(dot2(perp(a->u), b->u)));
    double ax = dot2(d, a->u), ay = dot2(d, perp(a->u)), bx = dot2(d, b->u), by = dot2(d, perp(b->u));
    int ka = fabs(ay) > fabs(ax), kb = fabs(by) > fabs(bx);
    double sa = ka ? ay : ax, sb = kb ? by : bx;
    int flip = fabs(sb) > fabs(sa);
    double dist = flip ? sb : sa;
    if (fabs(dist) > r + skin)
        return 0;
    int k = flip ? kb : ka;
    Vec n = scale2(axis(flip ? b->u : a->u, k), dist < 0 ? -1 : 1);
    Vec ref = flip ? scale2(n, -1) : n, t = perp(n), u = flip ? a->u : b->u;
    int ki = fabs(dot2(ref, u)) < fabs(dot2(ref, perp(u)));
    Vec inc = axis(u, ki);
    double s = dot2(ref, inc) > 0 ? -1 : 1;
    Vec center = add2(flip ? scale2(d, -1) : d, scale2(inc, s * h));
    Vec edge = perp(inc);
    if (dot2(t, edge) < 0)
        edge = scale2(edge, -1);
    double x = dot2(t, center), span = dot2(t, edge);
    double l = (-h - x) / span, q = (h - x) / span;
    if (l > h || q < -h)
        return 0;
    l = l < -h ? -h : l;
    q = q > h ? h : q;
    m->n = n;
    m->count = 0;
    /* Face identifiers expressed in each body's local coordinates, independent of reference flip. */
    int fa = 2 * k + (dot2(ref, axis(flip ? b->u : a->u, k)) < 0), fb = 2 * ki + (s < 0);
    m->face = flip ? 4 * fb + fa : 4 * fa + fb;
    for (int j = 0; j < 2; j++) {
        Vec z = add2(center, scale2(edge, j ? q : l));
        double g = dot2(ref, z) - h;
        if (g <= skin && (!j || q > l)) {
            int i = m->count++;
            m->gap[i] = g;
            Vec p = sub2(z, scale2(ref, .5 * g));
            m->point[i] = flip ? add2(p, d) : p;
        }
    }
    return m->count;
}
static inline int ground(const Pose *b, double h, double skin, Manifold *m) {
    if (b->p.y > 1.415 * h + skin)
        return 0;
    int k = fabs(b->u.x) > fabs(b->u.y);
    Vec u = axis(b->u, k);
    Vec center = scale2(u, u.y > 0 ? -h : h), t = perp(u);
    if (t.x > 0)
        t = scale2(t, -1);
    m->n = (Vec){0, 1};
    m->face = 2 * k + (u.y > 0);
    m->count = 0;
    for (int j = 0; j < 2; j++) {
        Vec p = add2(center, scale2(t, j ? h : -h));
        double g = b->p.y + p.y;
        if (g <= skin) {
            int i = m->count++;
            m->gap[i] = g;
            p.y -= .5 * g;
            m->point[i] = p;
        }
    }
    return m->count;
}
/* Only a previous-bank edge with both generations intact may seed the solve. */
static inline int remember(World *w, Bank *bank, int a, int b, int slot) {
    int x = w->pose[a].id, y = w->pose[b].id;
    Bank *prev = &w->bank[!(w->epoch & 1)];
    bank->other[slot] = x;
    bank->link[slot] = bank->head[y];
    bank->head[y] = slot + 1;
    bank->generation[x] = w->gen[x];
    bank->generation[y] = w->gen[y];
    if (prev->generation[x] != w->gen[x] || prev->generation[y] != w->gen[y])
        return -1;
    for (int l = prev->head[y]; l; l = prev->link[l - 1])
        if (prev->other[l - 1] == x)
            return l - 1;
    return -1;
}
static inline int preparePair(World *w, int a, int b, Manifold *m, double invDt) {
    double mu = a ? w->mu : w->floorMu;
    if (w->mixed)
        mu = sqrt((a ? w->shape[a].mu : w->floorMu) * w->shape[b].mu);
    if (w->decide && !w->decide(w->user, handle(w, a), handle(w, b), m, &mu))
        return 1;
    if (!(mu >= 0 && isfinite(mu)))
        return 0;
    unsigned avail = ~(w->mask[a] | w->mask[b]);
    if (!avail)
        return 0;
    unsigned color = __builtin_ctz(avail);
    if (a)
        w->mask[a] |= 1u << color;
    w->mask[b] |= 1u << color;
    int group = 2 * color + m->count - 1;
    Bank *bank = &w->bank[w->epoch & 1];
    int ix = w->tail[group];
    if (ix < 0 || bank->blocks[ix].used == WIDTH) {
        if (bank->size == BLOCKS)
            return 0;
        ix = w->tail[group] = bank->size++;
        bank->blocks[ix].used = 0;
        bank->blocks[ix].sleeping = 0;
    }
    Block *p = &bank->blocks[ix];
    int i = p->used++;
    p->a[i] = a;
    p->b[i] = b;
    p->face[i] = 2 * m->face + m->count;
    Vec n = m->n, t = perp(n), d = a ? sub2(w->pose[b].p, w->pose[a].p) : (Vec){0, 0};
    double dyn = a != 0, k = w->invI, ia = dyn, ib = 1, ka = k, kb = k;
    if (w->mixed) {
        ia = w->shape[a].im;
        ib = w->shape[b].im;
        ka = w->shape[a].ii;
        kb = w->shape[b].ii;
        p->ib.x[i] = ib;
        p->ka.x[i] = ka;
        p->kb.x[i] = kb;
    }
    p->nx.x[i] = n.x;
    p->ny.x[i] = n.y;
    p->mu.x[i] = mu;
    p->surface.x[i] = 0;
    p->ia.x[i] = ia;
    int found = remember(w, bank, a, b, ix * WIDTH + i), off = found < 0 ? 0 : found, j = off % WIDTH;
    Block *old = &w->bank[!(w->epoch & 1)].blocks[off / WIDTH];
    int warm = found >= 0 && old->face[j] == p->face[i] && old->nx.x[j] * n.x + old->ny.x[j] * n.y > .98;
#if PROBE
    if (warm)
        w->reused++;
#endif
    Vec center = m->count == 2 ? scale2(add2(m->point[0], m->point[1]), .5) : m->point[0];
    double ta = dyn * dot2(n, center), tb = dot2(n, sub2(center, d));
    p->ta.x[i] = ta;
    p->tb.x[i] = tb;
    p->tm.x[i] =
        w->mixed ? 1 / (ia + ib + ka * ta * ta + kb * tb * tb) : 1 / (1 + ia + k * (ta * ta + tb * tb));
    double sum = 0;
    for (int r = 0; r < 2; r++) {
        Normal *z = p->row + r;
        if (r < m->count) {
            double ra = -dyn * dot2(t, m->point[r]), rb = -dot2(t, sub2(m->point[r], d));
            z->a.x[i] = ra;
            z->b.x[i] = rb;
            z->inv.x[i] = w->mixed ? 1 / (ia + ib + ka * ra * ra + kb * rb * rb)
                                   : 1 / (1 + ia + k * (ra * ra + rb * rb));
            double g = m->gap[r], err = -g - .002 * w->side;
            z->target.x[i] = g > 0 ? -g * invDt : err > 0 ? .2 * invDt * err : 0;
            z->lambda.x[i] = warm ? old->row[r].lambda.x[j] : 0;
            sum += z->lambda.x[i];
        } else
            z->a.x[i] = z->b.x[i] = z->inv.x[i] = z->target.x[i] = z->lambda.x[i] = 0;
    }
    double jt = warm ? old->jt.x[j] : 0, cap = mu * sum;
    p->jt.x[i] = jt > cap ? cap : jt < -cap ? -cap : jt;
    return 1;
}
static inline unsigned bucket(int x, int y) {
    return ((uint32_t)x * 0x85ebca6bu ^ (uint32_t)y * 0xc2b2ae35u) & (BINS - 1);
}
static inline int discover(World *w, double dt) {
    w->erased14 = 0; /* Rearm before any pair can populate the table, including on an aborted discovery. */
    double h = .5 * w->side, skin = .015 * w->side, gridScale = 1 / (1.46 * w->side), invDt = 1 / dt;
    if (w->mixed)
        gridScale = 1 / (2 * w->radius + 2 * skin);
    memset(w->grid, 0, sizeof w->grid);
    memset(w->mask, 0, (w->count + 1) * sizeof(unsigned));
    memset(w->tail, -1, sizeof w->tail);
    if (++w->epoch == 0) {
        flush(w);
        w->epoch = 2;
    }
    w->bank[w->epoch & 1].size = 0;
    memset(w->bank[w->epoch & 1].head, 0, sizeof w->bank[0].head);
    for (int b = 1; b <= w->count; b++) {
        Pose *body = &w->pose[b];
        Manifold m;
        if (w->mixed)
            orient(&w->hull[b], &w->shape[b], body->u);
        if (w->floorOn && (w->mixed ? plane(&w->hull[b], body->p.y, skin, &m) : ground(body, h, skin, &m)) &&
            !preparePair(w, 0, b, &m, invDt))
            return 0;
        double x = body->p.x * gridScale, y = body->p.y * gridScale;
        if (!(fabs(x) < 2147483645. && fabs(y) < 2147483645.))
            return 0;
        int cx = w->gx[b] = (int)floor(x), cy = w->gy[b] = (int)floor(y);
        for (int u = cx - 1; u <= cx + 1; u++)
            for (int v = cy - 1; v <= cy + 1; v++) {
                for (int a = w->grid[bucket(u, v)]; a; a = w->next[a]) {
                    if (w->gx[a] != u || w->gy[a] != v)
                        continue;
                    if ((w->mixed ? query13(w, a, b, sub2(body->p, w->pose[a].p), skin, &m)
                                  : detect(&w->pose[a], body, h, skin, &m)) &&
                        !preparePair(w, a, b, &m, invDt))
                        return 0;
                }
            }
        unsigned slot = bucket(cx, cy);
        w->next[b] = w->grid[slot];
        w->grid[slot] = b;
    }
    return 1;
}
/* Unilateral normal pair. x >= 0, Kx >= h, x.(Kx-h) = 0.
 * K = J M^-1 J^T. Reject near-parallel rows before inversion. */
static inline int activePair(double a, double b, double c, double h, double g, double *x, double *y) {
    double det = a * c - b * b;
    if (!(det > 1e-10 * a * c))
        return 0;
    if (h <= 0 && g <= 0) {
        *x = *y = 0;
        return 1;
    }
    if (h > 0 && b * (h / a) >= g) {
        *x = h / a;
        *y = 0;
        return 1;
    }
    if (g > 0 && b * (g / c) >= h) {
        *x = 0;
        *y = g / c;
        return 1;
    }
    double u = (c * h - b * g) / det, v = (a * g - b * h) / det;
    if (!(u >= 0 && v >= 0 && isfinite(u + v)))
        return 0;
    *x = u;
    *y = v;
    return 1;
}

typedef void Kernel(Motion *, Block *, int);
extern Kernel scalar58, native58;
extern unsigned long long stores58;
