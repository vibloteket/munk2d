#include "query.h"
static int posts;
static void count(void *ctx, Post59 p) { ++posts; }
static void mixed(int hz,int native) {
    select58(native);
    Space *s=new54(-10,1);
    CHECK(s && sleepPolicy59(s,.25,.001) && track59(s,(Hooks59){.post=count}));
    Id id[4];
    for(int i=0;i<4;i++) {
        id[i]=body54(s,(Vec){3*i,.5},0,(Motion){0},1,1);
        CHECK(attach54(s,id[i],(Spec54){disk(.5,1,0),{0},everyone,0}));
    }
    for(int i=0;i<hz;i++) CHECK(step84(s,1./hz,hz/8));
    unsigned long long before=lanes58,vec=vectors;
    posts=0;
    CHECK(step84(s,1./hz,hz/8) && !s->stats.solved && !posts && lanes58==before && vectors==vec);
    CHECK(motion59(s,id[2],(Motion){{0,-1},0}));
    CHECK(step84(s,1./hz,hz/8) && s->stats.solved==1 && posts==1 && lanes58-before==1+hz/8 && vectors==vec);
    CHECK(fabs(s->w.vel[row54(s,id[2],0)].v.y)<1e-10 && sleeping59(s,id[0]));
    CHECK(close54(s));
}
static void support(int hz) {
    Space *s=new54(-10,0);
    CHECK(s && sleepPolicy59(s,.25,.001));
    Id fixed=passive72(s,STATIC72,(Vec){0},0,(Motion){0});
    Id floor=attach54(s,fixed,(Spec54){segment59((Vec){3,0},0,0),{0},everyone,0});
    Id a=body54(s,(Vec){0,.5},0,(Motion){0},1,1);
    Id b=body54(s,(Vec){0,1.5},0,(Motion){0},1,1);
    CHECK(floor && attach54(s,a,(Spec54){disk(.5,1,0),{0},everyone,0}));
    PivotId73 j=pivot73(s,a,b,(PivotSpec73){{0,1},{0},10,10,100});
    CHECK(j.value);
    for(int i=0;i<hz;i++) CHECK(step84(s,1./hz,hz/8));
    CHECK(sleeping59(s,a) && sleeping59(s,b) && !s->stats.solved);
    CHECK(wake59(s,b) && !sleeping59(s,a));
    for(int i=0;i<hz;i++) CHECK(step84(s,1./hz,hz/8));
    CHECK(sleeping59(s,b) && detach54(s,floor) && !sleeping59(s,a) && !sleeping59(s,b));
    CHECK(step84(s,1./hz,hz/8));
    CHECK(s->w.vel[row54(s,a,0)].v.y<0 && s->w.vel[row54(s,b,0)].v.y<0);
    CHECK(close54(s));
}
int main(void) {
    for(int hz=64;hz<=128;hz*=2) {mixed(hz,0);mixed(hz,1);support(hz);}
}
