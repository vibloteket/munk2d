#include "query.h"
static void origin(int hz,enum Kind72 kind) {
    Space *s=new54(0,0);
    Vec o={4,-3};
    Motion v=kind==STATIC72?(Motion){0}:(Motion){{2,1},.5};
    Id b=kind==DYNAMIC72?body54(s,o,.7,v,1,1):passive72(s,kind,o,.7,v);
    CHECK(b && attach54(s,b,(Spec54){disk(.2,1,0),{0},everyone,0}));
    int i=row54(s,b,0);
    for(int k=0;k<6;k++) {
        Vec c={k*.3,1-k*.7};
        CHECK(center59(s,b,c));
        Vec now=origin59(s,i);
        NEAR(now.x,o.x); NEAR(now.y,o.y); NEAR(s->w.pose[i].angle,.7);
        CHECK(points59(s,o,-.19,everyone,1,NULL,0)==1);
        CHECK(!memcmp(&v,&s->w.vel[i],sizeof v));
    }
    if(kind==DYNAMIC72) {
        CHECK(forceLocal71(s,b,(Vec){0,1},(Vec){2.5,-2.5}));
        Load71 load; CHECK(getLoad71(s,b,&load)); NEAR(load.torque,1);
        CHECK(setLoad71(s,b,(Load71){0}));
    }
    CHECK(step84(s,1./hz,hz/8));
    double t=.7+v.w/hz;
    Vec now=origin59(s,i);
    NEAR(now.x,o.x+v.v.x/hz+1.5*(cos(.7)-cos(t))+2.5*(sin(.7)-sin(t)));
    NEAR(now.y,o.y+v.v.y/hz+1.5*(sin(.7)-sin(t))-2.5*(cos(.7)-cos(t)));
    CHECK(close54(s));
}
static void rotation(int hz,int separate) {
    Space *s=new54(0,0);
    CHECK(s && budget55(s,8));
    double pi=acos(-1.);
    Id a=body54(s,(Vec){32,32},pi/4,(Motion){0},1,1);
    Id b=body54(s,(Vec){33.375,33.375},pi/4,(Motion){0},1,1);
    Shape box=rectShape(1,1,1,0);
    CHECK(attach54(s,a,(Spec54){box,{0},everyone,0}));
    CHECK(attach54(s,b,(Spec54){box,{0},everyone,1}));
    for(int k=0;k<4;k++) {
        double x=separate?33.5:33.375;
        if(k==2) CHECK(frame59(s,b,(Vec){x,x},pi*1.25,(Vec){0}));
        CHECK(step84(s,1./hz,hz/8));
        CHECK(s->stats.sensed==(k<2 || !separate));
    }
    Event e[2];
    CHECK(drain54(s,e,2)==1+separate && e[0].reason==BEGIN54);
    if(separate) CHECK(e[1].reason==SEPARATE54);
    CHECK(close54(s));
    Hull h,r;
    orient(&h,&box,(Vec){1,0}); orient(&r,&box,(Vec){0,1});
    for(int x=-4;x<=4;x++) {
        Manifold m={0}; unsigned code=0;
        CHECK(!!search13(&code,&h,&r,(Vec){x,0},0,&m)==(abs(x)<=2));
        if(m.count) {NEAR(dot2(m.n,m.n),1); NEAR(m.gap[0],abs(x)-2);}
    }
}
int main(void) {
    select58(0);
    for(int hz=64;hz<=128;hz*=2) {
        for(int k=DYNAMIC72;k<=KINEMATIC72;k++) origin(hz,k);
        rotation(hz,0); rotation(hz,1);
    }
}
