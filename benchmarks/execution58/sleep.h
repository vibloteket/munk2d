// Stable body slots, not dense rows. Keep collision discovery active while
// sleeping so a new accepted edge can wake a component before gravity/solve.
static int sleeping59(const Space *s,Id id) {
    return kind72(s,id)==DYNAMIC72 && s->rest[id&4095].asleep;
}
static void wakeSlot59(Space *s,int slot) {
    if (!s->sleepTime) return;
    if(s->mass[s->w.index[slot]].kind==STATIC72) {
        for(int k=1;k<LIMIT;k++) s->rest[k]=(Rest59){.active=1};
        return;
    }
    int group=s->rest[slot].group;
    for(int k=1;k<LIMIT;k++) if(k==slot || (group && s->rest[k].group==group))
        s->rest[k]=(Rest59){.active=1};
}
static int wake59(Space *s,Id id) {
    if (!s || s->w.locked || kind72(s,id)!=DYNAMIC72) return 0;
    wakeSlot59(s,id&4095);
    return 1;
}
static int motion59(Space *s,Id id,Motion v) {
    if (!saneVec(v.v) || !isfinite(v.w) || !wake59(s,id)) return 0;
    s->w.vel[row54(s,id,0)]=v;
    return 1;
}
static int sleepPolicy59(Space *s,double seconds,double speed) {
    if (!s || s->w.locked || !(seconds>=0 && speed>=0 && isfinite(seconds+speed))) return 0;
    s->sleepTime=seconds; s->idleSpeed=speed;
    memset(s->rest,0,sizeof s->rest);
    return 1;
}
static int inactive59(const Space *s,int a,int b) {
    return s->rest[s->w.pose[a].id].asleep || s->rest[s->w.pose[b].id].asleep;
}
