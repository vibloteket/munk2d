#include "bridge.h"
#include "../capabilities59/batch.h"
struct World60 {
  Space *s;
  Decision60 decide;
  Id shape[LIMIT];
  Key events[CONTACTS];
  int n;
};
static int pre(void *ctx, Visit59 v, int ignored, double *mu) {
  World60 *w = ctx;
  return !ignored && (!w->decide || w->decide(v.pair.bodyB));
}
static void bounce(void *ctx, Visit59 v, Material59 *m) {
  m->restitution = .75;
}
static void post(void *ctx, Post59 p) {
  World60 *w = ctx;
  if (w->n < 0)
    return;
  if (w->n < CONTACTS)
    w->events[w->n++] = p.pair.bodyB;
  else
    w->n = -1;
}
static Frame59 slide(void *ctx, Id id, Frame59 f, Motion v, double dt) {
  f.origin.x += dt;
  f.origin.y += v.v.y * dt;
  return f;
}
int abi60(void) { return 1; }
World60 *open60(void) {
  select58(0);
  World60 *w = calloc(1, sizeof *w);
  if (!w)
    return NULL;
  w->s = new54(0, 1);
  if (!w->s ||
      !track59(
          w->s,
          (Hooks59){.user = w, .pre = pre, .post = post, .material = bounce})) {
    if (w->s)
      close54(w->s);
    free(w);
    return NULL;
  }
  return w;
}
int close60(World60 *w) {
  if (!close54(w->s))
    return 0;
  free(w);
  return 1;
}
Key add60(World60 *w, double x, double y, double vx, double vy) {
  Space *s = w->s;
  if (s->w.locked)
    return 0;
  Id k = body54(s, (Vec){x, y}, 0, (Motion){{vx, vy}, 0}, 1, 1);
  if (!k)
    return 0;
  Id shape = position59(s, k, slide, NULL)
                 ? attach54(s, k, (Spec54){disk(.5, 1, 0), {0}, everyone, 0})
                 : 0;
  if (!shape) {
    dropBody54(s, k);
    return 0;
  }
  w->shape[s->w.pose[row54(s, k, 0)].id] = shape;
  return k;
}
int remove60(World60 *w, Key k) {
  Space *s = w->s;
  int i = row54(s, k, 0);
  return !s->w.locked && i && detach54(s, w->shape[s->w.pose[i].id]) &&
         dropBody54(s, k);
}
int read60(World60 *w, Row *out, int cap) {
  BodyRow59 b[LIMIT];
  int n = bodies59(w->s, b, LIMIT);
  if (cap < 0 || (!out && cap))
    return -1;
  if (n <= cap)
    for (int i = 0; i < n; i++) {
      Vec p = b[i].frame.origin, v = b[i].motion.v;
      out[i] = (Row){b[i].id, p.x, p.y, v.x, v.y};
    }
  return n;
}
int write60(World60 *w, const Row *in, int n) {
  Space *s = w->s;
  BodyRow59 b[LIMIT];
  if (s->w.locked || n < 0 || n >= LIMIT || (!in && n))
    return 0;
  for (int i = 0; i < n; i++) {
    Row r = in[i];
    int j = row54(s, r.key, 0);
    if (!j)
      return 0;
    b[i] = (BodyRow59){
        r.key, {{r.x, r.y}, s->w.pose[j].angle}, {{r.vx, r.vy}, s->w.vel[j].w}};
  }
  return writeBodies59(s, b, n);
}
int point60(World60 *w, double x, double y) {
  return points59(w->s, (Vec){x, y}, 0, everyone, 0, NULL, 0);
}
int step60(World60 *w, Decision60 d) {
  if (w->s->w.locked || w->n)
    return 0;
  w->decide = d;
  int ok = step84(w->s, 1. / 64, 8);
  w->decide = NULL;
  return ok && w->n >= 0;
}
int drain60(World60 *w, Key *out, int cap) {
  if (w->s->w.locked || cap < 0 || (!out && cap))
    return -1;
  int n = w->n;
  if (n > 0 && n <= cap) {
    memcpy(out, w->events, n * sizeof(Key));
    w->n = 0;
  }
  return n;
}
