#include "query.h"
typedef struct { Space *s; enum JointKind79 kind; int pre,post,law; } Log;
static double before(void *ctx,Joint79 j) {
    Log *l=ctx;
    CHECK(j.kind==l->kind && l->pre==l->post && !dropPivot73(l->s,j.id));
    ++l->pre;
    return j.kind==RATCHET_KIND79?256:32;
}
static void after(void *ctx,Joint79 j) {
    Log *l=ctx;
    CHECK(++l->post==l->pre && j.kind==l->kind);
    double impulse=hypot(j.impulse.x,j.impulse.y)+fabs(j.scalar);
    CHECK(impulse<=(j.kind==RATCHET_KIND79?256:32)*j.dt+1e-10);
    if(l->post==1) CHECK(impulse>0);
}
static double law(void *ctx,Joint79 j,double x,Spring76 spec) {
    Log *l=ctx;
    CHECK(++l->law==l->pre && j.kind==l->kind);
    return -16*(x-spec.rest);
}
static void trial(int hz,enum JointKind79 kind) {
    Space *s=new54(0,0);
    CHECK(s);
    Id a=passive72(s,STATIC72,(Vec){0},0,(Motion){0});
    Vec pos=kind==GROOVE_KIND79?(Vec){.5,1}:(Vec){2,0};
    Id b=body54(s,pos,1,(Motion){.w=kind==RATCHET_KIND79?-1:0},1,1);
    PivotSpec73 spec={{0},{0},12,4,100};
    Spring76 spring={0,64,8,100};
    Drive77 drive={0,12,4,256};
    PivotId73 id={0};
    switch(kind) {
    case PIVOT_KIND79:id=pivot73(s,a,b,spec);break;
    case PIN_KIND79:id=pin74(s,a,b,spec,1);break;
    case SLIDE_KIND79:id=slide74(s,a,b,spec,.5,1);break;
    case MOTOR_KIND79:id=motor75(s,a,b,2,100);break;
    case ROTARY_KIND79:id=rotary75(s,a,b,(Angular75){-.5,.5,12,4,100});break;
    case RADIAL_KIND79:id=spring76(s,a,b,(Vec){0},(Vec){0},spring);break;
    case TORSION_KIND79:id=rotarySpring76(s,a,b,spring);break;
    case GEAR_KIND79:id=gear77(s,a,b,2,drive);break;
    case RATCHET_KIND79:id=ratchet77(s,a,b,.5,drive);break;
    case GROOVE_KIND79:id=groove78(s,a,b,spec,(Vec){1,0});break;
    }
    Log l={s,kind};
    int custom=kind==RADIAL_KIND79 || kind==TORSION_KIND79;
    CHECK(id.value && bind79(s,id,(Hooks79){&l,before,after,custom?law:NULL}));
    CHECK(!dropBody54(s,b));
    for(int i=0;i<3*hz;i++) {
        CHECK(step84(s,1./hz,hz/8));
        if(!i && kind==MOTOR_KIND79) NEAR(s->w.vel[row54(s,b,0)].w,-32./hz);
    }
    CHECK(l.post==3*hz && l.law==custom*l.post);
    Pose p=s->w.pose[row54(s,b,0)];
    Motion v=s->w.vel[row54(s,b,0)];
    switch(kind) {
    case PIVOT_KIND79:NEAR(p.p.x,0);break;
    case PIN_KIND79:NEAR(p.p.x,1);break;
    case SLIDE_KIND79:CHECK(p.p.x>=.49 && p.p.x<=1.01);break;
    case MOTOR_KIND79:NEAR(v.w,-2);break;
    case ROTARY_KIND79:CHECK(fabs(p.angle)<=.51);break;
    case RADIAL_KIND79:CHECK(fabs(p.p.x)<.001);break;
    case TORSION_KIND79:CHECK(fabs(p.angle)<.001);break;
    case GEAR_KIND79:NEAR(p.angle,0);break;
    case RATCHET_KIND79:NEAR(p.angle,1);break;
    case GROOVE_KIND79:NEAR(p.p.x,.5);NEAR(p.p.y,0);break;
    }
    CHECK(dropPivot73(s,id) && !dropPivot73(s,id) && dropBody54(s,b));
    CHECK(step84(s,1./hz,hz/8) && l.pre==3*hz && close54(s));
}
int main(void) {
    select58(0);
    for(int hz=64;hz<=128;hz*=2) for(int k=0;k<=GROOVE_KIND79;k++) trial(hz,k);
}
