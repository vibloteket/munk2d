/* One ordered dense pair per bucket. No dense index can be reassigned without invalidation. */
_Static_assert(LIMIT<=4096 && sizeof(uint64_t)==8,"12-bit slots");
static inline unsigned slot13(unsigned a,unsigned b){return (a+137u*b)&(16u*LIMIT-1);}
static inline uint64_t key13(uint32_t epoch,unsigned a,unsigned b){
    return ((uint64_t)epoch<<32) | (b<<20) | (a<<8);
}
#if PROBE
static inline uint64_t dots13(uint64_t n,int a,int b){return n<=(unsigned)a?n*b:(uint64_t)a*b+(n-a)*a;}
#endif
static inline void invalidate13(World *w){ADD21(clears,1);memset(w->hints,0,sizeof w->hints);}
/* Keep C14's storage, hash and lifecycle. No feature or result crosses a key mismatch. */
static inline int query13(World *w,unsigned x,unsigned y,Vec d,double skin,Manifold *m){
    const Hull *a=w->hull+x,*b=w->hull+y;
    if (special59(a) || special59(b)) return contact59(a,b,d,skin,m);
#if PROBE
    Manifold check={0};uint64_t before=axes;
    int ref=collide(a,b,d,skin,&check);
    uint64_t refAxes=axes-before,after=axes,oldSlow=slow,oldGroups=groups;
    uint64_t ax=work21.axes,v=work21.vertex;
#endif
    int n=0;
    if(!a->n||!b->n)n=roundPair(a,b,d,skin,m);
    else {
        ADD21(queries,1);
        uint64_t *slot=&w->hints[slot13(x,y)],prior=*slot,key=key13(w->epoch,x,y);
        unsigned code=previous21(prior,key),stored=0;
        int success=0,cert=0;
        if(code>=128){
            ADD21(guards,1);ADD21(tries,1);
            int f=code>>6&1,k=code>>3&7,j=code&7;
            const Hull *r=f?b:a,*s=f?a:b;
            if(k<r->n && j<s->n && bounded21(d) && domain21(a) && domain21(b)){
                cert=prove21(a,b,d,skin,f,k,j);
                ADD21(proofAxes,work21.axes-ax);ADD21(proofVertex,work21.vertex-v);
                if(cert)n=clip21(&stored,r,s,d,skin,m,f,k,j,1);
            }else ADD21(domainFail,1);
        }else if(code && code<=(unsigned)(a->n+b->n)){
            ADD21(tests,1);
            int flip=code>(unsigned)a->n,k=code-1-(flip?a->n:0);
            const Hull *r=flip?b:a,*s=flip?a:b;
            Vec n=r->normal[k],delta=flip?scale2(d,-1):d;
            double gap=projection21(n,s)+dot2(n,sub2(delta,r->v[k]));
            ADD21(testDots,work21.vertex-v);
            success=gap>skin;
            if(success){
                stored=code;ADD21(pass,1);ADD21(savedAxes,refAxes);ADD21(savedDots,dots13(refAxes,a->n,b->n));
            }
        }
        if(!success && !cert){ADD21(full,1);n=search13(&stored,a,b,d,skin,m);}
        ADD21(hits,!!n);ADD21(points,n);
        if(stored){
            ADD21(writes,1);
            ADD21(evict,((prior>>32)==w->epoch || (prior>>32)==w->epoch-1) && (prior&0xffffff00u)!=(key&0xffffff00u));
            *slot=key|stored;
        }
#if PROBE
        if(trace21){
            CHECK(work21.axes-ax<256 && work21.vertex-v<256);
            uint8_t bytes[]={x,y,code,stored,success,cert,work21.axes-ax,work21.vertex-v};
            CHECK(fwrite(bytes,1,sizeof bytes,trace21)==sizeof bytes);
        }
#endif
    }
#if PROBE
    axes=after;slow=oldSlow;groups=oldGroups;
    CHECK(sameManifold(n,m,ref,&check));
#endif
    return n;
}
