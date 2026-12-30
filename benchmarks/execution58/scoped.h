/* Shape slots (not child rows or owner rows) key the *directed* Space54 banks.
 * Call only after a successful public mutation, outside the step. The floor is
 * slot zero, never supplied as the edited shape. A detach prunes before reuse.
 * Do not repack: retained lanes keep their original provenance and order. */
static void invalidateShape192(Space *s, int slot) {
    World *w = &s->w;
    invalidate13(w); /* Query hints use dense rows, unlike the warm cache. */
    for (int i = 0; i < 2; ++i) {
        Bank *b = &w->bank[i];
        b->head[slot] = 0;
        for (int y = 1; y < LIMIT; ++y) {
            int *edge = &b->head[y];
            while (*edge) {
                int k = *edge - 1;
                if (b->other[k] == slot)
                    *edge = b->link[k];
                else
                    edge = &b->link[k];
            }
        }
    }
}
