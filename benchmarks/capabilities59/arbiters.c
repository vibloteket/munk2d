#include "batch.h"
// Caller-owned capture. Publish only after a successful step; reset on retry.
typedef struct { Visit59 visit; Vec impulse; double energy; int sensor; } Row;
typedef struct { Row rows[8]; int count; } Capture;
static void record(Capture *c,Visit59 v,int sensor) {
    CHECK(c->count<8);
    c->rows[c->count++]=(Row){.visit=v,.sensor=sensor};
}
static void sensor(void *ctx,Visit59 v) { record(ctx,v,1); }
static int solid(void *ctx,Visit59 v,int ignored,double *mu) {
    record(ctx,v,0); return 1;
}
static void solved(void *ctx,Post59 p) {
    Capture *c=ctx;
    for(int i=0;i<c->count;i++) {
        Row *r=c->rows+i;
        Pair pair=r->visit.pair;
        if(pair.shapeA==p.pair.shapeA && pair.shapeB==p.pair.shapeB) {
            r->impulse=p.onB; r->energy=p.energy; return;
        }
    }
    CHECK(0);
}
static void run(int hz) {
    Capture c={0};
    Space *s=new54(0,0);
    CHECK(s && track59(s,(Hooks59){.user=&c,.pre=solid,.post=solved,.sensor=sensor}));
    Id a=passive72(s,STATIC72,(Vec){0},0,(Motion){0});
    Id b=body54(s,(Vec){0,1},0,(Motion){{0,-2},0},1,1);
    Spec54 diskSpec={disk(.5,1,0),{0},everyone,0};
    CHECK(attach54(s,a,diskSpec));
    diskSpec.sensor=1; diskSpec.offset.y=.125;
    CHECK(attach54(s,a,diskSpec));
    diskSpec.sensor=0; diskSpec.offset.y=0;
    CHECK(attach54(s,b,diskSpec));
    CHECK(!step84(s,1./hz,hz/8) && s->result.status==GROW55);
    CHECK(budget55(s,4));
    for(int k=0;k<2;k++) {
        c.count=0;
        CHECK(step84(s,1./hz,hz/8) && c.count==2);
        CHECK(c.rows[0].sensor!=c.rows[1].sensor);
        for(int i=0;i<2;i++) {
            Row r=c.rows[i];
            CHECK(r.visit.first==!k && r.visit.pair.bodyA==a && r.visit.pair.bodyB==b);
            CHECK(r.visit.m.count==1 && r.visit.m.n.y==1);
            NEAR(r.visit.m.gap[0],r.sensor?-.125:0);
            NEAR(r.impulse.y,!r.sensor && !k?2:0);
            NEAR(r.energy,!r.sensor && !k?4:0);
        }
    }
    CHECK(close54(s) && c.rows[0].visit.pair.bodyB==b);
}
int main(void) {select58(0);run(64);run(128);}
