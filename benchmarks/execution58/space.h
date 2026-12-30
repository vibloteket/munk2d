#pragma once
enum { MAX55 = 1048576 };
enum Status55 { ERROR55, OK55, DRAIN55, GROW55, SET55, LIMIT59, VELOCITY70, PIVOT73, HOOK79 };
typedef struct {
    enum Status55 status;
    int pending, incoming, required;
} Result55;
typedef struct {
    unsigned shapes, neighbors, queries, overlaps, staged;
} Pre55;

/* C54 internal single-owner prototype, one translation unit. 0 = floor/null. */
#pragma once
#include "core.h"

enum Kind72 {INVALID72, DYNAMIC72, STATIC72, KINEMATIC72};
#include <stdatomic.h>
#include <limits.h>
_Static_assert(LIMIT <= 4096, "handle index bits");
typedef struct {
    uint32_t group, category, mask;
} Filter;
static const Filter everyone = {0, UINT32_MAX, UINT32_MAX};
typedef struct {
    Shape geometry;
    Vec offset;
    Filter filter;
    int sensor;
    double restitution;
    Vec surface;
} Spec54;
typedef struct {
    int slot, owner;
    Vec local, arm, center;
    Filter filter;
    int sensor;
    double restitution;
    Vec surface;
} Child;
typedef struct { Vec origin; double angle; } Frame59;
typedef Frame59 (*Position59)(void *,Id,Frame59,Motion,double);
typedef struct {
    double im, ii;
    int children;
    enum Kind72 kind;
    Vec center;
    Position59 position;
    void *positionUser;
} Mass;
typedef struct {
    Id bodyA, bodyB, shapeA, shapeB;
} Pair;
enum Reason { BEGIN54 = 1, SEPARATE54, EDIT54, REMOVE54 };
typedef struct {
    Pair pair;
    enum Reason reason;
} Event;
typedef int (*Policy)(void *, Pair, const Manifold *, double *);
typedef struct {
    int a, b, link;
} Overlap;
typedef struct {
    int count, head[LIMIT];
    Overlap contact[CONTACTS];
} Set54;
typedef struct {
    Set54 sets[2];
    int current, count;
    Event *events;
    struct { unsigned len, overflow, self, filtered; uint32_t entry[CONTACTS]; } tape;
} Sensors;
typedef struct {
    unsigned shapes, neighbors, self, filtered, queries, hits, sensed, solved, warm, wide, begin, end;
} Counts;
typedef struct { double idle; int group,asleep,active; } Rest59;
typedef struct {
    World w;
    double sleepTime,idleSpeed;
    Rest59 rest[LIMIT];
    uint32_t token, generation[LIMIT];
    int index[LIMIT], next[LIMIT], free, count;
    Child child[LIMIT];
    int productFriction;
    Mass mass[LIMIT];
    Sensors *sensor;
    Policy policy;
    void *context;
    Counts stats;
    int capacity;
    Result55 result;
    Pre55 pre;
    struct Life59 *life;
    struct Updates70 *updates;
    double retention;
    struct Pivots73 *pivots;
    struct Extensions79 *extensions;
} Space;
#include "queue.h"
static atomic_uint tokens54;
static Space *new54(double gravity, int floorOn) {
    if (!isfinite(gravity))
        return NULL;
    Space *s = calloc(1, sizeof *s);
    if (!s)
        return NULL;
    unsigned n = atomic_load(&tokens54);
    do {
        if (n >= 0x7ffff) {
            free(s);
            return NULL;
        }
    } while (!atomic_compare_exchange_weak(&tokens54, &n, n + 1));
    s->token = n + 1;
    World *w = &s->w;
    w->side = 1;
    s->retention=1;
    w->gravity = gravity;
    w->floorOn = floorOn;
    w->mixed = 1;
    s->mass[0].kind=STATIC72;
    w->mu = w->floorMu = .6;
    w->invI = 6;
    w->radius = sqrt(.5);
    w->epoch = 1;
    w->freeHead = s->free = 1;
    for (int i = 1; i < LIMIT - 1; i++)
        s->next[i] = w->freeNext[i] = i + 1;
    return s;
}
static int close54(Space *s) {
    if (!s || s->w.locked)
        return 0;
    if(s->sensor) free(s->sensor->events);
    free(s->sensor);
    free(s->life);
    free(s->updates);
    free(s->extensions);
    free(s->pivots);
    free(s);
    return 1;
}
static Id id54(const Space *s, int kind, int slot) {
    if (!slot)
        return 0;
    return ((Id)(kind ? s->generation[slot] : s->w.gen[slot]) << 32) | ((Id)s->token << 13) | (kind << 12) |
           slot;
}
static int row54(const Space *s, Id id, int kind) {
    int k = id & 4095;
    if (!k || k >= LIMIT || id != id54(s, kind, k))
        return 0;
    return kind ? s->index[k] : s->w.index[k];
}
static int saneVec(Vec p) { return isfinite(p.x) && isfinite(p.y); }
static Id body54(Space *s, Vec p, double angle, Motion v, double mass, double inertia) {
    World *w = &s->w;
    int k = w->freeHead;
    if (w->locked || !k || !saneVec(p) || !saneVec(v.v) || !isfinite(angle) || !isfinite(v.w) ||
        !(mass > 0 && inertia > 0 && isfinite(mass) && isfinite(inertia) && isfinite(1 / mass) &&
          isfinite(1 / inertia)))
        return 0;
    w->freeHead = w->freeNext[k];
    int i = ++w->count;
    w->index[k] = i;
    w->gen[k]++;
    w->pose[i] = (Pose){p, {cos(angle), sin(angle)}, angle, k};
    w->vel[i] = v;
    s->mass[i] = (Mass){1 / mass, 1 / inertia, 0, DYNAMIC72};
    s->rest[k]=(Rest59){.active=1};
    return id54(s, 0, k);
}
/* Body kind is immutable. Dense Mass rows move with Pose and Motion. */
static enum Kind72 kind72(const Space *s,Id id) {
    int i=s?row54(s,id,0):0;
    return i ? s->mass[i].kind : INVALID72;
}
#include "sleep.h"
static Id passive72(Space *s,enum Kind72 kind,Vec p,double angle,Motion v) {
    if (!s || (kind!=STATIC72 && kind!=KINEMATIC72)) return 0;
    if (kind==STATIC72 && (v.v.x!=0 || v.v.y!=0 || v.w!=0)) return 0;
    Id id=body54(s,p,angle,v,1,1);
    if (id) s->mass[s->w.count]=(Mass){0,0,0,kind};
    return id;
}
static int drive72(Space *s,Id id,Motion v) {
    if (!s || s->w.locked || !saneVec(v.v) || !isfinite(v.w)) return 0;
    int i=row54(s,id,0);
    if (!i || s->mass[i].kind!=KINEMATIC72) return 0;
    s->w.vel[i]=v;
    return 1;
}
static int writable72(const Space *s,int a,int b) {
    return s->mass[a].kind==DYNAMIC72 || s->mass[b].kind==DYNAMIC72;
}
typedef struct { Vec force; double torque; } Load71;
/* Value callback; the caller owns user data. No borrowed body or solver pointers. */
typedef struct {
    Id body;
    Vec position;
    double angle;
    Motion motion;
    double invMass, invInertia;
    Vec gravity;
    double dt;
    Load71 load;
    double damping;
} Input70;
typedef Motion (*Velocity70)(void *, Input70);
typedef struct { Velocity70 fn; void *user; } Binding70;
typedef struct Updates70 {
    Binding70 slot[LIMIT];  /* stable body slot */
    Motion next[LIMIT];     /* dense row, unpublished */
    Load71 load[LIMIT];
    unsigned active, loaded;
} Updates70;
_Static_assert(sizeof(Updates70) <= 64*LIMIT+64, "optional velocity storage");
static int velocity70(Space *s, Id body, Velocity70 fn, void *user) {
    if (!s || s->w.locked || kind72(s,body)!=DYNAMIC72) return 0;
    Updates70 *u=s->updates;
    if (!u) {
        if (!fn) return 1;
        u=calloc(1,sizeof *u);
        if (!u) return 0;
        s->updates=u;
    }
    Binding70 *b=u->slot+(body&4095);
    if (b->fn) u->active--;
    *b=(Binding70){fn,fn?user:NULL};
    if (fn) u->active++;
    return 1;
}
/* The table is shared with the hook registry and motion staging. Held until close. */
static int reserve71(Space *s) {
    if (!s->updates) s->updates=calloc(1,sizeof *s->updates);
    return s->updates!=NULL;
}
static int damping71(Space *s,double d) {
    if (!s || s->w.locked || !(d>=0 && isfinite(d))) return 0;
    if (d!=1 && !reserve71(s)) return 0;
    s->retention=d==0?0:d;
    return 1;
}
static int nonzero71(Load71 a) { return a.force.x!=0 || a.force.y!=0 || a.torque!=0; }
static int getLoad71(const Space *s,Id id,Load71 *out) {
    if (!s || !out || !row54(s,id,0)) return 0;
    *out=s->updates ? s->updates->load[id&4095] : (Load71){0};
    return 1;
}
static int setLoad71(Space *s,Id id,Load71 a) {
    if (!s || s->w.locked || kind72(s,id)!=DYNAMIC72 || !saneVec(a.force) || !isfinite(a.torque)) return 0;
    if (!s->updates && !nonzero71(a)) return 1;
    if (!reserve71(s)) return 0;
    Load71 *old=s->updates->load+(id&4095);
    s->updates->loaded-=nonzero71(*old);
    s->updates->loaded+=nonzero71(a);
    *old=nonzero71(a)?a:(Load71){0};
    if(nonzero71(a)) wakeSlot59(s,id&4095);
    return 1;
}
static int addLoad71(Space *s,Id id,Load71 delta) {
    Load71 a;
    if (!s || s->w.locked || !getLoad71(s,id,&a)) return 0;
    return setLoad71(s,id,(Load71){add2(a.force,delta.force),a.torque+delta.torque});
}
static int forceWorld71(Space *s,Id id,Vec f,Vec point) {
    if (!s || s->w.locked || !saneVec(f) || !saneVec(point)) return 0;
    int i=row54(s,id,0);if (!i) return 0;
    Vec r=sub2(point,s->w.pose[i].p);
    return addLoad71(s,id,(Load71){f,r.x*f.y-r.y*f.x});
}
static int forceLocal71(Space *s,Id id,Vec f,Vec offset) {
    if (!s || s->w.locked || !saneVec(f) || !saneVec(offset)) return 0;
    int i=row54(s,id,0);if (!i) return 0;
    Vec u=s->w.pose[i].u;
    Vec world=add2(scale2(u,f.x),scale2(perp(u),f.y));
    // Rotation preserves the cross product. Never round-trip via a translated point.
    offset=sub2(offset,s->mass[i].center);
    return addLoad71(s,id,(Load71){world,offset.x*f.y-offset.y*f.x});
}
static Motion default70(Input70 in) {
    Motion m=in.motion;
    if (in.damping!=1) {
        m.v=scale2(m.v,in.damping);
        m.w*=in.damping;
    }
    if (in.load.force.x!=0 || in.gravity.x!=0)
        m.v.x+=(in.gravity.x+in.load.force.x*in.invMass)*in.dt;
    double ay=in.gravity.y;
    if (in.load.force.y!=0) ay+=in.load.force.y*in.invMass;
    m.v.y+=ay*in.dt;
    if (in.load.torque!=0) m.w+=in.load.torque*in.invInertia*in.dt;
    return m;
}
/* Pivot handles have their own namespace, not interchangeable with Id. */
typedef struct { uint64_t value; } PivotId73;
typedef struct {
    Vec localA, localB;
    double rate, maxBias, maxForce;
} PivotSpec73;
enum Row75 { LINEAR75, MOTOR75, ROTARY75, RADIAL76, TORSION76, GEAR77, RATCHET77, GROOVE78 };
typedef struct { double phase,rate,maxBias,maxTorque; } Drive77;
typedef struct { double rest,stiffness,damping,limit; } Spring76;
typedef struct { double min,max,rate,maxBias,maxTorque; } Angular75;
typedef struct {
    Id bodyA,bodyB;
    union { PivotSpec73 spec; Angular75 angular;
        struct { Drive77 spec; double ratioOrPitch,tooth,proposed; } drive;
        struct { Vec localA,localB; double rest,stiffness,damping; } spring;
    };
    Vec impulse;             /* on B, last completed step */
    double lastDt;
    int slot,a,b; enum Row75 kind;            /* dense endpoints resolved on each attempt */
    Vec ra,rb,warm;
    union {
        struct { Vec target; double xx,xy,yy; };
        struct { Vec axis; double inv,bias,seed; };
    };
    double cap;
    union { struct { double lo,hi; }; struct { double limit,drag; }; double invRatio; Vec end78; };
    union { Vec lastAxis; Vec tangent78; };
    double scalar;
    int lastSide,side;
} Pivot73;
typedef struct Pivots73 {
    Pivot73 dense[LIMIT];
    uint32_t generation[LIMIT];
    int index[LIMIT];        /* live dense row >0, else negative free successor */
    int count,head;
} Pivots73;
_Static_assert(sizeof(Pivots73)==264*LIMIT+8,"joint storage");
static int valid73(PivotSpec73 p){
    return saneVec(p.localA) && saneVec(p.localB) && isfinite(p.rate) && p.rate>=0 &&
        p.maxBias>=0 && p.maxForce>=0;
}
static PivotId73 key73(const Space *s,int slot){
    return (PivotId73){((uint64_t)s->pivots->generation[slot]<<32)|((uint64_t)s->token<<12)|slot};
}
static int lookup73(const Space *s,PivotId73 id){
    int slot=id.value&4095;
    if (!s || !s->pivots || !slot || slot>=LIMIT || key73(s,slot).value!=id.value) return 0;
    int i=s->pivots->index[slot];return i>0?i:0;
}
/* All public callback inputs are copies. Context is borrowed until unbind/drop. */
enum JointKind79 { PIVOT_KIND79, PIN_KIND79, SLIDE_KIND79, MOTOR_KIND79, ROTARY_KIND79,
    RADIAL_KIND79,TORSION_KIND79,GEAR_KIND79,RATCHET_KIND79,GROOVE_KIND79 };
typedef struct {
    PivotId73 id;Id a,b;enum JointKind79 kind;double dt;
    Vec positionA,positionB;double angleA,angleB;Motion velocityA,velocityB;
    Vec impulse;double scalar;
} Joint79;
typedef struct {
    void *user;
    double (*pre)(void *,Joint79);
    void (*post)(void *,Joint79);
    double (*law)(void *,Joint79,double coordinate,Spring76);
} Hooks79;
typedef struct Extensions79 {
    Hooks79 hooks[LIMIT];
    uint32_t pair[LIMIT];
    uint16_t head[2*LIMIT],next[LIMIT];
    int blocked,posts;
} Extensions79;
_Static_assert(sizeof(Extensions79)<=48*LIMIT+64,"extension storage");
static int reserve79(Space *s){
    if(!s->extensions)s->extensions=calloc(1,sizeof(Extensions79));
    return s->extensions!=NULL;
}
static int springKind79(const Pivot73 *p){return p->kind==RADIAL76 || p->kind==TORSION76;}
static void wakeJoint59(Space *s,const Pivot73 *p) {
    if (!s->sleepTime) return;
    if (kind72(s,p->bodyA)==DYNAMIC72) wakeSlot59(s,p->bodyA&4095);
    if (kind72(s,p->bodyB)==DYNAMIC72) wakeSlot59(s,p->bodyB&4095);
}
static int bind79(Space *s,PivotId73 id,Hooks79 h){
    int i=lookup73(s,id);if(!i || s->w.locked)return 0;
    Pivot73 *p=s->pivots->dense+i;if(h.law && !springKind79(p))return 0;
    if(!h.pre && !h.post && !h.law){if(!s->extensions)return 1;h.user=NULL;}
    if(!reserve79(s))return 0;
    wakeJoint59(s,p);
    Hooks79 *old=s->extensions->hooks+p->slot;
    s->extensions->posts+=(h.post!=NULL)-(old->post!=NULL);*old=h;return 1;
}
/* Body slots cannot be recycled while linked. One chain entry per opt-out,
   including duplicate pairs. A hash hit alone never proves suppression. */
static uint32_t pairKey79(unsigned a,unsigned b){return a<b?(a<<12)|b:(b<<12)|a;}
static unsigned bucket79(uint32_t key){return ((key>>12)*137+(key&4095))%(2*LIMIT);}
static int blocked79(const Space *s,int a,int b){
    const Extensions79 *e=s->extensions;if(!e || !e->blocked)return 0;
    uint32_t key=pairKey79(a,b);
    for(int k=e->head[bucket79(key)];k;k=e->next[k])if(e->pair[k]==key)return 1;
    return 0;
}
static void unblock79(Extensions79 *e,int k){
    if(!e->pair[k])return;
    uint16_t *link=e->head+bucket79(e->pair[k]);
    while(*link!=k)link=e->next+*link;
    *link=e->next[k];e->next[k]=0;e->pair[k]=0;e->blocked--;
}
static int collideBodies79(Space *s,PivotId73 id,int allow){
    int i=lookup73(s,id);if(!i || s->w.locked || (allow!=0 && allow!=1))return 0;
    const Pivot73 *p=s->pivots->dense+i;int k=p->slot;
    if(allow){if(s->extensions)unblock79(s->extensions,k);return 1;}
    if(!reserve79(s))return 0;
    Extensions79 *e=s->extensions;if(e->pair[k])return 1;
    uint32_t key=pairKey79(p->bodyA&4095,p->bodyB&4095);unsigned bucket=bucket79(key);
    e->pair[k]=key;e->next[k]=e->head[bucket];e->head[bucket]=k;e->blocked++;return 1;
}
static void release79(Extensions79 *e,int k){
    unblock79(e,k);e->posts-=e->hooks[k].post!=NULL;e->hooks[k]=(Hooks79){0};
}
/* Shared by public copies and stored impulses only. Zero carries no direction. */
static inline double impulseScalar81(double x){return x==0.0 ? 0.0 : x;}
static inline Vec impulseVector81(Vec j){return (Vec){impulseScalar81(j.x),impulseScalar81(j.y)};}
static Joint79 view79(const Space *s,const Pivot73 *p,double dt){
    enum JointKind79 kind;
    switch(p->kind){
        case LINEAR75:kind=!p->hi?PIVOT_KIND79:p->hi==p->lo?PIN_KIND79:SLIDE_KIND79;break;
        case MOTOR75:kind=MOTOR_KIND79;break;
        case ROTARY75:kind=ROTARY_KIND79;break;
        case RADIAL76:kind=RADIAL_KIND79;break;
        case TORSION76:kind=TORSION_KIND79;break;
        case GEAR77:kind=GEAR_KIND79;break;
        case RATCHET77:kind=RATCHET_KIND79;break;
        default:kind=GROOVE_KIND79;break;
    }
    Pose a=s->w.pose[p->a],b=s->w.pose[p->b];
    Joint79 v={.id=key73(s,p->slot),.a=p->bodyA,.b=p->bodyB,.kind=kind,.dt=dt,
        .positionA=a.p,.positionB=b.p,.angleA=a.angle,.angleB=b.angle,
        .velocityA=s->w.vel[p->a],.velocityB=s->w.vel[p->b]};
    if(p->kind==LINEAR75 || p->kind==GROOVE78)v.impulse=impulseVector81(p->impulse);
    else v.scalar=impulseScalar81(p->scalar);
    return v;
}
static void posts79(Space *s,double dt){
    Extensions79 *e=s->extensions;if(!e || !e->posts)return;
    for(int i=1;i<=s->pivots->count;i++){
        Pivot73 *p=s->pivots->dense+i;Hooks79 h=e->hooks[p->slot];
        if(h.post)h.post(h.user,view79(s,p,dt));
    }
}
static PivotId73 pivot73(Space *s,Id a,Id b,PivotSpec73 spec){
    PivotId73 none={0};
    if (!s || s->w.locked || a==b || !valid73(spec)) return none;
    int x=row54(s,a,0),y=row54(s,b,0);
    if (!x || !y || !writable72(s,x,y)) return none;
    Pivots73 *q=s->pivots;
    if (!q){
        q=calloc(1,sizeof *q);if (!q) return none;
        for(int i=1;i<LIMIT-1;i++) q->index[i]=-(i+1);
        q->head=1;s->pivots=q;
    }
    int k=q->head;if (!k) return none;
    q->head=-q->index[k];q->generation[k]++;
    q->index[k]=++q->count;
    q->dense[q->count]=(Pivot73){.bodyA=a,.bodyB=b,.spec=spec,.slot=k};
    wakeJoint59(s,q->dense+q->count);
    return key73(s,k);
}
static int editPivot73(Space *s,PivotId73 id,PivotSpec73 spec){
    int i=lookup73(s,id);if (!i || s->w.locked || !valid73(spec)) return 0;
    Pivot73 *p=s->pivots->dense+i;
    if(p->kind!=LINEAR75)return 0;
    p->lastAxis=(Vec){0};p->lastSide=p->side=0;p->scalar=0;
    wakeJoint59(s,p);
    p->spec=spec;p->impulse=p->warm=(Vec){0};p->lastDt=0;
    return 1;
}
static int dropPivot73(Space *s,PivotId73 id){
    int i=lookup73(s,id);if (!i || s->w.locked) return 0;
    Pivots73 *q=s->pivots;int k=q->dense[i].slot;
    wakeJoint59(s,q->dense+i);
    if(s->extensions)release79(s->extensions,k);
    q->dense[i]=q->dense[q->count--];q->index[q->dense[i].slot]=i;
    q->index[k]=0;
    if (q->generation[k]!=UINT32_MAX){q->index[k]=-q->head;q->head=k;}
    return 1;
}
static int impulse73(const Space *s,PivotId73 id,Vec *out){
    int i=lookup73(s,id);if (!i || !out) return 0;
    enum Row75 kind=s->pivots->dense[i].kind;
    if(kind!=LINEAR75 && kind!=GROOVE78)return 0;
    *out=impulseVector81(s->pivots->dense[i].impulse);return 1;
}
static int linked73(const Space *s,Id body){
    const Pivots73 *q=s->pivots;
    if (q) for(int i=1;i<=q->count;i++)
        if(q->dense[i].bodyA==body || q->dense[i].bodyB==body) return 1;
    return 0;
}
static Vec arm73(Vec u,Vec local){return add2(scale2(u,local.x),scale2(perp(u),local.y));}
#include "frame.h"
static Vec limit73(Vec v,double cap){
    if (isinf(cap)) return v;
    double m=fmax(fabs(v.x),fabs(v.y));if (!m) return v;
    Vec n={v.x/m,v.y/m};double radius=cap/sqrt(dot2(n,n));
    return m>radius?scale2(n,radius):v;
}
static inline Vec capped81(Vec j,double cap){
    if(cap==0.0)return (Vec){0};
    return impulseVector81(limit73(j,cap));
}
/* Prepare scratch only. Even after an early return the last successful history is intact. */
/* One shared typed handle. Zero/zero bounds use the full two-axis pivot. */
enum { SLACK74=0, PIN74=1, LOWER74=2, UPPER74=3 };
static int bounds74(double lo,double hi){return lo>=0 && lo<=hi && isfinite(hi);}
static PivotId73 slide74(Space *s,Id a,Id b,PivotSpec73 spec,double lo,double hi){
    if (!bounds74(lo,hi)) return (PivotId73){0};
    PivotId73 id=pivot73(s,a,b,spec);
    if(id.value){
        Pivot73 *p=s->pivots->dense+s->pivots->count;
        p->lo=lo;p->hi=hi;
    }
    return id;
}
static PivotId73 pin74(Space *s,Id a,Id b,PivotSpec73 spec,double length){
    return slide74(s,a,b,spec,length,length);
}
/* editPivot73 updates common parameters; this form also replaces the distance limits. */
static int editDistance74(Space *s,PivotId73 id,PivotSpec73 spec,double lo,double hi){
    if (!bounds74(lo,hi) || !editPivot73(s,id,spec)) return 0;
    Pivot73 *p=s->pivots->dense+lookup73(s,id);
    p->lo=lo;p->hi=hi;return 1;
}
static double clamp74(const Pivot73 *p,double j){
    if(p->side==SLACK74 || p->cap==0.0) return 0;
    double low=p->side==LOWER74?0:-p->cap, high=p->side==UPPER74?0:p->cap;
    return impulseScalar81(fmin(high,fmax(low,j)));
}
static Vec direction76(const Pivot73 *p,Vec delta){
    // Scale before normalization: even subnormal diagonal components need a unit direction.
    double m=fmax(fabs(delta.x),fabs(delta.y));
    Vec n=p->lastAxis;
    if(m){Vec u={delta.x/m,delta.y/m};n=scale2(u,1/sqrt(dot2(u,u)));}
    else if(!n.x && !n.y) n=(Vec){p->bodyA<p->bodyB?1:-1,0};
    return n;
}
static int prepareDistance74(Pivot73 *p,Vec delta,double im,double ka,double kb,double dt){
    if(!saneVec(delta)) return 0;
    double length=hypot(delta.x,delta.y);
    if(!isfinite(length)) return 0;
    Vec n=direction76(p,delta);
    p->axis=n;
    p->side=p->lo==p->hi?PIN74:length>=p->hi?UPPER74:
        p->lo>0 && length<=p->lo?LOWER74:SLACK74;
    if(!p->side){p->warm=(Vec){0};p->seed=0;return 1;}
    double r=cross(p->ra,n),t=cross(p->rb,n);
    double k=im+ka*r*r+kb*t*t;
    if(!(k>0 && isfinite(k) && isfinite(1/k)))return 0;
    p->inv=1/k;
    double error=length-(p->side==UPPER74?p->hi:p->lo);
    double bias=error*(expm1(-p->spec.rate*dt)/dt);
    p->cap=fmin(p->spec.maxForce,p->cap)*dt;
    double seed=p->side==p->lastSide && p->lastDt?p->scalar*(dt/p->lastDt):0;
    if(!isfinite(bias) || !isfinite(seed) || (isfinite(p->spec.maxForce) && !isfinite(p->cap)))return 0;
    p->bias=fmin(p->spec.maxBias,fmax(-p->spec.maxBias,bias));
    p->seed=clamp74(p,seed);p->warm=impulseVector81(scale2(n,p->seed));
    return 1;
}
/* Angular impulses are signed on B. Motor sign follows cpSimpleMotor: B-A = -rate. */
static int validAngular75(enum Row75 kind,Angular75 z){
    if(!isfinite(z.rate) || !(z.maxTorque>=0))return 0;
    if(kind==MOTOR75)return 1;
    return kind==ROTARY75 && isfinite(z.min) && isfinite(z.max) && z.min<=z.max &&
        z.rate>=0 && z.maxBias>=0;
}
static PivotId73 angular75(Space *s,Id a,Id b,enum Row75 kind,Angular75 z){
    if(!validAngular75(kind,z))return (PivotId73){0};
    PivotId73 id=pivot73(s,a,b,(PivotSpec73){0});
    if(id.value){
        Pivot73 *p=s->pivots->dense+s->pivots->count;
        p->kind=kind;p->angular=z;
    }
    return id;
}
static PivotId73 motor75(Space *s,Id a,Id b,double rate,double maxTorque){
    return angular75(s,a,b,MOTOR75,(Angular75){.rate=rate,.maxTorque=maxTorque});
}
static PivotId73 rotary75(Space *s,Id a,Id b,Angular75 z){
    return angular75(s,a,b,ROTARY75,z);
}
static int editAngular75(Space *s,PivotId73 id,enum Row75 kind,Angular75 z){
    int i=lookup73(s,id);
    if(!i || s->w.locked || !validAngular75(kind,z))return 0;
    Pivot73 *p=s->pivots->dense+i;if(p->kind!=kind)return 0;
    wakeJoint59(s,p);
    p->angular=z;p->lastDt=p->scalar=p->seed=0;p->lastSide=p->side=SLACK74;
    return 1;
}
static int editMotor75(Space *s,PivotId73 id,double rate,double maxTorque){
    return editAngular75(s,id,MOTOR75,(Angular75){.rate=rate,.maxTorque=maxTorque});
}
static int editRotary75(Space *s,PivotId73 id,Angular75 z){
    return editAngular75(s,id,ROTARY75,z);
}
static int angularImpulse75(const Space *s,PivotId73 id,double *out){
    int i=lookup73(s,id);if(!i || !out || (s->pivots->dense[i].kind!=MOTOR75 && s->pivots->dense[i].kind!=ROTARY75))return 0;
    *out=impulseScalar81(s->pivots->dense[i].scalar);return 1;
}
static int prepareAngular75(const Space *s,Pivot73 *p,double dt){
    Angular75 z=p->angular;
    p->side=PIN74; /* bilateral unless a one-sided stop is active */
    if(p->kind==MOTOR75)p->bias=-z.rate;
    else {
        double angle=s->w.pose[p->b].angle-s->w.pose[p->a].angle;
        if(!isfinite(angle))return 0;
        if(z.min!=z.max){
            if(angle<=z.min)p->side=LOWER74;
            else if(angle>=z.max)p->side=UPPER74;
            else {p->side=SLACK74;p->seed=p->bias=0;return 1;}
        }
        double err=angle-(p->side==UPPER74?z.max:z.min);
        double target=err*(expm1(-z.rate*dt)/dt);
        if(!isfinite(target))return 0;
        p->bias=fmin(z.maxBias,fmax(-z.maxBias,target));
    }
    double invI=s->mass[p->a].ii+s->mass[p->b].ii;
    if(!(invI>0 && isfinite(invI) && isfinite(1/invI)))return 0;
    p->inv=1/invI;p->cap=fmin(z.maxTorque,p->cap)*dt;
    double warm=p->lastSide==p->side && p->lastDt?p->scalar*(dt/p->lastDt):0;
    if(!isfinite(warm) || (isfinite(z.maxTorque) && !isfinite(p->cap)))return 0;
    p->seed=clamp74(p,warm);
    return 1;
}
/* Test the actual rounded velocity contribution, not the unscaled impulse.
   In particular, adding positive zero would change a stored negative zero. */
static inline void addVelocity82(double *value,double delta){
    if(delta!=0.0)*value+=delta;
}
static inline void subVelocity82(double *value,double delta){
    if(delta!=0.0)*value-=delta;
}
static void solveAngular75(Space *s,Pivot73 *p,double dt,int warm){
    int a=p->a,b=p->b;Motion *v=s->w.vel;double j;
    if(warm){
        p->lastDt=dt;p->lastSide=p->side;j=p->scalar=p->seed;
    }else{
        if(!p->side)return;
        double d=(p->bias-(v[b].w-v[a].w))*p->inv;
        double next=clamp74(p,p->scalar+d);
        j=next-p->scalar;p->scalar=next;
    }
    if(j==0)return;
    if(s->mass[a].kind==DYNAMIC72)subVelocity82(&v[a].w,j*s->mass[a].ii);
    if(s->mass[b].kind==DYNAMIC72)addVelocity82(&v[b].w,j*s->mass[b].ii);
}
/* limit is force for radial rows and torque for torsional rows. */
static int validSpring76(enum Row75 kind,Vec a,Vec b,Spring76 z){
    return (kind==TORSION76 || (kind==RADIAL76 && z.rest>=0)) && saneVec(a) && saneVec(b) &&
        isfinite(z.rest) && isfinite(z.stiffness) && z.stiffness>=0 &&
        isfinite(z.damping) && z.damping>=0 && z.limit>=0;
}
static void assignSpring76(Pivot73 *p,enum Row75 kind,Vec a,Vec b,Spring76 z){
    p->kind=kind;p->spring.localA=a;p->spring.localB=b;
    p->spring.rest=z.rest;p->spring.stiffness=z.stiffness;p->spring.damping=z.damping;
    p->limit=z.limit;p->lastDt=p->scalar=0;p->lastAxis=(Vec){0};
}
static PivotId73 createSpring76(Space *s,Id a,Id b,enum Row75 kind,Vec x,Vec y,Spring76 z){
    if(!validSpring76(kind,x,y,z))return (PivotId73){0};
    PivotId73 id=pivot73(s,a,b,(PivotSpec73){0});
    if(id.value)assignSpring76(s->pivots->dense+s->pivots->count,kind,x,y,z);
    return id;
}
static PivotId73 spring76(Space *s,Id a,Id b,Vec x,Vec y,Spring76 z){
    return createSpring76(s,a,b,RADIAL76,x,y,z);
}
static PivotId73 rotarySpring76(Space *s,Id a,Id b,Spring76 z){
    return createSpring76(s,a,b,TORSION76,(Vec){0},(Vec){0},z);
}
static int changeSpring76(Space *s,PivotId73 id,enum Row75 kind,Vec a,Vec b,Spring76 z){
    int i=lookup73(s,id);if(!i || s->w.locked || !validSpring76(kind,a,b,z))return 0;
    Pivot73 *p=s->pivots->dense+i;if(p->kind!=kind)return 0;
    wakeJoint59(s,p);
    assignSpring76(p,kind,a,b,z);return 1;
}
static int editSpring76(Space *s,PivotId73 id,Vec x,Vec y,Spring76 z){
    return changeSpring76(s,id,RADIAL76,x,y,z);
}
static int editRotarySpring76(Space *s,PivotId73 id,Spring76 z){
    return changeSpring76(s,id,TORSION76,(Vec){0},(Vec){0},z);
}
static int springImpulse76(const Space *s,PivotId73 id,double *out){
    int i=lookup73(s,id);if(!i || !out)return 0;
    const Pivot73 *p=s->pivots->dense+i;
    if(p->kind!=RADIAL76 && p->kind!=TORSION76)return 0;
    *out=impulseScalar81(p->scalar);return 1;
}
static int prepareSpring76(Space *s,Pivot73 *p,double dt){
    Pose a=s->w.pose[p->a],b=s->w.pose[p->b];
    Mass ma=s->mass[p->a],mb=s->mass[p->b];double coordinate,w;
    if(p->kind==RADIAL76){
        p->ra=lever59(s,&a,p->spring.localA);p->rb=lever59(s,&b,p->spring.localB);
        Vec delta=add2(sub2(b.p,a.p),sub2(p->rb,p->ra));
        if(!saneVec(delta))return 0;
        Vec n=p->axis=direction76(p,delta);
        double r=cross(p->ra,n),t=cross(p->rb,n);
        w=ma.im+mb.im+ma.ii*r*r+mb.ii*t*t;
        coordinate=hypot(delta.x,delta.y);
    }else{
        w=ma.ii+mb.ii;coordinate=b.angle-a.angle;
    }
    if(!isfinite(coordinate))return 0;
    Hooks79 *h=s->extensions?s->extensions->hooks+p->slot:NULL;
    if(h && h->law){
        Spring76 z={p->spring.rest,p->spring.stiffness,p->spring.damping,p->limit};
        double force=h->law(h->user,view79(s,p,dt),coordinate,z);
        if(!isfinite(force)){s->result.status=HOOK79;return 0;}
        p->bias=dt*force;p->drag=dt*z.damping;
    }else{
        double hk=dt*p->spring.stiffness;
        p->bias=-hk*(coordinate-p->spring.rest);p->drag=dt*(p->spring.damping+hk);
    }
    p->cap=fmin(p->limit,p->cap)*dt;
    double denom=1+w*p->drag;
    if(!(w>0 && isfinite(w) && isfinite(p->bias) && isfinite(denom)) ||
       (isfinite(p->limit) && !isfinite(p->cap)))return 0;
    p->inv=1/denom;return 1;
}
/* Select the last crossed tooth in increasing index order for either pitch sign.
   Division can round across a boundary. Certify the result against adjacent
   represented tooth locations rather than nudging the quotient by an epsilon. */
static int tooth77(double angle,double phase,double pitch,double *out){
    double k=floor((angle-phase)/pitch);
    for(int pass=0;pass<3;pass++){
        if(!(fabs(k)<0x1p52))return 0;
        double t=phase+k*pitch,lo=phase+(k-1)*pitch,hi=phase+(k+1)*pitch;
        if(!isfinite(t) || !isfinite(lo) || !isfinite(hi))return 0;
        if(!(pitch>0?(lo<t && t<hi):(lo>t && t>hi)))return 0;
        if(pitch>0?angle<t:angle>t){k--;continue;}
        if(pitch>0?angle>=hi:angle<=hi){k++;continue;}
        *out=t;return 1;
    }
    return 0;
}
static int validDrive77(const Space *s,Id a,Id b,enum Row75 kind,double q,Drive77 z,double *tooth){
    if(!s || s->w.locked || !isfinite(q) || !q || !isfinite(z.phase) || !isfinite(z.rate) ||
       z.rate<0 || !(z.maxBias>=0 && z.maxTorque>=0))return 0;
    *tooth=0;
    if(kind==GEAR77)return isfinite(1/q);
    if(kind!=RATCHET77)return 0;
    int x=row54(s,a,0),y=row54(s,b,0);
    return x && y && tooth77(s->w.pose[y].angle-s->w.pose[x].angle,z.phase,q,tooth);
}
static void assignDrive77(Pivot73 *p,enum Row75 kind,double q,Drive77 z,double tooth){
    p->kind=kind;p->drive.spec=z;p->drive.ratioOrPitch=q;
    p->drive.tooth=p->drive.proposed=tooth;p->lastDt=p->scalar=p->seed=0;
    p->lastSide=p->side=SLACK74;
}
static PivotId73 createDrive77(Space *s,Id a,Id b,enum Row75 kind,double q,Drive77 z){
    double tooth;if(!validDrive77(s,a,b,kind,q,z,&tooth))return (PivotId73){0};
    PivotId73 id=pivot73(s,a,b,(PivotSpec73){0});
    if(id.value)assignDrive77(s->pivots->dense+s->pivots->count,kind,q,z,tooth);
    return id;
}
static PivotId73 gear77(Space *s,Id a,Id b,double ratio,Drive77 z){
    return createDrive77(s,a,b,GEAR77,ratio,z);
}
static PivotId73 ratchet77(Space *s,Id a,Id b,double pitch,Drive77 z){
    return createDrive77(s,a,b,RATCHET77,pitch,z);
}
static int editDrive77(Space *s,PivotId73 id,enum Row75 kind,double q,Drive77 z){
    int i=lookup73(s,id);if(!i)return 0;
    Pivot73 *p=s->pivots->dense+i;double tooth;
    if(p->kind!=kind || !validDrive77(s,p->bodyA,p->bodyB,kind,q,z,&tooth))return 0;
    wakeJoint59(s,p);
    assignDrive77(p,kind,q,z,tooth);return 1;
}
static int editGear77(Space *s,PivotId73 id,double ratio,Drive77 z){return editDrive77(s,id,GEAR77,ratio,z);}
static int editRatchet77(Space *s,PivotId73 id,double pitch,Drive77 z){return editDrive77(s,id,RATCHET77,pitch,z);}
static int latch77(const Space *s,PivotId73 id,double *out){
    int i=lookup73(s,id);if(!i || !out || s->pivots->dense[i].kind!=RATCHET77)return 0;
    *out=s->pivots->dense[i].drive.tooth;return 1;
}
static int driveImpulse77(const Space *s,PivotId73 id,double *out){
    int i=lookup73(s,id);if(!i || !out)return 0;
    const Pivot73 *p=s->pivots->dense+i;if(p->kind!=GEAR77 && p->kind!=RATCHET77)return 0;
    /* Canonicalize only the copied API value, not stored impulse or motion. */
    *out=impulseScalar81(p->scalar);return 1;
}
static int prepareDrive77(const Space *s,Pivot73 *p,double dt){
    Drive77 z=p->drive.spec;double q=p->drive.ratioOrPitch;
    double a=s->w.pose[p->a].angle,b=s->w.pose[p->b].angle,err;
    if(p->kind==GEAR77){
        err=q*b-a-z.phase;p->invRatio=1/q;p->side=PIN74;
    }else{
        double delta=b-a,t;
        if(!tooth77(delta,z.phase,q,&t))return 0;
        p->drive.proposed=q>0?fmax(t,p->drive.tooth):fmin(t,p->drive.tooth);
        err=delta-p->drive.proposed;p->invRatio=1;
        p->side=q>0?(err<=0?LOWER74:SLACK74):(err>=0?UPPER74:SLACK74);
        if(!p->side){p->seed=p->bias=0;return 1;}
    }
    /* Normalize the Jacobian on B. The correction cap is in the original coordinate. */
    double rate=err*(expm1(-z.rate*dt)/dt);
    double w=s->mass[p->b].ii+s->mass[p->a].ii*p->invRatio*p->invRatio;
    if(!isfinite(rate) || !(w>0 && isfinite(w) && isfinite(1/w)))return 0;
    p->bias=fmax(-z.maxBias,fmin(z.maxBias,rate))*p->invRatio;
    p->inv=1/w;p->cap=dt*fmin(z.maxTorque,p->cap);
    int same=p->lastSide==p->side && p->drive.tooth==p->drive.proposed;
    double seed=same && p->lastDt?p->scalar*(dt/p->lastDt):0;
    if(!isfinite(p->bias) || !isfinite(seed) || (isfinite(z.maxTorque) && !isfinite(p->cap)))return 0;
    p->seed=clamp74(p,seed);return 1;
}
/* spec.localA and end are the two local endpoints on A, spec.localB the anchor on B. */
static int validGroove78(PivotSpec73 z,Vec end){
    Vec d=sub2(end,z.localA);
    return valid73(z) && saneVec(end) && saneVec(d) && (d.x!=0 || d.y!=0);
}
static PivotId73 groove78(Space *s,Id a,Id b,PivotSpec73 z,Vec end){
    if(!validGroove78(z,end))return (PivotId73){0};
    PivotId73 id=pivot73(s,a,b,z);
    if(id.value){
        Pivot73 *p=s->pivots->dense+s->pivots->count;
        p->kind=GROOVE78;p->end78=end;
    }
    return id;
}
static int editGroove78(Space *s,PivotId73 id,PivotSpec73 z,Vec end){
    int i=lookup73(s,id);if(!i || s->w.locked || !validGroove78(z,end))return 0;
    Pivot73 *p=s->pivots->dense+i;if(p->kind!=GROOVE78)return 0;
    wakeJoint59(s,p);
    p->spec=z;p->end78=end;p->lastDt=0;p->lastSide=p->side=0;p->impulse=p->warm=(Vec){0};
    return 1;
}
static int inward78(int side,double jt){
    return (side==LOWER74 && jt>=0) || (side==UPPER74 && jt<=0);
}
static int prepareGroove78(const Space *s,Pivot73 *p,double dt){
    Pose a=s->w.pose[p->a],b=s->w.pose[p->b];PivotSpec73 z=p->spec;
    Vec start=lever59(s,&a,z.localA),end=lever59(s,&a,p->end78),rb=p->rb=lever59(s,&b,z.localB);
    Vec d=sub2(end,start);double m=fmax(fabs(d.x),fabs(d.y));
    if(!saneVec(d) || !saneVec(rb) || !m)return 0;
    Vec unitAxis={d.x/m,d.y/m};
    Vec t=p->tangent78=scale2(unitAxis,1/sqrt(dot2(unitAxis,unitAxis))),n=perp(t);
    /* Measure from both endpoints, not against a rounded projected length. */
    Vec centers=sub2(b.p,a.p),u=add2(centers,sub2(rb,start)),v=add2(centers,sub2(rb,end));
    double x=dot2(u,t),y=dot2(v,t);if(!isfinite(x) || !isfinite(y))return 0;
    Vec error;
    if(x<=0){p->side=LOWER74;p->ra=start;error=u;}
    else if(y>=0){p->side=UPPER74;p->ra=end;error=v;}
    else{
        p->side=SLACK74;p->ra=add2(start,scale2(t,x));error=scale2(n,dot2(u,n));
    }
    Mass ma=s->mass[p->a],mb=s->mass[p->b];double im=ma.im+mb.im;
    double at=cross(p->ra,t),an=cross(p->ra,n),bt=cross(rb,t),bn=cross(rb,n);
    /* K in guide coordinates. Keep K_nn for the released one-row solve. */
    p->xx=im+ma.ii*at*at+mb.ii*bt*bt;p->xy=ma.ii*at*an+mb.ii*bt*bn;
    p->yy=im+ma.ii*an*an+mb.ii*bn*bn;
    if(!(p->yy>0 && isfinite(p->yy) && isfinite(p->xy) && isfinite(p->xx)))return 0;
    if(p->side){
        double det=p->xx*p->yy-p->xy*p->xy;
        if(!(det>0 && isfinite(det) && isfinite(1/det)))return 0;
        p->scalar=1/det;
    }
    p->cap=fmin(z.maxForce,p->cap)*dt;
    Vec bias=scale2(error,expm1(-z.rate*dt)/dt);
    Vec seed=p->lastDt?scale2(p->impulse,dt/p->lastDt):(Vec){0};
    if(!saneVec(bias) || !saneVec(seed) || (isfinite(z.maxForce) && !isfinite(p->cap)))return 0;
    if(p->side!=p->lastSide || !inward78(p->side,dot2(t,seed)))seed=scale2(n,dot2(n,seed));
    if(!saneVec(seed))return 0;
    p->target=limit73(bias,z.maxBias);p->warm=capped81(seed,p->cap);return 1;
}
static int preparePivots73(Space *s,double dt){
    Pivots73 *q=s->pivots;World *w=&s->w;
    for(int i=1;i<=q->count;i++){
        Pivot73 *p=q->dense+i;
        int a=p->a=row54(s,p->bodyA,0),b=p->b=row54(s,p->bodyB,0);
        if(!a || !b) return 0;
        p->cap=INFINITY;
        if(s->extensions){
            Hooks79 h=s->extensions->hooks[p->slot];
            if(h.pre){
                p->cap=h.pre(h.user,view79(s,p,dt));
                if(!(p->cap>=0) || (isfinite(p->cap) && !isfinite(p->cap*dt))){s->result.status=HOOK79;return 0;}
            }
        }
        if(p->kind==GROOVE78){
            if(!prepareGroove78(s,p,dt))return 0;
            continue;
        }
        if(p->kind==GEAR77 || p->kind==RATCHET77){
            if(!prepareDrive77(s,p,dt))return 0;
            continue;
        }
        if(p->kind==RADIAL76 || p->kind==TORSION76){
            if(!prepareSpring76(s,p,dt))return 0;
            continue;
        }
        if(p->kind!=LINEAR75){
            if(!prepareAngular75(s,p,dt))return 0;
            continue;
        }
        PivotSpec73 z=p->spec;
        Pose x=w->pose[a],y=w->pose[b];
        Vec r=p->ra=lever59(s,&x,z.localA),t=p->rb=lever59(s,&y,z.localB);
        Vec delta=add2(sub2(y.p,x.p),sub2(t,r));
        double im=s->mass[a].im+s->mass[b].im,ka=s->mass[a].ii,kb=s->mass[b].ii;
        if(p->hi>0){
            if(!prepareDistance74(p,delta,im,ka,kb,dt))return 0;
            continue;
        }
        double xx=im+ka*r.y*r.y+kb*t.y*t.y,yy=im+ka*r.x*r.x+kb*t.x*t.x;
        double xy=-ka*r.x*r.y-kb*t.x*t.y;
        double det=xx*yy-xy*xy;
        if (!(det>0 && isfinite(det)) || !saneVec(delta)) return 0;
        p->xx=yy/det;p->xy=-xy/det;p->yy=xx/det;
        p->cap=fmin(z.maxForce,p->cap)*dt;
        Vec bias=scale2(delta,expm1(-z.rate*dt)/dt);
        Vec warm=p->lastDt?scale2(p->impulse,dt/p->lastDt):(Vec){0};
        if (!isfinite(p->xx) || !isfinite(p->xy) || !isfinite(p->yy) ||
            !saneVec(bias) || !saneVec(warm) || (isfinite(z.maxForce) && !isfinite(p->cap))) return 0;
        p->target=limit73(bias,z.maxBias);p->warm=capped81(warm,p->cap);
    }
    return 1;
}
static inline void apply73(Space *s,int i,Vec r,Vec j){
    Mass m=s->mass[i];if (m.kind!=DYNAMIC72) return;
    Motion *v=s->w.vel+i;
    addVelocity82(&v->v.x,j.x*m.im);
    addVelocity82(&v->v.y,j.y*m.im);
    addVelocity82(&v->w,m.ii*cross(r,j));
}
static inline Vec speed73(Motion v,Vec r){return add2(v.v,scale2(perp(r),v.w));}

static void solveSpring76(Space *s,Pivot73 *p,double dt,int warm){
    int radial=p->kind==RADIAL76,a=p->a,b=p->b;
    if(warm){
        /* A new step starts cold, only after all fallible preparation has succeeded. */
        if(radial)p->lastAxis=p->axis;
        p->lastDt=dt;p->scalar=0;return;
    }
    Motion *v=s->w.vel;
    double u=radial?dot2(sub2(speed73(v[b],p->rb),speed73(v[a],p->ra)),p->axis):v[b].w-v[a].w;
    /* Eliminate the speed change w*dj from j+dj = bias - drag*(u+w*dj). */
    double next=p->scalar+(p->bias-p->drag*u-p->scalar)*p->inv;
    next=p->cap==0.0?0.0:impulseScalar81(fmax(-p->cap,fmin(next,p->cap)));
    double dj=next-p->scalar;p->scalar=next;if(dj==0)return;
    if(radial){
        apply73(s,a,p->ra,scale2(p->axis,-dj));apply73(s,b,p->rb,scale2(p->axis,dj));
    }else{
        if(s->mass[a].kind==DYNAMIC72)subVelocity82(&v[a].w,dj*s->mass[a].ii);
        if(s->mass[b].kind==DYNAMIC72)addVelocity82(&v[b].w,dj*s->mass[b].ii);
    }
}

static void solveDrive77(Space *s,Pivot73 *p,double dt,int warm){
    int a=p->a,b=p->b;Motion *v=s->w.vel;double j;
    if(warm){
        p->drive.tooth=p->drive.proposed;p->lastSide=p->side;p->lastDt=dt;
        j=p->scalar=p->seed;
    }else{
        if(!p->side)return;
        double rel=v[b].w-v[a].w*p->invRatio;
        double next=clamp74(p,p->scalar+(p->bias-rel)*p->inv);
        j=next-p->scalar;p->scalar=next;
    }
    if(j==0)return;
    if(s->mass[a].kind==DYNAMIC72)subVelocity82(&v[a].w,j*(s->mass[a].ii*p->invRatio));
    if(s->mass[b].kind==DYNAMIC72)addVelocity82(&v[b].w,j*s->mass[b].ii);
}

static void solveGroove78(Space *s,Pivot73 *p,double dt,int warm){
    Vec j;
    if(warm){
        p->lastSide=p->side;p->lastDt=dt;j=p->impulse=p->warm;
    }else{
        Vec t=p->tangent78,n=perp(t);
        Vec rel=sub2(speed73(s->w.vel[p->b],p->rb),speed73(s->w.vel[p->a],p->ra));
        Vec diff=sub2(p->target,rel);
        double ot=dot2(p->impulse,t),on=dot2(p->impulse,n),dn=dot2(diff,n);
        double jt=0,jn=0;
        if(p->side){
            double dx=dot2(diff,t);
            jt=ot+(p->yy*dx-p->xy*dn)*p->scalar;
            jn=on+(p->xx*dn-p->xy*dx)*p->scalar;
        }
        if(!inward78(p->side,jt)){
            /* Remove the accumulated tangent, including its effect on normal speed. */
            jt=0;jn=on+(dn+p->xy*ot)/p->yy;
        }
        Vec next=capped81(add2(scale2(t,jt),scale2(n,jn)),p->cap);
        j=sub2(next,p->impulse);p->impulse=next;
    }
    apply73(s,p->a,p->ra,scale2(j,-1));apply73(s,p->b,p->rb,j);
}
static void sweep73(Space *s,double dt,int warm){
    Pivots73 *q=s->pivots;
    for(int i=1;i<=q->count;i++){
        Pivot73 *p=q->dense+i;Vec j;
        if(s->sleepTime && inactive59(s,p->a,p->b))continue;
        if(p->kind==GROOVE78){solveGroove78(s,p,dt,warm);continue;}
        if(p->kind==GEAR77 || p->kind==RATCHET77){solveDrive77(s,p,dt,warm);continue;}
        if(p->kind==RADIAL76 || p->kind==TORSION76){solveSpring76(s,p,dt,warm);continue;}
        if(p->kind!=LINEAR75){solveAngular75(s,p,dt,warm);continue;}
        if(p->hi>0){
            if(warm){
                p->lastAxis=p->axis;p->lastSide=p->side;p->lastDt=dt;
                p->scalar=p->seed;j=p->impulse=p->warm;
            }else{
                if(!p->side)continue;
                Vec rel=sub2(speed73(s->w.vel[p->b],p->rb),speed73(s->w.vel[p->a],p->ra));
                double d=(p->bias-dot2(rel,p->axis))*p->inv;
                double next=clamp74(p,p->scalar+d);
                j=scale2(p->axis,next-p->scalar);
                p->scalar=next;p->impulse=impulseVector81(scale2(p->axis,next));
            }
            if(!p->side)continue;
        }
        else if (warm){j=p->impulse=p->warm;p->lastDt=dt;}
        else {
            Vec rel=sub2(speed73(s->w.vel[p->b],p->rb),speed73(s->w.vel[p->a],p->ra));
            Vec v=sub2(p->target,rel);
            Vec d={p->xx*v.x+p->xy*v.y,p->xy*v.x+p->yy*v.y};
            Vec next=capped81(add2(p->impulse,d),p->cap);
            j=sub2(next,p->impulse);p->impulse=next;
        }
        apply73(s,p->a,p->ra,scale2(j,-1));apply73(s,p->b,p->rb,j);
    }
}
#if SCOPED192
#include "scoped.h"
#endif
static int dropBody54(Space *s, Id id) {
    World *w = &s->w;
    int i = row54(s, id, 0);
    if (!i || w->locked || s->mass[i].children || linked73(s,id))
        return 0;
    if (s->mass[i].kind==DYNAMIC72 && (!velocity70(s,id,NULL,NULL) || !setLoad71(s,id,(Load71){0}))) return 0;
    int k = w->pose[i].id, last = w->count--;
    s->rest[k]=(Rest59){0};
    if (i != last) {
        w->pose[i] = w->pose[last];
        w->vel[i] = w->vel[last];
        s->mass[i] = s->mass[last];
        w->index[w->pose[i].id] = i;
    }
    w->index[k] = 0;
    if (w->gen[k] != UINT32_MAX) {
        w->freeNext[k] = w->freeHead;
        w->freeHead = k;
    }
#if SCOPED192
    /* Childless owner: historical block row indices are not used by warm start. */
    invalidate13(w);
#else
    flush(w);
#endif
    return 1;
}
static int policy54(Space *s, Policy fn, void *ctx) {
    if (s->w.locked || s->life)
        return 0;
    s->policy = fn;
    s->context = ctx;
    return 1;
}
static Pair pair54(const Space *s, int x, int y) {
    int a = x ? s->child[s->index[x]].owner : 0, b = s->child[s->index[y]].owner;
    return (Pair){id54(s, 0, a), id54(s, 0, b), id54(s, 1, x), id54(s, 1, y)};
}
/* Unordered sensor identity is canonical by stable shape slot, not dense order. */
static int has54(const Set54 *set, int x, int y) {
    for (int k = set->head[y]; k; k = set->contact[k - 1].link)
        if (set->contact[k - 1].a == x)
            return 1;
    return 0;
}
static int overlap54(Set54 *set, int x, int y) {
    if (set->count == CONTACTS)
        return 0;
    if (x > y) {
        int t = x;
        x = y;
        y = t;
    }
    set->contact[set->count++] = (Overlap){x, y, set->head[y]};
    set->head[y] = set->count;
    return 1;
}
static void reset54(Set54 *set) {
    set->count = 0;
    memset(set->head, 0, sizeof set->head);
}
#include "stage.h"
#include "islands.h"
static int velocities70(Space *s,double dt) {
    if (s->pivots && !preparePivots73(s,dt)) {
        flush(&s->w);s->stats=(Counts){0};if(s->result.status!=HOOK79)s->result.status=PIVOT73;return 0;
    }
    World *w=&s->w;
    Updates70 *u=s->updates;
    if(s->sleepTime) islands59(s,dt);
    if (s->retention==1 && (!u || (!u->active && !u->loaded))) {
        for (int i=1;i<=w->count;i++) if(s->mass[i].kind==DYNAMIC72 && !s->rest[w->pose[i].id].asleep) w->vel[i].v.y+=w->gravity*dt;
    } else {
        double k=s->retention==1?1:pow(s->retention,dt);
        if (!isfinite(k)) goto invalid;
        for (int i=1;i<=w->count;i++) {
            Pose p=w->pose[i];
            if (s->mass[i].kind!=DYNAMIC72 || s->rest[p.id].asleep) continue;
            Binding70 b=u->slot[p.id];
            Input70 in={id54(s,0,p.id),p.p,p.angle,w->vel[i],s->mass[i].im,s->mass[i].ii,
                        {0,w->gravity},dt,u->load[p.id],k};
            Motion m=b.fn ? b.fn(b.user,in) : default70(in);
            if (!saneVec(m.v) || !isfinite(m.w)) goto invalid;
            u->next[i]=m;
        }
        for (int i=1;i<=w->count;i++) if(s->mass[i].kind==DYNAMIC72 && !s->rest[w->pose[i].id].asleep) w->vel[i]=u->next[i];
        if (u->loaded) {
            for (int i=1;i<=w->count;i++) u->load[w->pose[i].id]=(Load71){0};
            u->loaded=0;
        }
    }
    commit55(s);
    return 1;
invalid:
    s->result.status=VELOCITY70;
    flush(w);
    s->stats=(Counts){0};
    return 0;
}

typedef struct {
    uint32_t word[CONTACTS];
    unsigned char floorTag[LIMIT];
    Manifold value[LIMIT];
    unsigned len, overflow, saved, neighbors, self, filtered;
} Tape66;
_Static_assert(sizeof(Tape66)<=112*LIMIT+64,"tracked budget");
typedef struct { double mu, restitution; Vec relativeSurface; } Material59;
/* Optional locked solid callbacks. Manifold points are relative to body A (body B for floor). */
typedef struct {
    Pair pair;
    Manifold m;
    int predictive, first;
} Visit59;
typedef struct {
    Pair pair;
    Vec n, onB;
    double normal[2], tangent, mu;
    int count, predictive;
    double energy;
} Post59;
typedef struct {
    void *user;
    int (*begin)(void *, Visit59);
    int (*pre)(void *, Visit59, int ignored, double *mu);
    void (*post)(void *, Post59);
    void (*end)(void *, Pair, enum Reason);
    void (*material)(void *, Visit59, Material59 *);
    Manifold (*contact)(void *, Visit59);
    void (*sensor)(void *,Visit59);
} Hooks59;
/* Slots stay directed for notification; lookup is unordered. Mutation unlinks before reuse. */
typedef struct {
    uint16_t x, y, next;
    uint8_t ignored, predictive;
} Entry59;
_Static_assert(CONTACTS <= UINT16_MAX, "one-based chains");
typedef struct {
    int count;
    uint16_t head[LIMIT];
    uint32_t generation[LIMIT];
    Entry59 list[CONTACTS];
} Set59;
typedef struct Life59 {
    Hooks59 hooks;
    int active;
    Set59 sets[2];
    int slot[CONTACTS];
    Tape66 scratch;
} Life59;
static int track59(Space *s, Hooks59 hooks) {
    if (s->w.locked || s->life || s->policy)
        return 0;
    Life59 *l = calloc(1, sizeof *l);
    if (!l)
        return 0;
    l->hooks = hooks;
    s->life = l;
    return 1;
}
static void clear59(Set59 *set) {
    set->count = 0;
    memset(set->head, 0, sizeof set->head);
}
static const Entry59 *find59(const Space *s, const Set59 *set, int x, int y) {
    if (set->generation[x] != s->generation[x] || set->generation[y] != s->generation[y])
        return NULL;
    for (int k = set->head[x > y ? x : y]; k;) {
        const Entry59 *e = &set->list[k - 1];
        if ((e->x == x && e->y == y) || (e->x == y && e->y == x))
            return e;
        k = e->next;
    }
    return NULL;
}
static void add59(const Space *s, Set59 *set, Entry59 e) {
    int key = e.x > e.y ? e.x : e.y;
    set->generation[e.x] = s->generation[e.x];
    set->generation[e.y] = s->generation[e.y];
    e.next = set->head[key];
    set->list[set->count++] = e;
    set->head[key] = set->count;
}
static void retire59(Space *s, int slot, enum Reason reason) {
    Life59 *l = s->life;
    if (!l)
        return;
    Set59 *before = l->sets + l->active, *after = l->sets + !l->active;
    clear59(after);
    s->w.locked = 1;
    for (int i = 0; i < before->count; i++) {
        Entry59 e = before->list[i];
        if (e.x != slot && e.y != slot)
            add59(s, after, e);
        else if (l->hooks.end)
            l->hooks.end(l->hooks.user, pair54(s, e.x, e.y), reason);
    }
    l->active ^= 1;
    s->w.locked = 0;
}

/* All or nothing drain. Negative result is required capacity; INT_MIN means locked. */
static int drain54(Space *s, Event *out, int cap) {
    if (s->w.locked)
        return INT_MIN;
    Sensors *q = s->sensor;
    if (!q || !q->count)
        return 0;
    int n = q->count;
    if (!out || cap < n)
        return -n;
    memcpy(out, q->events, n * sizeof(Event));
    q->count = 0;
    return n;
}
static int validate54(Spec54 *p) {
    Shape g = p->geometry;
    if (!(p->restitution >= 0 && isfinite(p->restitution)) || !saneVec(p->surface)) return 0;
    if (!saneVec(p->offset) || !(g.mu >= 0 && isfinite(g.mu)) || g.n < 0 || g.n > MAXV ||
        (p->sensor != 0 && p->sensor != 1))
        return 0;
    if (!g.n) {
        if (!(g.radius > 0 && isfinite(g.radius)))
            return 0;
        p->geometry = disk(g.radius, 1, g.mu);
    } else {
        for (int j = 0; j < g.n; j++)
            if (!saneVec(g.v[j]))
                return 0;
        if (g.n == 2) {
            if (g.v[0].x != -g.v[1].x || g.v[0].y != -g.v[1].y) return 0;
            p->geometry = segment59(g.v[1],g.bevel,g.mu);
        } else p->geometry = rounded59(polygon(g.v,g.n,1,g.mu),g.bevel);
    }
    g = p->geometry;
    return g.radius > 0 && g.radius <= 1e6 && g.ii > 0 && isfinite(g.ii);
}
static int reserve54(Space *s,int sensor){
    if(!sensor || s->sensor) return 1;
    Sensors *q=calloc(1,sizeof *q);
    if(!q)return 0;
    if(s->capacity && !(q->events=malloc(sizeof(Event)*s->capacity))){free(q);return 0;}
    s->sensor=q;
    return 1;
}
static void install54(Space *s, int i, Spec54 p) {
    Child *c = s->child + i;
    c->local = p.offset;
    c->filter = p.filter;
    c->sensor = p.sensor;
    c->restitution = p.restitution;
    c->surface = p.surface;
    s->w.shape[i] = p.geometry;
    s->w.radius = fmax(s->w.radius, p.geometry.radius);
#if !SCOPED192
    flush(&s->w);
#endif
}
static Id attach54(Space *s, Id owner, Spec54 p) {
    int b = row54(s, owner, 0), slot = s->free;
    if (s->w.locked || !b || !slot || !validate54(&p) || !reserve54(s, p.sensor))
        return 0;
    int i = ++s->count;
    s->free = s->next[slot];
    s->index[slot] = i;
    s->generation[slot]++;
    s->child[i] = (Child){.slot = slot, .owner = s->w.pose[b].id};
    s->mass[b].children++;
    wakeSlot59(s,s->w.pose[b].id);
    install54(s, i, p);
#if SCOPED192
    /* Free slots have no reachable lanes (initially empty or pruned on detach). */
    invalidate13(&s->w);
#endif
    return id54(s, 1, slot);
}
static int edit54(Space *s, Id id, Spec54 p) {
    if(s->w.locked)return 0;
    start55(s);
    int i = row54(s, id, 1);
    if (s->w.locked || !i || !validate54(&p) || !reserve54(s, p.sensor) ||
        !end54(s, s->child[i].slot, EDIT54))
        return 0;
    retire59(s,s->child[i].slot,EDIT54);
    wakeSlot59(s,s->child[i].owner);
    install54(s, i, p);
#if SCOPED192
    invalidateShape192(s, s->child[i].slot);
#endif
    return 1;
}
static int detach54(Space *s, Id id) {
    if(s->w.locked)return 0;
    start55(s);
    int i = row54(s, id, 1);
    if (s->w.locked || !i)
        return 0;
    Child c = s->child[i];
    if (!end54(s, c.slot, REMOVE54))
        return 0;
    retire59(s,c.slot,REMOVE54);
    wakeSlot59(s,c.owner);
    s->mass[s->w.index[c.owner]].children--;
    int last = s->count--;
    s->child[i] = s->child[last];
    s->w.shape[i] = s->w.shape[last];
    s->index[s->child[i].slot] = i;
    s->index[c.slot] = 0;
    if (s->generation[c.slot] != UINT32_MAX) {
        s->next[c.slot] = s->free;
        s->free = c.slot;
    }
#if SCOPED192
    invalidateShape192(s, c.slot);
#else
    flush(&s->w);
#endif
    return 1;
}
static inline int remember54(Space *s, Bank *bank, int x, int y, int slot) {
    World *w=&s->w;
    Bank *prev = &w->bank[!(w->epoch & 1)];
    bank->other[slot] = x;
    bank->link[slot] = bank->head[y];
    bank->head[y] = slot + 1;
    bank->generation[x] = s->generation[x];
    bank->generation[y] = s->generation[y];
    if (prev->generation[x] != s->generation[x] || prev->generation[y] != s->generation[y])
        return -1;
    for (int l = prev->head[y]; l; l = prev->link[l - 1])
        if (prev->other[l - 1] == x)
            return l - 1;
    return -1;
}
static inline int pack58(Space *s,int a,int b,int x,int y,Manifold *m,double invDt,Material59 mat){
    double mu=mat.mu;
    if (!(mat.restitution>=0 && isfinite(mat.restitution)) || !saneVec(mat.relativeSurface)) return 0;
    World *w=&s->w;
    if (!(mu >= 0 && isfinite(mu)))
        return 0;
    unsigned avail = ~(w->mask[a] | w->mask[b]);
    if (!avail)
        return 0;
    unsigned color = __builtin_ctz(avail);
    if (s->mass[a].kind==DYNAMIC72)
        w->mask[a] |= 1u << color;
    if (s->mass[b].kind==DYNAMIC72) w->mask[b] |= 1u << color;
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
        ia = s->mass[a].im;
        ib = s->mass[b].im;
        ka = s->mass[a].ii;
        kb = s->mass[b].ii;
        p->ib.x[i] = ib;
        p->ka.x[i] = ka;
        p->kb.x[i] = kb;
    }
    p->nx.x[i] = n.x;
    p->ny.x[i] = n.y;
    p->mu.x[i] = mu;
    p->elasticity.x[i]=mat.restitution;
    p->surface.x[i] = dot2(t,mat.relativeSurface);
    if (!isfinite(p->surface.x[i])) return 0;
    p->ia.x[i] = ia;
    int found = remember54(s, bank, x, y, ix * WIDTH + i), off = found < 0 ? 0 : found, j = off % WIDTH;
    Block *old = &w->bank[!(w->epoch & 1)].blocks[off / WIDTH];
    int warm = found >= 0 && old->face[j] == p->face[i] && old->nx.x[j] * n.x + old->ny.x[j] * n.y > .98;
#ifdef TRACE192
    TRACE192(s, x, y, ix * WIDTH + i, found, warm);
#endif
#if PROBE
    if (warm)
        w->reused++;
#endif
    s->stats.warm+=warm; s->stats.solved++;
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
            if (mat.restitution && g<=0) {
                Motion va=w->vel[a], vb=w->vel[b];
                double vn=dot2(n,sub2(vb.v,va.v))+rb*vb.w-ra*va.w;
                double bounce=-mat.restitution*vn;
                if (!isfinite(bounce)) return 0;
                z->target.x[i]=fmax(z->target.x[i],bounce);
            }
            z->lambda.x[i] = warm ? old->row[r].lambda.x[j] : 0;
            sum += z->lambda.x[i];
        } else
            z->a.x[i] = z->b.x[i] = z->inv.x[i] = z->target.x[i] = z->lambda.x[i] = 0;
    }
    double jt = warm ? old->jt.x[j] : 0, cap = mu * sum;
    p->jt.x[i] = jt > cap ? cap : jt < -cap ? -cap : jt;
#ifdef SEED192
    SEED192(s, x, y, p, i);
#endif
    return 1;
}

#include "measure.h"
static inline int prepare54(Space *s,int a,int b,int x,int y,Manifold *m,double invDt,Material59 mat){
    START58();
    int ok=pack58(s,a,b,x,y,m,invDt,mat);
    END58(packTime);
    return ok;
}
#include "dispatch.h"
static void integrate54(Space *s,double dt,int iterations){
#if DETAIL
    prep193(s,dt,iterations);
#endif
    World *w=&s->w;
    solve58(s,dt,iterations);
    for (int i = 1; i <= w->count; i++) {
        Pose *p = w->pose + i;
        if (s->mass[i].kind==STATIC72) continue;
        if (s->rest[p->id].asleep) { w->vel[i]=(Motion){0}; continue; }
        Motion z = w->vel[i];
        Mass *mass=s->mass+i;
        if(mass->position) {
            Frame59 f={origin59(s,i),p->angle};
            f=mass->position(mass->positionUser,id54(s,0,p->id),f,z,dt);
            Vec u={cos(f.angle),sin(f.angle)}, center=add2(f.origin,arm73(u,mass->center));
            // Invalid custom output falls back to ordinary integration.
            if(saneVec(center) && isfinite(f.angle)) {
                p->p=center; p->angle=f.angle; p->u=u; continue;
            }
        }
        p->p = add2(p->p, scale2(z.v, dt));
        p->angle += z.w * dt;
        p->u = (Vec){cos(p->angle), sin(p->angle)};
    }
    posts79(s,dt);
}

#ifndef SEEN196
#define SEEN196(pass,i,j) ((void)0)
#endif
#ifndef TRACE54
#define TRACE54(i, j) ((void)0)
#endif
static int allowed54(Filter a, Filter b) {
    return !(a.group && a.group == b.group) && (a.mask & b.category) && (b.mask & a.category);
}
#ifndef COUNT56
#define COUNT56(key) ((void)0)
#endif
static int eligible72(const Space *s,const Child *a,const Child *b) {
    return allowed54(a?a->filter:everyone,b->filter) &&
        (!a || !blocked79(s,a->owner,b->owner)) &&
        (s->mass[s->w.index[b->owner]].kind!=STATIC72 ||
         (a && s->mass[s->w.index[a->owner]].kind!=STATIC72));
}
/* T's fresh search, not its hint table: capacity refusal may dirty only scratch. */
static int observe55(Space *s, int i, int j, const Manifold *m) {
    if (m->gap[0] > 0 && (m->count == 1 || m->gap[1] > 0))
        return 1;
    Sensors *q = s->sensor;
    if (!overlap54(&q->sets[!q->current], s->child[i].slot, s->child[j].slot)) {
        s->result.status = SET55;
        return 0;
    }
    if(s->life && s->life->hooks.sensor) {
        int x=s->child[i].slot,y=s->child[j].slot;
        Visit59 v={.pair=pair54(s,x,y),.m=*m,
            .first=!has54(q->sets+q->current,x<y?x:y,x<y?y:x)};
        Vec arm=s->child[i?i:j].arm;
        for(int k=0;k<m->count;k++) v.m.point[k]=add2(m->point[k],arm);
        s->life->hooks.sensor(s->life->hooks.user,v);
    }
    s->pre.overlaps++;
    return 1;
}
static int preflight55(Space *s) {
    World *w = &s->w;
    const double skin = .015, scale = 1 / (2 * w->radius + 2 * skin);
    Sensors *q=s->sensor;
    q->tape.len=q->tape.overflow=q->tape.self=q->tape.filtered=0;
    reset54(&s->sensor->sets[!s->sensor->current]);
    memset(w->grid, 0, sizeof w->grid);
    for (int j = 1; j <= s->count; j++) {
        Child *b = s->child + j;
        Pose *p = w->pose + w->index[b->owner];
        Manifold m = {0};
        s->pre.shapes++;
        b->arm = lever59(s,p,b->local);
        b->center = add2(p->p, b->arm);
        orient(w->hull + j, w->shape + j, p->u);
        double x = b->center.x * scale, y = b->center.y * scale;
        if (!(fabs(x) < 2147483645. && fabs(y) < 2147483645.))
            return 0;
        if (b->sensor && w->floorOn && eligible72(s,NULL,b) &&
            plane(w->hull + j, b->center.y, skin, &m) && !observe55(s, 0, j, &m))
            return 0;
        int cx = w->gx[j] = (int)floor(x), cy = w->gy[j] = (int)floor(y);
        for (int u = cx - 1; u <= cx + 1; u++)
            for (int v = cy - 1; v <= cy + 1; v++)
                for (int i = w->grid[bucket(u, v)]; i; i = w->next[i]) {
                    if (w->gx[i] != u || w->gy[i] != v)
                        continue;
                    s->pre.neighbors++;
                    Child *a = s->child + i;
                    if(a->owner==b->owner){q->tape.self++;continue;}
                    if(!eligible72(s,a,b)){q->tape.filtered++;continue;}
                    unsigned tag=0;
                    if(a->sensor||b->sensor){
                        s->pre.queries++;
                        unsigned code=0;
                        int hit=search13(&code,w->hull+i,w->hull+j,sub2(b->center,a->center),skin,&m);
                        if(hit && !observe55(s,i,j,&m))return 0;
                        if(!w->hull[i].n||!w->hull[j].n)
                            tag=!hit ? 1 : m.gap[0]>0 ? 2 : 3;
                    }
                    if(q->tape.len<CONTACTS){
                        q->tape.entry[q->tape.len++]=i|(j<<12)|(tag<<24);
                        COUNT56(writes);
                    }else q->tape.overflow=1;
                }
        unsigned k = bucket(cx, cy);
        w->next[j] = w->grid[k];
        w->grid[k] = j;
    }
    return diff55(s);
}

static int visit59(Space *s, int x, int y, Manifold *m, double invDt, Material59 mat) {
    Life59 *l = s->life;
    Hooks59 h = l->hooks;
    Set59 *next = l->sets + !l->active;
    if (next->count >= CONTACTS)
        return 0;
    const Entry59 *prior = find59(s, l->sets + l->active, x, y);
    Visit59 v = {.pair = pair54(s, x, y), .predictive = m->gap[0] > 0 && (m->count == 1 || m->gap[1] > 0)};
    v.m.n = m->n;
    v.m.face = m->face;
    v.m.count = m->count;
    for (int i = 0; i < m->count; i++) {
        v.m.point[i] = m->point[i];
        v.m.gap[i] = m->gap[i];
    }
    v.first=!prior;
    int ignored = prior ? prior->ignored : h.begin && !h.begin(h.user, v);
    int allowed = !h.pre || h.pre(h.user, v, ignored, &mat.mu);
    if (allowed && !ignored && h.contact) {
        Manifold edit=h.contact(h.user,v);
        if (edit.count!=m->count || !saneVec(edit.n) || fabs(dot2(edit.n,edit.n)-1)>1e-10) return 0;
        for (int i=0;i<edit.count;i++)
            if (!saneVec(edit.point[i]) || !isfinite(edit.gap[i])) return 0;
        edit.face=m->face;
        v.m=*m=edit;
        v.predictive=edit.gap[0]>0 && (edit.count==1 || edit.gap[1]>0);
    }
    int ix = next->count;
    l->slot[ix] = -1;
    add59(s, next, (Entry59){.x = x, .y = y, .ignored = ignored, .predictive = v.predictive});
    if (ignored || !allowed || !writable72(s,s->w.index[v.pair.bodyA&4095],s->w.index[v.pair.bodyB&4095]))
        return 1;
    World *w = &s->w;
    if (h.material) h.material(h.user,v,&mat);
    if (!prepare54(s, w->index[v.pair.bodyA & 4095], w->index[v.pair.bodyB & 4095], x, y, m, invDt, mat))
        return 0;
    /* remember54 prepends the exact accepted lane, independent of packet fill order. */
    l->slot[ix] = w->bank[w->epoch & 1].head[y] - 1;
    return 1;
}
static void finish59(Space *s) {
    Life59 *l = s->life;
    Hooks59 h = l->hooks;
    Set59 *old = l->sets + l->active, *next = l->sets + !l->active;
    l->active ^= 1;
    Bank *bank = s->w.bank + (s->w.epoch & 1);
    if (h.post)
        for (int j = 0; j < next->count; j++) {
            int slot = l->slot[j];
            if (slot < 0)
                continue;
            int k = slot % WIDTH;
            Block *p = bank->blocks + slot / WIDTH;
            if(p->sleeping & (1u<<k)) continue;
            Entry59 e = next->list[j];
            double a = p->row[0].lambda.x[k], b = p->row[1].lambda.x[k], jt = p->jt.x[k];
            Vec n = {p->nx.x[k], p->ny.x[k]};
            double elasticity=p->elasticity.x[k], loss=a*a/p->row[0].inv.x[k];
            if(p->row[1].inv.x[k]>0) loss+=b*b/p->row[1].inv.x[k];
            loss=loss*((1-elasticity)/(1+elasticity))+jt*jt/p->tm.x[k];
            h.post(h.user, (Post59){.energy=loss,.pair = pair54(s, e.x, e.y),
                                    .n = n,
                                    .onB = add2(scale2(n, a + b), scale2(perp(n), jt)),
                                    .normal = {a, b},
                                    .tangent = jt,
                                    .mu = p->mu.x[k],
                                    .count = p->row[1].inv.x[k] > 0 ? 2 : 1,
                                    .predictive = e.predictive});
        }
    if (h.end)
        for (int j = 0; j < old->count; j++) {
            Entry59 e = old->list[j];
            if (!find59(s, next, e.x, e.y))
                h.end(h.user, pair54(s, e.x, e.y), SEPARATE54);
        }
}

static int deliver54(Space *s, int i, int j, Manifold *m, double invDt) {
    Child *a = s->child + i, *b = s->child + j;
    World *w = &s->w;
    int x = a->slot, y = b->slot;
    s->stats.hits++;
    if (a->sensor || b->sensor) {
        if (m->gap[0] > 0 && (m->count == 1 || m->gap[1] > 0))
            return 1;
        s->stats.sensed++;
        return 1; /* staged before callbacks; retain T hint writes here */
    }
    Vec arm = i ? a->arm : b->arm;
    if (arm.x || arm.y)
        for (int k = 0; k < m->count; k++)
            m->point[k] = add2(m->point[k], arm);
    double friction=(i ? w->shape[i].mu : w->floorMu)*w->shape[j].mu;
    Material59 mat={s->productFriction ? friction : sqrt(friction),
                    a->restitution*b->restitution,sub2(b->surface,a->surface)};
    if (s->life) return visit59(s,x,y,m,invDt,mat);
    if (s->policy && !s->policy(s->context, pair54(s, x, y), m, &mat.mu))
        return 1;
    if (!writable72(s,w->index[a->owner],w->index[b->owner])) return 1;
    return prepare54(s, w->index[a->owner], w->index[b->owner], x, y, m, invDt, mat);
}
#include "row56.h"

static int ordinaryPre(Space *s) {
    World *w = &s->w;
    const double skin = .015, scale = 1 / (2 * w->radius + 2 * skin);
    reset54(&s->sensor->sets[!s->sensor->current]);
    memset(w->grid, 0, sizeof w->grid);
    for (int j = 1; j <= s->count; j++) {
        Child *b = s->child + j;
        Pose *p = w->pose + w->index[b->owner];
        Manifold m = {0};
        s->pre.shapes++;
        Vec off = lever59(s,p,b->local);
        b->center = add2(p->p, off);
        orient(w->hull + j, w->shape + j, p->u);
        double x = b->center.x * scale, y = b->center.y * scale;
        if (!(fabs(x) < 2147483645. && fabs(y) < 2147483645.))
            return 0;
        if (b->sensor && w->floorOn && eligible72(s,NULL,b) &&
            plane(w->hull + j, b->center.y, skin, &m) && !observe55(s, 0, j, &m))
            return 0;
        int cx = w->gx[j] = (int)floor(x), cy = w->gy[j] = (int)floor(y);
        for (int u = cx - 1; u <= cx + 1; u++)
            for (int v = cy - 1; v <= cy + 1; v++)
                for (int i = w->grid[bucket(u, v)]; i; i = w->next[i]) {
                    if (w->gx[i] != u || w->gy[i] != v)
                        continue;
                    s->pre.neighbors++;
                    Child *a = s->child + i;
                    if (!(a->sensor || b->sensor) || a->owner == b->owner || !eligible72(s,a,b))
                        continue;
                    s->pre.queries++;
                    unsigned code = 0;
                    if (search13(&code, w->hull + i, w->hull + j, sub2(b->center, a->center), skin, &m) &&
                        !observe55(s, i, j, &m))
                        return 0;
                }
        unsigned k = bucket(cx, cy);
        w->next[j] = w->grid[k];
        w->grid[k] = j;
    }
    return diff55(s);
}

static int fit59(Space *s) {
    World *w = &s->w;
    double skin = .015, scale = 1 / (2 * w->radius + 2 * skin);
    memset(w->grid, 0, sizeof w->grid);
    unsigned hits=0;
    for (int j = 1; j <= s->count; j++) {
        Child *b = s->child + j;
        Pose *p = &w->pose[w->index[b->owner]];
        Manifold m = {0};
        b->arm = lever59(s,p,b->local);
        b->center = add2(p->p, b->arm);
        orient(w->hull + j, w->shape + j, p->u);
        double x = b->center.x * scale, y = b->center.y * scale;
        if (!(fabs(x) < 2147483645. && fabs(y) < 2147483645.))
            return 0;
        if (!b->sensor && w->floorOn && eligible72(s,NULL,b) && plane(w->hull + j, b->center.y, skin, &m) &&
            ++hits>CONTACTS)
            return 0;
        int cx = w->gx[j] = (int)floor(x), cy = w->gy[j] = (int)floor(y);
        for (int u = cx - 1; u <= cx + 1; u++)
            for (int v = cy - 1; v <= cy + 1; v++)
                for (int i = w->grid[bucket(u, v)]; i; i = w->next[i]) {
                    if (w->gx[i] != u || w->gy[i] != v)
                        continue;
                    Child *a = s->child + i;
                    if (a->owner == b->owner) {
                        continue;
                    }
                    if (!eligible72(s,a,b)) {
                        continue;
                    }
                    unsigned code=0;
                    if (!a->sensor && !b->sensor && search13(&code,w->hull+i,w->hull+j,sub2(b->center,a->center),skin,&m) && ++hits>CONTACTS)
                        return 0;
                }
        unsigned k = bucket(cx, cy);
        w->next[j] = w->grid[k];
        w->grid[k] = j;
    }
    return 1;
}
static int stage59(Space *s) {
    Life59 *l=s->life;
    if (!l) return 1;
    unsigned n=s->count;
    if (n*(n+1)/2>CONTACTS && !fit59(s)) {
        s->result.status=LIMIT59;
        return 0;
    }
    clear59(&l->sets[!l->active]);
    return 1;
}
static int ordinaryScan(Space *s, double dt) {
    World *w = &s->w;
    double skin = .015, scale = 1 / (2 * w->radius + 2 * skin), invDt = 1 / dt;
    memset(w->grid, 0, sizeof w->grid);
    memset(w->mask, 0, (w->count + 1) * sizeof *w->mask);
    memset(w->tail, -1, sizeof w->tail);
    if (++w->epoch == 0) {
        flush(w);
        w->epoch = 2;
    }
    Bank *bank = &w->bank[w->epoch & 1];
    bank->size = 0;
    memset(bank->head, 0, sizeof bank->head);
    for (int j = 1; j <= s->count; j++) {
        Child *b = s->child + j;
        Pose *p = &w->pose[w->index[b->owner]];
        Manifold m = {0};
        s->stats.shapes++;
        b->arm = lever59(s,p,b->local);
        b->center = add2(p->p, b->arm);
        orient(w->hull + j, w->shape + j, p->u);
        double x = b->center.x * scale, y = b->center.y * scale;
        if (!(fabs(x) < 2147483645. && fabs(y) < 2147483645.))
            return 0;
        if (w->floorOn && eligible72(s,NULL,b) && plane(w->hull + j, b->center.y, skin, &m) &&
            !deliver54(s, 0, j, &m, invDt))
            return 0;
        int cx = w->gx[j] = (int)floor(x), cy = w->gy[j] = (int)floor(y);
        for (int u = cx - 1; u <= cx + 1; u++)
            for (int v = cy - 1; v <= cy + 1; v++)
                for (int i = w->grid[bucket(u, v)]; i; i = w->next[i]) {
                    if (w->gx[i] != u || w->gy[i] != v)
                        continue;
                    Child *a = s->child + i;
                    s->stats.neighbors++;
                    if (a->owner == b->owner) {
                        s->stats.self++;
                        continue;
                    }
                    if (!eligible72(s,a,b)) {
                        s->stats.filtered++;
                        continue;
                    }
                    s->stats.queries++;
                    TRACE54(i, j);
                    if (query13(w, i, j, sub2(b->center, a->center), skin, &m) &&
                        !deliver54(s, i, j, &m, invDt))
                        return 0;
                }
        unsigned k = bucket(cx, cy);
        w->next[j] = w->grid[k];
        w->grid[k] = j;
    }
    for (int i = 0; i < bank->size; i++)
        if (bank->blocks[i].used > 1)
            s->stats.wide += bank->blocks[i].used;
    return 1;
}
static __attribute__((noipa)) int ordinary58(Space *s, double dt, int it) {
    World *w = &s->w;
    if(w->locked)return 0;
    start55(s);
    if (!(dt > 0 && isfinite(dt) && isfinite(1 / dt)) || it < 1)
        return 0;
    w->locked = 1;
    s->stats = (Counts){0};
    if (!stage59(s)) { w->locked=0;return 0; }
    if (s->sensor && !ordinaryPre(s)) { w->locked=0; return 0; }
    if (!ordinaryScan(s, dt)) {
        s->result.status=ERROR55;
        flush(w);
        w->locked = 0;
        s->stats = (Counts){0};
        return 0;
    }
    if (!velocities70(s,dt)) { w->locked=0; return 0; }
    integrate54(s, dt, it);
    if(s->life) finish59(s);
    w->locked = 0;
    return 1;
}

static int scan54(Space *s, double dt) {
    World *w = &s->w;
    double skin = .015, scale = 1 / (2 * w->radius + 2 * skin), invDt = 1 / dt;
    Sensors *q=s->sensor;
    int replay=q && !q->tape.overflow;
    unsigned cursor=0;uint32_t record=0;
    if (replay) {
        s->stats.neighbors=s->pre.neighbors;
        s->stats.self=q->tape.self;
        s->stats.filtered=q->tape.filtered;
        record=next56(q,&cursor);
    } else memset(w->grid, 0, sizeof w->grid);
    memset(w->mask, 0, (w->count + 1) * sizeof *w->mask);
    memset(w->tail, -1, sizeof w->tail);
    if (++w->epoch == 0) {
        flush(w);
        w->epoch = 2;
    }
    Bank *bank = &w->bank[w->epoch & 1];
    bank->size = 0;
    memset(bank->head, 0, sizeof bank->head);
    for (int j = 1; j <= s->count; j++) {
        Child *b = s->child + j;
        Pose *p = &w->pose[w->index[b->owner]];
        Manifold m = {0};
        s->stats.shapes++;
        if (!s->sensor) {
        b->arm = lever59(s,p,b->local);
        b->center = add2(p->p, b->arm);
        orient(w->hull + j, w->shape + j, p->u);
        double x = b->center.x * scale, y = b->center.y * scale;
        if (!(fabs(x) < 2147483645. && fabs(y) < 2147483645.))
            return 0;
        }
        if (w->floorOn && eligible72(s,NULL,b) && plane(w->hull + j, b->center.y, skin, &m) &&
            !deliver54(s, 0, j, &m, invDt))
            return 0;
        if (replay) {
            if (!row56(s, j, &cursor, &record, invDt, &m))return 0;
            continue;
        }
        int cx=w->gx[j],cy=w->gy[j];
        if(!s->sensor){
            cx=w->gx[j]=(int)floor(b->center.x*scale);
            cy=w->gy[j]=(int)floor(b->center.y*scale);
        }
        for (int u = cx - 1; u <= cx + 1; u++)
            for (int v = cy - 1; v <= cy + 1; v++)
                for (int i = w->grid[bucket(u, v)]; i; i = w->next[i]) {
                    if (w->gx[i] != u || w->gy[i] != v)
                        continue;
                    Child *a = s->child + i;
                    s->stats.neighbors++;
                    if (a->owner == b->owner) {
                        s->stats.self++;
                        continue;
                    }
                    if (!eligible72(s,a,b)) {
                        s->stats.filtered++;
                        continue;
                    }
                    s->stats.queries++;
                    TRACE54(i, j);
                    if (query13(w, i, j, sub2(b->center, a->center), skin, &m) &&
                        !deliver54(s, i, j, &m, invDt))
                        return 0;
                }
        unsigned k = bucket(cx, cy);
        w->next[j] = w->grid[k];
        w->grid[k] = j;
    }
    for (int i = 0; i < bank->size; i++)
        if (bank->blocks[i].used > 1)
            s->stats.wide += bank->blocks[i].used;
    if(replay && record)return 0;
    return 1;
}
static __attribute__((noipa)) int replay58(Space *s, double dt, int it) {
    World *w = &s->w;
    if(w->locked)return 0;
    start55(s);
    if (!(dt > 0 && isfinite(dt) && isfinite(1 / dt)) || it < 1)
        return 0;
    w->locked = 1;
    s->stats = (Counts){0};
    if (!stage59(s)) { w->locked=0;return 0; }
    if (s->sensor && !preflight55(s)) { w->locked=0; return 0; }
    if (!scan54(s, dt)) {
        s->result.status=ERROR55;
        flush(w);
        w->locked = 0;
        s->stats = (Counts){0};
        return 0;
    }
    if (!velocities70(s,dt)) { w->locked=0; return 0; }
    integrate54(s, dt, it);
    if(s->life) finish59(s);
    w->locked = 0;
    return 1;
}

static int step59(Space *s,double dt,int it){return s->sensor?replay58(s,dt,it):ordinary58(s,dt,it);}

/* One-attempt scratch. No write can outlive the metadata reset at admission. */
#ifndef WORK66
#define WORK66(k) ((void)0)
#endif
enum { QUERY66, MISS66, PRED66, OVERLAP66, VALUE66 };
static unsigned tag66(Tape66 *t, int sensor, int polygonPair, int hit, const Manifold *m) {
    if (polygonPair) return QUERY66; // including misses and sensors: maintain hint order
    if (!hit) return MISS66;
    if (sensor) return m->gap[0]>0 && (m->count==1 || m->gap[1]>0) ? PRED66 : OVERLAP66;
    if (t->saved==LIMIT) { WORK66(excess); return QUERY66; }
    WORK66(save);
    t->value[t->saved++]=*m;
    return VALUE66;
}
static int stage66(Space *s) {
    Tape66 *t=&s->life->scratch;
    World *w=&s->w;
    Sensors *q=s->sensor;
    unsigned hits=0;
    int setFailed=0;
    const double skin=.015, scale=1/(2*w->radius+2*skin);
    t->len=t->overflow=t->saved=t->neighbors=t->self=t->filtered=0;
    if (q) reset54(&q->sets[!q->current]);
    memset(w->grid,0,sizeof w->grid);
    for (int j=1;j<=s->count;j++) {
        Child *b=s->child+j;
        Pose *p=w->pose+w->index[b->owner];
        Manifold m={0};
        if(q && !setFailed) s->pre.shapes++;
        b->arm=lever59(s,p,b->local);
        b->center=add2(p->p,b->arm);
        orient(w->hull + j, w->shape + j, p->u);
        double x=b->center.x*scale,y=b->center.y*scale;
        if (!(fabs(x)<2147483645. && fabs(y)<2147483645.)) goto limit;
        int floorHit=0;
        if ((!setFailed || !b->sensor) && w->floorOn && eligible72(s,NULL,b)) {
            floorHit=plane(w->hull + j, b->center.y, skin, &m);
            if (floorHit && b->sensor) setFailed=!observe55(s,0,j,&m);
            if (floorHit && !b->sensor && ++hits>CONTACTS) goto limit;
        }
        if(!t->overflow && !setFailed) {
            WORK66(fwrite);
            t->floorTag[j]=tag66(t,b->sensor,0,floorHit,&m);
        }
        int cx=w->gx[j]=(int)floor(x),cy=w->gy[j]=(int)floor(y);
        for(int u=cx-1;u<=cx+1;u++) for(int v=cy-1;v<=cy+1;v++)
            for(int i=w->grid[bucket(u,v)];i;i=w->next[i]) {
                if (w->gx[i]!=u || w->gy[i]!=v) continue;
                WORK66(neighbors);
                t->neighbors++;
                if(q && !setFailed) s->pre.neighbors++;
                Child *a=s->child+i;
                if(a->owner==b->owner){ t->self++; continue; }
                if(!eligible72(s,a,b)){ t->filtered++; continue; }
                int sensor=a->sensor||b->sensor;
                if(sensor && setFailed) continue;
                if(sensor) s->pre.queries++;
                unsigned code=0;
                SEEN196(0,i,j);
                int hit=search13(&code,w->hull+i,w->hull+j,sub2(b->center,a->center),skin,&m);
                if(hit && sensor) setFailed=!observe55(s,i,j,&m);
                if(hit && !sensor && ++hits>CONTACTS) goto limit;
                if(setFailed || t->overflow) continue;
                // Both round-pair paths bypass the hint table. Misses have no replay effect.
                int pp=w->hull[i].n && w->hull[j].n;
                if(!hit && !pp){ WORK66(omit); continue; }
                if(t->len==CONTACTS){ t->overflow=1; continue; }
                unsigned tag=tag66(t,sensor,pp,hit,&m);
                WORK66(write);
                t->word[t->len++]=i|(j<<12)|(tag<<24);
            }
        unsigned k=bucket(cx,cy);
        w->next[j]=w->grid[k]; w->grid[k]=j;
    }
    clear59(&s->life->sets[!s->life->active]);
    return !setFailed && (!q || diff55(s));
limit:
    // In C59 the sensor pass would not have run at all, even if it would fail.
    s->pre=(Pre55){0};
    s->result.status=LIMIT59;
    return 0;
}
static int consume66(Space *s,int i,int j,unsigned tag,unsigned *used,double invDt) {
    Tape66 *t=&s->life->scratch;
    if(tag==MISS66) return 1;
    if(tag==PRED66 || tag==OVERLAP66) {
        s->stats.hits++; s->stats.sensed+=tag==OVERLAP66;
        return 1;
    }
    if(tag==VALUE66){
        WORK66(load);
        return deliver54(s,i,j,&t->value[(*used)++],invDt);
    }
    World *w=&s->w;
    Manifold m={0};
    const double skin=.015;
    Child *b=s->child+j;
    int hit=i ? query13(w, i, j, sub2(b->center,s->child[i].center),skin,&m)
              : plane(w->hull + j, b->center.y, skin, &m);
    return !hit || deliver54(s,i,j,&m,invDt);
}
static int replay66(Space *s,double dt) {
    Tape66 *t=&s->life->scratch;
    if(t->overflow){
        WORK66(fallback);
        if(!s->sensor) return ordinaryScan(s,dt);
        s->sensor->tape.overflow=1; // rebuild every candidate from the current transforms
        return scan54(s,dt);
    }
    WORK66(replay);
    World *w=&s->w;
    double invDt=1/dt;
    s->stats.neighbors=t->neighbors; s->stats.self=t->self; s->stats.filtered=t->filtered;
    memset(w->mask,0,(w->count+1)*sizeof *w->mask);
    memset(w->tail,-1,sizeof w->tail);
    if(++w->epoch==0){flush(w);w->epoch=2;}
    Bank *bank=&w->bank[w->epoch&1];
    bank->size=0; memset(bank->head,0,sizeof bank->head);
    unsigned used=0,k=0;
    uint32_t rec=0;
    if(k<t->len){WORK66(read);rec=t->word[k++];}
    for(int j=1;j<=s->count;j++){
        s->stats.shapes++;
        WORK66(fread);
        if(!consume66(s,0,j,t->floorTag[j],&used,invDt))return 0;
        while((int)((rec>>12)&4095)==j){
            int i=rec&4095;
            TRACE54(i,j); // physical replay only
            if(!consume66(s,i,j,rec>>24,&used,invDt))return 0;
            rec=0;
            if(k<t->len){WORK66(read);rec=t->word[k++];}
        }
    }
    if(rec || used!=t->saved)return 0;
    // Every eligible stencil pair was queried in stage66, including omitted misses.
    s->stats.queries=t->neighbors-t->self-t->filtered;
    for(int i=0;i<bank->size;i++)if(bank->blocks[i].used>1)s->stats.wide+=bank->blocks[i].used;
    return 1;
}
static int step84(Space *s,double dt,int it){
    unsigned n=s->count;
    if(!s->life || n*(n+1)/2<=CONTACTS)return step59(s,dt,it);
    World *w=&s->w;
    if(w->locked)return 0;
    start55(s);
    if(!(dt>0 && isfinite(dt) && isfinite(1/dt)) || it<1)return 0;
    w->locked=1; s->stats=(Counts){0};
    if(!stage66(s)){w->locked=0;return 0;}
    if(!replay66(s,dt)){
        s->result.status=ERROR55; flush(w); w->locked=0; s->stats=(Counts){0};return 0;
    }
    if (!velocities70(s,dt)) { w->locked=0; return 0; }
    integrate54(s, dt, it);finish59(s);w->locked=0;return 1;
}
