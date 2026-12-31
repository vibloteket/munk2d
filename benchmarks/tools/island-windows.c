/* Native, single-caller #57 screen. Use run-island-windows.sh for the matrix. */
#define _POSIX_C_SOURCE 200809L
#include <inttypes.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <time.h>
#include "chipmunk/chipmunk.h"

#define CHECK(x) do { if(!(x)){ fprintf(stderr,"island-windows:%d: %s\n",__LINE__,#x); exit(1); } } while(0)
enum { Stacks, Mechanisms, Sparse, Tiny, Height = 6, Links = 12 };
static const cpFloat dt = 1.0/120.0;
static const char *names[] = {"stacks", "mechanisms", "sparse", "tiny"};

typedef struct {
	cpSpace *s;
	int scene, groups, n, ns, nc;
	cpBody **b;
	cpShape **shapes;
	cpConstraint **joints;
	int contacts;
	double origin;
} World;

static double now(clockid_t clock)
{
	struct timespec t;
	CHECK(clock_gettime(clock, &t) == 0);
	return t.tv_sec + t.tv_nsec*1e-9;
}

static void post(cpArbiter *a, cpSpace *s, void *data)
{
	(void)a; (void)s;
	((World *)data)->contacts++;
}

static void setup(World *w, int scene, int groups, int sleeping, double origin)
{
	memset(w, 0, sizeof(*w));
	w->scene=scene; w->groups=groups; w->origin=origin;
	w->n=groups*(scene==Mechanisms ? Links : scene==Stacks ? Height : 1);
	w->s=cpSpaceNew();
	w->b=calloc(w->n,sizeof(*w->b)); w->shapes=calloc(w->n+1,sizeof(*w->shapes)); w->joints=calloc(w->n,sizeof(*w->joints));
	CHECK(w->b && w->shapes && w->joints);
	cpSpaceSetGravity(w->s,cpv(0,-10));
	cpSpaceSetCollisionSlop(w->s,.005);
	cpSpaceSetIterations(w->s,30);
	if(sleeping){
		cpSpaceSetSleepTimeThreshold(w->s,.4);
		cpSpaceSetIdleSpeedThreshold(w->s,.01);
	}
	cpBody *anchor=cpSpaceGetStaticBody(w->s);
	if(scene!=Mechanisms) w->shapes[w->ns++]=cpSpaceAddShape(w->s,cpSegmentShapeNew(anchor,cpv(origin-2,origin),cpv(origin+groups*4,origin),0));
	for(int i=0;i<w->n;i++){
		int group=scene==Mechanisms ? i/Links : scene==Stacks ? i/Height : i;
		int member=scene==Mechanisms ? i%Links : scene==Stacks ? i%Height : 0;
		cpFloat x=origin+4*group, y=origin+(scene==Mechanisms ? -1-member : .5+member);
		cpBody *b=w->b[i]=cpSpaceAddBody(w->s,cpBodyNew(1,1));
		cpBodySetPosition(b,cpv(x,y));
		if(scene==Mechanisms){
			cpBody *a=member ? w->b[i-1] : anchor;
			w->joints[w->nc++]=cpSpaceAddConstraint(w->s,cpPinJointNew(a,b,member ? cpvzero : cpv(x,origin),cpvzero));
		} else {
			cpShape *shape=scene==Stacks ? cpBoxShapeNew(b,1,1,0) : cpCircleShapeNew(b,.5,cpvzero);
			w->shapes[w->ns++]=cpSpaceAddShape(w->s,shape);
			cpShapeSetFriction(shape,.7);
		}
	}
	cpCollisionHandler *h=cpSpaceAddGlobalCollisionHandler(w->s);
	h->postSolveFunc=post; h->userData=w;
}

static void cleanup(World *w)
{
	for(int i=0;i<w->nc;i++){ cpSpaceRemoveConstraint(w->s,w->joints[i]); cpConstraintFree(w->joints[i]); }
	for(int i=0;i<w->ns;i++){ cpSpaceRemoveShape(w->s,w->shapes[i]); cpShapeFree(w->shapes[i]); }
	for(int i=0;i<w->n;i++){ cpSpaceRemoveBody(w->s,w->b[i]); cpBodyFree(w->b[i]); }
	cpSpaceFree(w->s);
	free(w->joints); free(w->shapes); free(w->b);
}

static uint64_t mix(uint64_t hash, double value)
{
	uint64_t bits;
	memcpy(&bits,&value,sizeof(bits));
	return (hash^bits)*UINT64_C(1099511628211);
}

static int inspect(World *w, uint64_t *digest, double *depth, double *gap, double *speed)
{
	int dormant=0;
	for(int i=0;i<w->n;i++){
		cpBody *b=w->b[i];
		cpVect p=cpBodyGetPosition(b), v=cpBodyGetVelocity(b);
		double ang=cpBodyGetAngle(b), spin=cpBodyGetAngularVelocity(b);
		CHECK(isfinite(p.x)&&isfinite(p.y)&&isfinite(v.x)&&isfinite(v.y)&&isfinite(ang)&&isfinite(spin));
		int asleep=cpBodyIsSleeping(b);
		dormant+=asleep;
		const double values[]={p.x,p.y,v.x,v.y,ang,spin,asleep};
		for(unsigned j=0;j<sizeof(values)/sizeof(*values);j++) *digest=mix(*digest,values[j]);
		*speed=fmax(*speed,cpvlength(v));
		if(w->scene==Mechanisms){
			cpVect a=i%Links ? cpBodyGetPosition(w->b[i-1]) : cpv(w->origin+4*(i/Links),w->origin);
			*gap=fmax(*gap,fabs(cpvdist(a,p)-1));
		} else {
			// Independently compute shape support against the plane from its pose.
			double support=w->scene==Stacks ? .5*(fabs(cos(ang))+fabs(sin(ang))) : .5;
			*depth=fmax(*depth,w->origin+support-p.y);
		}
	}
	*digest=mix(*digest,w->contacts);
	return dormant;
}

static int compare(const void *a,const void *b)
{
	double x=*(const double *)a,y=*(const double *)b;
	return (x>y)-(x<y);
}

static void row(World *w,const char *label,int sleeping,double *sample,int n,double cpu,int dormant,uint64_t digest,double depth,double gap,double speed)
{
	struct rusage ru;
	CHECK(!getrusage(RUSAGE_SELF,&ru));
	double sum=0;
	for(int i=0;i<n;i++) sum+=sample[i];
	qsort(sample,n,sizeof(*sample),compare);
	printf("%s,%d,%d,%.0f,%s,%d,%.3f,%.3f,%.3f,%.3f,%.3f,%ld,%d,%d,%016" PRIx64 ",%.9g,%.9g,%.9g\n",
		names[w->scene],w->groups,sleeping,w->origin,label,n,(sum/n)*1e6,sample[(n-1)/2]*1e6,
		sample[(99*n+99)/100-1]*1e6,sample[n-1]*1e6,cpu*1e6/n,ru.ru_maxrss,dormant,w->contacts,digest,depth,gap,speed);
}

int main(int argc,char **argv)
{
	CHECK(argc==6);
	int scene=0;
	while(scene<=Tiny && strcmp(argv[1],names[scene])) scene++;
	int groups=atoi(argv[2]),mode=atoi(argv[3]),n=atoi(argv[4]);
	double origin=atof(argv[5]);
	/* Mode 0: sleeping disabled. 1: enabled. 2: enabled but timer unreachable. */
	CHECK(scene<=Tiny && groups>0 && groups<=4096 && mode>=0 && mode<=2 && n>=30 && n<=36000);
	World w;
	setup(&w,scene,groups,mode,origin);
	if(mode==2) cpSpaceSetSleepTimeThreshold(w.s,1e9);
	puts("scene,groups,mode,origin,window,samples,mean_us,p50_us,p99_us,max_us,cpu_us,peak_rss_kib,sleeping,post_contacts,digest,floor_depth,pin_gap,peak_speed");
	double *sample=calloc(n,sizeof(*sample)),depth=0,gap=0,speed=0;
	CHECK(sample);
	uint64_t digest=UINT64_C(1469598103934665603);
	int dormant=0;
	for(int window=0;window<2;window++){
		if(window){ for(int i=0;i<720;i++) cpSpaceStep(w.s,dt); }
		w.contacts=0;
		int count=window ? n : 36;
		CHECK(n>=count);
		double cpu=now(CLOCK_PROCESS_CPUTIME_ID);
		for(int i=0;i<count;i++){
			double t=now(CLOCK_MONOTONIC);
			cpSpaceStep(w.s,dt);
			sample[i]=now(CLOCK_MONOTONIC)-t;
		}
		cpu=now(CLOCK_PROCESS_CPUTIME_ID)-cpu;
		dormant=inspect(&w,&digest,&depth,&gap,&speed);
		CHECK(mode==1 || dormant==0);
		CHECK(!window || mode!=1 || dormant==w.n);
		row(&w,window?"settled":"startup",mode,sample,count,cpu,dormant,digest,depth,gap,speed);
	}
	/* Interrupt one island at a time; keep newly awakened groups out of the
	 * timing of subsequent impulses by waiting for full return to rest. */
	int wake=12;
	double cpu=0;
	w.contacts=0;
	for(int i=0;i<wake;i++){
		int at=(i%groups)*(w.n/groups)+(w.n/groups)-1;
		cpBody *b=w.b[at];
		CHECK(mode!=1 || cpBodyIsSleeping(b));
		double c=now(CLOCK_PROCESS_CPUTIME_ID),t=now(CLOCK_MONOTONIC);
		cpBodyApplyImpulseAtLocalPoint(b,cpv(0,scene==Mechanisms ? -.2 : .2),cpvzero);
		cpSpaceStep(w.s,dt);
		sample[i]=now(CLOCK_MONOTONIC)-t;
		cpu+=now(CLOCK_PROCESS_CPUTIME_ID)-c;
		dormant=inspect(&w,&digest,&depth,&gap,&speed);
		CHECK(mode!=1 || dormant==w.n-w.n/groups);
		for(int j=0;j<480;j++){
			cpSpaceStep(w.s,dt);
			// Sample every recovery step in a separate, untimed quality pass.
			if(groups<=24) dormant=inspect(&w,&digest,&depth,&gap,&speed);
		}
		if(groups>24) dormant=inspect(&w,&digest,&depth,&gap,&speed);
		CHECK(mode!=1 || dormant==w.n);
	}
	CHECK(depth<=.015 && gap<=.015 && speed<.5);
	row(&w,"wake+step",mode,sample,wake,cpu,dormant,digest,depth,gap,speed);
	free(sample); cleanup(&w);
}
