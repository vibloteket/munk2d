/* One-attempt records: low 12 bits i, next 12 j, then 0=run query13,
 * 1=disk sensor miss, 2=predictive, 3=overlap. Zero word terminates. */
#ifndef COUNT56
#define COUNT56(key) ((void)0)
#endif
static uint32_t next56(Sensors *q, unsigned *cursor) {
    if (*cursor == q->tape.len)
        return 0;
    COUNT56(reads);
    return q->tape.entry[(*cursor)++];
}
static int row56(Space *s, int j, unsigned *cursor, uint32_t *record, double invDt, Manifold *m) {
    while ((int)((*record >> 12) & 4095) == j) {
        unsigned tag = *record >> 24;
        int i = *record & 4095;
        s->stats.queries++;
        TRACE54(i, j);
        if (tag) {
            s->stats.hits += tag >= 2;
            s->stats.sensed += tag == 3;
        } else {
            COUNT56(narrow);
            Vec d = sub2(s->child[j].center, s->child[i].center);
            if (query13(&s->w, i, j, d, .015, m) && !deliver54(s, i, j, m, invDt))
                return 0;
        }
        *record = next56(s->sensor, cursor);
    }
    return 1;
}
