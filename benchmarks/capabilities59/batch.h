#pragma once
#include "query.h"
// Caller-owned value rows. A short read reports required length without writes.
typedef struct { Id id; Frame59 frame; Motion motion; Load71 load; } BodyRow59;
static int bodies59(const Space *s,BodyRow59 *rows,int capacity) {
    if(!s || s->w.locked || capacity<0 || (capacity && !rows)) return -1;
    int n=s->w.count;
    if(capacity<n) return n;
    for(int i=1;i<=n;i++) {
        Pose p=s->w.pose[i];
        Id id=id54(s,0,p.id);
        BodyRow59 r={id,{origin59(s,i),p.angle},s->w.vel[i]};
        if(!getLoad71(s,id,&r.load)) return -1;
        rows[i-1]=r;
    }
    return n;
}
// Validate the full selection before mutating, including generation, space,
// duplicate IDs, passive-body restrictions and transformed center overflow.
static int writeBodies59(Space *s,const BodyRow59 *rows,int n) {
    if(!s || s->w.locked || n<0 || n>s->w.count || (n && !rows)) return 0;
    unsigned char seen[LIMIT]={0};
    int loads=0;
    for(int j=0;j<n;j++) {
        BodyRow59 r=rows[j];
        int i=row54(s,r.id,0);
        if(!i || seen[i]++) return 0;
        double a=r.frame.angle;
        if(!isfinite(a) || !saneVec(r.frame.origin) || !saneVec(r.motion.v) ||
           !isfinite(r.motion.w) || !saneVec(r.load.force) || !isfinite(r.load.torque)) return 0;
        Mass m=s->mass[i];
        if(!saneVec(add2(r.frame.origin,arm73((Vec){cos(a),sin(a)},m.center)))) return 0;
        if(m.kind==STATIC72 && (r.motion.v.x || r.motion.v.y || r.motion.w)) return 0;
        if(nonzero71(r.load)) {
            if(m.kind!=DYNAMIC72) return 0;
            loads=1;
        }
    }
    if(loads && !reserve71(s)) return 0;
    for(int j=0;j<n;j++) {
        BodyRow59 r=rows[j];
        int i=row54(s,r.id,0);
        if(!frame59(s,r.id,r.frame.origin,r.frame.angle,s->mass[i].center)) return 0;
        s->w.vel[i]=r.motion;
        if(s->mass[i].kind==DYNAMIC72 && !setLoad71(s,r.id,r.load)) return 0;
    }
    return 1;
}
