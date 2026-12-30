#include "query.h"
static Manifold change(void *user,Visit59 v) {
    CHECK(v.m.count==1 && v.m.n.y==1);
    v.m.point[0].x=.5;
    v.m.gap[0]=-.012;
    return v.m;
}
int main(void) {
    select58(0);
    for(int hz=64;hz<=128;hz*=2) {
        Space *s=new54(0,1);
        CHECK(s && track59(s,(Hooks59){.contact=change}));
        Id b=body54(s,(Vec){0,.5},0,(Motion){{0,-1},0},1,1);
        CHECK(attach54(s,b,(Spec54){disk(.5,1,0),{0},everyone,0}));
        CHECK(step84(s,1./hz,hz/8));
        Motion v=s->w.vel[row54(s,b,0)];
        double j=(1+.2*.01*hz)/1.25;
        NEAR(v.v.y,j-1); NEAR(v.w,.5*j);
        CHECK(close54(s));
    }
}
