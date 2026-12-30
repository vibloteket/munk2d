static inline void packetPair(int lane, Block *p, Real vn, Real *aw, Real *bw,
                              Real *dn, Real *total) {
  Normal *l = p->row, *r = l + 1;
  Real a = LOAD(l->a), b = LOAD(l->b), c = LOAD(r->a), d = LOAD(r->b);
  Real m = LOAD(p->ia) + LOAD(p->ib), ka = LOAD(p->ka), kb = LOAD(p->kb);
  Real x = LOAD(l->lambda), y = LOAD(r->lambda);
  Real aa = m + ka * a * a + kb * b * b, ab = m + ka * a * c + kb * b * d,
       bb = m + ka * c * c + kb * d * d;
  Real s = LOAD(l->target) - (vn + b * (*bw) - a * (*aw));
  Real t = LOAD(r->target) - (vn + d * (*bw) - c * (*aw));
  Field A, B, C, H, G, U, V, S, T;
  SAVE(A, aa);
  SAVE(B, ab);
  SAVE(C, bb);
  SAVE(H, s + (aa * x + ab * y));
  SAVE(G, t + (ab * x + bb * y));
  SAVE(S, s);
  SAVE(T, t);

  for (int i = lane; i < lane + N; i++) {
    if (activePair(A.x[i], B.x[i], C.x[i], H.x[i], G.x[i], &U.x[i], &V.x[i])) {
#if PROBE
      coupled++;
#endif
    } else {
#if PROBE
      fallback++;
#endif
      double prev = l->lambda.x[i];
      U.x[i] = fmax(0, prev + S.x[i] * l->inv.x[i]);
      V.x[i] = fmax(0, r->lambda.x[i] +
                           (T.x[i] - B.x[i] * (U.x[i] - prev)) * r->inv.x[i]);
    }
  }
  Real u = LOAD(U), v = LOAD(V), du = u - x, dv = v - y;
  SAVE(l->lambda, u);
  SAVE(r->lambda, v);
  *dn = du + dv;
  *total = u + v;
  *aw = minus84(*aw, ka * (a * du + c * dv));
  *bw = plus84(*bw, kb * (b * du + d * dv));
}

static inline void chunk(Motion *v, Block *p, int warm, int lane) {
  Real ib = LOAD(p->ib), ka = LOAD(p->ka), kb = LOAD(p->kb);
  Real ax = gather(v, p->a + lane, 0), ay = gather(v, p->a + lane, 1),
       aw = gather(v, p->a + lane, 2);
  Real bx = gather(v, p->b + lane, 0), by = gather(v, p->b + lane, 1),
       bw = gather(v, p->b + lane, 2);
  Real x = LOAD(p->nx), y = LOAD(p->ny), ia = LOAD(p->ia), zero = SPLAT(0.0);
  Real vn = (bx - ax) * x + (by - ay) * y, vt = (by - ay) * x - (bx - ax) * y;
  Real dn = zero, total = zero;
  if (!warm && p->row[1].inv.x[0] > 0)
    packetPair(lane, p, vn, &aw, &bw, &dn, &total);
  else
    for (int r = 0; r < 2; r++) {
      Normal *z = p->row + r;
      Real a = LOAD(z->a), b = LOAD(z->b), prev = LOAD(z->lambda), j = prev;
      if (!warm) {
        Real delta = (LOAD(z->target) - (vn + b * bw - a * aw)) * LOAD(z->inv);
        Real next = MAX2(zero, prev + delta);
        j = next - prev;
        SAVE(z->lambda, next);
        total += next;
      }
      dn += j;
      vn += ib * j + ia * j;
      aw = minus84(aw, a * (ka * j));
      bw = plus84(bw, b * (kb * j));
    }
  Real a = LOAD(p->ta), b = LOAD(p->tb), jt = LOAD(p->jt);
  if (!warm) {
    Real cap = total * LOAD(p->mu);
    Real next =
        MIN2(cap, MAX2(-cap, jt - (vt + b * bw - a * aw + LOAD(p->surface)) * LOAD(p->tm)));
    SAVE(p->jt, next);
    jt = next - jt;
  }
  Real dx = x * dn - y * jt, dy = y * dn + x * jt;
  Real vx = minus84(ax, ia * dx), vy = minus84(ay, ia * dy),
       va = minus84(aw, a * (ka * jt));
  Real wx = plus84(bx, ib * dx), wy = plus84(by, ib * dy),
       wb = plus84(bw, b * (kb * jt));
  START58();
  for (int j = 0; j < N; j++) {
    int i = lane + j;
    if (p->ia.x[i] > 0)
      v[p->a[i]] = (Motion){{GET(vx, j), GET(vy, j)}, GET(va, j)};
    if (p->ib.x[i] > 0)
      v[p->b[i]] = (Motion){{GET(wx, j), GET(wy, j)}, GET(wb, j)};
  }
  END58(stores58);
}
void ENTRY(Motion *v, Block *p, int warm) {
  for (int i = 0; i < p->used; i += N)
    if (N != 1 || !(p->sleeping & (1u << i))) chunk(v, p, warm, i);
}
