#include <chipmunk/chipmunk.h>
#include <assert.h>
#include <stdio.h>
int eligible59;
static int seen, solved, mode;
static void pre(cpArbiter *a,cpSpace *s,void *data) {
    seen++;
    if(mode==2) cpArbiterSetProcessCollision(a,cpFalse);
}
static void post(cpArbiter *a,cpSpace *s,void *data) { solved++; }
static void trial(int hz,int kind,int end,double gap,double angle) {
    cpSpace *s=cpSpaceNew();
    cpCollisionHandler *h=cpSpaceAddGlobalCollisionHandler(s);
    h->preSolveFunc=pre; h->postSolveFunc=post;
    cpBody *a=cpSpaceGetStaticBody(s), *b=cpSpaceAddBody(s,cpBodyNew(1,1));
    cpBodySetAngle(a,angle); cpBodySetPosition(a,cpv(-3.1,-.005));
    double r=kind==1?.125:0;
    cpVect n=end?cpv(.6,.8):cpv(0,1);
    cpVect p=cpvadd(cpv(end,kind==2?.25:0),cpvmult(n,.25+r+gap));
    cpBodySetPosition(b,cpBodyLocalToWorld(a,p));
    cpShape *target=kind==2?cpBoxShapeNew(a,2,.5,0):cpSegmentShapeNew(a,cpv(-1,0),cpv(1,0),r);
    if(mode==1) cpShapeSetSensor(target,cpTrue);
    if(mode==3) cpShapeSetFilter(target,cpShapeFilterNew(0,1,0));
    cpShape *remote=cpCircleShapeNew(a,.2,cpv(12,0)), *probe=cpCircleShapeNew(b,.25,cpvzero);
    cpSpaceAddShape(s,target); cpSpaceAddShape(s,remote); cpSpaceAddShape(s,probe);
    eligible59=seen=solved=0;
    cpSpaceStep(s,1./hz);
    int expected=gap<0 && mode!=3;
    assert(!expected || eligible59);
    assert(seen==expected && solved==(expected && mode==0));
    cpSpaceRemoveShape(s,target); cpSpaceRemoveShape(s,remote); cpSpaceRemoveShape(s,probe);
    cpShapeFree(target); cpShapeFree(remote); cpShapeFree(probe);
    cpSpaceRemoveBody(s,b); cpBodyFree(b); cpSpaceFree(s);
}
int main(void) {
    for(int hz=64;hz<=128;hz*=2) {
        int candidates=0,hits=0,posts=0;
        for(int k=0;k<3;k++) for(int e=0;e<2;e++) for(mode=0;mode<4;mode++)
            for(int j=0;j<8;j++) for(int g=0;g<2;g++) {
                trial(hz,k,e,g?.03:-.001,j*.79);
                candidates+=eligible59; hits+=seen; posts+=solved;
            }
        printf("%d Hz: 384 samples, %d eligible, %d overlaps, %d post-solve\n",hz,candidates,hits,posts);
    }
}
