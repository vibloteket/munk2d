/* Include the original benchmark to reuse the constructors, wake event and metric functions. */
#define main stockMain
#include "../munkbench.c"
#undef main
#include <assert.h>
#include <math.h>


static void translate(cpBody *body, void *data) {
    cpFloat x = *(cpFloat *)data;
    cpBodySetPosition(body, cpvadd(cpBodyGetPosition(body), cpv(x, 0)));
}
static void countContact(cpBody *body, cpArbiter *arb, void *data) {
    (void)body;
    (void)arb;
    (*(int *)data)++;
}
int main(int argc, char **argv) {
    assert(argc == 6);
    int size = atoi(argv[1]), passes = atoi(argv[2]), iterations = atoi(argv[3]), noSleep = atoi(argv[5]);
    cpFloat offset = strtod(argv[4], NULL);
    assert((size == 100 || size == 500 || size == 2000) && (passes == 1 || passes == 2 || passes == 4));
    assert(iterations == 10 || iterations == 20 || iterations == 40);
    assert(offset == 0 || offset == 1e6 || offset == 1e9);
    assert(noSleep == 0 || noSleep == 1);
    void *state;
    cpSpace *space = init_constraint_mix(size, &state);
    ConstraintMixState *mix = state;
    cpSpaceSetIterations(space, iterations);
    if (offset) {
        translate(cpSpaceGetStaticBody(space), &offset);
        cpSpaceReindexStatic(space);
        cpSpaceEachBody(space, translate, &offset);
    }
    if (noSleep) cpSpaceSetSleepTimeThreshold(space, INFINITY);
    // Resolve the stock 600-frame scene, retaining exact wake-frame numbering.
    double *peaks = calloc(size, sizeof(*peaks));
    int *peakTick = calloc(size, sizeof(*peakTick));
    int *sleepFirst = calloc(size, sizeof(*sleepFirst));
    assert(peaks && peakTick && sleepFirst);
    for (int tick = 1; tick <= 600; tick++) {
        for (int j = 1; j < passes; j++) cpSpaceStep(space, (1.0 / FPS) / passes);
        constraint_mix_update(space, state, (1.0 / FPS) / passes);
        constraint_mix_collect_metrics(mix);
        for (int i = 0; i < size; i++) {
            double e = constraint_error_for_kind(mix->kinds[i], mix->constraints[i]);
            assert(isfinite(e));
            if (e > peaks[i]) { peaks[i] = e; peakTick[i] = tick; }
            if (!sleepFirst[i] && cpBodyIsSleeping(mix->dynamic_bodies[i])) sleepFirst[i] = tick;
        }
    }
    puts("kind,final_error,peak_error,worst_final_id,worst_final_peak,worst_final_peak_frame,first_sleep_frame,asleep,body_a_type,contacts_a,contacts_b,peak_impulse,wake_was_sleeping,wake_is_awake");
    for (int k = 0; k < CONSTRAINT_KIND_COUNT; k++) {
        int worst = -1;
        double error = -1;
        for (int i = 0; i < size; i++) if ((int)mix->kinds[i] == k) {
            double e = constraint_error_for_kind(mix->kinds[i], mix->constraints[i]);
            if (e > error) { error = e; worst = i; }
        }
        assert(worst >= 0);
        cpBody *a = cpConstraintGetBodyA(mix->constraints[worst]), *b = mix->dynamic_bodies[worst];
        int ca = 0, cb = 0;
        cpBodyEachArbiter(a, countContact, &ca);
        cpBodyEachArbiter(b, countContact, &cb);
        printf("%d,%.17g,%.17g,%d,%.17g,%d,%d,%d,%d,%d,%d,%.17g,%d,%d\n", k, error,
               (double)mix->peak_error[k], worst, peaks[worst], peakTick[worst], sleepFirst[worst],
               cpBodyIsSleeping(b), (int)cpBodyGetType(a), ca, cb, (double)mix->peak_impulse[k],
               mix->wake_body_was_sleeping, mix->wake_body_is_awake);
    }
    free(peaks); free(peakTick); free(sleepFirst);
    free_space_children(space);
    cpSpaceFree(space);
    constraint_mix_destroy_state(state);
}
