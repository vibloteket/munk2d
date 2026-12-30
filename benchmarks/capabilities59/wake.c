static int pairs;
#define TRACE54(i,j) (++pairs)
#include "query.h"
static void run(int hz) {
    Space *s=new54(0,0);
    CHECK(s && sleepPolicy59(s,.25,.001));
    Spec54 diskSpec={disk(.5,1,0),{0},everyone,0};
    Id a=body54(s,(Vec){0},0,(Motion){0},1,1);
    Id b=body54(s,(Vec){1,0},0,(Motion){0},1,1);
    Id c=body54(s,(Vec){8,0},0,(Motion){0},1,1);
    Id sa=attach54(s,a,diskSpec),sb=attach54(s,b,diskSpec);
    CHECK(sa && sb && attach54(s,c,diskSpec));
    for(int i=0;i<hz;i++) CHECK(step84(s,1./hz,hz/8));
    CHECK(sleeping59(s,a) && sleeping59(s,b) && sleeping59(s,c));
    CHECK(motion59(s,a,(Motion){{4,0},0}));
    CHECK(!sleeping59(s,a) && !sleeping59(s,b) && sleeping59(s,c));
    pairs=0;
    CHECK(step84(s,1./hz,hz/8) && pairs==1 && s->stats.solved==1);
    CHECK(s->w.vel[row54(s,b,0)].v.x>1.99);
    CHECK(detach54(s,sb) && dropBody54(s,b));
    CHECK(!motion59(s,b,(Motion){0}) && !detach54(s,sb));
    CHECK(motion59(s,a,(Motion){0}));
    for(int i=0;i<hz;i++) CHECK(step84(s,1./hz,hz/8));
    CHECK(sleeping59(s,a) && !s->stats.hits);
    Vec p=s->w.pose[row54(s,a,0)].p;
    Id d=body54(s,add2(p,(Vec){.999,0}),0,(Motion){{-4,0},0},1,1);
    Id sd=attach54(s,d,diskSpec);
    CHECK(sd && sd!=sb && d!=b);
    pairs=0;
    CHECK(step84(s,1./hz,hz/8) && pairs==1 && s->stats.solved==1);
    CHECK(!sleeping59(s,a) && s->w.vel[row54(s,a,0)].v.x< -1.99 && sleeping59(s,c));
    CHECK(close54(s));
}
int main(void) {select58(0);run(64);run(128);}
