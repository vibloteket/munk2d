#include <assert.h>
#include <stdio.h>
#include <math.h>
#ifdef RELEASE59
#include <chipmunk/chipmunk.h>
static cpSpace *space;
static cpBody *body[8];
static cpShape *shapes[9];
static int count;
static void init(double gravity,int it) {
    space=cpSpaceNew(); count=0;
    cpSpaceSetGravity(space,cpv(0,gravity)); cpSpaceSetIterations(space,it);
    cpSpaceSetCollisionSlop(space,.002);
}
static void add(int i,double x,double y,double vx,double mass,double e,int floor) {
    cpBody *b=body[i]=cpSpaceAddBody(space,cpBodyNew(mass,mass/6));
    cpBodySetPosition(b,cpv(x,y)); cpBodySetVelocity(b,cpv(vx,0));
    cpShape *g=shapes[count++]=floor?cpBoxShapeNew(b,1,1,0):cpCircleShapeNew(b,.5,cpvzero);
    cpShapeSetElasticity(g,e); cpShapeSetFriction(g,.5); cpSpaceAddShape(space,g);
    if(!i && floor) {
        g=shapes[count++]=cpSegmentShapeNew(cpSpaceGetStaticBody(space),cpv(-20,0),cpv(20,0),0);
        cpShapeSetFriction(g,1); cpSpaceAddShape(space,g);
    }
}
static void advance(double dt,int it) {cpSpaceStep(space,dt);}
#define POS(i) cpBodyGetPosition(body[i])
#define VEL(i) cpBodyGetVelocity(body[i])
static void done(int n) {
    while(count){cpShape *g=shapes[--count];cpSpaceRemoveShape(space,g);cpShapeFree(g);}
    while(n){cpBody *b=body[--n];cpSpaceRemoveBody(space,b);cpBodyFree(b);}
    cpSpaceFree(space);
}
#else
#include "query.h"
static Space *space;
static Id body[8];
static void init(double gravity,int it) {
    space=new54(gravity,0); CHECK(space); space->productFriction=1;
}
static void add(int i,double x,double y,double vx,double mass,double e,int floor) {
    body[i]=body54(space,(Vec){x,y},0,(Motion){{vx,0},0},mass,mass/6);
    Shape g=floor?rectShape(.5,.5,1,.5):disk(.5,1,.5);
    CHECK(attach54(space,body[i],(Spec54){g,{0},everyone,0,e}));
    if(!i && floor) {
        Id base=passive72(space,STATIC72,(Vec){0},0,(Motion){0});
        CHECK(attach54(space,base,(Spec54){segment59((Vec){20,0},0,1),{0},everyone,0}));
    }
}
static void advance(double dt,int it) { CHECK(step84(space,dt,it)); }
#define POS(i) space->w.pose[row54(space,body[i],0)].p
#define VEL(i) space->w.vel[row54(space,body[i],0)].v
static void done(int n) {CHECK(close54(space));}
#endif
static void run(int hz,int it,int n,double ratio,double e,double boost) {
    int boxes=n!=2;
    init(boxes?-10:0,it);
    for(int i=0;i<n;i++) {
        if(boxes) add(i,0,.5+i,n==1?4:0,1,0,1);
        else add(i,i?1:-1,0,boost+(i?-2:2),i?ratio:1,i?1:e,0);
    }
    double peak=0,tail=0,jitter=0;
    int worst=0;
    for(int k=1;k<=4*hz;k++) {
        advance(1./hz,it);
        for(int i=0;i<n;i++) {
            assert(isfinite(POS(i).x+POS(i).y+VEL(i).x+VEL(i).y));
            double depth=boxes?(i?1+POS(i-1).y:.5)-POS(i).y:1-fabs(POS(1).x-POS(0).x);
            if(depth>peak) {peak=depth;worst=k;}
            if(k>3*hz && boxes) {
                tail=fmax(tail,depth); jitter=fmax(jitter,hypot(VEL(i).x,VEL(i).y));
            }
        }
    }
    double err=0,energy=0,momentum=0;
    if(!boxes) {
        double a=VEL(0).x-boost,b=VEL(1).x-boost;
        double cm=2*(1-ratio)/(1+ratio);
        err=fmax(fabs(a-cm+4*ratio*e/(1+ratio)),fabs(b-cm-4*e/(1+ratio)));
        energy=fabs(((a-cm)*(a-cm)+ratio*(b-cm)*(b-cm))*(1+ratio)/(16*ratio)-e*e);
        momentum=fabs(a-2+ratio*(b+2))/(2*(1+ratio));
    } else err=n==1?fabs(POS(0).x-1.6):fabs(POS(n-1).y-(n-.5));
    printf("%d,%d,%d,%.8g,%g,%g,%.10g,%d,%.10g,%.10g,%.10g,%.10g,%.10g\n",hz,it,n,ratio,e,boost,peak,worst,tail,jitter,err,energy,momentum);
    done(n);
}
int main(void) {
    puts("hz,iterations,bodies,ratio,e,boost,peak,worst_step,tail,jitter,error,energy,momentum");
    for(int hz=64;hz<=128;hz*=2) for(int it=8;it<=16;it*=2) {
        run(hz,it,1,1,0,0); run(hz,it,8,1,0,0);
        run(hz,it,2,1,.5,0); run(hz,it,2,1e6,1,0); run(hz,it,2,1,1,1e5);
    }
    run(16,1,8,1,0,0);
}
