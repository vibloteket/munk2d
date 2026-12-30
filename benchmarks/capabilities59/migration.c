#include "query.h"
// Pymunk 7.4.0 test_body.test_position_func, with a nonzero mass offset.
static Frame59 lift(void *ctx,Id id,Frame59 f,Motion v,double dt) {
    CHECK(!position59(ctx,id,NULL,NULL));
    f.origin.y+=dt;
    return f;
}
int main(void) {
    select58(0);
    Space *a=new54(0,0), *b=new54(0,0);
    CHECK(a && b);
    Id id=body54(a,(Vec){0},0,(Motion){0},1,1);
    CHECK(center59(a,id,(Vec){.5,0}) && position59(a,id,lift,a));
    CHECK(step84(a,10,6) && step84(a,1,6) && step84(a,1,6));
    int i=row54(a,id,0);
    NEAR(origin59(a,i).y,12);
    CHECK(position59(a,id,NULL,NULL) && step84(a,1,6));
    NEAR(origin59(a,i).y,12);
    Spec54 specs[2]={{disk(.5,1,0),{0},everyone,0},{disk(.25,1,0),{1,0},everyone,1}};
    Id old[2];
    for(int k=0;k<2;k++) CHECK((old[k]=attach54(a,id,specs[k])));
    // Transfer by rebuilding from owned specs. Stage destination before
    // retiring source handles. Rebind user data; never copy a space token.
    Mass m=a->mass[i];
    Id next=body54(b,origin59(a,i),a->w.pose[i].angle,a->w.vel[i],1/m.im,1/m.ii);
    CHECK(next && center59(b,next,m.center) && !row54(b,id,0));
    for(int k=0;k<2;k++) CHECK(attach54(b,next,specs[k]));
    for(int k=0;k<2;k++) CHECK(detach54(a,old[k]));
    CHECK(dropBody54(a,id) && close54(a));
    CHECK(points59(b,(Vec){0,12},0,everyone,0,NULL,0)==1);
    CHECK(points59(b,(Vec){1,12},0,everyone,1,NULL,0)==1);
    CHECK(position59(b,next,lift,b) && step84(b,1,6));
    NEAR(origin59(b,row54(b,next,0)).y,13);
    CHECK(close54(b));
}
