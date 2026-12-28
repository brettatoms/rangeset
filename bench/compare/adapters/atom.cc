// The marker index from Atom's superstring library. At the edges of an insertion,
// a marker that isn't exclusive keeps its start and moves its end, and an
// exclusive one does the opposite.
#include "marker-index.h"

#include "../adapter.h"

const int adapter_uses_lines = 1;

struct set {
    MarkerIndex *index;
};

static Point at(int64_t position) {
    return Point(static_cast<unsigned>(position >> 32),
                 static_cast<unsigned>(position));
}

static int64_t packed(Point point) {
    return static_cast<int64_t>(point.row) << 32 | point.column;
}

void *adapter_new(uint32_t) {
    return new set{new MarkerIndex(1)};
}

void adapter_free(void *p) {
    set *s = static_cast<set *>(p);
    delete s->index;
    delete s;
}

void adapter_clear(void *p) {
    set *s = static_cast<set *>(p);
    delete s->index;
    s->index = new MarkerIndex(1);
}

void adapter_add(void *p, uint32_t id, int64_t start, int64_t end,
                 unsigned flags) {
    MarkerIndex *index = static_cast<set *>(p)->index;
    index->insert(id, at(start), at(end));
    if (flags & BENCH_START_MOVES) index->set_exclusive(id, true);
}

void adapter_remove(void *p, uint32_t id) {
    static_cast<set *>(p)->index->remove(id);
}

void adapter_edit(void *p, int64_t start, int64_t old_n, int64_t new_n) {
    static_cast<set *>(p)->index->splice(at(start), Point(0, old_n), Point(0, new_n));
}

size_t adapter_query(void *p, int64_t start, int64_t end, bench_range *out) {
    MarkerIndex *index = static_cast<set *>(p)->index;
    size_t n = 0;
    for (MarkerIndex::MarkerId id : index->find_intersecting(at(start), at(end))) {
        Range range = index->get_range(id);
        out[n++] = {packed(range.start), packed(range.end), id};
    }
    return n;
}
