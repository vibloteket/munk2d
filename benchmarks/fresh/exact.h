// Untimed native binary comparison only; never compare struct padding.
#include "chipmunk/chipmunk_private.h"
#define EMIT(x) REQUIRE(fwrite(&(x), sizeof(x), 1, stdout) == 1)
static void exact64(World *w, int t) {
  EMIT(t);
  for (int i = 0; i < w->n; i++) {
    cpBody *b = w->body[i];
    EMIT(b->p);
    EMIT(b->v);
    EMIT(b->w);
    EMIT(b->a);
    cpBool asleep = cpBodyIsSleeping(b);
    EMIT(asleep);
  }
  cpArray *arbs = w->s->arbiters;
  EMIT(arbs->num);
  for (int i = 0; i < arbs->num; i++) {
    cpArbiter *a = arbs->arr[i];
    EMIT(a->a->hashid);
    EMIT(a->b->hashid);
    EMIT(a->state);
    EMIT(a->n);
    EMIT(a->count);
    for (int j = 0; j < a->count; j++) {
      struct cpContact *c = &a->contacts[j];
      EMIT(c->hash);
      EMIT(c->r1);
      EMIT(c->r2);
      EMIT(c->jnAcc);
      EMIT(c->jtAcc);
      EMIT(c->jBias);
    }
  }
}
