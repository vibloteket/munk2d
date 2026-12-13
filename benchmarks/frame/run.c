/* One world per invocation; same harness for release, clocks and allocation census. */
#include "../../src/cpContactSolver.h"
#include "frame.h"
#define MUNK 1
static int vector;
#define VECTOR vector
#define main matchedMain
#include "../matched/matched.c"
#undef main
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wswitch" /* Unused v5 constraint benchmark variants. */
#define main benchMain
#include "../munkbench.c"
#pragma GCC diagnostic pop
#undef main
Profile pf;
int level, phaseIndex;
uint64_t previousMark;
static uint64_t allocs, volume, live, peakBytes;
#ifdef CENSUS
/* No allocation headers, so the allocator sees unchanged sizes. Untimed. */
static struct {
    void *p;
    size_t bytes;
} ledger[50000];
static int usedSlots;
static void record(void *p, size_t size) {
    CHECK(p && usedSlots < 50000);
    ledger[usedSlots].p = p;
    ledger[usedSlots++].bytes = size;
    allocs++;
    volume += size;
    live += size;
    if (live > peakBytes)
        peakBytes = live;
}
static void removeEntry(void *p) {
    if (!p)
        return;
    for (int i = usedSlots - 1; i >= 0; i--)
        if (ledger[i].p == p) {
            live -= ledger[i].bytes;
            ledger[i] = ledger[--usedSlots];
            return;
        }
    CHECK(0);
}
void *__real_malloc(size_t);
void *__real_calloc(size_t, size_t);
void *__real_realloc(void *, size_t);
void __real_free(void *);
void *__wrap_malloc(size_t n) {
    void *p = __real_malloc(n);
    record(p, n);
    return p;
}
void *__wrap_calloc(size_t n, size_t s) {
    void *p = __real_calloc(n, s);
    record(p, n * s);
    return p;
}
void *__wrap_realloc(void *old, size_t n) {
    removeEntry(old);
    void *p = __real_realloc(old, n);
    record(p, n);
    return p;
}
void __wrap_free(void *p) {
    removeEntry(p);
    __real_free(p);
}
#endif
static uint64_t digest;
static int asleep, seen;
static void mix64(uint64_t u) { digest = (digest ^ u) * UINT64_C(1099511628211); }
static void number(double x) {
    uint64_t u;
    CHECK(isfinite(x));
    memcpy(&u, &x, 8);
    mix64(u);
}
static void stateBody(cpBody *body, void *unused) {
    (void)unused;
    seen++;
    int sl = !!cpBodyIsSleeping(body);
    asleep += sl;
    mix64(sl);
    number(body->p.x);
    number(body->p.y);
    number(body->a);
    number(body->v.x);
    number(body->v.y);
    number(body->w);
    number(body->v_bias.x);
    number(body->v_bias.y);
    number(body->w_bias);
}
static uint64_t fingerprint(void) {
    digest = UINT64_C(14695981039346656037);
    asleep = seen = 0;
    cpSpaceEachBody(space, stateBody, NULL);
    mix64(seen);
    mix64(space->arbiters->num);
    for (int i = 0; i < space->arbiters->num; i++) {
        cpArbiter *a = space->arbiters->arr[i];
        mix64(a->a->hashid);
        mix64(a->b->hashid);
        mix64(a->count);
        number(a->n.x);
        number(a->n.y);
        for (int j = 0; j < a->count; j++) {
            struct cpContact *c = a->contacts + j;
            mix64(c->hash);
            number(c->jnAcc);
            number(c->jtAcc);
            number(c->jBias);
        }
    }
    mix64(space->constraints->num);
    for (int i = 0; i < space->constraints->num; i++)
        number(cpConstraintGetImpulse(space->constraints->arr[i]));
    return digest;
}
typedef struct {
    Profile profile;
    uint64_t wall, cpu, first, p99, worst, hash, roll, ref, live, peak, allocs, volume;
    int frames, seen, asleep;
    CallbackState cb;
} Window;
static Window windows[3];
static uint64_t frameNs[1500];
#define PRINT(k) printf(",\"" #k "\":%" PRIu64, w->k);
#define STAT(k) printf(",\"" #k "\":%" PRIu64, w->profile.k);
#define PH(k) printf(",\"" #k "\":%" PRIu64, w->profile.ns[F_##k]);
int main(int argc, char **argv) {
    CHECK(argc == 10);
    const char *name = argv[1], *mode = argv[7];
    steps = atoi(argv[2]);
    iterations = atoi(argv[3]);
    int frames = atoi(argv[4]), size = atoi(argv[5]);
    vector = atoi(argv[6]);
    int validation = atoi(argv[8]), round = atoi(argv[9]);
    level = !strcmp(mode, "on") ? 1 : !strcmp(mode, "detail") ? 2 : 0;
    CHECK(frames > 180 && frames <= 1500);
    Benchmark *bench = find_benchmark(name);
    void *state = NULL;
    uint64_t init = nano();
    if (bench) {
        CHECK(bench->steps == frames && size > 0);
        benchmarkContactSolver = vector ? SOLVER : CP_CONTACT_SOLVER_BASELINE;
        space = bench->init(size, &state);
    } else {
        CHECK(size == 0);
        scene(name);
        setup();
    }
    CHECK(cpSpaceGetIterations(space) == iterations);
    CHECK(cpSpaceGetContactSolver(space) == (vector ? SOLVER : CP_CONTACT_SOLVER_BASELINE));
    init = nano() - init;
    uint64_t base = live, baseCalls = allocs, baseVolume = volume, basePeak = peakBytes;
    int start = 0;
    for (int win = 0; win < 3; win++) {
        Window *w = windows + win;
        int end = win == 0 ? 60 : win == 1 ? frames - 120 : frames, n = end - start;
        w->frames = n;
        memset(&pf, 0, sizeof(pf));
        peakBytes = live;
        allocs = volume = 0;
        uint64_t roll = 0;
        uint64_t cpu = CPU(), t0 = nano(), last = t0;
        for (int i = 0; i < n; i++) {
            if (bench)
                bench->update(space, state, 1.0 / FPS);
            else
                step();
            uint64_t t = nano();
            frameNs[i] = t - last;
            last = t;
            if (validation)
                roll = (roll ^ fingerprint()) * UINT64_C(1099511628211);
        }
        w->cpu = CPU() - cpu;
        w->wall = last - t0;
        w->profile = pf;
        w->roll = roll;
        w->live = live;
        w->peak = peakBytes;
        w->allocs = allocs;
        w->volume = volume;
        w->first = frameNs[0];
        qsort(frameNs, n, sizeof(uint64_t), cmp);
        w->p99 = frameNs[(99 * n - 1) / 100];
        w->worst = frameNs[n - 1];
        w->hash = fingerprint();
        w->seen = seen;
        w->asleep = asleep;
        w->ref = bench ? 0 : snapshot();
        if (!strcmp(name, "CollisionCallbacks"))
            w->cb = *(CallbackState *)state;
        start = end;
    }
    if (bench) {
        free_space_children(space);
        cpSpaceFree(space);
        if (bench->destroy_state)
            bench->destroy_state(state);
    } else
        finish();
    CHECK(!live);
#ifdef CENSUS
    CHECK(!usedSlots);
#endif
    struct rusage ru;
    CHECK(!getrusage(RUSAGE_SELF, &ru));
    for (int i = 0; i < 3; i++) {
        Window *w = windows + i;
        printf("{\"scene\":\"%s\",\"steps\":%d,\"it\":%d,\"size\":%d,\"vector\":%d,\"mode\":\"%s\","
               "\"validation\":%d,\"round\":%d,\"window\":%d,\"frames\":%d,\"seen\":%d,\"asleep\":%d,\"rss\":"
               "%ld",
               name, steps, iterations, size, vector, mode, validation, round, i, w->frames, w->seen,
               w->asleep, ru.ru_maxrss);
        printf(",\"hash\":\"%016" PRIx64 "\",\"ref\":\"%016" PRIx64 "\",\"roll\":\"%016" PRIx64 "\"", w->hash,
               w->ref, w->roll);
        printf(",\"init\":%" PRIu64 ",\"base\":%" PRIu64 ",\"baseCalls\":%" PRIu64 ",\"baseVolume\":%" PRIu64
               ",\"basePeak\":%" PRIu64,
               init, base, baseCalls, baseVolume, basePeak);
        CallbackState c = w->cb;
        printf(",\"cb\":[%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 "]", c.begin_count,
               c.pre_solve_count, c.post_solve_count, c.separate_count, c.wildcard_count);
        PRINT(wall)
        PRINT(cpu) PRINT(first) PRINT(p99) PRINT(worst) PRINT(live) PRINT(peak) PRINT(allocs) PRINT(volume)
            WORK(STAT) PHASES(PH) puts("}");
    }
    return ferror(stdout) ? 1 : 0;
}
