#pragma once
#include <stdint.h>
#include <time.h>
extern uint64_t fc_phase[6], fc_counts[8], fc_trace;
static inline uint64_t fc_clock(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec*1000000000+t.tv_nsec;
}
#define FC_BEGIN uint64_t fc_stamp = fc_clock()
#define FC_MARK(i) do { uint64_t now = fc_clock(); fc_phase[i] += now-fc_stamp; fc_stamp=now; } while(0)
