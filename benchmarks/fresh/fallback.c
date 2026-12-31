// Exercise the private support paths against the original branch rules.
#include "cpCollision.c"
#include <stdlib.h>
int main(void) {
  struct cpSplittingPlane p[12] = {0};
  for (int count = 3; count <= 12; count++) {
    cpPolyShape poly = {0};
    poly.count = count;
    poly.planes = p;
    for (int i = 0; i < count; i++) {
      p[i].v0 = cpvforangle(6.283185307179586 * i / count);
      p[i].n = cpvforangle(6.283185307179586 * (i - .5) / count);
    }
    for (int x = -12; x <= 12; x++)
      for (int y = -12; y <= 12; y++) {
        cpVect n = cpv(x, y);
        int k = 0;
        for (int i = 1; i < count; i++)
          if (cpvdot(p[i].v0, n) > cpvdot(p[k].v0, n))
            k = i;
        if (PolySupportPointIndex(count, p, n) != k)
          abort();
        struct Edge e = SupportEdgeForPoly(&poly, n);
        int j = (k + 1) % count;
        int a =
            cpvdot(n, p[k].n) > cpvdot(n, p[j].n) ? (k + count - 1) % count : k;
        if (!cpveql(e.a.p, p[a].v0) || !cpveql(e.b.p, p[(a + 1) % count].v0))
          abort();
      }
  }
}
