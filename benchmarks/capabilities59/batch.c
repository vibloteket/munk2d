#include "batch.h"
int main(void) {
    Space *s=new54(0,0);
    CHECK(s && !bodies59(s,NULL,0) && writeBodies59(s,NULL,0));
    Id a=body54(s,(Vec){0},0,(Motion){0},2,4);
    Id b=body54(s,(Vec){1,2},0,(Motion){0},1,1);
    CHECK(center59(s,a,(Vec){2,0}));
    BodyRow59 r[2]={0};
    CHECK(bodies59(s,r,1)==2 && !r[0].id && bodies59(s,r,2)==2);
    r[0]=(BodyRow59){a,{{3,4},acos(-1.)/2},{{1,2},3},{{4,6},8}};
    r[1].motion.w=NAN;
    CHECK(!writeBodies59(s,r,2) && origin59(s,1).x==0);
    r[1]=r[0]; CHECK(!writeBodies59(s,r,2));
    r[1]=(BodyRow59){.id=b};
    CHECK(writeBodies59(s,r,2) && bodies59(s,r,2)==2);
    NEAR(r[0].frame.origin.y,4); NEAR(s->w.pose[1].p.y,6);
    CHECK(r[0].load.torque==8 && r[0].motion.w==3);
    CHECK(step84(s,.125,6));
    NEAR(s->w.vel[1].v.x,1.25); NEAR(s->w.vel[1].w,3.25);
    CHECK(dropBody54(s,b));
    Id c=body54(s,(Vec){0},0,(Motion){0},1,1);
    CHECK(c!=b && (c&4095)==(b&4095));
    CHECK(!writeBodies59(s,r,2) && !wake59(s,b));
    NEAR(s->w.vel[1].w,3.25);
    CHECK(close54(s));
    CHECK(r[0].load.force.x==4 && r[1].id==b);
}
