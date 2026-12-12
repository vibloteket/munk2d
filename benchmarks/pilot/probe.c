/* Standalone, untimed companion to the stock CLI, one scenario/world per process.
 * Include the actual fixtures like benchmarks/test_cleanup.c. Never time this binary. */
#include "../../src/cpContactSolver.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

static void observedStep(cpSpace *, cpFloat);
#define cpSpaceStep observedStep
#define main stockMain
#include "../munkbench.c"
#undef main
#undef cpSpaceStep

static cpContactSolverKernel kernel;
static long long steps, packetSteps, wideSteps, wideLanes, pairs, newPairs, points, active, edges, initial;
static int maxPairs, largest, components, maxSleeping, maxJoints;
static uint64_t *previous, *current;
static int prevCount;
static int *parent;
static int comparePair(const void *a, const void *b) {
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return (x > y) - (x < y);
}
static void countKernel(cpContactSolverContext *s, int iterations) {
    for (int i = 0; i < s->packetCount; ++i) {
        int n = s->packets[i].lanes;
        if (n > 1) wideLanes += (long long)n * iterations;
    }
    kernel(s, iterations);
}
static int root(int i) {
    while (parent[i] >= 0) i = parent[i];
    return i;
}
/* Components induced by contacts and joints on active dynamic bodies only.
 * Temporarily tag unused fixture body user-data slots between steps. */
static void join(cpBody *a, cpBody *b) {
    int i = (int)(uintptr_t)a->userData - 1, j = (int)(uintptr_t)b->userData - 1;
    if (i < 0 || j < 0) return;
    i = root(i); j = root(j);
    if (i == j) return;
    if (parent[i] > parent[j]) { int t = i; i = j; j = t; }
    parent[i] += parent[j]; parent[j] = i;
}
static void observedStep(cpSpace *space, cpFloat dt) {
    cpContactSolverContext *ctx = cpContactSolverGet(space);
    if (ctx && !kernel) { kernel = ctx->kernel; ctx->kernel = countKernel; }
    long long before = wideLanes;
    cpSpaceStep(space, dt);
    assert(cpSpaceGetIterations(space) == 10);
    ++steps;
    packetSteps += ctx && ctx->usedLastStep;
    wideSteps += wideLanes > before;
    cpArray *bodies = space->dynamicBodies, *arbs = space->arbiters, *joints = space->constraints;
    parent = realloc(parent, (bodies->num + 1) * sizeof(*parent));
    current = realloc(current, (arbs->num + 1) * sizeof(*current));
    assert(parent && current);
    int n = 0, sleeping = 0;
    for (int i = 0; i < space->sleepingComponents->num; ++i)
        for (cpBody *b = space->sleepingComponents->arr[i]; b; b = b->sleeping.next) ++sleeping;
    if (sleeping > maxSleeping) maxSleeping = sleeping;
    for (int i = 0; i < bodies->num; ++i) {
        cpBody *b = bodies->arr[i];
        assert(!b->userData);
        if (cpBodyGetType(b) == CP_BODY_TYPE_DYNAMIC) {
            parent[n] = -1;
            b->userData = (void *)(uintptr_t)(++n);
        }
    }
    active += n;
    for (int i = 0; i < arbs->num; ++i) {
        cpArbiter *a = arbs->arr[i];
        join(a->body_a, a->body_b);
        uint64_t x = a->a->hashid, y = a->b->hashid;
        assert(x <= UINT32_MAX && y <= UINT32_MAX && x != y);
        current[i] = x < y ? (x << 32) | y : (y << 32) | x;
        points += a->count;
    }
    for (int i = 0; i < joints->num; ++i) {
        cpConstraint *j = joints->arr[i];
        join(j->a, j->b);
    }
    if (joints->num > maxJoints) maxJoints = joints->num;
    int count = 0;
    for (int i = 0; i < n; ++i) if (parent[i] < 0) {
        ++count;
        if (-parent[i] > largest) largest = -parent[i];
    }
    if (count > components) components = count;
    for (int i = 0; i < bodies->num; ++i) ((cpBody *)bodies->arr[i])->userData = NULL;
    qsort(current, arbs->num, sizeof(*current), comparePair);
    int j = 0;
    for (int i = 0; i < arbs->num; ++i) {
        assert(i == 0 || current[i] > current[i-1]);
        while (j < prevCount && previous[j] < current[i]) ++j;
        if (steps > 1 && (j == prevCount || previous[j] != current[i])) ++newPairs;
    }
    if (steps == 1) initial = arbs->num;
    if (maxPairs < arbs->num) maxPairs = arbs->num;
    pairs += arbs->num;
    edges += joints->num;
    prevCount = arbs->num;
    uint64_t *swap = previous; previous = current; current = swap;
}
int main(int argc, char **argv) {
    /* Run through the unmodified summary path, including metrics and cleanup. */
    assert(argc == 8 && !strcmp(argv[1], "--summary-json") && !strcmp(argv[2], "--checkpoints") && !strcmp(argv[4], "--profile") && !strcmp(argv[6], "-b"));
    const char *mode = getenv("PILOT_SOLVER");
    assert(mode && (!strcmp(mode, "baseline") || !strcmp(mode, "avx2")));
    char *args[11] = {argv[0], "--contact-solver", (char *)mode, argv[1], argv[2], argv[3], argv[4], argv[5], argv[6], argv[7], NULL};
    Benchmark *bench = find_benchmark(argv[7]);
    assert(bench);
    int status = stockMain(10, args);
    assert(!status && steps == bench->steps * (bench->update == add_pair_update ? 4 : 1));
    fprintf(stderr, "{\"steps\":%lld,\"active\":%lld,\"pairs\":%lld,\"initial\":%lld,\"newPairs\":%lld,\"points\":%lld,\"maxPairs\":%d,\"largest\":%d,\"components\":%d,\"maxSleeping\":%d,\"maxJoints\":%d,\"jointSteps\":%lld,\"packetSteps\":%lld,\"wideSteps\":%lld,\"wideLanes\":%lld}\n",
            steps, active, pairs, initial, newPairs, points, maxPairs, largest, components, maxSleeping, maxJoints, edges, packetSteps, wideSteps, wideLanes);
    free(parent); free(previous); free(current);
    return status;
}
