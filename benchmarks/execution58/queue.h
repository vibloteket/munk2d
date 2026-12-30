/* No queue allocated until first sensor. No implicit growth. */
static int budget55(Space *s, int cap) {
    if (s->w.locked || cap < 0 || cap > MAX55)
        return 0;
    Sensors *q = s->sensor;
    if (q && q->count > cap)
        return 0;
    if (s->capacity == cap)
        return 1;
    if (q) {
        Event *p = cap ? realloc(q->events, (size_t)cap * sizeof *p) : NULL;
        if (cap && !p)
            return 0;
        if (!cap)
            free(q->events);
        q->events = p;
    }
    s->capacity = cap;
    return 1;
}
static void start55(Space *s) {
    int n = s->sensor ? s->sensor->count : 0;
    s->result = (Result55){ERROR55, n, 0, n};
    s->pre = (Pre55){0};
}
