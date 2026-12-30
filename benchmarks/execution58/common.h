#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <time.h>
#define CHECK(x)                                                                                             \
    do {                                                                                                     \
        if (!(x)) {                                                                                          \
            fprintf(stderr, "%d: %s\n", __LINE__, #x);                                                       \
            exit(2);                                                                                         \
        }                                                                                                    \
    } while (0)
#define NEAR(a, b) CHECK(fabs((double)(a) - (double)(b)) <= 1e-5)
enum { CAP = 220, FRAMES = 900, TAIL = 120 };
static const float dt = 1.0f / 60;
typedef struct {
    double x, y, c, s, vx, vy, w;
    int asleep;
} State;
static State states[CAP];
#if PROBE
static uint64_t lanes, wide, scalar;
static int width, activeFrames, wideFrames;
#endif
