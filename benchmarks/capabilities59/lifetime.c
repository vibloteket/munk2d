#include "batch.h"
Space *open59(void) { return new54(0,0); }
Id add59body(Space *s) { return body54(s,(Vec){3,4},0,(Motion){0},1,1); }
int remove59body(Space *s,Id id) { return dropBody54(s,id); }
int awake59body(Space *s,Id id) { return wake59(s,id); }
int destroy59(Space *s) { return close54(s); }
int positions59(Space *s,double *out,int n) {
    BodyRow59 rows[LIMIT];
    int count=bodies59(s,rows,LIMIT);
    if(count<0 || count>n) return -1;
    for(int i=0;i<count;i++) {
        out[2*i]=rows[i].frame.origin.x;
        out[2*i+1]=rows[i].frame.origin.y;
    }
    return count;
}
