#include <stdlib.h>
static int deny;
static void *testAlloc(size_t n,size_t size){return deny?NULL:calloc(n,size);}
#define calloc testAlloc
#include "space.h"
int main(void){
 deny=1;CHECK(!new54(-10,1));deny=0;
 Space *s=new54(-10,1);CHECK(s);deny=1;
 CHECK(!track59(s,(Hooks59){0}) && !s->life);
 CHECK(!strcmp(select58(1),"scalar") && !enabled);
 for(int i=0;i<4;i++){
 Id id=body54(s,(Vec){3*i,.5},0,(Motion){0},1,.125);CHECK(id);
 CHECK(attach54(s,id,(Spec54){disk(.5,1,.5),{0},everyone,0}));
 }
 CHECK(step84(s,1./64,6) && lanes58==28 && !vectors);
 CHECK(close54(s));
}
