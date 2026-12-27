/* rangeset.c - see rangeset.h for the interface.
 *
 * The ranges are in arrays, one for each field, so that the loops over starts
 * and ends are fast. The arrays share one block of memory. starts ascends, and
 * the other fields are in the same order. ends has no order.
 */
#include "rangeset.h"

#include <stdlib.h>
#include <string.h>

/* The bytes that one range uses, in all the arrays together. */
#define ENTRY (2 * sizeof(uint64_t) + 2 * sizeof(size_t) + sizeof(uint8_t))
#define MAX_CAP ((size_t)PTRDIFF_MAX / ENTRY)
#define MIN_CAP 16

#define ALL_FLAGS (RANGESET_START_MOVES | RANGESET_END_MOVES)

struct rangeset {
    /* ids is the start of the block. The arrays with the strictest alignment
     * come first. All of them are NULL if cap is 0. */
    rangeset_id *ids;
    uint64_t *data;
    size_t *starts;
    size_t *ends;
    uint8_t *flags;

    size_t count, cap;
    rangeset_id last_id;
    rangeset_allocator allocator;
};

static void *default_alloc(void *ctx, size_t size) {
    (void)ctx;
    return malloc(size);
}

static void default_free(void *ctx, void *ptr, size_t size) {
    (void)ctx;
    (void)size;
    free(ptr);
}

rangeset *rangeset_new(const rangeset_allocator *allocator) {
    rangeset_allocator a = {default_alloc, default_free, NULL};
    if (allocator != NULL) a = *allocator;
    rangeset *rs = a.alloc(a.ctx, sizeof *rs);
    if (rs == NULL) return NULL;
    *rs = (rangeset){.allocator = a};
    return rs;
}

static void free_block(rangeset *rs) {
    if (rs->ids != NULL)
        rs->allocator.free(rs->allocator.ctx, rs->ids, rs->cap * ENTRY);
}

void rangeset_free(rangeset *rs) {
    if (rs == NULL) return;
    free_block(rs);
    rs->allocator.free(rs->allocator.ctx, rs, sizeof *rs);
}

void rangeset_clear(rangeset *rs) {
    rs->count = 0;
}

size_t rangeset_count(const rangeset *rs) {
    return rs->count;
}

/* The first index whose start is at least pos, or count. */
static size_t first_at(const rangeset *rs, size_t pos) {
    size_t lo = 0, hi = rs->count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (rs->starts[mid] < pos)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

/* The first index whose start is more than pos, or count. */
static size_t first_after(const rangeset *rs, size_t pos) {
    return pos == SIZE_MAX ? rs->count : first_at(rs, pos + 1);
}

/* The index of a range, or count if it isn't in the set. */
static size_t find(const rangeset *rs, rangeset_id id) {
    size_t i = 0;
    while (i < rs->count && rs->ids[i] != id) i++;
    return i;
}

static rangeset_range entry_at(const rangeset *rs, size_t i) {
    return (rangeset_range){.start = rs->starts[i],
                            .end = rs->ends[i],
                            .data = rs->data[i],
                            .id = rs->ids[i],
                            .flags = rs->flags[i]};
}

static void set_entry(rangeset *rs, size_t i, rangeset_range r) {
    rs->starts[i] = r.start;
    rs->ends[i] = r.end;
    rs->data[i] = r.data;
    rs->ids[i] = r.id;
    rs->flags[i] = (uint8_t)r.flags;
}

/* Move n entries from one index to another. They can overlap. */
static void move_entries(rangeset *rs, size_t to, size_t from, size_t n) {
    if (n == 0) return;
    memmove(rs->ids + to, rs->ids + from, n * sizeof *rs->ids);
    memmove(rs->data + to, rs->data + from, n * sizeof *rs->data);
    memmove(rs->starts + to, rs->starts + from, n * sizeof *rs->starts);
    memmove(rs->ends + to, rs->ends + from, n * sizeof *rs->ends);
    memmove(rs->flags + to, rs->flags + from, n * sizeof *rs->flags);
}

static bool grow(rangeset *rs) {
    if (rs->cap > MAX_CAP / 2) return false;
    size_t cap = rs->cap == 0 ? MIN_CAP : rs->cap * 2;
    void *block = rs->allocator.alloc(rs->allocator.ctx, cap * ENTRY);
    if (block == NULL) return false;

    rangeset old = *rs;
    rs->ids = block;
    rs->data = rs->ids + cap;
    rs->starts = (size_t *)(void *)(rs->data + cap);
    rs->ends = rs->starts + cap;
    rs->flags = (uint8_t *)(rs->ends + cap);
    rs->cap = cap;
    if (old.count > 0) {
        memcpy(rs->ids, old.ids, old.count * sizeof *rs->ids);
        memcpy(rs->data, old.data, old.count * sizeof *rs->data);
        memcpy(rs->starts, old.starts, old.count * sizeof *rs->starts);
        memcpy(rs->ends, old.ends, old.count * sizeof *rs->ends);
        memcpy(rs->flags, old.flags, old.count * sizeof *rs->flags);
    }
    free_block(&old);
    return true;
}

rangeset_id rangeset_add(rangeset *rs, size_t start, size_t end, unsigned flags,
                         uint64_t data) {
    if (end < start || (flags & ~(unsigned)ALL_FLAGS) != 0) return 0;
    if (rs->count == rs->cap && !grow(rs)) return 0;
    size_t i = first_after(rs, start);
    move_entries(rs, i + 1, i, rs->count - i);
    rangeset_id id = ++rs->last_id;
    set_entry(rs, i, (rangeset_range){start, end, data, id, flags});
    rs->count++;
    return id;
}

bool rangeset_remove(rangeset *rs, rangeset_id id) {
    size_t i = find(rs, id);
    if (i == rs->count) return false;
    rs->count--;
    move_entries(rs, i, i + 1, rs->count - i);
    return true;
}

bool rangeset_move(rangeset *rs, rangeset_id id, size_t start, size_t end) {
    size_t i = find(rs, id);
    if (i == rs->count || end < start) return false;
    rangeset_range r = entry_at(rs, i);
    size_t to = first_after(rs, start);
    if (to > i) {
        to--; /* The entries before it move back by 1. */
        move_entries(rs, i, i + 1, to - i);
    } else {
        move_entries(rs, to + 1, to, i - to);
    }
    r.start = start;
    r.end = end;
    set_entry(rs, to, r);
    return true;
}

bool rangeset_get(const rangeset *rs, rangeset_id id, rangeset_range *out) {
    size_t i = find(rs, id);
    if (i == rs->count) return false;
    *out = entry_at(rs, i);
    return true;
}

size_t rangeset_query(const rangeset *rs, size_t start, size_t end,
                      rangeset_range *out, size_t max) {
    if (end < start) return 0;
    size_t found = 0, stop = first_after(rs, end);
    for (size_t i = 0; i < stop; i++) {
        if (rs->ends[i] < start) continue;
        if (found < max) out[found] = entry_at(rs, i);
        found++;
    }
    return found;
}
