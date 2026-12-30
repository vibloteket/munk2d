#pragma once
#include <stdint.h>
typedef struct World60 World60;
typedef uint64_t Key;
typedef struct {
  Key key;
  double x, y, vx, vy;
} Row;
typedef int (*Decision60)(Key);
int abi60(void);
World60 *open60(void);
int close60(World60 *);
Key add60(World60 *, double, double, double, double);
int remove60(World60 *, Key);
int read60(World60 *, Row *, int);
int write60(World60 *, const Row *, int);
int point60(World60 *, double, double);
int step60(World60 *, Decision60);
int drain60(World60 *, Key *, int);
