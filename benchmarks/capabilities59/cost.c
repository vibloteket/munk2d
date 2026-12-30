#include "batch.h"
static long ns(void){struct timespec t;CHECK(!clock_gettime(CLOCK_MONOTONIC,&t));return t.tv_sec*1000000000L+t.tv_nsec;}
static int cmp(const void *a,const void *b){long x=*(const long*)a,y=*(const long*)b;return (x>y)-(x<y);}
static unsigned calls;
static void surface(void *ctx,Visit59 v,Material59 *m){calls++;m->mu=.5;m->restitution=.2;}
static void sample(int hz,int mode,int rep){
    Space *s=new54(-10,0); CHECK(s && budget55(s,256));
    if(mode>=1) CHECK(track59(s,(Hooks59){.material=surface}));
    if(mode==5) CHECK(sleepPolicy59(s,.25,.001));
    for(int i=0;i<32;i++){
        Vec p={i*4.,0}; Id a=passive72(s,STATIC72,p,0,(Motion){0});
        Id b=body54(s,add2(p,(Vec){0,.5}),0,(Motion){0},1,1);
        CHECK(attach54(s,a,(Spec54){segment59((Vec){1,0},0,.5),{0},everyone,0}));
        CHECK(attach54(s,b,(Spec54){disk(.5,1,.5),{0},everyone,0}));
        if(mode>=2) CHECK(attach54(s,a,(Spec54){disk(.25,1,0),{0,.5},everyone,1}));
        if(mode>=3) CHECK(pin74(s,a,b,(PivotSpec73){{-1,0},{0,-.5},10,4,50},1).value);
    }
    long times[1024],sum=0; calls=0;
    for(int k=-hz;k<8*hz;k++){
        long start=ns(); CHECK(step84(s,1./hz,hz/8));
        if(mode>=4){BodyRow59 rows[64];CHECK(bodies59(s,rows,64)==64);CHECK(isfinite(rows[63].frame.origin.y));
            CHECK(points59(s,(Vec){0,.5},0,everyone,1,NULL,0)==2);}
        long t=ns()-start;
        CHECK(s->stats.sensed==(mode>=2?32:0));
        if(k>=0){CHECK(s->stats.solved==(mode==5?0:32));sum+=t;times[k]=t;}
    }
    CHECK(calls==(mode?9*hz*32:0));
    int n=8*hz; qsort(times,n,sizeof(long),cmp);
    printf("%d,%d,%d,%.3f,%ld\n",hz,mode,rep,(double)sum/n,times[n*99/100]);
    CHECK(close54(s));
}
int main(void){select58(0);puts("hz,mode,rep,mean_ns,p99_ns");
    for(int r=0;r<6;r++)for(int hz=64;hz<=128;hz*=2)for(int m=0;m<6;m++)sample(hz,(m+r)%6,r);}
