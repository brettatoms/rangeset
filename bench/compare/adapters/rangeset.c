#include "../../../rangeset.h"
#include "../adapter.h"

#include <stdlib.h>

const int adapter_uses_lines = 0;

typedef struct {
    rangeset *rs;
    rangeset_id *ids; /* From the benchmark's IDs. */
    rangeset_range *out; /* Made by the first query, so memory leaves it out. */
    uint32_t max_ids;
} set;

void *adapter_new(uint32_t max_ids) {
    set *s = malloc(sizeof *s);
    if (s == NULL) abort();
    s->rs = rangeset_new(NULL);
    s->ids = malloc(max_ids * sizeof *s->ids);
    s->out = NULL;
    s->max_ids = max_ids;
    if (s->rs == NULL || s->ids == NULL) abort();
    return s;
}

void adapter_free(void *p) {
    set *s = p;
    rangeset_free(s->rs);
    free(s->ids);
    free(s->out);
    free(s);
}

void adapter_add(void *p, uint32_t id, int64_t start, int64_t end,
                 unsigned flags) {
    set *s = p;
    s->ids[id] = rangeset_add(s->rs, (size_t)start, (size_t)end, flags, id);
    if (s->ids[id] == 0) abort();
}

void adapter_remove(void *p, uint32_t id) {
    set *s = p;
    if (!rangeset_remove(s->rs, s->ids[id])) abort();
}

void adapter_edit(void *p, int64_t start, int64_t old_n, int64_t new_n) {
    set *s = p;
    rangeset_edit(s->rs, (size_t)start, (size_t)old_n, (size_t)new_n);
}

void adapter_clear(void *p) {
    set *s = p;
    rangeset_clear(s->rs);
}

size_t adapter_query(void *p, int64_t start, int64_t end, bench_range *out) {
    set *s = p;
    if (s->out == NULL) s->out = malloc(s->max_ids * sizeof *s->out);
    if (s->out == NULL) abort();
    size_t n = rangeset_query(s->rs, (size_t)start, (size_t)end, s->out,
                              s->max_ids);
    for (size_t i = 0; i < n; i++) {
        rangeset_range r = s->out[i];
        out[i] = (bench_range){(int64_t)r.start, (int64_t)r.end,
                               (uint32_t)r.data};
    }
    return n;
}
