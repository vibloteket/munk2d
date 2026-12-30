#pragma once
#include "query.h"
// In-process snapshot/fork only. Caller-owned hook contexts are borrowed,
// not serialized. Rebind before stepping if those contexts refer to the source.
static Id remap59(const Space *dst,Id old) {
    return old ? (old & ~((Id)0x7ffff<<13)) | ((Id)dst->token<<13) : 0;
}
static Space *fork59(const Space *src) {
    if (!src || src->w.locked) return NULL;
    Space *dst=new54(0,0);
    if (!dst) return NULL;
    uint32_t token=dst->token;
    *dst=*src;
    dst->token=token;
    dst->sensor=NULL; dst->updates=NULL; dst->pivots=NULL;
    dst->extensions=NULL; dst->life=NULL;
#define COPY59(field) do { if (src->field) { \
    dst->field=malloc(sizeof *dst->field); \
    if (!dst->field) goto fail; \
    *dst->field=*src->field; \
} } while(0)
    COPY59(updates); COPY59(pivots); COPY59(extensions); COPY59(life);
    COPY59(sensor);
#undef COPY59
    if (dst->sensor) {
        Sensors *q=dst->sensor;
        q->events=NULL;
        if (dst->capacity) {
            q->events=malloc(sizeof(Event)*dst->capacity);
            if (!q->events) goto fail;
        }
        for (int i=0;i<q->count;i++) {
            Event e=src->sensor->events[i];
            Pair p=e.pair;
            e.pair=(Pair){remap59(dst,p.bodyA),remap59(dst,p.bodyB),
                          remap59(dst,p.shapeA),remap59(dst,p.shapeB)};
            q->events[i]=e;
        }
    }
    if (dst->pivots) for (int i=1;i<=dst->pivots->count;i++) {
        Pivot73 *p=dst->pivots->dense+i;
        p->bodyA=remap59(dst,p->bodyA); p->bodyB=remap59(dst,p->bodyB);
    }
    return dst;
fail:
    close54(dst);
    return NULL;
}
