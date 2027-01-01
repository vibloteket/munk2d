// Linux native independent-world screen (#51).
#define _GNU_SOURCE
#include "../apps/fixture.h"
#include "chipmunk/chipmunk_structs.h"
#include "chipmunk/cpHastySpace.h"
#include <malloc.h>
#include <pthread.h>
#include <string.h>

// GNU ld wraps allocation calls from the static engine, not libc/pthreads.
// Each world is allocated and destroyed on its owner thread.
static _Thread_local size_t live;
void *__real_calloc(size_t, size_t);
void *__real_realloc(void *, size_t);
void __real_free(void *);
void *__wrap_calloc(size_t n, size_t size) {
  void *p = __real_calloc(n, size);
  REQUIRE(p);
  live += malloc_usable_size(p);
  return p;
}
void *__wrap_realloc(void *old, size_t size) {
  if (old)
    live -= malloc_usable_size(old);
  void *p = __real_realloc(old, size);
  REQUIRE(p);
  live += malloc_usable_size(p);
  return p;
}
void __wrap_free(void *p) {
  if (p)
    live -= malloc_usable_size(p);
  __real_free(p);
}

enum { Budget = 4, Limit = 16, Frames = 480, Lanes = 4, Trials = 5 };
static int cpus[Budget], scene;
static pthread_barrier_t barrier;
static double seconds(clockid_t clock) {
  struct timespec t;
  REQUIRE(!clock_gettime(clock, &t));
  return t.tv_sec + 1e-9 * t.tv_nsec;
}
static void sync_all(void) {
  int e = pthread_barrier_wait(&barrier);
  REQUIRE(!e || e == PTHREAD_BARRIER_SERIAL_THREAD);
}
static void pin(int i) {
  cpu_set_t mask;
  CPU_ZERO(&mask);
  CPU_SET(cpus[i], &mask);
  REQUIRE(!sched_setaffinity(0, sizeof(mask), &mask));
  REQUIRE(sched_getcpu() == cpus[i]);
}
static void create(World *w, int seed, int hasty) {
  *w = (World){0};
  cpSpace *s = hasty ? cpHastySpaceNew() : cpSpaceNew();
  if (hasty) {
    cpHastySpaceSetThreads(s, 2);
    // Do not label caller-only samples as idle-helper controls after #72.
    if (cpHastySpaceGetThreads(s) != 2) {
      fputs("Idle-helper control requires the historical #51 engine (see README.md).\n", stderr);
      exit(EXIT_FAILURE);
    }
  }
  populate(w, scene, Lanes, s);
  cpBodySetVelocity(w->body[w->n - 1], cpv(0, .01 * (seed + 1)));
}
static void destroy(World *w, int hasty) {
  for (int i = 0; i < w->n; i++)
    drop(w, i);
  cpSpaceRemoveShape(w->s, w->floor);
  cpShapeFree(w->floor);
  if (hasty)
    cpHastySpaceFree(w->s);
  else
    cpSpaceFree(w->s);
}
static void step(World *w, int t, int hasty) {
  input(w, t);
  if (hasty)
    cpHastySpaceStep(w->s, 1.0 / 120);
  else
    cpSpaceStep(w->s, 1.0 / 120);
}
// All dynamic bodies, every frame. Fresh isolated cpSpace is the oracle.
typedef struct {
  double state[Lanes * Height][6];
  int pairs;
} Snapshot;
static Snapshot ref[Limit][Frames];
static void check(World *w, int seed, int t, int record) {
  Snapshot *r = &ref[seed][t];
  int pairs = w->s->arbiters->num;
  REQUIRE(pairs <= 50 && !w->s->constraints->num);
  if (record)
    r->pairs = pairs;
  REQUIRE(pairs == r->pairs);
  for (int i = 0; i < w->n; i++) {
    cpBody *b = w->body[i];
    cpVect p = cpBodyGetPosition(b), v = cpBodyGetVelocity(b);
    double x[] = {
        p.x, p.y, v.x, v.y, cpBodyGetAngle(b), cpBodyGetAngularVelocity(b)};
    for (int k = 0; k < 6; k++)
      REQUIRE(isfinite(x[k]));
    if (record)
      memcpy(r->state[i], x, sizeof x);
    else if (memcmp(r->state[i], x, sizeof x)) {
      fprintf(stderr, "seed=%d frame=%d body=%d diverged\n", seed, t, i);
      exit(1);
    }
  }
}

typedef struct {
  int worlds, owners, hasty;
} Mode;
typedef struct {
  Mode mode;
  int id;
  double setup, reset, latency;
  size_t bytes;
} Owner;
static void *run(void *arg) {
  Owner *o = arg;
  Mode m = o->mode;
  int n = m.worlds / m.owners;
  World w[Limit];
  pin(o->id);
  // Reuse slots with different seeds, then restore the original seeds.
  for (int pass = 0; pass < 3; pass++) {
    for (int j = 0; j < n; j++) {
      if (pass)
        destroy(&w[j], m.hasty);
      create(&w[j], (o->id * n + j + pass % 2) % Limit, m.hasty);
    }
    sync_all();
    for (int t = 0; t < Frames; t++)
      for (int j = 0; j < n; j++) {
        step(&w[j], t, m.hasty);
        check(&w[j], (o->id * n + j + pass % 2) % Limit, t, 0);
      }
    sync_all();
  }
  o->bytes = live;
  for (int j = 0; j < n; j++)
    destroy(&w[j], m.hasty);
  REQUIRE(!live);
  double start = seconds(CLOCK_MONOTONIC);
  for (int j = 0; j < n; j++)
    create(&w[j], o->id * n + j, m.hasty);
  o->setup = seconds(CLOCK_MONOTONIC) - start;
  sync_all();
  sync_all(); // ready, timed release
  for (int j = 0; j < n; j++) {
    start = seconds(CLOCK_MONOTONIC);
    for (int t = 0; t < Frames; t++)
      step(&w[j], t, m.hasty);
    o->latency += seconds(CLOCK_MONOTONIC) - start;
  }
  sync_all();
  sync_all(); // done, clocks stopped
  for (int j = 0; j < n; j++)
    check(&w[j], o->id * n + j, Frames - 1, 0);
  start = seconds(CLOCK_MONOTONIC);
  for (int j = 0; j < n; j++) {
    destroy(&w[j], m.hasty);
    create(&w[j], o->id * n + j, m.hasty);
  }
  o->reset = seconds(CLOCK_MONOTONIC) - start;
  for (int j = 0; j < n; j++)
    destroy(&w[j], m.hasty);
  REQUIRE(!live);
  return NULL;
}
static void sample(Mode m, int trial) {
  pthread_t threads[Budget];
  Owner owners[Budget];
  REQUIRE(m.worlds % m.owners == 0 && m.owners <= Budget);
  REQUIRE(!pthread_barrier_init(&barrier, NULL, m.owners + 1));
  for (int i = 0; i < m.owners; i++) {
    owners[i] = (Owner){.mode = m, .id = i};
    REQUIRE(!pthread_create(&threads[i], NULL, run, &owners[i]));
  }
  for (int i = 0; i < 6; i++)
    sync_all();
  sync_all();
  double cpu = seconds(CLOCK_PROCESS_CPUTIME_ID),
         wall = seconds(CLOCK_MONOTONIC);
  sync_all();
  sync_all();
  wall = seconds(CLOCK_MONOTONIC) - wall;
  cpu = seconds(CLOCK_PROCESS_CPUTIME_ID) - cpu;
  sync_all();
  double latency = 0, setup = 0, reset = 0, bytes = 0;
  for (int i = 0; i < m.owners; i++) {
    REQUIRE(!pthread_join(threads[i], NULL));
    Owner o = owners[i];
    latency += o.latency;
    setup += o.setup;
    reset += o.reset;
    bytes += o.bytes;
  }
  REQUIRE(!pthread_barrier_destroy(&barrier));
  double n = m.worlds;
  printf("%s,%d,%d,%d,%d,%.9f,%.9f,%.6f,%.6f,%.3f,%.3f,%.1f\n",
         scene == Heavy ? "Heavy" : "Level", trial, m.worlds, m.owners,
         m.hasty ? m.worlds : 0, wall, cpu, 4 * n / wall, 1000 * latency / n,
         1e6 * setup / n, 1e6 * reset / n, bytes / n);
  fflush(stdout);
}
int main(int argc, char **argv) {
  REQUIRE(argc == Budget + 1);
  for (int i = 0; i < Budget; i++) {
    char *end;
    long c = strtol(argv[i + 1], &end, 10);
    REQUIRE(end != argv[i + 1] && !*end && c >= 0 && c < CPU_SETSIZE);
    for (int j = 0; j < i; j++)
      REQUIRE(c != cpus[j]);
    cpus[i] = c;
  }
  pin(0);
  Mode modes[] = {{1, 1, 0},  {1, 1, 1},  {2, 1, 0}, {2, 2, 0},
                  {2, 2, 1},  {4, 1, 0},  {4, 2, 0}, {4, 4, 0},
                  {16, 1, 0}, {16, 2, 0}, {16, 4, 0}};
  int count = sizeof modes / sizeof *modes;
  puts("scene,trial,worlds,active_owners,idle_helpers,wall_s,cpu_s,sim_s_per_s,"
       "latency_ms,setup_us,reset_us,heap_B_per_world");
  for (int s = 0; s < 2; s++) {
    scene = s ? Heavy : Level;
    for (int i = 0; i < Limit; i++) {
      World w;
      create(&w, i, 0);
      for (int t = 0; t < Frames; t++) {
        step(&w, t, 0);
        check(&w, i, t, 1);
      }
      destroy(&w, 0);
      REQUIRE(!live);
    }
    for (int trial = 0; trial < Trials; trial++)
      for (int i = 0; i < count; i++)
        sample(modes[trial % 2 ? count - 1 - i : i], trial);
  }
}
