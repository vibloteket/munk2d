/* Write only into unpublished suffix; count even after the last free slot. */
static void append55(Space *s, Overlap o, enum Reason reason) {
    Result55 *r = &s->result;
    if (r->required < s->capacity) {
        s->sensor->events[r->required] = (Event){pair54(s, o.a, o.b), reason};
        s->pre.staged++;
    }
    r->incoming++;
    r->required++;
}
static int fits55(Space *s) {
    Result55 *r = &s->result;
    if (r->required <= s->capacity)
        return 1;
    r->status = r->incoming > s->capacity ? GROW55 : DRAIN55;
    return 0;
}
static void commit55(Space *s) {
    Sensors *q = s->sensor;
    if (q) {
        q->count = s->result.required;
        q->current ^= 1;
    }
    s->result.status = OK55;
}
static int diff55(Space *s) {
    Sensors *q = s->sensor;
    for (int op = 0; op < 2; op++) {
        Set54 *src = &q->sets[q->current ^ op], *other = &q->sets[q->current ^ op ^ 1];
        for (int i = 0; i < src->count; i++) {
            Overlap o = src->contact[i];
            if (has54(other, o.a, o.b))
                continue;
            append55(s, o, op ? BEGIN54 : SEPARATE54);
            if (op)
                s->stats.begin++;
            else
                s->stats.end++;
        }
    }
    return fits55(s);
}
static int end54(Space *s, int slot, enum Reason reason) {
    Sensors *q = s->sensor;
    if (q) {
        Set54 *old = &q->sets[q->current], *next = &q->sets[!q->current];
        reset54(next);
        for (int i = 0; i < old->count; i++) {
            Overlap o = old->contact[i];
            if (o.a == slot || o.b == slot)
                append55(s, o, reason);
            else if (!overlap54(next, o.a, o.b))
                return 0;
        }
        if (!fits55(s))
            return 0;
    }
    commit55(s);
    return 1;
}
