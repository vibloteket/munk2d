#define _POSIX_C_SOURCE 200809L
#include "api.h"
#include "chipmunk/chipmunk_private.h"
#include "chipmunk/cpHastySpace.h"
#include "cpContactSolver.h"
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <time.h>

#define CHECK(x) do { if(!(x)){fprintf(stderr,"line %d, tick %d: %s\n",__LINE__,tick,#x); exit(2);} } while(0)
static int tick, pre, post, joints_pre, joints_post, deferred, separated, natural, veto, denied;
static pthread_t owner;
static int strict;
static const cpConstraintClass *original;
static cpConstraintClass custom;
static uint64_t mix(uint64_t h, uint64_t x) { return (h ^ x) * UINT64_C(1099511628211); }
static uint64_t real(uint64_t h, double x) { uint64_t u; CHECK(isfinite(x)); memcpy(&u,&x,sizeof(u)); return mix(h,u); }
static uint64_t vec(uint64_t h, cpVect v) { return real(real(h,v.x),v.y); }
static uint64_t now(clockid_t clock) { struct timespec t; CHECK(clock_gettime(clock,&t)==0); return (uint64_t)t.tv_sec*1000000000+t.tv_nsec; }
#ifndef S12_STOCK
#define SET(s,n) s12SetWorkers(s,n)
#define STATS(s) s12Stats(s)
#else
#define SET(s,n) ((n)==1)
#define STATS(s) ((S12Stats){ .workers=1 })
#endif

static void later(cpSpace *s, void *key, void *data) {
    (void)data;
    CHECK(!cpSpaceIsLocked(s) && pthread_equal(owner,pthread_self()));
    cpShape *shape=key;
    CHECK(cpSpaceContainsShape(s,shape));
    cpSpaceRemoveShape(s,shape);
    cpSpaceAddShape(s,shape);
    ++deferred;
}
static void presolve(cpArbiter *a, cpSpace *s, cpDataPointer data) {
    (void)data;
    CHECK(cpSpaceIsLocked(s) && pthread_equal(owner,pthread_self()));
    ++pre;
    if(strict==1 && tick==2 && !denied){
#ifndef S12_STOCK
        CHECK(!SET(s,1) && !SET(s,4));
#endif
        CHECK(!cpSpaceSetContactSolver(s,CP_CONTACT_SOLVER_BASELINE));
        ++denied;
    }
    cpShape *x,*y; cpArbiterGetShapes(a,&x,&y);
    cpShape *target=cpShapeGetCollisionType(x)==5 ? x : (cpShapeGetCollisionType(y)==5 ? y : NULL);
    if(target && tick==1){cpArbiterSetProcessCollision(a,cpFalse); ++veto;}
    if(target && tick==3){
        cpArbiterSetSurfaceVelocity(a,cpv(.2,0));
        cpArbiterSetFriction(a,1);
        CHECK(cpSpaceAddPostStepCallback(s,later,target,NULL));
        CHECK(!cpSpaceAddPostStepCallback(s,later,target,NULL));
    }
}
static void postsolve(cpArbiter *a, cpSpace *s, cpDataPointer data) {
    (void)a; (void)data;
    CHECK(cpSpaceIsLocked(s) && pthread_equal(owner,pthread_self())); ++post;
}
static void separate(cpArbiter *a, cpSpace *s, cpDataPointer data) {
    (void)data;
    CHECK(cpSpaceIsLocked(s) && pthread_equal(owner,pthread_self()));
    if(cpArbiterIsRemoval(a)) ++separated;
    else ++natural;
}
static void jointpre(cpConstraint *c, cpSpace *s) {
    CHECK(cpSpaceIsLocked(s) && pthread_equal(owner,pthread_self())); ++joints_pre;
    if(tick==2 && cpConstraintIsSimpleMotor(c)) cpSimpleMotorSetRate(c,.05);
}
static void jointpost(cpConstraint *c, cpSpace *s) {
    CHECK(cpSpaceIsLocked(s) && pthread_equal(owner,pthread_self()));
    CHECK(isfinite(cpConstraintGetImpulse(c))); ++joints_post;
}
static void customImpulse(cpConstraint *c, cpFloat dt) {
    CHECK(pthread_equal(owner,pthread_self())); original->applyImpulse(c,dt);
}

static double depth(cpBody **body, int n) {
    double peak=0;
    for(int i=0;i<n;++i){
        cpVect u=cpvforangle(body[i]->a);
        peak=fmax(peak,.5*(fabs(u.x)+fabs(u.y))-body[i]->p.y);
        for(int j=0;j<i;++j){
            cpVect d=cpvsub(body[j]->p,body[i]->p);
            if(fabs(d.x)>2 || fabs(d.y)>2) continue;
            cpVect v=cpvforangle(body[j]->a);
            double r=.5*(1+fabs(cpvdot(u,v))+fabs(cpvcross(u,v)));
            double du=fmax(fabs(cpvdot(u,d)),fabs(cpvcross(u,d)));
            double dv=fmax(fabs(cpvdot(v,d)),fabs(cpvcross(v,d)));
            peak=fmax(peak,r-fmax(du,dv));
        }
    }
    return peak;
}

int main(int argc, char **argv) {
    CHECK(argc==8);
    const char *names[]={"tiny","disks","pile","churn","chain","quality","lifecycle","custom","sleep","shared"};
    unsigned scene=0;
    while(scene<sizeof(names)/sizeof(*names) && strcmp(names[scene],argv[1])) ++scene;
    CHECK(scene<sizeof(names)/sizeof(*names));
    int n=atoi(argv[2]), count=atoi(argv[3]), steps=atoi(argv[4]), warm=atoi(argv[5]);
    int packet=!strcmp(argv[6],"packet"), avx=packet || !strcmp(argv[6],"avx"), hasty=!strcmp(argv[6],"hasty");
    CHECK(avx || hasty || !strcmp(argv[6],"scalar"));
    strict=atoi(argv[7]); /* 0 timing, 1 trace, 2 fresh qualified timing preflight */
    CHECK(n>0 && n<=8192 && steps>0 && warm>=0);
    CHECK(!hasty || (count==1 && strict!=1));
    owner=pthread_self();
    cpSpace *s=hasty ? cpHastySpaceNew() : cpSpaceNew();
    if(avx){
#ifdef S12_NOAVX
        CHECK(!cpSpaceSetContactSolver(s, CP_CONTACT_SOLVER_AVX2));
#else
        CHECK(cpSpaceSetContactSolver(s, CP_CONTACT_SOLVER_AVX2));
        if(packet) cpContactSolverGet(s)->kernel=cpContactSolverKernelScalar;
#endif
    }
    uint64_t ram_start=now(CLOCK_MONOTONIC);
    CHECK(SET(s,count ? (unsigned)count : 1));
    uint64_t startup=now(CLOCK_MONOTONIC)-ram_start;
#ifndef S12_STOCK
    CHECK(!s12SetWorkers(s,0) && !s12SetWorkers(s,5));
#endif
    cpSpaceSetIterations(s, scene==2 ? 12 : 9);
    cpSpaceSetGravity(s,cpv(0,-10));
    cpSpaceSetCollisionSlop(s,.005);
    if(scene==8) cpSpaceSetSleepTimeThreshold(s, 100);
    cpShape *floor=cpSpaceAddShape(s,cpSegmentShapeNew(cpSpaceGetStaticBody(s),cpv(-n*4,0),cpv(n*4,0),0));
    cpShapeSetFriction(floor,1);
    cpBody **body=calloc(n,sizeof(*body)); cpShape **shape=calloc(n,sizeof(*shape));
    cpConstraint **joint=calloc(n,sizeof(*joint));
    CHECK(body && shape && joint);
    cpCollisionHandler *handler=cpSpaceAddGlobalCollisionHandler(s);
    if(scene==6){handler->preSolveFunc=presolve; handler->postSolveFunc=postsolve; handler->separateFunc=separate;}
    int box=scene==2 || scene==5, nj=0;
    if(scene==2) CHECK(n%8==0);
    if(scene==5) CHECK(n%16==0 && steps>=3600);
    cpFloat dt=scene==5 ? 1./240 : 1./128;
    for(int i=0;i<n;++i){
        cpBody *b=body[i]=cpSpaceAddBody(s,cpBodyNew(1,box ? cpMomentForBox(1,1,1) : 1));
        cpBodySetUserData(b,(void *)(uintptr_t)(i+1));
        cpVect p=scene==2 ? cpv(i%(n/8)*.995+(i/(n/8)%2)*.04,.496+i/(n/8)*.994)
                : scene==5 ? cpv(6*(i/16)+(i%2)*1.1,.6+(i%16/2)*1.02)
                : cpv(i*2,.498);
        cpBodySetPosition(b,p);
        shape[i]=cpSpaceAddShape(s,box ? cpBoxShapeNew(b,1,1,0) : cpCircleShapeNew(b,.5,cpvzero));
        cpShapeSetFriction(shape[i],.8);
        if(scene==6 && i==0) {cpShapeSetCollisionType(shape[i],5);cpBodySetVelocity(b,cpv(0,-1));}
        if(((scene==4 || scene==7) && i) || scene==9){
            cpBody *a=scene==9 ? cpSpaceGetStaticBody(s) : body[i-1];
            cpConstraint *j;
            if(scene==9) j=cpSimpleMotorNew(a,b,0);
            else if(i%4==0) j=cpSlideJointNew(a,b,cpvzero,cpvzero,1.98,2.02);
            else if(i%4==1) j=cpPinJointNew(a,b,cpvzero,cpvzero);
            else if(i%4==2) j=cpDampedSpringNew(a,b,cpvzero,cpvzero,2,30,2);
            else j=cpSimpleMotorNew(a,b,0);
            if(scene==6 || strict==1){cpConstraintSetPreSolveFunc(j,jointpre); cpConstraintSetPostSolveFunc(j,jointpost);}
            if(scene==7 && i==1){original=j->klass; custom=*original;custom.applyImpulse=customImpulse;j->klass=&custom;}
            joint[nj++]=cpSpaceAddConstraint(s,j);
        }
    }
    uint64_t *wall=calloc(steps,sizeof(*wall)), h=1, hw=1;
    CHECK(wall);
    uint64_t helpers[4]={0}, wide[4]={0}; unsigned routes=0, batches=0, selected=0, asleep_frames=0;
    size_t max_heap=0, max_stack=0;
    double peak=0,tail=0,velocity=0,spin=0,height=0;
    uint64_t wall_start=0, cpu_start=0, totals=0, end=0, cpu_total=0;
    unsigned rnd=12345;
    for(tick=1;tick<=warm+steps;++tick){
        if(!count){
            const unsigned change[]={1,2,4,1};
            unsigned next=change[(tick-1)*4/(warm+steps)];
#ifdef S12_WITNESS
            if(tick==2){s12FailNext(1); CHECK(!SET(s,2) && s12GetWorkers(s)==1);}
            if(tick==3){s12FailNext(2); CHECK(!SET(s,4) && s12GetWorkers(s)==1);}
            if(tick==(warm+steps)/4+2){s12FailNext(2); CHECK(!SET(s,4) && s12GetWorkers(s)==2);}
            if(tick==(warm+steps)/4+3 && scene==1) s12FailNext(3);
#endif
            CHECK(SET(s,next));
#ifndef S12_STOCK
            CHECK(s12GetWorkers(s)==next);
#endif
        }
        if(tick==warm+1){wall_start=now(CLOCK_MONOTONIC);cpu_start=now(CLOCK_PROCESS_CPUTIME_ID);}
        uint64_t begin=now(CLOCK_MONOTONIC);
        if(scene==3 && tick%4==1){
            rnd=rnd*1664525u+1013904223u;
            int k=rnd%(unsigned)n;
            cpSpaceRemoveShape(s,shape[k]);cpBodySetPosition(body[k],cpv(k*2,.56));
            cpBodySetVelocity(body[k],cpv(0,-.8));cpSpaceAddShape(s,shape[k]);
        }
        if(scene==8 && (tick%40==5 || tick%40==25)){
            for(int i=0;i<n/2;++i){if(tick%40==5) cpBodySleep(body[i]); else cpBodyActivate(body[i]);}
        }
        if(hasty) cpHastySpaceStep(s,dt); else cpSpaceStep(s,dt);
        uint64_t elapsed=now(CLOCK_MONOTONIC)-begin;
        if(tick>warm){wall[tick-warm-1]=elapsed; totals+=elapsed;}
        if(tick==warm+steps){end=now(CLOCK_MONOTONIC);cpu_total=now(CLOCK_PROCESS_CPUTIME_ID)-cpu_start;}
        if(strict){
            S12Stats z=STATS(s);
            routes |= 1u<<z.route; batches+=z.batches;
            if(z.schedule_bytes>max_heap) max_heap=z.schedule_bytes;
            if(z.stack_bytes>max_stack) max_stack=z.stack_bytes;
            if(avx && cpContactSolverGet(s) && cpContactSolverGet(s)->usedLastStep) ++selected;
            if(cpBodyIsSleeping(body[0])) ++asleep_frames;
            for(int k=0;k<4;++k){helpers[k]+=z.tasks[k]; wide[k]+=z.wide[k];}
#ifdef S12_WITNESS
            if(z.route==S12_LEVELS || z.route==S12_ISLANDS){
                CHECK(z.tasks[0]+z.tasks[1]+z.tasks[2]+z.tasks[3]==(uint64_t)(s->arbiters->num+s->constraints->num)*s->iterations);
            }
            if(!count && scene==1 && tick==(warm+steps)/4+3) CHECK(z.route==S12_SERIAL && !z.batches);
            if(z.route==S12_AVX2){
                CHECK(cpContactSolverGet(s)->usedLastStep);
                CHECK(z.tasks[0]+z.tasks[1]+z.tasks[2]+z.tasks[3]>0);
            }
#endif
            uint64_t next=1;
            for(int i=0;i<n;++i){
                cpBody *b=body[i];next=vec(vec(vec(next,b->p),b->v),b->v_bias);
                next=real(real(real(next,b->a),b->w),b->w_bias);
                next=mix(next,cpBodyIsSleeping(b));
            }
            for(int i=0;i<s->arbiters->num;++i){
                cpArbiter *a=s->arbiters->arr[i];
                next=mix(mix(next,(uintptr_t)a->body_a->userData),(uintptr_t)a->body_b->userData);
                next=vec(mix(next,a->count),a->n);
                for(int k=0;k<a->count;++k){
                    struct cpContact *c=&a->contacts[k];
                    CHECK(c->jnAcc>=0 && fabs(c->jtAcc)<=a->u*c->jnAcc+1e-10);
                    next=real(real(real(next,c->jnAcc),c->jtAcc),c->jBias);
                }
            }
            for(int j=0;j<nj;++j) next=real(next,cpConstraintGetImpulse(joint[j]));
            h=mix(h,next);
            if(scene==5){
                double d=depth(body,n); peak=fmax(peak,d);
                if(tick>warm+steps-480){
                    tail=fmax(tail,d);
                    for(int i=0;i<n;++i){velocity=fmax(velocity,cpvlength(body[i]->v));spin=fmax(spin,fabs(body[i]->w));}
                }
                if(tick==warm+steps){for(int i=0;i<n;++i) height=fmax(height,fabs(body[i]->p.y-(.5+i%16/2)));}
            }
            hw=mix(hw,z.route);
        }
        if(scene==6 && tick==1) CHECK(veto==1 && body[0]->v.y < -1 && post==n-1);
        if(scene==6 && tick==3) CHECK(deferred==1 && separated==1);
    }
    if(scene==6) CHECK(denied== (strict==1) && pre>0 && post>0);
    if(scene==5 && strict) CHECK(peak<=.03 && tail<=.007 && velocity<=.025 && spin<=.01 && height<=.05);
    if(strict==1 && nj) CHECK(joints_pre>0 && joints_post==joints_pre);
    if(scene==8 && strict) CHECK(asleep_frames>0 && asleep_frames<(unsigned)(warm+steps));
#ifndef S12_STOCK
    if(strict==1 && !count && avx){
        CHECK(cpSpaceSetContactSolver(s,CP_CONTACT_SOLVER_BASELINE) && s12GetWorkers(s)==1);
        CHECK(SET(s,2) && cpSpaceSetContactSolver(s,CP_CONTACT_SOLVER_AVX2) && s12GetWorkers(s)==2);
    }
#endif
    S12Stats z=STATS(s);
    if(z.schedule_bytes>max_heap) max_heap=z.schedule_bytes;
    if(z.stack_bytes>max_stack) max_stack=z.stack_bytes;
    struct rusage usage; CHECK(getrusage(RUSAGE_SELF,&usage)==0);
    long vmhwm=0;
    FILE *status=fopen("/proc/self/status","r");
    if(status){char line[256];while(fgets(line,sizeof(line),status)) if(sscanf(line,"VmHWM: %ld kB",&vmhwm)==1) break;fclose(status);}
    printf("state=%016llx routehash=%016llx routes=%u batches=%u selected=%u asleep=%u tasks=%llu,%llu,%llu,%llu wide=%llu,%llu,%llu,%llu peak=%.9g tail=%.9g speed=%.9g spin=%.9g height=%.9g pre=%d post=%d remove=%d natural=%d\n",
        (unsigned long long)h,(unsigned long long)hw,routes,batches,selected,asleep_frames,
        (unsigned long long)helpers[0],(unsigned long long)helpers[1],(unsigned long long)helpers[2],(unsigned long long)helpers[3],
        (unsigned long long)wide[0],(unsigned long long)wide[1],(unsigned long long)wide[2],(unsigned long long)wide[3],
        peak,tail,velocity,spin,height,pre,post,separated,natural);
    printf("runtime startup=%llu elapsed=%llu cpu=%llu step=%llu rss=%ld hwm=%ld heap=%zu stacks=%zu\n",
        (unsigned long long)startup,(unsigned long long)(end-wall_start),(unsigned long long)cpu_total,
        (unsigned long long)totals,usage.ru_maxrss,vmhwm,max_heap,max_stack);
    if(!strict){for(int i=0;i<steps;++i) printf("%llu\n",(unsigned long long)wall[i]);}
    for(int i=0;i<nj;++i){cpSpaceRemoveConstraint(s,joint[i]);cpConstraintFree(joint[i]);}
    for(int i=0;i<n;++i){cpSpaceRemoveShape(s,shape[i]);cpShapeFree(shape[i]);cpSpaceRemoveBody(s,body[i]);cpBodyFree(body[i]);}
    cpSpaceRemoveShape(s,floor);cpShapeFree(floor);
    if(hasty) cpHastySpaceFree(s); else cpSpaceFree(s);
    free(joint);free(shape);free(body);free(wall);
    return 0;
}
