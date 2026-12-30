#include "continuation.h"
static Motion wind(void *ctx,Input70 in) {
    Motion v=default70(in);
    v.v.x+=2*in.dt;
    return v;
}
static void replay(int hz) {
    Space *s=new54(-10,1);
    CHECK(s && track59(s,(Hooks59){0}) && budget55(s,8) && sleepPolicy59(s,.25,.001));
    Id a=body54(s,(Vec){0,.5},0,(Motion){0},1,1);
    Id b=body54(s,(Vec){0,2},0,(Motion){0},1,1);
    Id c=passive72(s,STATIC72,(Vec){0,2},0,(Motion){0});
    CHECK(attach54(s,a,(Spec54){disk(.5,1,0),{0},everyone,0}));
    CHECK(attach54(s,b,(Spec54){disk(.25,1,0),{0},everyone,0}));
    CHECK(attach54(s,c,(Spec54){disk(.75,1,0),{0},everyone,1}));
    PivotId73 j=motor75(s,c,b,-3,10);
    CHECK(j.value && collideBodies79(s,j,1) && velocity70(s,b,wind,NULL));
    CHECK(step84(s,1./hz,hz/8));
    NEAR(s->w.vel[row54(s,b,0)].v.x,2./hz);
    CHECK(setLoad71(s,b,(Load71){{4,0},0}));
    Space *snap=fork59(s), *r=fork59(snap);
    CHECK(r && !row54(r,b,0) && !lookup73(r,j));
    CHECK(close54(snap));
    Event x[8],y[8];
    CHECK(drain54(s,x,8)==1 && drain54(r,y,8)==1);
    CHECK(y[0].reason==BEGIN54 && y[0].pair.shapeA==remap59(r,x[0].pair.shapeA));
    for(int i=0;i<hz;i++) {
        CHECK(step84(s,1./hz,hz/8) && step84(r,1./hz,hz/8));
        if(!i) {
            CHECK(r->stats.warm && s->stats.warm);
            NEAR(r->w.vel[row54(r,remap59(r,b),0)].v.x,8./hz);
        }
        for(int k=1;k<=s->w.count;k++) {
            CHECK(!memcmp(&s->w.pose[k],&r->w.pose[k],sizeof(Pose)));
            CHECK(!memcmp(&s->w.vel[k],&r->w.vel[k],sizeof(Motion)));
        }
        CHECK(s->stats.solved==r->stats.solved && s->stats.warm==r->stats.warm);
    }
    CHECK(close54(s) && step84(r,1./hz,hz/8) && close54(r));
}
int main(void) {select58(0);replay(64);replay(128);}
