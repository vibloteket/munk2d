#include "query.h"
int main(void) {
    Space *s = new54(0,0);
    CHECK(s);
    Id b = body54(s,(Vec){10,20},acos(-1.)/2,(Motion){0},1,1);
    CHECK(b);
    Id a = attach54(s,b,(Spec54){rectShape(2,1,1,.5),{0},everyone,0});
    Id c = attach54(s,b,(Spec54){disk(1,1,.5),{3,0},{7,2,1},1});
    CHECK(a && c);
    PointHit59 hits[2];
    Vec q = {10,23};
    CHECK(points59(s,q,2,everyone,1,hits,1)==2 && hits[0].shape==a);
    CHECK(fabs(hits[0].distance-1)<1e-12);
    CHECK(points59(s,q,0,everyone,1,hits,2)==1 && hits[0].shape==c);
    CHECK(fabs(hits[0].distance+1)<1e-12);
    CHECK(points59(s,q,0,everyone,0,NULL,0)==0);
    CHECK(points59(s,q,0,(Filter){7,1,2},1,NULL,0)==0);
    CHECK(points59(s,q,0,(Filter){0,1,4},1,NULL,0)==0);
    CHECK(points59(s,(Vec){12,23},2,everyone,0,hits,2)==1);
    CHECK(fabs(hits[0].distance-sqrt(2))<1e-12);
    CHECK(points59(s,(Vec){10,20},-.5,everyone,0,hits,2)==1);
    CHECK(fabs(hits[0].distance+1)<1e-12);
    CHECK(close54(s));
}
