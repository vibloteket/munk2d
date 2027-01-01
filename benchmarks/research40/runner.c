/* Compile the pinned scene definitions directly, without editing the suite. */
#define _POSIX_C_SOURCE 200809L
#include "chipmunk/chipmunk_private.h"
#include "cpContactSolver.h"
#include <sys/resource.h>
#define main stock_cli
#include "../munkbench.c"
#undef main

#if ENGINE == 69
#include "space68.h"
#elif ENGINE == 196
#include "spaceV84.h"
#include "matched.h"
#endif

static uint64_t ns(clockid_t clock) {
    struct timespec t;
    if(clock_gettime(clock,&t)) exit(2);
    return (uint64_t)t.tv_sec*1000000000+t.tv_nsec;
}
#if ENGINE
static Space *world;
static Id *keys;
static const char *reason;
#if ENGINE == 196
static PivotId73 *joints;
#endif
static Vec vec(cpVect v) { return (Vec){v.x,v.y}; }
static Id key(cpSpace *s, cpBody *b) {
    (void)s;
    if(!b->userData) abort();
    return keys[(uintptr_t)b->userData-1];
}

#if ENGINE == 196
static Vec anchor(cpBody *b,cpVect a) { return vec(cpvsub(a,b->cog)); }
static int bind_joint(cpSpace *s,cpConstraint *j,PivotId73 *out) {
    Id a=key(s,j->a),b=key(s,j->b);
    double rate=-log(j->errorBias);
    PivotSpec73 p={.rate=rate,.maxBias=j->maxBias,.maxForce=j->maxForce};
    Angular75 z={.rate=rate,.maxBias=j->maxBias,.maxTorque=j->maxForce};
    Drive77 d={.rate=rate,.maxBias=j->maxBias,.maxTorque=j->maxForce};
    if(cpConstraintIsSlideJoint(j)){
        cpSlideJoint *v=(void*)j; p.localA=anchor(j->a,v->anchorA);p.localB=anchor(j->b,v->anchorB);
        *out=slide74(world,a,b,p,v->min,v->max);
    }else if(cpConstraintIsPinJoint(j)){
        cpPinJoint *v=(void*)j;p.localA=anchor(j->a,v->anchorA);p.localB=anchor(j->b,v->anchorB);
        *out=pin74(world,a,b,p,v->dist);
    }else if(cpConstraintIsPivotJoint(j)){
        cpPivotJoint *v=(void*)j;p.localA=anchor(j->a,v->anchorA);p.localB=anchor(j->b,v->anchorB);
        *out=pivot73(world,a,b,p);
    }else if(cpConstraintIsGrooveJoint(j)){
        cpGrooveJoint *v=(void*)j;p.localA=anchor(j->a,v->grv_a);p.localB=anchor(j->b,v->anchorB);
        *out=groove78(world,a,b,p,anchor(j->a,v->grv_b));
    }else if(cpConstraintIsGearJoint(j)){
        cpGearJoint *v=(void*)j;d.phase=v->phase;*out=gear77(world,a,b,v->ratio,d);
    }else if(cpConstraintIsRatchetJoint(j)){
        cpRatchetJoint *v=(void*)j;d.phase=v->phase;*out=ratchet77(world,a,b,v->ratchet,d);
    }else if(cpConstraintIsRotaryLimitJoint(j)){
        cpRotaryLimitJoint *v=(void*)j;z.min=v->min;z.max=v->max;*out=rotary75(world,a,b,z);
    }else if(cpConstraintIsDampedSpring(j)){
        cpDampedSpring *v=(void*)j;*out=spring76(world,a,b,anchor(j->a,v->anchorA),anchor(j->b,v->anchorB),
              (Spring76){v->restLength,v->stiffness,v->damping,j->maxForce});
    }else if(cpConstraintIsDampedRotarySpring(j)){
        cpDampedRotarySpring *v=(void*)j;*out=rotarySpring76(world,a,b,
              (Spring76){-v->restAngle,v->stiffness,v->damping,j->maxForce});
    }else if(cpConstraintIsSimpleMotor(j)){
        *out=motor75(world,a,b,((cpSimpleMotor*)j)->rate,j->maxForce);
    }else return 0;
    return out->value && (j->collideBodies || collideBodies79(world,*out,0));
}
#endif

static int import_scene(cpSpace *s, Benchmark *b, PtrArray *bodies, PtrArray *shapes) {
    cpSpaceEachBody(s,collect_body,bodies);
    cpSpaceEachShape(s,collect_shape,shapes);
    const int nj=s->constraints->num;
    int statics=0, segments=0, material=0, implicit=0;
    /* Inventory every stock fixture, even if an earlier feature blocks it. */
    for(size_t i=0;i<shapes->count;i++){
        cpShape *sh=shapes->items[i];
        segments+=sh->klass->type==CP_SEGMENT_SHAPE;
        material+=sh->e!=0 || sh->surfaceV.x!=0 || sh->surfaceV.y!=0;
        implicit+=sh->body==cpSpaceGetStaticBody(s);
    }
    for(size_t i=0;i<bodies->count;i++) statics+=cpBodyGetType(bodies->items[i])!=CP_BODY_TYPE_DYNAMIC;
    printf("\"inventory\":{\"bodies\":%zu,\"shapes\":%zu,\"joints\":%d,\"passive_bodies\":%d,\"segments\":%d,\"special_materials\":%d,\"embedded_children\":%d,\"slots\":%d},",
          bodies->count,shapes->count,nj,statics,segments,material,implicit,LIMIT);
    if(isfinite(s->sleepTimeThreshold)) reason="sleep/wake policy absent from this pin";
    else if(b->init==init_collision_callbacks) reason="handler chain and restitution writes not expressible";
    else if(material) reason="restitution or surface velocity not expressible";
    else if(segments) reason="finite rounded segments not expressible; infinite floor is not equivalent";
#if ENGINE == 69
    else if(statics || implicit) reason="finite static or kinematic shapes not expressible";
    else if(nj) reason="built-in joint rows absent from C69";
#endif
    else if(shapes->count>=LIMIT || bodies->count+(implicit!=0)>=LIMIT || nj>=LIMIT)
        reason="stock scene exceeds prototype slot capacity";
    else if(b->update!=default_update && b->update!=add_pair_update) reason="stock update hooks not implemented";
    if(reason) return 0;
    int use_embedded=implicit!=0;
    for(int i=0;i<nj;i++){
        cpConstraint *j=s->constraints->arr[i];
        use_embedded|=j->a==cpSpaceGetStaticBody(s) || j->b==cpSpaceGetStaticBody(s);
    }
    if(use_embedded && bodies->count+1>=LIMIT){reason="embedded static anchor exceeds slot capacity";return 0;}
    if(use_embedded) ptr_array_push(bodies,cpSpaceGetStaticBody(s));
    keys=calloc(bodies->count,sizeof(*keys));
    world=new54(s->gravity.y,0);
    if(!keys || !world || !track59(world,(Hooks59){0})) exit(3);
    for(size_t i=0;i<bodies->count;i++){
        cpBody *body=bodies->items[i];body->userData=(void*)(uintptr_t)(i+1);
        /* Store the center of mass; stock shape offsets and joint anchors
         * below are relative to that center, not the public body origin. */
        Motion v={vec(body->v),body->w};
#if ENGINE == 196
        cpBodyType type=cpBodyGetType(body);
        if(type!=CP_BODY_TYPE_DYNAMIC){
            keys[i]=passive72(world,type==CP_BODY_TYPE_STATIC?STATIC72:KINEMATIC72,vec(body->p),body->a,v);
        }else
#endif
        keys[i]=body54(world,vec(body->p),body->a,v,body->m,body->i);
        if(!keys[i]) {reason="body import refused";return 0;}
    }
    for(size_t i=0;i<shapes->count;i++){
        cpShape *sh=shapes->items[i];
        double friction=sh->u*sh->u; /* prototype geometric mean => stock product for nonnegative u */
        cpVect center;Shape g;
        if(sh->klass->type==CP_CIRCLE_SHAPE){
            center=cpCircleShapeGetOffset(sh);g=disk(cpCircleShapeGetRadius(sh),1,friction);
        }else{
            int n=cpPolyShapeGetCount(sh);
            if(n>MAXV || cpPolyShapeGetRadius(sh)!=0){reason="convex vertex limit or bevel";return 0;}
            cpVect vertices[MAXV];Vec v[MAXV];
            for(int j=0;j<n;j++)vertices[j]=cpPolyShapeGetVert(sh,j);
            center=cpCentroidForPoly(n,vertices);
            int reverse=cpAreaForPoly(n,vertices,0)<0;
            for(int j=0;j<n;j++)v[j]=vec(cpvsub(vertices[reverse?n-1-j:j],center));
            g=polygon(v,n,1,friction);
            if(g.n!=n){reason="convex polygon import refused";return 0;}
        }
        cpShapeFilter f=sh->filter;
        if(f.group>UINT32_MAX || f.categories>UINT32_MAX || f.mask>UINT32_MAX){reason="filter width";return 0;}
        Spec54 spec={g,vec(cpvsub(center,sh->body->cog)),{f.group,f.categories,f.mask},sh->sensor};
        if(!attach54(world,key(s,sh->body),spec)){reason="shape import refused";return 0;}
    }
#if ENGINE == 196
    if(nj){
        joints=calloc(nj,sizeof(*joints));if(!joints)exit(3);
        for(int i=0;i<nj;i++){
            cpConstraint *j=s->constraints->arr[i];
            if(!bind_joint(s,j,joints+i)){reason="joint import refused";return 0;}
        }
    }
#endif
    return 1;
}

static int adapter_step(Benchmark *b,int it) {
    int subs=b->update==add_pair_update?4:1;
    for(int k=0;k<subs;k++){
#if ENGINE == 69
        if(!step68(world,1.0/(FPS*subs),it))return 0;
#else
        if(!matched(world,2*LIMIT,1.0/(FPS*subs),it))return 0;
#endif
    }
    return 1;
}

/* Readback only on the qualification path. Keep the fixture's original
 * checks, origin-based bounds and joint formulae. No stock physics steps. */
static Summary readback(cpSpace *s, int frame, PtrArray *bodies, PtrArray *shapes){
    for(size_t i=0;i<bodies->count;i++){
        cpBody *b=bodies->items[i];int r=row54(world,keys[i],0);
        Pose p=world->w.pose[r];Motion v=world->w.vel[r];
        cpBodySetAngle(b,p.angle);
        cpBodySetPosition(b,cpvsub(cpv(p.p.x,p.p.y),cpvrotate(b->cog,cpv(p.u.x,p.u.y))));
        cpBodySetVelocity(b,cpv(v.v.x,v.v.y));cpBodySetAngularVelocity(b,v.w);
    }
    for(size_t i=0;i<shapes->count;i++)cpShapeCacheBB(shapes->items[i]);
    Summary q=collect_summary(s,frame);
    /* Native candidate contact rows; predictive contacts are counted, too. */
    if(frame){
        Bank *bank=world->w.bank+(world->w.epoch&1);
        for(int p=0;p<bank->size;p++) for(int k=0;k<bank->blocks[p].used;k++){
            Block *x=bank->blocks+p;++q.contact_pairs;
            q.contact_points+=1+(x->row[1].inv.x[k]>0);
        }
    }
    return q;
}
#if ENGINE == 196
static void joint_metrics(cpSpace *s, ConstraintBenchState *st,cpFloat *last){
    for(int i=0;i<st->count;i++){
        cpConstraint *j=s->constraints->arr[i];
        if(j!=st->constraints[i])exit(3);
        int row=lookup73(world,joints[i]);Pivot73 *p=world->pivots->dense+row;
        last[i]= (p->kind==LINEAR75 && !cpConstraintIsSlideJoint(j) && !cpConstraintIsPinJoint(j)) || p->kind==GROOVE78
                   ? hypot(p->impulse.x,p->impulse.y):fabs(p->scalar);
        st->peak_error=fmax(st->peak_error,constraint_error(st,j));
        st->peak_impulse=fmax(st->peak_impulse,last[i]);
    }
}
#endif
#endif

static uint64_t signature(Summary *s){
    double values[]={s->sum_position_x,s->sum_position_y,s->sum_velocity_x,s->sum_velocity_y,
        s->total_kinetic_energy,s->max_linear_velocity,s->max_angular_velocity,
        s->body_bounds.l,s->body_bounds.b,s->body_bounds.r,s->body_bounds.t,
        s->shapes,s->bodies,s->constraints,s->contact_pairs,s->contact_points,s->sleeping_bodies};
    const unsigned char *p=(const unsigned char *)values;
    uint64_t v=UINT64_C(14695981039346656037);
    for(size_t i=0;i<sizeof(values);i++)v=(v^p[i])*UINT64_C(1099511628211);
    return v;
}

static uint64_t resident(void){
    long kb=0;FILE *f=fopen("/proc/self/status","r");char line[256];
    if(!f)exit(3);
    while(fgets(line,sizeof line,f))if(sscanf(line,"VmHWM: %ld kB",&kb)==1)break;
    fclose(f);if(kb<=0)exit(3);return kb;
}
#ifdef RESEARCH40_DRIVER
#define main panel_main
#endif
int main(int argc,char **argv){
    if(argc==2 && !strcmp(argv[1],"catalog")){
        for(int i=0;i<benchmark_count;i++){
            Benchmark *b=benchmarks+i;
            printf("%s,%d,%d,%d,%d\n",b->name,b->steps,b->smoke_size,b->reference_size,b->extended_size);
        }
        return 0;
    }
    if(argc!=5)return 2;
    Benchmark *b=find_benchmark(argv[1]);
    if(!b)return 2;
    int size=atoi(argv[2]), measure=!strcmp(argv[3],"time");
    if(size<1 || (!measure && strcmp(argv[3],"qualify") && strcmp(argv[3],"inventory")))return 2;
    int inventory_only=!strcmp(argv[3],"inventory");
    int steps=b->steps;
    if(!strcmp(argv[4],"avx2"))benchmarkContactSolver=CP_CONTACT_SOLVER_AVX2;
    else if(strcmp(argv[4],"scalar"))return 2;
    void *state=NULL;uint64_t setup=ns(CLOCK_MONOTONIC), import=0;
    cpSpace *space=b->init(size,&state);
    setup=ns(CLOCK_MONOTONIC)-setup;
    printf("{\"benchmark\":\"%s\",\"size\":%d,\"steps\":%d,\"simulated_steps\":%d,",b->name,size,steps,steps);
#if ENGINE
    PtrArray bodies={0}, shapes={0};
    import=ns(CLOCK_MONOTONIC);
    int ok=import_scene(space,b,&bodies,&shapes);
    import=ns(CLOCK_MONOTONIC)-import;
    if(!ok){printf("\"status\":\"unsupported\",\"reason\":\"%s\"}\n",reason);goto done;}
#endif
    if(inventory_only){puts("\"status\":\"expressible\"}");goto done;}
    int failed=0,it=cpSpaceGetIterations(space);
    (void)it;
    uint64_t *frames=measure?calloc(steps,sizeof(*frames)):NULL;
    if(measure && !frames)exit(3);
    if(!measure)printf("\"checkpoints\":[");
    int emitted=0;
    uint64_t final_signature=0;
    if(measure)putchar(' ' );
    uint64_t active=0, wide=0;
#if ENGINE == 196
    cpFloat *jlast=NULL;
    if(!measure && b->print_metrics==constraint_print_metrics){jlast=calloc(size,sizeof(*jlast));if(!jlast)exit(3);}
#endif
    uint64_t c0=ns(CLOCK_PROCESS_CPUTIME_ID),w0=ns(CLOCK_MONOTONIC);
    for(int i=0;i<=steps;i++){
        if(i){
            uint64_t start=measure?ns(CLOCK_MONOTONIC):0;
#if ENGINE
            if(!adapter_step(b,it)){failed=i;break;}
#else
            b->update(space,state,1.0/FPS);
#endif
            if(measure)frames[i-1]=ns(CLOCK_MONOTONIC)-start;
        }
        if(!measure){
            if(i){
#if ENGINE
                active+=world->stats.solved>0;
                wide+=world->stats.wide;
#else
                cpContactSolverContext *ctx=cpContactSolverGet(space);
                active+=ctx && ctx->usedLastStep;
#endif
            }
            int sample=i==0 || i==1 || i==10 || i==50 || i==179 || i==181 || i==steps;
#if ENGINE
            if(sample || b->print_metrics==constraint_print_metrics){
                Summary q=readback(space,i,&bodies,&shapes);
#if ENGINE == 196
                if(i && jlast)joint_metrics(space,state,jlast);
#endif
                if(sample){if(i==steps)final_signature=signature(&q);if(emitted++)putchar(',');print_summary_json(&q);}
            }
#else
            if(i && b->print_metrics==constraint_print_metrics)constraint_collect_metrics(state);
            if(i && b->print_metrics==constraint_mix_print_metrics)constraint_mix_collect_metrics(state);
            if(sample){Summary q=collect_summary(space,i);if(i==steps)final_signature=signature(&q);if(emitted++)putchar(',');print_summary_json(&q);}
#endif
        }
    }
    uint64_t elapsed=ns(CLOCK_MONOTONIC)-w0,cpu=ns(CLOCK_PROCESS_CPUTIME_ID)-c0;
    if(!measure){
        printf("]");
#if ENGINE == 196
        if(jlast && !failed){
            ConstraintBenchState *st=state;double max=0,sum=0;
            for(int i=0;i<st->count;i++){double e=constraint_error(st,st->constraints[i]);max=fmax(max,e);sum+=e;}
            printf(",\"benchmark_metrics\":{\"constraint_kind\":%d,\"constraint_count\":%d,\"max_error\":%.17g,\"sum_error\":%.17g,\"peak_error\":%.17g,\"peak_impulse\":%.17g}",
                   st->kind,st->count,max,sum,st->peak_error,st->peak_impulse);
        }
        free(jlast);
#elif !ENGINE
        if(b->print_metrics)b->print_metrics(state);
#endif
    }
    if(!measure)printf(",\"backend_active_frames\":%llu,\"wide_blocks\":%llu",(unsigned long long)active,(unsigned long long)wide);
    if(failed){
#if ENGINE
        printf(",\"status\":\"refused\",\"failed_frame\":%d,\"engine_status\":%d",failed,(int)world->result.status);
#endif
    }
    else printf("%s\"status\":\"ran\"",measure?"":",");
    if(measure && !failed){
        /* Sample RSS before validation allocations; readback is outside clocks. */
        uint64_t rss=resident();
#if ENGINE
        Summary q=readback(space,steps,&bodies,&shapes);
#else
        Summary q=collect_summary(space,steps);
#endif
        final_signature=signature(&q);
        printf(",\"setup_ns\":%llu,\"import_ns\":%llu,\"elapsed_ns\":%llu,\"cpu_ns\":%llu,\"rss_kib\":%llu,\"frames_ns\":[",
            (unsigned long long)setup,(unsigned long long)import,(unsigned long long)elapsed,
            (unsigned long long)cpu,(unsigned long long)rss);
        for(int k=0;k<steps;k++)printf("%s%llu",k?",":"",(unsigned long long)frames[k]);
        putchar(']');
    }
    printf(",\"signature\":\"%016llx\"}\n",(unsigned long long)final_signature);free(frames);
done:
#if ENGINE
    if(world)close54(world);
    free(keys);ptr_array_dispose(&bodies);ptr_array_dispose(&shapes);
#if ENGINE == 196
    free(joints);
#endif
#endif
    free_space_children(space);cpSpaceFree(space);if(b->destroy_state)b->destroy_state(state);
    return 0;
}
