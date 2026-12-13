#pragma once
#include <stdint.h>
#include <time.h>
#define PHASES(X)                                                                                            \
    X(reset)                                                                                                 \
    X(position) X(bounds) X(query) X(filter) X(narrow) X(persist) X(decide) X(wake) X(components) X(expire)  \
        X(prestep) X(velocity) X(warm) X(graph) X(pack) X(sync) X(packet) X(original) X(joints) X(commit)    \
            X(post) X(unlock)
#define WORK(X)                                                                                              \
    X(ticks)                                                                                                 \
    X(active) X(pairs) X(edges) X(attempts) X(used) X(mixed) X(small) X(failed) X(empty) X(candidates)       \
        X(pass) X(hit) X(fresh) X(lanes) X(wide) X(scalar) X(marks)
#define ENUM(k) F_##k,
enum { PHASES(ENUM) F_count };
#define FIELD(k) uint64_t k;
typedef struct {
    uint64_t ns[F_count];
    WORK(FIELD)
} Profile;
extern Profile pf;
extern int level, phaseIndex;
extern uint64_t previousMark;
static inline uint64_t nano(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000 + t.tv_nsec;
}
static inline void change(int next) {
    uint64_t t = nano();
    pf.ns[phaseIndex] += t - previousMark;
    previousMark = t;
    phaseIndex = next;
    pf.marks++;
}
#define MARK(k)                                                                                              \
    do {                                                                                                     \
        if (level)                                                                                           \
            change(F_##k);                                                                                   \
    } while (0)
#define DETAIL(k)                                                                                            \
    do {                                                                                                     \
        if (level == 2)                                                                                      \
            change(F_##k);                                                                                   \
    } while (0)
