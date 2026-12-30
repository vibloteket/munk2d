#include "query.h"
// Independent analytic distances: horizontal spine vs vertical spine or box.
static void sweep(int box,double radius) {
    Shape a=segment59((Vec){1,0},radius,.5);
    Shape b=box?rounded59(rectShape(.5,.75,1,.5),.125):segment59((Vec){0,.75},.125,.5);
    Hull x,y;
    orient(&x,&a,(Vec){1,0}); orient(&y,&b,(Vec){1,0});
    for(int i=-72;i<=72;i++) for(int j=-48;j<=48;j++) {
        Vec d={i/32.,j/32.};
        double gap=hypot(fmax(0,fabs(d.x)-1-.5*box),fmax(0,fabs(d.y)-.75))-radius-.125;
        Manifold m={0}; unsigned code=0;
        CHECK(!!search13(&code,&x,&y,d,0,&m)==(gap<=0));
        if(gap<=0) CHECK(m.count && m.gap[0]<=0 && fabs(dot2(m.n,m.n)-1)<1e-12);
    }
}
static void land(int hz,double bevel,int box) {
    Space *s=new54(-10,0);
    CHECK(s && track59(s,(Hooks59){0}));
    Id ground=passive72(s,STATIC72,(Vec){0},0,(Motion){0});
    Id body=body54(s,(Vec){0,2},0,(Motion){0},1,1);
    Shape a=segment59((Vec){3,0},bevel,.5);
    Shape b=box?rounded59(rectShape(.5,.375,1,.5),.125):disk(.5,1,.5);
    CHECK(attach54(s,ground,(Spec54){a,{0},everyone,0}));
    CHECK(attach54(s,body,(Spec54){b,{0},everyone,0}));
    for(int i=0;i<2*hz;i++) CHECK(step84(s,1./hz,hz/8));
    int k=row54(s,body,0);
    CHECK(fabs(s->w.pose[k].p.y-.5-bevel)<.02 && fabs(s->w.vel[k].v.y)<.02);
    CHECK(close54(s));
}
int main(void) {
    select58(0);
    for(int box=0;box<=1;box++) for(int i=0;i<2;i++) {
        sweep(box,.25*i);
        land(64,.25*i,box); land(128,.25*i,box);
    }
}
