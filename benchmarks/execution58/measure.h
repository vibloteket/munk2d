#pragma once
#if PROFILE
static inline uint64_t ticks58(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return t.tv_sec * 1000000000ULL + t.tv_nsec;
}
#define START58() uint64_t start58 = ticks58()
#define END58(counter) counter += ticks58() - start58
#else
#define START58() ((void)0)
#define END58(counter) ((void)0)
#endif
static uint64_t packTime;
