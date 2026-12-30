#include "continuation.h"
typedef struct { Space *s; Id body, shape, pending; int phase; } App;
static int begin(void *ctx,Visit59 v) {
    App *a=ctx;
    CHECK(a->phase++==0 && v.pair.bodyB==a->body && v.pair.shapeB==a->shape);
    CHECK(!fork59(a->s) && !close54(a->s));
    return 1;
}
static int pre(void *ctx,Visit59 v,int ignored,double *mu) {
    App *a=ctx;
    CHECK(a->phase++==1 && !ignored && !detach54(a->s,a->shape));
    CHECK(!body54(a->s,(Vec){0},0,(Motion){0},1,1));
    a->pending=v.pair.shapeB;
    return 1;
}
static void post(void *ctx,Post59 p) {
    App *a=ctx;
    CHECK(a->phase++==2 && p.pair.shapeB==a->pending && p.onB.y>0);
}
static void end(void *ctx,Pair p,enum Reason reason) {
    App *a=ctx;
    CHECK(a->phase++==3 && p.shapeB==a->pending && reason==REMOVE54);
    CHECK(!dropBody54(a->s,a->body));
}
int main(void) {
    select58(0);
    for(int hz=64;hz<=128;hz*=2) {
        Space *s=new54(0,1);
        App a={s};
        CHECK(s && track59(s,(Hooks59){&a,begin,pre,post,end}));
        a.body=body54(s,(Vec){0,.5},0,(Motion){{0,-1},0},1,1);
        Spec54 spec={disk(.5,1,0),{0},everyone,0};
        a.shape=attach54(s,a.body,spec);
        CHECK(step84(s,1./hz,hz/8) && a.phase==3);
        CHECK(detach54(s,a.pending) && a.phase==4 && dropBody54(s,a.body));
        Id next=body54(s,(Vec){0,3},0,(Motion){0},1,1);
        CHECK(next && next!=a.body && attach54(s,next,spec));
        CHECK(!detach54(s,a.pending) && step84(s,1./hz,hz/8) && !s->stats.hits);
        CHECK(close54(s));
    }
}
