/* rangeset.c - see rangeset.h for the interface.
 *
 * The ranges are in order of their start, in blocks. A block has an offset that
 * is added to all its positions, so moving a whole block changes one number.
 * For each block, in order:
 *
 *   offsets  The offset, without the pending shift.
 *   lows     The start of the first range.
 *   highs    The largest end.
 *   tops     The largest end in this block and all the blocks before it.
 *
 * lows, highs, and tops are relative to the offset too. All this arithmetic
 * wraps around, and only the sums are positions.
 *
 * An edit moves every block after it by the same amount. To avoid changing all
 * their offsets, the set keeps one pending shift, which applies to every block
 * from some index on. An edit close to the last one moves that index a little.
 * tops stays right for those blocks: it comes from an end after the edit, which
 * moves by the same amount. For the blocks before an edit, tops shows when none
 * of them reaches it.
 *
 * An ID is the number of a slot, and in the upper half its generation. The slot
 * says which block has the range. Its generation is odd while it has a range.
 */
#include "rangeset.h"

#include <stdlib.h>
#include <string.h>

/* AddressSanitizer builds mark the unused parts of blocks as unreadable. */
#if defined(__SANITIZE_ADDRESS__)
#define RANGESET_ASAN 1
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
#define RANGESET_ASAN 1
#endif
#endif
#ifdef RANGESET_ASAN
#include <sanitizer/asan_interface.h>
#endif

/* The number of ranges in a full block. */
#ifndef BLOCK
#define BLOCK 32
#endif

/* The last generation of a slot. It has to be odd. After it, the slot is never
 * used again, so that IDs don't repeat. */
#ifndef LAST_GENERATION
#define LAST_GENERATION (UINT32_MAX - 2)
#endif

#define NONE UINT32_MAX
#define MAX_BYTES ((size_t)PTRDIFF_MAX)
#define ALL_FLAGS (RANGESET_START_MOVES | RANGESET_END_MOVES)

typedef struct {
    size_t count;
    size_t starts[BLOCK];
    size_t ends[BLOCK];
    uint64_t data[BLOCK];
    rangeset_id ids[BLOCK];
    uint8_t flags[BLOCK];
} block;

typedef struct {
    uint32_t generation;
    uint32_t block; /* The block's number, or the next free slot. */
} slot;

struct rangeset {
    /* These arrays share one allocation, which starts at blocks. Blocks have
     * numbers that don't change when their order does. */
    block **blocks;     /* By number. */
    size_t *offsets;    /* This and the next 4 are in order. */
    size_t *lows;
    size_t *highs;
    size_t *tops;
    uint32_t *numbers;  /* After the blocks in use, the spare ones. */
    uint32_t *indexes;  /* By number, the block's place in the order. */
    size_t used, ready, cap; /* Blocks in use, allocated, and room for. */

    size_t pending;      /* Belongs to the offset of each block from here on: */
    size_t pending_from; /* At most used. */

    slot *slots;
    size_t slots_used, slots_cap;
    uint32_t free_slot; /* The first in a list, or NONE. */

    size_t count;
    rangeset_allocator allocator;
};

#define INDEX_ENTRY \
    (sizeof(block *) + 4 * sizeof(size_t) + 2 * sizeof(uint32_t))

/* --- Memory --- */

static void *default_alloc(void *ctx, size_t size) {
    (void)ctx;
    return malloc(size);
}

static void default_free(void *ctx, void *ptr, size_t size) {
    (void)ctx;
    (void)size;
    free(ptr);
}

static void *mem_alloc(const rangeset *rs, size_t size) {
    return rs->allocator.alloc(rs->allocator.ctx, size);
}

static void mem_free(const rangeset *rs, void *ptr, size_t size) {
    if (ptr != NULL) rs->allocator.free(rs->allocator.ctx, ptr, size);
}

/* memcpy doesn't accept NULL, even for 0 bytes. */
static void copy_bytes(void *dst, const void *src, size_t n) {
    if (n > 0) memcpy(dst, src, n);
}

/* Set the number of ranges in a block. Do this before writing a new range, and
 * after reading one that goes away. */
static void set_count(block *b, size_t count) {
    b->count = count;
#ifdef RANGESET_ASAN
    size_t unused = BLOCK - count;
    ASAN_UNPOISON_MEMORY_REGION(b, sizeof *b);
    ASAN_POISON_MEMORY_REGION(b->starts + count, unused * sizeof b->starts[0]);
    ASAN_POISON_MEMORY_REGION(b->ends + count, unused * sizeof b->ends[0]);
    ASAN_POISON_MEMORY_REGION(b->data + count, unused * sizeof b->data[0]);
    ASAN_POISON_MEMORY_REGION(b->ids + count, unused * sizeof b->ids[0]);
    ASAN_POISON_MEMORY_REGION(b->flags + count, unused);
#endif
}

static void free_block(const rangeset *rs, block *b) {
#ifdef RANGESET_ASAN
    ASAN_UNPOISON_MEMORY_REGION(b, sizeof *b);
#endif
    mem_free(rs, b, sizeof *b);
}

rangeset *rangeset_new(const rangeset_allocator *allocator) {
    rangeset_allocator a = {default_alloc, default_free, NULL};
    if (allocator != NULL) a = *allocator;
    rangeset *rs = a.alloc(a.ctx, sizeof *rs);
    if (rs == NULL) return NULL;
    *rs = (rangeset){.free_slot = NONE, .allocator = a};
    return rs;
}

void rangeset_free(rangeset *rs) {
    if (rs == NULL) return;
    for (size_t i = 0; i < rs->ready; i++) free_block(rs, rs->blocks[i]);
    mem_free(rs, rs->blocks, rs->cap * INDEX_ENTRY);
    mem_free(rs, rs->slots, rs->slots_cap * sizeof(slot));
    mem_free(rs, rs, sizeof *rs);
}

static bool grow_index(rangeset *rs) {
    size_t cap = rs->cap == 0 ? 4 : rs->cap * 2;
    if (cap > MAX_BYTES / INDEX_ENTRY || cap >= NONE) return false;
    block **blocks = mem_alloc(rs, cap * INDEX_ENTRY);
    if (blocks == NULL) return false;

    rangeset old = *rs;
    rs->blocks = blocks;
    rs->offsets = (size_t *)(void *)(blocks + cap);
    rs->lows = rs->offsets + cap;
    rs->highs = rs->lows + cap;
    rs->tops = rs->highs + cap;
    rs->numbers = (uint32_t *)(void *)(rs->tops + cap);
    rs->indexes = rs->numbers + cap;
    rs->cap = cap;
    copy_bytes(rs->blocks, old.blocks, old.ready * sizeof *rs->blocks);
    copy_bytes(rs->offsets, old.offsets, old.used * sizeof *rs->offsets);
    copy_bytes(rs->lows, old.lows, old.used * sizeof *rs->lows);
    copy_bytes(rs->highs, old.highs, old.used * sizeof *rs->highs);
    copy_bytes(rs->tops, old.tops, old.used * sizeof *rs->tops);
    copy_bytes(rs->numbers, old.numbers, old.ready * sizeof *rs->numbers);
    copy_bytes(rs->indexes, old.indexes, old.ready * sizeof *rs->indexes);
    mem_free(rs, old.blocks, old.cap * INDEX_ENTRY);
    return true;
}

static bool add_spare_block(rangeset *rs) {
    if (rs->ready == rs->cap && !grow_index(rs)) return false;
    block *b = mem_alloc(rs, sizeof *b);
    if (b == NULL) return false;
    set_count(b, 0);
    rs->blocks[rs->ready] = b;
    rs->numbers[rs->ready] = rs->indexes[rs->ready] = (uint32_t)rs->ready;
    rs->ready++;
    return true;
}

/* Make sure that slots[slots_used] can be used. */
static bool reserve_slot(rangeset *rs) {
    while (rs->slots_used < rs->slots_cap &&
           rs->slots[rs->slots_used].generation > LAST_GENERATION)
        rs->slots_used++;
    if (rs->slots_used < rs->slots_cap) return true;

    size_t cap = rs->slots_cap == 0 ? 16 : rs->slots_cap * 2;
    if (cap > MAX_BYTES / sizeof(slot) || cap >= NONE) return false;
    slot *slots = mem_alloc(rs, cap * sizeof *slots);
    if (slots == NULL) return false;
    copy_bytes(slots, rs->slots, rs->slots_cap * sizeof *slots);
    for (size_t i = rs->slots_cap; i < cap; i++) slots[i] = (slot){0, 0};
    mem_free(rs, rs->slots, rs->slots_cap * sizeof *slots);
    rs->slots = slots;
    rs->slots_cap = cap;
    return true;
}

/* --- Slots and IDs --- */

static rangeset_id take_slot(rangeset *rs) {
    uint32_t number = rs->free_slot;
    if (number != NONE)
        rs->free_slot = rs->slots[number].block;
    else
        number = (uint32_t)rs->slots_used++;
    uint32_t generation = ++rs->slots[number].generation;
    return (rangeset_id)generation << 32 | number;
}

static slot *slot_of(const rangeset *rs, rangeset_id id) {
    return &rs->slots[(uint32_t)id];
}

static void release_slot(rangeset *rs, rangeset_id id) {
    slot *s = slot_of(rs, id);
    s->generation++;
    if (s->generation > LAST_GENERATION) return;
    s->block = rs->free_slot;
    rs->free_slot = (uint32_t)id;
}

/* --- Blocks --- */

static block *block_at(const rangeset *rs, size_t k) {
    return rs->blocks[rs->numbers[k]];
}

static size_t offset_of(const rangeset *rs, size_t k) {
    return rs->offsets[k] + (k >= rs->pending_from ? rs->pending : 0);
}

static void set_offset(rangeset *rs, size_t k, size_t offset) {
    rs->offsets[k] = offset - (k >= rs->pending_from ? rs->pending : 0);
}

/* Change where the pending shift starts, without changing any position. */
static void move_pending(rangeset *rs, size_t to) {
    for (size_t k = rs->pending_from; k < to; k++) rs->offsets[k] += rs->pending;
    for (size_t k = to; k < rs->pending_from; k++) rs->offsets[k] -= rs->pending;
    rs->pending_from = to;
}

/* The number of blocks whose first range starts at or before pos. */
static size_t blocks_up_to(const rangeset *rs, size_t pos) {
    size_t lo = 0, hi = rs->used;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (rs->lows[mid] + offset_of(rs, mid) <= pos)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

/* The number of ranges in block k that start at or before pos. */
static size_t starts_up_to(const rangeset *rs, size_t k, size_t pos) {
    const block *b = block_at(rs, k);
    size_t offset = offset_of(rs, k), n = 0;
    for (size_t i = 0; i < b->count; i++) n += b->starts[i] + offset <= pos;
    return n;
}

static void measure(rangeset *rs, size_t k) {
    const block *b = block_at(rs, k);
    size_t offset = offset_of(rs, k), high = 0;
    for (size_t i = 0; i < b->count; i++) {
        size_t end = b->ends[i] + offset;
        high = end > high ? end : high;
    }
    rs->lows[k] = b->starts[0];
    rs->highs[k] = high - offset;
}

/* Update tops from index k, at least up to index to, and then for as long as it
 * changes. */
static void update_tops(rangeset *rs, size_t k, size_t to) {
    size_t top = k == 0 ? 0 : rs->tops[k - 1] + offset_of(rs, k - 1);
    for (; k < rs->used; k++) {
        size_t offset = offset_of(rs, k), high = rs->highs[k] + offset;
        top = high > top ? high : top;
        if (k >= to && rs->tops[k] == top - offset) return;
        rs->tops[k] = top - offset;
    }
}

/* Move the entries from index from on to another index. */
static void shift_index(rangeset *rs, size_t to, size_t from) {
    size_t n = rs->used - from;
    memmove(rs->offsets + to, rs->offsets + from, n * sizeof *rs->offsets);
    memmove(rs->lows + to, rs->lows + from, n * sizeof *rs->lows);
    memmove(rs->highs + to, rs->highs + from, n * sizeof *rs->highs);
    memmove(rs->tops + to, rs->tops + from, n * sizeof *rs->tops);
    memmove(rs->numbers + to, rs->numbers + from, n * sizeof *rs->numbers);
}

static void update_indexes(rangeset *rs, size_t k) {
    for (; k < rs->used; k++) rs->indexes[rs->numbers[k]] = (uint32_t)k;
}

/* Put an empty spare block at index k. */
static void insert_block(rangeset *rs, size_t k, size_t offset) {
    uint32_t number = rs->numbers[rs->used];
    shift_index(rs, k + 1, k);
    rs->numbers[k] = number;
    rs->used++;
    if (k < rs->pending_from) rs->pending_from++;
    set_offset(rs, k, offset);
    rs->lows[k] = rs->highs[k] = rs->tops[k] = 0;
    update_indexes(rs, k);
}

/* Make block k a spare one. */
static void remove_block(rangeset *rs, size_t k) {
    uint32_t number = rs->numbers[k];
    shift_index(rs, k, k + 1);
    rs->used--;
    rs->numbers[rs->used] = number;
    if (k < rs->pending_from) rs->pending_from--;
    update_indexes(rs, k);
}

/* --- Ranges in blocks --- */

static rangeset_range range_at(const block *b, size_t i, size_t offset) {
    return (rangeset_range){.start = b->starts[i] + offset,
                            .end = b->ends[i] + offset,
                            .data = b->data[i],
                            .id = b->ids[i],
                            .flags = b->flags[i]};
}

static void set_range(block *b, size_t i, size_t offset, rangeset_range r) {
    b->starts[i] = r.start - offset;
    b->ends[i] = r.end - offset;
    b->data[i] = r.data;
    b->ids[i] = r.id;
    b->flags[i] = (uint8_t)r.flags;
}

/* Copy n ranges. The places can overlap. */
static void copy_ranges(block *dst, size_t to, const block *src, size_t from,
                        size_t n) {
    memmove(dst->starts + to, src->starts + from, n * sizeof dst->starts[0]);
    memmove(dst->ends + to, src->ends + from, n * sizeof dst->ends[0]);
    memmove(dst->data + to, src->data + from, n * sizeof dst->data[0]);
    memmove(dst->ids + to, src->ids + from, n * sizeof dst->ids[0]);
    memmove(dst->flags + to, src->flags + from, n);
}

/* Move the ranges of block src from index from to the end of block dst. */
static void transfer(rangeset *rs, size_t dst, size_t src, size_t from) {
    block *a = block_at(rs, dst), *b = block_at(rs, src);
    size_t old = a->count, n = b->count - from;
    size_t change = offset_of(rs, src) - offset_of(rs, dst);
    set_count(a, old + n);
    copy_ranges(a, old, b, from, n);
    set_count(b, from);
    for (size_t i = old; i < old + n; i++) {
        a->starts[i] += change;
        a->ends[i] += change;
        slot_of(rs, a->ids[i])->block = rs->numbers[dst];
    }
}

/* Put a range in its place. There has to be a spare block. */
static void place(rangeset *rs, rangeset_range r) {
    if (rs->used == 0) insert_block(rs, 0, 0);
    size_t k = blocks_up_to(rs, r.start);
    if (k > 0) k--;
    size_t i = starts_up_to(rs, k, r.start), changed = k;

    if (i == BLOCK) {
        /* It goes after a full block. Adding in order fills every block. */
        k++;
        i = 0;
        if (k == rs->used || block_at(rs, k)->count == BLOCK)
            insert_block(rs, k, offset_of(rs, k - 1));
    } else if (block_at(rs, k)->count == BLOCK) {
        size_t half = BLOCK / 2;
        insert_block(rs, k + 1, offset_of(rs, k));
        transfer(rs, k + 1, k, half);
        measure(rs, k);
        measure(rs, k + 1);
        if (i > half) {
            k++;
            i -= half;
        }
    }

    block *b = block_at(rs, k);
    size_t n = b->count, offset = offset_of(rs, k);
    set_count(b, n + 1);
    copy_ranges(b, i + 1, b, i, n - i);
    set_range(b, i, offset, r);
    slot_of(rs, r.id)->block = rs->numbers[k];
    if (i == 0) rs->lows[k] = b->starts[0];
    if (n == 0 || r.end > rs->highs[k] + offset) rs->highs[k] = r.end - offset;
    update_tops(rs, changed, changed + 2);
}

/* Find a range. Returns false if the set didn't give out this ID, or if the
 * range was removed. */
static bool find(const rangeset *rs, rangeset_id id, size_t *k, size_t *i) {
    uint32_t number = (uint32_t)id, generation = (uint32_t)(id >> 32);
    if (number >= rs->slots_used || generation % 2 == 0 ||
        rs->slots[number].generation != generation)
        return false;
    const block *b = rs->blocks[rs->slots[number].block];
    *k = rs->indexes[rs->slots[number].block];
    /* Without an early exit, this loop is faster. */
    *i = 0;
    for (size_t j = 0; j < b->count; j++) *i += b->ids[j] == id ? j : 0;
    return true;
}

/* Take range i out of block k, and merge the block with one next to it if both
 * have few ranges. */
static void take_out(rangeset *rs, size_t k, size_t i) {
    block *b = block_at(rs, k);
    size_t n = b->count - 1;
    bool measured = i > 0 && b->ends[i] != rs->highs[k];
    copy_ranges(b, i, b, i + 1, n - i);
    set_count(b, n);
    if (n == 0) {
        remove_block(rs, k);
        update_tops(rs, k, k);
        return;
    }
    if (k + 1 < rs->used && n + block_at(rs, k + 1)->count <= BLOCK / 2) {
        transfer(rs, k, k + 1, 0);
        remove_block(rs, k + 1);
        measured = false;
    } else if (k > 0 && n + block_at(rs, k - 1)->count <= BLOCK / 2) {
        k--;
        transfer(rs, k, k + 1, 0);
        remove_block(rs, k + 1);
        measured = false;
    }
    if (measured) return;
    measure(rs, k);
    update_tops(rs, k, k + 1);
}

/* Fill every block except the last one, which leaves the others spare. */
static void pack(rangeset *rs) {
    size_t to = 0;
    for (size_t from = 1; from < rs->used; from++) {
        block *src = block_at(rs, from);
        while (src->count > 0) {
            block *dst = block_at(rs, to);
            size_t room = BLOCK - dst->count, n = src->count;
            if (room == 0) {
                if (++to == from) break;
                continue;
            }
            if (n <= room) {
                transfer(rs, to, from, 0);
                break;
            }
            /* Move the first ranges, and close the space that they leave. */
            size_t change = offset_of(rs, from) - offset_of(rs, to);
            size_t old = dst->count;
            set_count(dst, BLOCK);
            copy_ranges(dst, old, src, 0, room);
            for (size_t i = old; i < BLOCK; i++) {
                dst->starts[i] += change;
                dst->ends[i] += change;
                slot_of(rs, dst->ids[i])->block = rs->numbers[to];
            }
            copy_ranges(src, 0, src, room, n - room);
            set_count(src, n - room);
        }
    }
    while (rs->used > 0 && block_at(rs, rs->used - 1)->count == 0)
        remove_block(rs, rs->used - 1);
    for (size_t k = 0; k < rs->used; k++) measure(rs, k);
    update_tops(rs, 0, rs->used);
}

/* --- Interface, except for edits --- */

void rangeset_clear(rangeset *rs) {
    for (size_t k = 0; k < rs->used; k++) set_count(block_at(rs, k), 0);
    for (size_t i = 0; i < rs->slots_used; i++)
        if (rs->slots[i].generation % 2 == 1) rs->slots[i].generation++;
    rs->used = 0;
    rs->pending = rs->pending_from = 0;
    rs->slots_used = 0;
    rs->free_slot = NONE;
    rs->count = 0;
}

size_t rangeset_count(const rangeset *rs) {
    return rs->count;
}

rangeset_id rangeset_add(rangeset *rs, size_t start, size_t end, unsigned flags,
                         uint64_t data) {
    if (end < start || (flags & ~(unsigned)ALL_FLAGS) != 0) return 0;
    if (rs->free_slot == NONE && !reserve_slot(rs)) return 0;
    /* One block to split into. And if there's more than one, keep enough that
     * pack always leaves a spare one for rangeset_move. */
    size_t packed = rs->count / BLOCK + 1;
    while (rs->ready == rs->used || (packed > 1 && rs->ready <= packed))
        if (!add_spare_block(rs)) return 0;
    rangeset_id id = take_slot(rs);
    place(rs, (rangeset_range){start, end, data, id, flags});
    rs->count++;
    return id;
}

bool rangeset_remove(rangeset *rs, rangeset_id id) {
    size_t k, i;
    if (!find(rs, id, &k, &i)) return false;
    take_out(rs, k, i);
    release_slot(rs, id);
    rs->count--;
    return true;
}

bool rangeset_move(rangeset *rs, rangeset_id id, size_t start, size_t end) {
    size_t k, i;
    if (end < start || !find(rs, id, &k, &i)) return false;
    rangeset_range r = range_at(block_at(rs, k), i, offset_of(rs, k));
    take_out(rs, k, i);
    if (rs->ready == rs->used && !add_spare_block(rs)) pack(rs);
    r.start = start;
    r.end = end;
    place(rs, r);
    return true;
}

bool rangeset_get(const rangeset *rs, rangeset_id id, rangeset_range *out) {
    size_t k, i;
    if (!find(rs, id, &k, &i)) return false;
    *out = range_at(block_at(rs, k), i, offset_of(rs, k));
    return true;
}

size_t rangeset_query(const rangeset *rs, size_t start, size_t end,
                      rangeset_range *out, size_t max) {
    if (end < start) return 0;
    size_t stop = blocks_up_to(rs, end), k = stop, found = 0;
    while (k > 0 && rs->tops[k - 1] + offset_of(rs, k - 1) >= start) k--;
    for (; k < stop; k++) {
        size_t offset = offset_of(rs, k);
        if (rs->highs[k] + offset < start) continue;
        const block *b = block_at(rs, k);
        /* Only the last block can have ranges that start after the window. */
        size_t n = k + 1 == stop ? starts_up_to(rs, k, end) : b->count;
        for (size_t i = 0; i < n; i++) {
            if (b->ends[i] + offset < start) continue;
            if (found < max) out[found] = range_at(b, i, offset);
            found++;
        }
    }
    return found;
}

/* --- Edits --- */

/* An edit, in the form that the loops need. Positions before first stay, and
 * positions after last shift. The ones from first to last depend on their flag. */
typedef struct {
    size_t start, new_end;
    size_t first, last;
    size_t shift; /* Wraps around when the text gets shorter. */
    size_t limit; /* A position after this one becomes SIZE_MAX. */
} edit;

static size_t new_position(edit e, size_t pos, bool moves) {
    size_t between = moves ? e.new_end : e.start;
    size_t shifted = pos > e.limit ? SIZE_MAX : pos + e.shift;
    size_t later = pos <= e.last ? between : shifted;
    return pos < e.first ? pos : later;
}

/* The place of a range: the index of its block, and its index in the block. */
typedef struct {
    size_t k, i;
} spot;

static bool is_before(spot a, spot b) {
    return a.k < b.k || (a.k == b.k && a.i < b.i);
}

static bool start_moves(const rangeset *rs, spot s) {
    return block_at(rs, s.k)->flags[s.i] & RANGESET_START_MOVES;
}

static void swap_ranges(rangeset *rs, spot a, spot b) {
    block *x = block_at(rs, a.k), *y = block_at(rs, b.k);
    size_t x_offset = offset_of(rs, a.k), y_offset = offset_of(rs, b.k);
    rangeset_range r = range_at(x, a.i, x_offset);
    rangeset_range s = range_at(y, b.i, y_offset);
    set_range(x, a.i, x_offset, s);
    set_range(y, b.i, y_offset, r);
    slot_of(rs, s.id)->block = rs->numbers[a.k];
    slot_of(rs, r.id)->block = rs->numbers[b.k];
}

/* Reorder the ranges from lo to hi, so that the ones whose start stays come
 * before the ones whose start moves. */
static void put_moving_last(rangeset *rs, spot lo, spot hi) {
    for (;;) {
        while (is_before(lo, hi) && !start_moves(rs, lo))
            if (++lo.i == block_at(rs, lo.k)->count) lo = (spot){lo.k + 1, 0};
        while (is_before(lo, hi) && start_moves(rs, hi)) {
            if (hi.i == 0) hi = (spot){hi.k - 1, block_at(rs, hi.k - 1)->count};
            hi.i--;
        }
        if (!is_before(lo, hi)) return;
        swap_ranges(rs, lo, hi);
    }
}

/* Apply an edit to block k. The ranges whose start was inside are next to each
 * other. Set *i to the index of the first one, and return how many there are. */
static size_t edit_block(rangeset *rs, size_t k, edit e, size_t *i) {
    block *b = block_at(rs, k);
    size_t offset = offset_of(rs, k), n = b->count;
    size_t high = 0, before = 0, up_to_last = 0;
    for (size_t j = 0; j < n; j++) {
        size_t start = b->starts[j] + offset, end = b->ends[j] + offset;
        before += start < e.first;
        up_to_last += start <= e.last;
        start = new_position(e, start, b->flags[j] & RANGESET_START_MOVES);
        end = new_position(e, end, b->flags[j] & RANGESET_END_MOVES);
        end = end < start ? start : end;
        high = end > high ? end : high;
        b->starts[j] = start - offset;
        b->ends[j] = end - offset;
    }
    rs->lows[k] = b->starts[0];
    rs->highs[k] = high - offset;
    *i = before;
    return up_to_last - before;
}

/* Replace positions after limit with limit, in block k. */
static void limit_block(rangeset *rs, size_t k, size_t limit) {
    block *b = block_at(rs, k);
    size_t offset = offset_of(rs, k);
    for (size_t i = 0; i < b->count; i++) {
        size_t start = b->starts[i] + offset, end = b->ends[i] + offset;
        b->starts[i] = (start < limit ? start : limit) - offset;
        b->ends[i] = (end < limit ? end : limit) - offset;
    }
    measure(rs, k);
}

void rangeset_edit(rangeset *rs, size_t start, size_t old_n, size_t new_n) {
    /* No position is after SIZE_MAX, so nothing can change. */
    if (rs->used == 0 || start == SIZE_MAX) return;
    if (new_n > SIZE_MAX - start) new_n = SIZE_MAX - start;
    edit e = {.start = start, .new_end = start + new_n, .shift = new_n - old_n};
    e.limit = new_n > old_n ? SIZE_MAX - e.shift : SIZE_MAX;
    if (old_n == 0) {
        e.first = e.last = start;
    } else {
        /* If old_n is 1, last is before first, and no position is inside. */
        e.first = start + 1;
        e.last = old_n - 1 > SIZE_MAX - start ? SIZE_MAX : start + (old_n - 1);
    }

    /* The blocks from stop on only shift. Positions that would go past SIZE_MAX
     * first move to where they end up exactly there. That's the one case where
     * the tops of those blocks change. */
    size_t stop = blocks_up_to(rs, e.last), changed = stop;
    move_pending(rs, stop);
    if (rs->tops[rs->used - 1] + offset_of(rs, rs->used - 1) > e.limit) {
        changed = rs->used;
        for (size_t j = stop; j < rs->used; j++)
            if (rs->highs[j] + offset_of(rs, j) > e.limit) limit_block(rs, j, e.limit);
    }
    rs->pending += e.shift;

    size_t k = stop;
    spot lo = {0, 0}, hi = {0, 0};
    bool found = false; /* Whether any start is inside. */
    while (k > 0 && rs->tops[k - 1] + offset_of(rs, k - 1) >= e.first) {
        k--;
        if (rs->highs[k] + offset_of(rs, k) < e.first) continue;
        size_t i, inside = edit_block(rs, k, e, &i);
        if (inside > 0) {
            if (!found) hi = (spot){k, i + inside - 1};
            lo = (spot){k, i};
            found = true;
        }
    }
    if (found && new_n > 0) {
        put_moving_last(rs, lo, hi);
        for (size_t j = lo.k; j <= hi.k; j++) measure(rs, j);
    }
    update_tops(rs, k, changed);
}

/* --- Checks for tests --- */

#ifdef RANGESET_CHECK
#include <stdio.h>

void rangeset_check(const rangeset *rs);

#define VERIFY(condition)                                                \
    do {                                                                 \
        if (!(condition)) {                                              \
            fprintf(stderr, "%s:%d: broken: %s\n", __FILE__, __LINE__,   \
                    #condition);                                         \
            abort();                                                     \
        }                                                                \
    } while (0)

void rangeset_check(const rangeset *rs) {
    VERIFY(rs->used <= rs->ready && rs->ready <= rs->cap);
    VERIFY(rs->pending_from <= rs->used);
    VERIFY(rs->count <= BLOCK || rs->ready > (rs->count - 1) / BLOCK + 1);
    size_t count = 0, last_start = 0, top = 0;
    for (size_t k = 0; k < rs->ready; k++) {
        VERIFY(rs->numbers[k] < rs->ready);
        const block *b = block_at(rs, k);
        if (k >= rs->used) {
            VERIFY(b->count == 0);
            continue;
        }
        VERIFY(rs->indexes[rs->numbers[k]] == k);
        VERIFY(b->count > 0 && b->count <= BLOCK);
        size_t offset = offset_of(rs, k), high = 0;
        for (size_t i = 0; i < b->count; i++) {
            rangeset_range r = range_at(b, i, offset);
            VERIFY(last_start <= r.start && r.start <= r.end);
            VERIFY(r.flags <= ALL_FLAGS);
            last_start = r.start;
            if (r.end > high) high = r.end;
            VERIFY((uint32_t)r.id < rs->slots_used);
            VERIFY(slot_of(rs, r.id)->generation == r.id >> 32);
            VERIFY(slot_of(rs, r.id)->block == rs->numbers[k]);
        }
        /* Neighbors with few ranges merge, so there are never too many blocks. */
        VERIFY(k == 0 ||
               b->count + block_at(rs, k - 1)->count > BLOCK / 2);
        if (high > top) top = high;
        VERIFY(rs->lows[k] == b->starts[0]);
        VERIFY(rs->highs[k] + offset == high);
        VERIFY(rs->tops[k] + offset == top);
        count += b->count;
    }
    VERIFY(count == rs->count);

    size_t live = 0, unused = 0;
    for (size_t i = 0; i < rs->slots_used; i++) {
        live += rs->slots[i].generation % 2;
        unused += rs->slots[i].generation > LAST_GENERATION;
    }
    VERIFY(live == count);
    for (uint32_t i = rs->free_slot; i != NONE; i = rs->slots[i].block) {
        VERIFY(i < rs->slots_used && rs->slots[i].generation % 2 == 0);
        VERIFY(rs->slots[i].generation <= LAST_GENERATION);
        unused++;
    }
    VERIFY(live + unused == rs->slots_used);
}
#endif
