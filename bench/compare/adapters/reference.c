/* A plain array that follows the rules in rangeset.h one range at a time. It
 * checks the others, and isn't timed. */
#include "../adapter.h"

#include <stdbool.h>
#include <stdlib.h>

const int adapter_uses_lines = 0;

typedef struct {
    int64_t start, end;
    unsigned flags;
    bool present;
} range;

typedef struct {
    uint32_t max_ids;
    range ranges[];
} set;

void *adapter_new(uint32_t max_ids) {
    set *s = calloc(1, sizeof *s + max_ids * sizeof(range));
    if (s == NULL) abort();
    s->max_ids = max_ids;
    return s;
}

void adapter_free(void *p) {
    free(p);
}

void adapter_add(void *p, uint32_t id, int64_t start, int64_t end,
                 unsigned flags) {
    set *s = p;
    s->ranges[id] = (range){start, end, flags, true};
}

void adapter_remove(void *p, uint32_t id) {
    set *s = p;
    s->ranges[id].present = false;
}

void adapter_clear(void *p) {
    set *s = p;
    for (uint32_t i = 0; i < s->max_ids; i++) s->ranges[i].present = false;
}

static int64_t after_edit(int64_t pos, bool moves, int64_t start, int64_t old_n,
                          int64_t new_n) {
    if (old_n == 0 && pos == start) return moves ? start + new_n : pos;
    if (pos <= start) return pos;
    if (pos >= start + old_n) return pos - old_n + new_n;
    return moves ? start + new_n : start;
}

void adapter_edit(void *p, int64_t start, int64_t old_n, int64_t new_n) {
    set *s = p;
    for (uint32_t i = 0; i < s->max_ids; i++) {
        range *r = &s->ranges[i];
        r->start = after_edit(r->start, r->flags & BENCH_START_MOVES, start,
                              old_n, new_n);
        r->end = after_edit(r->end, r->flags & BENCH_END_MOVES, start, old_n,
                            new_n);
        if (r->end < r->start) r->end = r->start;
    }
}

size_t adapter_query(void *p, int64_t start, int64_t end, bench_range *out) {
    set *s = p;
    size_t n = 0;
    for (uint32_t i = 0; i < s->max_ids; i++) {
        range r = s->ranges[i];
        if (r.present && r.start <= end && r.end >= start)
            out[n++] = (bench_range){r.start, r.end, i};
    }
    return n;
}
