/* Standalone 2.4.1 reproducer: only the public API, no space, no observer. */
#include <chipmunk/chipmunk.h>
#include <math.h>
#include <stdio.h>

int main(void) {
    int failures = 0;
    puts("offset,y,order,nx,ny,distance,projected,overlap_after_separation,normal_ok,depth_ok");
    const double offsets[] = {.35, .25}, heights[] = {0, .001, -.001};
    for (int x = 0; x < 2; x++)
        for (int y = 0; y < 3; y++)
            for (int swap = 0; swap < 2; swap++) {
                cpBody *a = cpBodyNew(1, 1), *b = cpBodyNew(1, 1);
                cpBodySetPosition(a, cpv(0, heights[y]));
                cpBodySetPosition(b, cpv(offsets[x], 0));
                cpShape *circle = cpCircleShapeNew(a, .65, cpvzero);
                cpShape *capsule = cpSegmentShapeNew(b, cpv(-.75, 0), cpv(.75, 0), .3);
                cpShapeCacheBB(circle);
                cpShapeCacheBB(capsule);
                cpContactPointSet hit =
                    swap ? cpShapesCollide(capsule, circle) : cpShapesCollide(circle, capsule);
                if (hit.count != 1) {
                    fprintf(stderr, "expected one contact, got %d\n", hit.count);
                    return 2;
                }
                cpVect n = hit.normal;
                double projected = cpvdot(cpvsub(hit.points[0].pointB, hit.points[0].pointA), n);
                double depth = .95 - fabs(heights[y]);
                /* Translate the circle by slightly more than the true penetration along the
                 * reported exit. */
                cpBodySetPosition(
                    a, cpvadd(cpBodyGetPosition(a), cpvmult(n, (swap ? 1 : -1) * (depth + .0001))));
                cpShapeCacheBB(circle);
                int overlap = cpShapesCollide(circle, capsule).count;
                int normal_ok = fabs(n.x) < 1e-6 && fabs(fabs(n.y) - 1) < 1e-6 && overlap == 0;
                int depth_ok = fabs(projected + depth) < 1e-6 &&
                               fabs(hit.points[0].distance - projected) < 1e-6;
                printf("%.2f,%.3f,%s,%.10g,%.10g,%.10g,%.10g,%d,%d,%d\n", offsets[x], heights[y],
                       swap ? "capsule-first" : "circle-first", n.x, n.y, hit.points[0].distance,
                       projected, overlap, normal_ok, depth_ok);
                failures += !normal_ok || !depth_ok;
                cpShapeFree(circle);
                cpShapeFree(capsule);
                cpBodyFree(a);
                cpBodyFree(b);
            }
    return failures ? 1 : 0;
}
