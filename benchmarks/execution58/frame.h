// Pose.p and linear velocity refer to the mass center. Public local anchors,
// child offsets and local force points are measured from the body origin.
static Vec lever59(const Space *s,const Pose *p,Vec local) {
    return arm73(p->u,sub2(local,s->mass[s->w.index[p->id]].center));
}
static Vec origin59(const Space *s,int i) {
    const Pose *p=s->w.pose+i;
    return sub2(p->p,arm73(p->u,s->mass[i].center));
}
static int frame59(Space *s,Id id,Vec origin,double angle,Vec center) {
    if(!s || s->w.locked || !saneVec(origin) || !saneVec(center) || !isfinite(angle)) return 0;
    int i=row54(s,id,0);
    if(!i) return 0;
    Pose *p=s->w.pose+i;
    Vec u={cos(angle),sin(angle)}, pos=add2(origin,arm73(u,center));
    if(!saneVec(pos)) return 0;
    wakeSlot59(s,p->id);
    s->mass[i].center=center;
    p->u=u; p->angle=angle; p->p=pos;
    // New lever arms invalidate impulses. Keep geometry hints: query13
    // must certify them before reuse, including after a half turn.
    for(int k=0;k<2;k++) memset(s->w.bank[k].head,0,sizeof s->w.bank[k].head);
    if(s->pivots) for(int j=1;j<=s->pivots->count;j++) {
        Pivot73 *joint=s->pivots->dense+j;
        if(joint->bodyA==id || joint->bodyB==id) joint->lastDt=0;
    }
    return 1;
}
static int center59(Space *s,Id id,Vec center) {
    int i=s?row54(s,id,0):0;
    return i && frame59(s,id,origin59(s,i),s->w.pose[i].angle,center);
}
static int position59(Space *s,Id id,Position59 fn,void *user) {
    if(!s || s->w.locked) return 0;
    int i=row54(s,id,0);
    if(!i || s->mass[i].kind==STATIC72) return 0;
    wakeSlot59(s,s->w.pose[i].id);
    s->mass[i].position=fn;
    s->mass[i].positionUser=fn?user:NULL;
    return 1;
}
