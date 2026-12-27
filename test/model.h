/* model.h - checks rangeset against a plain list.
 *
 * model_run reads a byte string as a list of operations, applies each one to a
 * rangeset and to the list, and compares every query. The unit tests feed it
 * random bytes and the fuzzer feeds it generated ones. It aborts on the first
 * difference.
 */
#ifndef RANGESET_TEST_MODEL_H
#define RANGESET_TEST_MODEL_H

#include "heap.h"

#define MODEL_MAX 64
/* New ranges start and end below this, so that many share a position. */
#define MODEL_POSITIONS 64
#define MODEL_END 255

typedef struct {
    rangeset_range ranges[MODEL_MAX]; /* In no particular order. */
    size_t count;
} model;

/* The edit rules, in the same order as in rangeset.h. */
static size_t model_position(size_t pos, bool moves, size_t start, size_t old_n,
                             size_t new_n) {
    if (old_n == 0 && pos == start) return moves ? start + new_n : pos;
    if (pos <= start) return pos;
    if (pos >= start + old_n) return pos - old_n + new_n;
    return moves ? start + new_n : start;
}

static void model_edit(model *m, size_t start, size_t old_n, size_t new_n) {
    for (size_t i = 0; i < m->count; i++) {
        rangeset_range *r = &m->ranges[i];
        r->start = model_position(r->start, r->flags & RANGESET_START_MOVES,
                                  start, old_n, new_n);
        r->end = model_position(r->end, r->flags & RANGESET_END_MOVES, start,
                                old_n, new_n);
        if (r->end < r->start) r->end = r->start;
    }
}

static size_t model_last_position(const model *m) {
    size_t last = 0;
    for (size_t i = 0; i < m->count; i++)
        if (m->ranges[i].end > last) last = m->ranges[i].end;
    return last;
}

static bool same_range(rangeset_range a, rangeset_range b) {
    return a.start == b.start && a.end == b.end && a.data == b.data &&
           a.id == b.id && a.flags == b.flags;
}

static void check_window(const rangeset *rs, const model *m, size_t start,
                         size_t end) {
    rangeset_range out[MODEL_MAX + 1];
    size_t expected = 0;
    size_t n = rangeset_query(rs, start, end, out, MODEL_MAX);
    REQUIRE(n <= m->count);
    for (size_t i = 0; i < m->count; i++) {
        rangeset_range r = m->ranges[i];
        if (start > end || r.start > end || r.end < start) continue;
        expected++;
        size_t j = 0;
        while (j < n && out[j].id != r.id) j++;
        REQUIRE(j < n && same_range(out[j], r));
    }
    REQUIRE(n == expected);
    for (size_t i = 1; i < n; i++) REQUIRE(out[i - 1].start <= out[i].start);

    /* With less room, it counts the same and writes nothing past max. */
    rangeset_range part[MODEL_MAX + 1];
    part[n / 2].id = 0;
    REQUIRE(rangeset_query(rs, start, end, part, n / 2) == n);
    for (size_t i = 0; i < n / 2; i++) REQUIRE(same_range(part[i], out[i]));
    REQUIRE(part[n / 2].id == 0);
}

static void check_ranges(const rangeset *rs, const model *m) {
    REQUIRE(rangeset_count(rs) == m->count);
    for (size_t i = 0; i < m->count; i++) {
        rangeset_range r;
        REQUIRE(rangeset_get(rs, m->ranges[i].id, &r));
        REQUIRE(same_range(r, m->ranges[i]));
    }
    check_window(rs, m, 0, SIZE_MAX);
}

typedef struct {
    const uint8_t *p;
    size_t n;
} input;

static size_t take(input *in) {
    if (in->n == 0) return 0;
    in->n--;
    return *in->p++;
}

static void model_run(const uint8_t *data, size_t size) {
    test_heap heap = {0, 0, 0, 0, 0};
    rangeset_allocator a = heap_allocator(&heap);
    input in = {data, size};
    rangeset *rs = rangeset_new(&a);
    REQUIRE(rs != NULL);
    model m = {.count = 0};
    rangeset_id last_id = 0;

    while (in.n > 0) {
        size_t op = take(&in);
        size_t start = take(&in) % MODEL_POSITIONS;
        size_t end = start + take(&in) % (MODEL_POSITIONS - start);
        size_t which = m.count > 0 ? take(&in) % m.count : 0;

        if (op < 2) {
            rangeset_clear(rs);
            m.count = 0;
        } else if (op < 80) {
            if (m.count == MODEL_MAX) continue;
            unsigned flags = op & 3;
            size_t calls = heap.calls;
            if (op >= 70) heap.fail_in = 1;
            rangeset_id id = rangeset_add(rs, start, end, flags, op);
            if (heap.fail_in == 0 && heap.calls > calls && op >= 70) {
                REQUIRE(id == 0);
                check_ranges(rs, &m);
                id = rangeset_add(rs, start, end, flags, op);
            }
            heap.fail_in = 0;
            REQUIRE(id > last_id);
            last_id = id;
            m.ranges[m.count++] = (rangeset_range){start, end, op, id, flags};
        } else if (op < 100) {
            if (m.count == 0) continue;
            rangeset_id id = m.ranges[which].id;
            m.ranges[which] = m.ranges[--m.count];
            REQUIRE(rangeset_remove(rs, id));
            REQUIRE(!rangeset_remove(rs, id));
            REQUIRE(!rangeset_move(rs, id, start, end));
        } else if (op < 120) {
            if (m.count == 0) continue;
            rangeset_range *r = &m.ranges[which];
            REQUIRE(rangeset_move(rs, r->id, start, end));
            r->start = start;
            r->end = end;
        } else {
            /* Sometimes edit exactly at an endpoint, or replace a range. */
            size_t old_n = op % 3 == 0 ? 0 : take(&in) % 9;
            size_t new_n = op % 3 == 1 ? 0 : take(&in) % 9;
            if (m.count > 0 && (op & 0x60) == 0x60) {
                start = m.ranges[which].start;
                if (op & 1) old_n = m.ranges[which].end - start;
            }
            if (model_last_position(&m) + new_n > MODEL_END) {
                start = 0;
                old_n = MODEL_POSITIONS;
                new_n = 0;
            }
            size_t calls = heap.calls;
            rangeset_edit(rs, start, old_n, new_n);
            REQUIRE(heap.calls == calls);
            model_edit(&m, start, old_n, new_n);
        }
        check_ranges(rs, &m);
        size_t from = take(&in), to = take(&in);
        check_window(rs, &m, from % (2 * MODEL_POSITIONS),
                     to % (2 * MODEL_POSITIONS));
    }
    rangeset_free(rs);
    REQUIRE(heap.live_blocks == 0 && heap.live_bytes == 0);
}

#endif
