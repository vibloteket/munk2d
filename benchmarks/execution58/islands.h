static int root59(int *parent,int i) {
    while(parent[i]!=i) {parent[i]=parent[parent[i]]; i=parent[i];}
    return i;
}
static void islands59(Space *s,double dt) {
    World *w=&s->w;
    int parent[LIMIT], busy[LIMIT]={0}, awake[LIMIT]={0};
    for(int i=0;i<=w->count;i++) parent[i]=i;
    Bank *bank=w->bank+(w->epoch&1);
    for(int i=0;i<bank->size;i++) {
        Block *b=bank->blocks+i;
        for(int j=0;j<b->used;j++) {
            int x=b->a[j],y=b->b[j];
            if(b->surface.x[j]!=0) busy[x]=busy[y]=1;
            if(s->mass[x].kind==KINEMATIC72) busy[y]=1;
            if(s->mass[y].kind==KINEMATIC72) busy[x]=1;
            if(s->mass[x].kind==DYNAMIC72 && s->mass[y].kind==DYNAMIC72)
                parent[root59(parent,x)]=root59(parent,y);
        }
    }
    if(s->pivots) for(int i=1;i<=s->pivots->count;i++) {
        Pivot73 *p=s->pivots->dense+i;
        int x=p->a,y=p->b;
        if(s->mass[x].kind==DYNAMIC72 && s->mass[y].kind==DYNAMIC72)
            parent[root59(parent,x)]=root59(parent,y);
        Hooks79 h=s->extensions?s->extensions->hooks[p->slot]:(Hooks79){0};
        if(s->mass[x].kind==KINEMATIC72 || s->mass[y].kind==KINEMATIC72 ||
           h.pre || h.post || h.law || (p->kind==MOTOR75 && p->angular.rate!=0))
            busy[x]=busy[y]=1;
    }
    for(int i=1;i<=w->count;i++) if(s->mass[i].kind==DYNAMIC72) {
        int k=w->pose[i].id,r=root59(parent,i);
        Rest59 *z=s->rest+k;
        Motion v=w->vel[i];
        int driven=s->updates && (s->updates->slot[k].fn || nonzero71(s->updates->load[k]));
        if(z->active || s->mass[i].position || busy[i] || driven || hypot(v.v.x,v.v.y)>s->idleSpeed || fabs(v.w)>s->idleSpeed)
            z->idle=0;
        else z->idle+=dt;
        z->active=0;
        if(z->idle<s->sleepTime) awake[r]=1;
    }
    for(int i=1;i<=w->count;i++) if(s->mass[i].kind==DYNAMIC72) {
        int k=w->pose[i].id,r=root59(parent,i);
        Rest59 *z=s->rest+k;
        if(awake[r] && z->asleep) z->idle=0;
        z->asleep=!awake[r]; z->group=w->pose[r].id;
        if(z->asleep) w->vel[i]=(Motion){0};
    }
    // Preserve bank indices for warm lookup and post callbacks. A mixed
    // block falls back to scalar active lanes; a fully idle block is skipped.
    for(int i=0;i<bank->size;i++) {
        Block *b=bank->blocks+i;
        for(int j=0;j<b->used;j++) {
            if(!inactive59(s,b->a[j],b->b[j])) continue;
            b->sleeping|=1u<<j;
            s->stats.solved--;
        }
    }
}
