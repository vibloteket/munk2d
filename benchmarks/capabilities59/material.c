#include "query.h"
static int edits;
static void override(void *user,Visit59 v,Material59 *mat) {
    CHECK(!v.predictive && mat->mu==.25 && mat->restitution==.5);
    mat->mu=1;
    mat->restitution=.75;
    mat->relativeSurface=(Vec){1,100};
    ++edits;
}
static void impact(int hz,int native,int edit,int box,int swap) {
    select58(native);
    unsigned long long before=vectors;
    Space *s=new54(0,0);
    CHECK(s);
    s->productFriction=1;
    edits=0;
    if(edit) CHECK(track59(s,(Hooks59){.material=override}));
    Id bodies[4];
    for(int i=0;i<4;i++) {
        Id base=passive72(s,STATIC72,(Vec){5*i,0},0,(Motion){0});
        bodies[i]=body54(s,(Vec){5*i,.5},0,(Motion){{0,-4},0},1,1);
        Spec54 belt={segment59((Vec){1,0},0,.5),{0},everyone,0,1,{3,20}};
        Shape shape=box?rectShape(.5,.5,1,.5):disk(.5,1,.5);
        Spec54 object={shape,{0},everyone,0,.5};
        if(swap) CHECK(attach54(s,bodies[i],object));
        CHECK(attach54(s,base,belt));
        if(!swap) CHECK(attach54(s,bodies[i],object));
    }
    CHECK(step84(s,1./hz,hz/8));
    CHECK(edits==(edit?4:0) && s->stats.solved==4);
    CHECK((vectors>before)==!!enabled);
    for(int i=0;i<4;i++) {
        Motion v=s->w.vel[row54(s,bodies[i],0)];
        CHECK(fabs(v.v.y-(edit?3:2))<1e-8);
        // Unedited belt saturates Coulomb cap .25 * (4+2).
        // Override sticks at contact: vx + radius * omega = +/-1.
        if(edit) CHECK(fabs(v.v.x+.5*v.w-(swap?1:-1))<1e-8);
        else CHECK(fabs(v.v.x-1.5)<1e-8);
    }
    CHECK(close54(s));
}
int main(void) {
    for(int hz=64;hz<=128;hz*=2) for(int n=0;n<2;n++) for(int e=0;e<2;e++)
        for(int b=0;b<2;b++) for(int swap=0;swap<2;swap++) impact(hz,n,e,b,swap);
#ifdef AVX58
    CHECK(vectors>0);
#endif
}
