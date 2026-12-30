#include "query.h"
typedef struct { double max; int step; } Peak;
static void record(Peak *p,double value,int k) {
    CHECK(isfinite(value));
    if(fabs(value)>p->max) *p=(Peak){fabs(value),k};
}
static void run(int hz,int it,int seconds,double scale,double offset,double boost) {
    Space *s=new54(0,0);
    CHECK(s);
    Vec base={offset,offset}; Motion drift={{boost,0},0};
    Id axle=passive72(s,KINEMATIC72,base,0,drift);
    Id rotor=body54(s,add2(base,(Vec){scale,0}),0,(Motion){{boost,scale},1},1,scale*scale);
    CHECK(pivot73(s,axle,rotor,(PivotSpec73){{0},{-scale,0},32,8*scale,100*scale}).value);
    CHECK(motor75(s,axle,rotor,-1,1000*scale*scale).value);
    Id probe=body54(s,base,0,(Motion){{boost,scale/1024},0},1e6,1);
    Peak joint={0},phase={0},energy={0},small={0},jitter={0};
    double last=0;
    for(int k=1;k<=seconds*hz;k++) {
        CHECK(step84(s,1./hz,it));
        double t=(double)k/hz;
        int r=row54(s,rotor,0),q=row54(s,probe,0);
        Pose p=s->w.pose[r]; Motion v=s->w.vel[r];
        Vec d=scale2(sub2(p.p,s->w.pose[row54(s,axle,0)].p),1/scale);
        record(&joint,hypot(d.x-cos(p.angle),d.y-sin(p.angle)),k);
        record(&phase,p.angle-t,k);
        double x=(v.v.x-boost)/scale,y=v.v.y/scale;
        last=.5*(x*x+y*y+v.w*v.w)-1;
        record(&energy,last,k);
        record(&small,(s->w.pose[q].p.y-offset)/scale-t/1024,k);
        record(&jitter,s->w.vel[q].v.x-boost,k);
    }
    printf("%d,%d,%d,%g,%g,%g",hz,it,seconds,scale,offset,boost);
    Peak peaks[]={joint,phase,energy,small,jitter};
    for(int i=0;i<5;i++) printf(",%.10g,%d",peaks[i].max,peaks[i].step);
    printf(",%.10g\n",last);
    CHECK(joint.max<.002 && phase.max<.001 && energy.max<.02 && small.max<1e-5 && jitter.max<1e-9);
    CHECK(close54(s));
}
int main(void) {
    select58(0);
    // Binary32 cannot even represent the first translated probe increment.
    volatile float x=1e9f;
    CHECK((float)(x+1./(128*1024))==x && 1e9+1./(128*1024)>1e9);
    puts("hz,it,seconds,scale,offset,boost,joint,step_j,phase,step_p,energy,step_e,drift,step_d,jitter,step_v,end_energy");
    for(int hz=64;hz<=128;hz*=2) for(int t=4;t<=300;t+=296) {
        int it=hz/8;
        run(hz,it,t,1,0,0); run(hz,it,t,1,1e9,0); run(hz,it,t,1,0,1e5);
        run(hz,it,t,.01,0,0); run(hz,it,t,100,0,0);
    }
}
