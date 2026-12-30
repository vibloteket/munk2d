// Space owns mass and inertia separately. Segment endpoints are +/- half.
static inline Shape segment59(Vec half, double bevel, double mu) {
    double r = hypot(half.x, half.y);
    if (!(r > 0 && bevel >= 0 && isfinite(r+bevel))) return (Shape){0};
    return (Shape){.n=2,.v={{-half.x,-half.y},half},.radius=r+bevel,
                   .im=1,.ii=3/(r*r),.mu=mu,.bevel=bevel};
}
static inline Shape rounded59(Shape g, double bevel) {
    if (g.n < 3 || !(bevel >= 0)) return (Shape){0};
    g.radius += bevel-g.bevel;
    g.bevel = bevel;
    return g;
}
static inline int special59(const Hull *h) { return h->n==2 || h->bevel>0; }
static inline double margin59(const Hull *h) { return h->n?h->bevel:h->radius; }
static inline Vec vertex59(const Hull *h,int i) { return h->n?h->v[i]:(Vec){0}; }

// Maximize signed separation over edge normals and rounded vertex pairs.
// Segment tangents also separate collinear disjoint zero-width segments.
typedef struct { double gap, hi, lo; Vec n; } Axis59;
static inline void axis59(const Hull *a,const Hull *b,Vec d,Vec n,Axis59 *best) {
    double hi=dot2(n,vertex59(a,0)), lo=dot2(n,vertex59(b,0));
    for(int i=1;i<a->n;i++) hi=fmax(hi,dot2(n,a->v[i]));
    for(int i=1;i<b->n;i++) lo=fmin(lo,dot2(n,b->v[i]));
    hi+=margin59(a);
    lo+=dot2(n,d)-margin59(b);
    if(lo-hi>best->gap) *best=(Axis59){lo-hi,hi,lo,n};
}
static inline void span59(const Hull *h,Vec n,Vec t,double *left,double *right) {
    double p=dot2(n,vertex59(h,0));
    for(int i=1;i<h->n;i++) p=fmax(p,dot2(n,h->v[i]));
    *left=INFINITY; *right=-INFINITY;
    for(int i=0;i<(h->n?h->n:1);i++) {
        Vec v=vertex59(h,i);
        if(p-dot2(n,v)>1e-12*h->radius) continue;
        *left=fmin(*left,dot2(t,v)); *right=fmax(*right,dot2(t,v));
    }
}
static inline int contact59(const Hull *a,const Hull *b,Vec d,double skin,Manifold *m) {
    Axis59 best={.gap=-INFINITY};
    for(int f=0;f<2;f++) {
        const Hull *h=f?b:a;
        for(int i=0;i<h->n;i++) {
            Vec n=scale2(h->normal[i],f?-1:1);
            axis59(a,b,d,n,&best);
            if(h->n==2) axis59(a,b,d,perp(n),&best);
            if(best.gap>skin) return 0;
        }
    }
    for(int i=0;i<(a->n?a->n:1);i++) for(int j=0;j<(b->n?b->n:1);j++) {
        Vec v=add2(d,sub2(vertex59(b,j),vertex59(a,i)));
        double len=hypot(v.x,v.y);
        if(len>0) axis59(a,b,d,(Vec){v.x/len,v.y/len},&best);
        if(best.gap>skin) return 0;
    }
    Vec n=best.n,t=perp(n);
    // Retain both incident edge points on a segment face even under a
    // small tilt. Exact extremal vertices alone alternate corners at rest.
    if ((a->n==2 && b->n>=3) || (b->n==2 && a->n>=3)) {
        int flip=b->n==2;
        const Hull *line=flip?b:a,*poly=flip?a:b;
        Vec out=flip?scale2(n,-1):n;
        if (fabs(cross(out,line->normal[0]))<1e-12) {
            int k=0;
            for(int i=1;i<poly->n;i++)
                if(dot2(poly->normal[i],out)<dot2(poly->normal[k],out)) k=i;
            Vec delta=flip?scale2(d,-1):d;
            double half=hypot(line->v[0].x,line->v[0].y);
            m->count=0;
            for(int i=0;i<2;i++) {
                Vec v=add2(delta,poly->v[(k+i)%poly->n]);
                double g=dot2(v,out)-line->bevel-poly->bevel;
                if(g>skin || fabs(dot2(v,t))>half) continue;
                Vec p=sub2(v,scale2(out,poly->bevel+.5*g));
                m->point[m->count]=flip?add2(p,d):p;
                m->gap[m->count++]=g;
            }
            if(m->count) {m->face=140+2*k+flip; m->n=n; return m->count;}
        }
    }
    double al,ar,bl,br;
    span59(a,n,t,&al,&ar); span59(b,scale2(n,-1),t,&bl,&br);
    double l=fmax(al,bl+dot2(t,d)), r=fmin(ar,br+dot2(t,d));
    m->n=n; m->face=129; m->count=r-l>1e-12?2:1;
    for(int i=0;i<m->count;i++) {
        double u=m->count==1?.5*(l+r):(i?r:l);
        m->point[i]=add2(scale2(n,.5*(best.hi+best.lo)),scale2(t,u));
        m->gap[i]=best.gap;
    }
    return m->count;
}
