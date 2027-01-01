/* Diagnostics for the untouched stock FallingCircles reference fixture. */
#define RESEARCH40_DRIVER 1
#include "probe.h"
#include "../runner.c"
#undef main
uint64_t fc_phase[6], fc_counts[8], fc_trace=UINT64_C(14695981039346656037);
#if ENGINE && (FC_WITNESS || FC_PHASE)
static uint64_t sum_pairs, sum_solved, sum_wide, routes[5];
#endif
#if ENGINE && FC_WITNESS
static void hash(const void *in, size_t n) {
    const unsigned char *p=in;
    for(size_t j=0;j<n;++j)fc_trace=(fc_trace^p[j])*UINT64_C(1099511628211);
}
#endif
int main(void) {
    Benchmark *b=find_benchmark("FallingCircles");
    if(!b || b->reference_size!=50 || b->steps!=1300)return 9;
    benchmarkContactSolver=CP_CONTACT_SOLVER_AVX2;
    void *state=NULL;
    cpSpace *space=b->init(50,&state);
#if ENGINE
    PtrArray bodies={0}, shapes={0};
    printf("{");
    if(!import_scene(space,b,&bodies,&shapes))return 9;
#else
    printf("{");
#endif
    uint64_t frame[1300], c0=ns(CLOCK_PROCESS_CPUTIME_ID), w0=ns(CLOCK_MONOTONIC);
    for(int i=0;i<1300;++i){
        uint64_t start=ns(CLOCK_MONOTONIC);
#if ENGINE
        if(!adapter_step(b,cpSpaceGetIterations(space)))return 9;
#else
        b->update(space,state,1.0/FPS);
#endif
        frame[i]=ns(CLOCK_MONOTONIC)-start;
#if ENGINE && (FC_WITNESS || FC_PHASE)
        ++routes[scratch.route];
        sum_pairs+=world->stats.queries;sum_solved+=world->stats.solved;sum_wide+=world->stats.wide;
#if FC_WITNESS
        for(int j=1;j<=world->w.count;j++){
            Pose p=world->w.pose[j];Motion v=world->w.vel[j];
            double values[]={p.p.x,p.p.y,p.u.x,p.u.y,p.angle,v.v.x,v.v.y,v.w};
            hash(values,sizeof(values));
        }
        Bank *bank=world->w.bank+(world->w.epoch&1);
        for(int j=0;j<bank->size;j++){
            Block *x=bank->blocks+j;
            for(int k=0;k<x->used;k++){
                int ids[]={x->a[k],x->b[k],x->face[k]};
                double f[]={x->nx.x[k],x->ny.x[k],x->row[0].lambda.x[k],x->row[1].lambda.x[k],x->jt.x[k]};
                hash(ids,sizeof(ids));hash(f,sizeof(f));
            }
        }
        hash(&scratch.used,sizeof(scratch.used));
#endif
#endif
    }
    uint64_t wall=ns(CLOCK_MONOTONIC)-w0,cpu=ns(CLOCK_PROCESS_CPUTIME_ID)-c0;
#if ENGINE
    Summary q=readback(space,1300,&bodies,&shapes);
#else
    Summary q=collect_summary(space,1300);
#endif
    printf("\"signature\":\"%016llx\",\"trace\":\"%016llx\",\"wall\":%llu,\"cpu\":%llu,\"frames\":[",
       (unsigned long long)signature(&q),(unsigned long long)fc_trace,(unsigned long long)wall,(unsigned long long)cpu);
    for(int i=0;i<1300;++i)printf("%s%llu",i?",":"",(unsigned long long)frame[i]);
    printf("],\"phase\":[");for(int i=0;i<6;++i)printf("%s%llu",i?",":"",(unsigned long long)fc_phase[i]);
    printf("],\"counts\":[");for(int i=0;i<8;++i)printf("%s%llu",i?",":"",(unsigned long long)fc_counts[i]);
    printf("]");
#if ENGINE && (FC_WITNESS || FC_PHASE)
    printf(",\"routes\":[");for(int i=0;i<5;++i)printf("%s%llu",i?",":"",(unsigned long long)routes[i]);
    printf("],\"queries\":%llu,\"solved\":%llu,\"wide\":%llu,\"cell_width\":%.10g",
       (unsigned long long)sum_pairs,(unsigned long long)sum_solved,(unsigned long long)sum_wide,2*world->w.radius+.03);
#endif
    puts("}");
#if ENGINE
    if(!close54(world))return 9;
    free(keys);ptr_array_dispose(&bodies);ptr_array_dispose(&shapes);
#endif
    free_space_children(space);cpSpaceFree(space);if(b->destroy_state)b->destroy_state(state);
}
