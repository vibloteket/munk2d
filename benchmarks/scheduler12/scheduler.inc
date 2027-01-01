/* Included in the research copy of cpContactSolver.c for private packet access. */
#include "scheduler12_api.h"
#include <pthread.h>
#include <stdlib.h>

enum { S12_MAX = 4, STACK_BYTES = 512*1024, MIN_ROWS = 64, MIN_PACKETS = 16 };
typedef struct { cpBody *body; int parent, size, last, group; unsigned writes; } S12Node;
typedef struct { int a, b, group; } S12Row;
typedef struct { int start, end; } S12Range;
typedef struct { S12Pool *pool; pthread_t thread; unsigned index; } S12Helper;
struct S12Pool {
    pthread_mutex_t lock;
    pthread_cond_t begin, done;
    unsigned count, created, pending;
    uint64_t generation;
    cpBool stop;
    S12Helper helpers[S12_MAX-1];
    void *arena;
    size_t arena_bytes;
    cpSpace *space;
    cpContactSolverContext *simd;
    unsigned active;
    int lo, hi, it, arbs;
    S12Range *group;
    int *order;
    S12Stats stats;
};

#ifdef S12_WITNESS
static _Thread_local int s12Fault;
void s12FailNext(int fault) { s12Fault = fault; }
#define WITNESS(stmt) do { stmt; } while(0)
#else
#define WITNESS(stmt) ((void)0)
#endif

static void
s12Work(S12Pool *p, unsigned id, int participants)
{
    int size = p->hi - p->lo;
    if(p->stats.route == S12_AVX2){
        int a = p->lo + size*(int)id/participants;
        int b = p->lo + size*((int)id+1)/participants;
        /* Share only the immutable input context and disjoint packet/body rows.
         * Kernel entry never touches the original context metadata. */
        cpContactSolverContext view = {0};
        view.velocity = p->simd->velocity;
        view.packets = p->simd->packets + a;
        view.packetCount = b - a;
        p->simd->kernel(&view, 1);
        WITNESS(p->stats.tasks[id] += b-a;
            for(int i = a; i < b; ++i) if(p->simd->packets[i].lanes > 1)
                p->stats.wide[id] += p->simd->packets[i].lanes);
    }else{
        cpSpace *s = p->space;
        for(int i = p->lo + (int)id; i < p->hi; i += participants){
            S12Range r = p->group[i];
            WITNESS(p->stats.tasks[id] += (uint64_t)(r.end-r.start)*p->it);
            for(int pass = 0; pass < p->it; ++pass){
                for(int j = r.start; j < r.end; ++j){
                    int k = p->order[j];
                    if(k < p->arbs) cpArbiterApplyImpulse((cpArbiter *)s->arbiters->arr[k]);
                    else{
                        cpConstraint *c = (cpConstraint *)s->constraints->arr[k-p->arbs];
                        c->klass->applyImpulse(c, s->curr_dt);
                    }
                }
            }
        }
    }
}

static void *
s12HelperMain(void *arg)
{
    S12Helper *helper = arg;
    S12Pool *p = helper->pool;
    uint64_t seen = 0;
    pthread_mutex_lock(&p->lock);
    for(;;){
        while(!p->stop && seen == p->generation) pthread_cond_wait(&p->begin, &p->lock);
        if(p->stop) break;
        seen = p->generation;
        if(helper->index >= p->active) continue;
        pthread_mutex_unlock(&p->lock);
        s12Work(p, helper->index, (int)p->active);
        pthread_mutex_lock(&p->lock);
        if(--p->pending == 0) pthread_cond_signal(&p->done);
    }
    pthread_mutex_unlock(&p->lock);
    return NULL;
}

static void
s12Batch(S12Pool *p, int lo, int hi, int iterations, unsigned use)
{
    p->lo = lo; p->hi = hi; p->it = iterations;
    if(use == 1){
        /* No new generation: excluded helpers can only observe the old
         * active count and must not read the unpublished batch. */
        s12Work(p, 0, 1);
        return;
    }
    pthread_mutex_lock(&p->lock);
    p->active = use;
    p->pending = use-1;
    ++p->generation;
    ++p->stats.batches;
    pthread_cond_broadcast(&p->begin);
    pthread_mutex_unlock(&p->lock);
    s12Work(p, 0, (int)use);
    pthread_mutex_lock(&p->lock);
    while(p->pending) pthread_cond_wait(&p->done, &p->lock);
    pthread_mutex_unlock(&p->lock);
}

static void
s12Stop(S12Pool *p)
{
    if(!p) return;
    pthread_mutex_lock(&p->lock);
    p->stop = cpTrue;
    pthread_cond_broadcast(&p->begin);
    pthread_mutex_unlock(&p->lock);
    for(unsigned i = 0; i < p->created; ++i) pthread_join(p->helpers[i].thread, NULL);
    pthread_cond_destroy(&p->done);
    pthread_cond_destroy(&p->begin);
    pthread_mutex_destroy(&p->lock);
    free(p->arena);
    free(p);
}

static S12Pool *
s12Start(unsigned count)
{
    S12Pool *p = calloc(1, sizeof(*p));
    if(!p) return NULL;
    if(pthread_mutex_init(&p->lock, NULL)) goto release;
    if(pthread_cond_init(&p->begin, NULL)) goto mutex;
    if(pthread_cond_init(&p->done, NULL)) goto begin;
    pthread_attr_t attr;
    if(pthread_attr_init(&attr)) { s12Stop(p); return NULL; }
    int error = pthread_attr_setstacksize(&attr, STACK_BYTES);
    p->count = count;
    for(unsigned i = 0; i+1 < count && !error; ++i){
        S12Helper *h = &p->helpers[i];
        h->pool = p; h->index = i+1;
#ifdef S12_WITNESS
        if(s12Fault == (int)(1+i)){ s12Fault = 0; error = 1; break; }
#endif
        error = pthread_create(&h->thread, &attr, s12HelperMain, h);
        if(!error) ++p->created;
    }
    pthread_attr_destroy(&attr);
    if(error){ s12Stop(p); return NULL; }
    return p;
begin: pthread_cond_destroy(&p->begin);
mutex: pthread_mutex_destroy(&p->lock);
release: free(p); return NULL;
}

static S12Pool **
s12Slot(const cpSpace *s)
{
    return &((cpSpaceBufferStorage *)s->allocatedBuffers)->scheduler12;
}

cpBool
s12SetWorkers(cpSpace *s, unsigned count)
{
    if(s->locked || count < 1 || count > S12_MAX) return cpFalse;
    S12Pool **slot = s12Slot(s), *old = *slot;
    if(count == (old ? old->count : 1)) return cpTrue;
    S12Pool *next = count == 1 ? NULL : s12Start(count);
    if(count != 1 && !next) return cpFalse;
    *slot = next;
    s12Stop(old);
    return cpTrue;
}

void s12Destroy(cpSpace *s) { S12Pool **slot = s12Slot(s); s12Stop(*slot); *slot = NULL; }

unsigned s12GetWorkers(cpSpace *s) { S12Pool *p = *s12Slot(s); return p ? p->count : 1; }
S12Stats s12Stats(cpSpace *s) {
    S12Pool *p = *s12Slot(s);
    if(!p) return (S12Stats){ .workers=1 };
    S12Stats stats = p->stats;
    stats.workers = p->count;
    stats.schedule_bytes = sizeof(*p) + p->arena_bytes;
    stats.stack_bytes = p->created * (size_t)STACK_BYTES;
    return stats;
}

static void *
s12Reserve(S12Pool *p, size_t bytes)
{
#ifdef S12_WITNESS
    if(s12Fault == 3){ s12Fault = 0; return NULL; }
#endif
    if(bytes > p->arena_bytes){
        void *next = realloc(p->arena, bytes);
        if(!next) return NULL;
        p->arena = next; p->arena_bytes = bytes;
    }
    return p->arena;
}

static int
s12Node(S12Node *nodes, int *map, int mask, int *count, cpBody *body)
{
    int slot = (int)(((uintptr_t)body >> 4)*UINT64_C(11400714819323198485) & (unsigned)mask);
    while(map[slot] >= 0){
        int i = map[slot];
        if(nodes[i].body == body) return i;
        slot = (slot+1)&mask;
    }
    int id = (*count)++;
    map[slot] = id;
    nodes[id] = (S12Node){ .body=body, .parent=id, .size=1, .last=-1, .group=-1 };
    return id;
}

static int
s12Root(S12Node *nodes, int a)
{
    while(nodes[a].parent != a){
        a = nodes[a].parent = nodes[nodes[a].parent].parent;
    }
    return a;
}

static void
s12Union(S12Node *nodes, int a, int b)
{
    a = s12Root(nodes, a); b = s12Root(nodes, b);
    if(a != b){
        if(nodes[a].size < nodes[b].size){ int t=a; a=b; b=t; }
        nodes[b].parent = a;
        nodes[a].size += nodes[b].size;
    }
}

static cpBool
s12Scalar(S12Pool *p, cpSpace *s)
{
    int a = s->arbiters->num, c = s->constraints->num;
    if(a > 1000000 || c > 1000000-a || a+c < MIN_ROWS || !constraintsSupported(s->constraints)) return cpFalse;
    int n = a+c, hash = 1;
    while(hash < 4*n) hash *= 2;
    /* Natural alignment retained: largest requirement (nodes) is first. */
    S12Node *nodes = s12Reserve(p, 2*n*sizeof(*nodes) + n*sizeof(S12Row) +
                              n*sizeof(S12Range) + (hash+2*n)*sizeof(int));
    if(!nodes) return cpFalse;
    S12Row *row = (void *)(nodes+2*n);
    S12Range *group = (void *)(row+n);
    int *map = (void *)(group+n), *sizes = map+hash, *order = sizes+n;
    for(int i=0; i<hash; ++i) map[i] = -1;
    int count = 0;
    for(int i=0; i<n; ++i){
        cpBody *u, *v;
        if(i < a){
            cpArbiter *arb = s->arbiters->arr[i];
            u=arb->body_a; v=arb->body_b;
        }else{
            cpConstraint *j = s->constraints->arr[i-a];
            u=j->a; v=j->b;
        }
        int x=s12Node(nodes,map,hash-1,&count,u), y=s12Node(nodes,map,hash-1,&count,v);
        row[i]=(S12Row){x,y,0};
        /* Joints may store v/w even at inverse mass/inertia zero. If any
         * row writes an endpoint, all rows reading it depend on that node. */
        cpBool fu = u->m_inv == 0 && u->i_inv == 0;
        cpBool fv = v->m_inv == 0 && v->i_inv == 0;
        nodes[x].writes |= i>=a || !fu || fv;
        nodes[y].writes |= i>=a || !fv || fu;
    }
    for(int i=0; i<n; ++i){
        if(!nodes[row[i].a].writes) row[i].a=-1;
        if(!nodes[row[i].b].writes) row[i].b=-1;
        if(row[i].a < 0 && row[i].b < 0) return cpFalse;
        if(row[i].a >= 0 && row[i].b >= 0) s12Union(nodes,row[i].a,row[i].b);
    }
    int groups=0, biggest=0;
    memset(sizes,0,n*sizeof(*sizes));
    for(int i=0; i<n; ++i){
        int root=s12Root(nodes, row[i].a<0 ? row[i].b : row[i].a);
        if(nodes[root].group<0) nodes[root].group=groups++;
        row[i].group=nodes[root].group;
        int size=++sizes[row[i].group];
        if(size>biggest) biggest=size;
    }
    if(biggest > n/2 || groups < 2){
        p->stats.route = S12_LEVELS;
        groups=0;
        memset(sizes,0,n*sizeof(*sizes));
        for(int i=0; i<n; ++i){
            int x=row[i].a, y=row[i].b;
            int lx=x>=0 ? nodes[x].last : -1, ly=y>=0 ? nodes[y].last : -1;
            int level=1+(lx>ly ? lx : ly);
            if(x>=0) nodes[x].last=level;
            if(y>=0) nodes[y].last=level;
            row[i].group=level;
            ++sizes[level];
            if(level>=groups) groups=level+1;
        }
    }else p->stats.route = S12_ISLANDS;
    int pos=0;
    for(int i=0; i<groups; ++i){ group[i].start=pos; pos+=sizes[i]; group[i].end=pos; sizes[i]=group[i].start; }
    for(int i=0; i<n; ++i) order[sizes[row[i].group]++]=i;
    p->space=s; p->group=group; p->order=order; p->arbs=a;
    if(p->stats.route == S12_ISLANDS){
        unsigned use = (unsigned)groups < p->count ? (unsigned)groups : p->count;
        s12Batch(p,0,groups,s->iterations,use);
    }else{
        for(int pass=0; pass<s->iterations; ++pass){
            for(int g=0; g<groups; ++g){
                int size=group[g].end-group[g].start;
                if(size<8) s12Batch(p,g,g+1,1,1);
                else{
                    /* Each row at a level is disjoint. Partition those rows,
                     * not the number of levels, into deterministic shards. */
                    S12Range split[S12_MAX];
                    for(unsigned k=0;k<p->count;++k){
                        split[k]=(S12Range){group[g].start+size*(int)k/(int)p->count,
                                           group[g].start+size*((int)k+1)/(int)p->count};
                    }
                    p->group=split;
                    s12Batch(p,0,(int)p->count,1,p->count);
                    p->group=group;
                }
            }
        }
    }
    p->space=NULL; p->group=NULL; p->order=NULL;
    return cpTrue;
}

cpBool
s12Solve(cpSpace *s, S12Pool *p)
{
    p->stats = (S12Stats){0};
    if(s->iterations <= 0) return cpFalse;
    cpContactSolverContext *simd = cpContactSolverGet(s);
    if(!simd) return s12Scalar(p,s);
    /* Avoid changing the stock mixed-SIMD order or dispatching user code. */
    int n=s->arbiters->num;
    if(s->constraints->num || n<MIN_ROWS || n>1000000) return cpFalse;
    int *colors = s12Reserve(p, n*sizeof(int));
    if(!colors) return cpFalse;
    simd->bodyCount=simd->packetCount=simd->jointBodyCount=0;
    simd->s12Colors=colors;
    cpBool ok=prepare(simd,s->arbiters);
    simd->s12Colors=NULL;
    if(!ok){ simd->bodyCount=simd->packetCount=0; return cpFalse; }
    int ends[CP_CONTACT_SOLVER_COLORS+1], groups=0, pos=0;
    ends[0]=0;
    while(pos<simd->packetCount){
        int color=colors[pos++];
        while(pos<simd->packetCount && colors[pos]==color) ++pos;
        ends[++groups]=pos;
    }
    p->stats.route=S12_AVX2;
    p->simd=simd;
    for(int it=0;it<s->iterations;++it){
        for(int g=0;g<groups;++g){
            int lo=ends[g], hi=ends[g+1];
            s12Batch(p,lo,hi,1,hi-lo>=MIN_PACKETS ? p->count : 1);
        }
    }
    p->simd=NULL;
    s12Commit(simd);
    return cpTrue;
}
