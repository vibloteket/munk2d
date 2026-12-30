static int candidate[4][4];
#define TRACE54(i,j) (++candidate[i][j])
#include "query.h"

enum Mode { SOLID, SENSOR, REJECT, FILTER };
static int preCount, postCount, reject;
static Vec expected;
static int pre(void *ctx, Visit59 v, int ignored, double *mu) {
    CHECK(!ignored && !v.predictive && dot2(expected,v.m.n)>.999999);
    ++preCount;
    return !reject;
}
static void post(void *ctx, Post59 p) {
    CHECK(dot2(p.onB,expected)>0);
    ++postCount;
}
static int missing(int eligibleOverlap) {
    return eligibleOverlap && !candidate[1][3];
}
// Static compound: rotated spine or box plus a remote disk. Local closest
// point to probe is (1,halfHeight) for endpoint trials, (0,halfHeight) otherwise.
static void trial(int hz,int kind,int endpoint,int mode,double gap,double angle) {
    Space *s=new54(0,0);
    CHECK(s && budget55(s,8) && track59(s,(Hooks59){.pre=pre,.post=post}));
    const double x=cos(angle), y=sin(angle), bevel=kind==1?.125:0, half=kind==2?.25:0;
    double nx=endpoint?.6:0, ny=endpoint?.8:1;
    expected=(Vec){nx*x-ny*y,nx*y+ny*x};
    double px=endpoint+nx*(.25+bevel+gap), py=half+ny*(.25+bevel+gap);
    Vec origin={-3.1,-.005};
    Vec p={origin.x+x*px-y*py,origin.y+y*px+x*py};
    Id a=passive72(s,STATIC72,origin,angle,(Motion){0});
    Id b=body54(s,p,0,(Motion){scale2(expected,-1),0},1,1);
    Shape target=kind==2?rectShape(1,half,1,0):segment59((Vec){1,0},bevel,0);
    Filter f=mode==FILTER?(Filter){0,1,0}:everyone;
    Id first=attach54(s,a,(Spec54){target,{0},f,mode==SENSOR});
    CHECK(first && attach54(s,a,(Spec54){disk(.2,1,0),{12,0},everyone,0}));
    Id last=attach54(s,b,(Spec54){disk(.25,1,0),{0},everyone,0});
    CHECK(last);
    memset(candidate,0,sizeof candidate);
    preCount=postCount=0; reject=mode==REJECT;
    CHECK(step84(s,1./hz,hz/8));
    int overlap=gap<0 && mode!=FILTER;
    CHECK(!missing(overlap));
    CHECK(!candidate[1][2] && !candidate[2][3] && candidate[1][3]<=1);
    CHECK(mode!=FILTER || !candidate[1][3]);
    CHECK(s->stats.hits==overlap && s->stats.sensed==(overlap && mode==SENSOR));
    CHECK(preCount==(overlap && mode!=SENSOR));
    CHECK(postCount==(overlap && mode==SOLID) && s->stats.solved==postCount);
    Event e;
    CHECK(drain54(s,&e,1)==(overlap && mode==SENSOR));
    if(overlap && mode==SENSOR) CHECK(e.reason==BEGIN54 && e.pair.shapeA==first && e.pair.shapeB==last);
    double vn=dot2(expected,s->w.vel[row54(s,b,0)].v);
    CHECK(postCount ? vn>-.01 : fabs(vn+1)<1e-10);
    if(overlap) { candidate[1][3]=0; CHECK(missing(overlap)); }
    CHECK(close54(s));
}
// Analytic crossing of y=0 at half step, with disjoint sampled endpoints.
static void crossing(int hz,int slices) {
    Space *s=new54(0,0);
    CHECK(s);
    Id a=passive72(s,STATIC72,(Vec){0},0,(Motion){0});
    Id b=body54(s,(Vec){0,1},0,(Motion){{0,-2*hz},0},1,1);
    CHECK(attach54(s,a,(Spec54){segment59((Vec){2,0},0,0),{0},everyone,0}));
    CHECK(attach54(s,b,(Spec54){disk(.25,1,0),{0},everyone,0}));
    Hit59 h;
    Query59 q={.kind=CAST59,.a={0,1},.b={0,-1},.radius=.25,.filter=everyone};
    CHECK(query59(s,q,&h,1)==2);
    q.exclude=h.shape;
    CHECK(query59(s,q,&h,1)==1 && h.fraction==.375 && h.normal.y==1);
    int contacts=0;
    for(int i=0;i<slices;i++) {
        CHECK(step84(s,1./(hz*slices),hz/8));
        contacts+=s->stats.solved;
    }
    double y=s->w.pose[row54(s,b,0)].p.y;
    CHECK(slices==1 ? !contacts && y==-1 : contacts && y>=.249);
    CHECK(close54(s));
}
int main(void) {
    select58(0);
    for(int hz=64;hz<=128;hz*=2) {
        for(int k=0;k<3;k++) for(int e=0;e<2;e++) for(int m=0;m<4;m++)
            for(int j=0;j<8;j++) for(int g=0;g<2;g++)
                trial(hz,k,e,m,g?.03:-.001,j*.79);
        crossing(hz,1); crossing(hz,16);
    }
}
