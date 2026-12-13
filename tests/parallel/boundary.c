/* Standalone public API reproducer, no trace hooks, no private headers. */
#include <chipmunk/chipmunk.h>
#include <chipmunk/cpHastySpace.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    int n = atoi(argv[1]), threads = atoi(argv[2]);
    if ((n != 50 && n != 51) || threads < 1 || threads > 2) return 2;
    cpSpace *s = cpHastySpaceNew();
    cpHastySpaceSetThreads(s, threads);
    cpSpaceSetGravity(s, cpv(0, -10));
    cpShape *floor = cpSpaceAddShape(s, cpSegmentShapeNew(cpSpaceGetStaticBody(s), cpv(-2,0), cpv(110,0), 0));
    cpShape *shapes[51];
    cpBody *bodies[51];
    for (int i=0; i<n; i++) {
        bodies[i] = cpSpaceAddBody(s, cpBodyNew(1,1));
        cpBodySetPosition(bodies[i], cpv(2*i,.49));
        shapes[i] = cpSpaceAddShape(s, cpCircleShapeNew(bodies[i],.5,cpvzero));
    }
    printf("bodies=%d threads=%lu\n", n, cpHastySpaceGetThreads(s));
    fflush(stdout);
    for (int i=0; i<32; i++) cpHastySpaceStep(s, 1./240);
    for (int i=0; i<n; i++) {
        cpSpaceRemoveShape(s,shapes[i]); cpShapeFree(shapes[i]);
        cpSpaceRemoveBody(s,bodies[i]); cpBodyFree(bodies[i]);
    }
    cpSpaceRemoveShape(s,floor); cpShapeFree(floor); cpHastySpaceFree(s);
    puts("completed");
    return 0;
}
