/* Research overlay only. One owner thread per space. 1 = caller, no pool. */
#ifndef SCHEDULER12_API_H
#define SCHEDULER12_API_H
#include "chipmunk/chipmunk.h"
#include <stdint.h>
enum { S12_SERIAL, S12_ISLANDS, S12_LEVELS, S12_AVX2 };
typedef struct {
    unsigned route, batches, workers;
    uint64_t tasks[4], wide[4]; /* populated by the separate witness build */
    size_t schedule_bytes, stack_bytes;
} S12Stats;
cpBool s12SetWorkers(cpSpace *space, unsigned participants);
unsigned s12GetWorkers(cpSpace *space);
S12Stats s12Stats(cpSpace *space);
#ifdef S12_WITNESS
/* Fail the next reconfiguration (1: before first create, 2: after one),
 * or make the next eligible step decline scratch preparation (3). */
void s12FailNext(int fault);
#endif
#endif
