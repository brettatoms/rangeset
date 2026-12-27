/* rangeset.h - keeps ranges of text in the right place while the text changes.
 *
 * A set holds ranges, each with a start and an end. When you edit the text,
 * report the edit with rangeset_edit, and every range moves to match. An anchor
 * is an empty range: its start and end are the same.
 *
 * Positions are numbers from 0. They can count bytes, characters, or anything
 * else, as long as you always count the same thing. The set never sees the text,
 * so it can't check that a position is inside it.
 *
 * Use one set for each kind of range, such as search matches or diagnostics.
 * Then rangeset_clear removes one kind and leaves the others.
 *
 * No integer argument causes undefined behavior. The rangeset pointer itself must
 * be valid, except in rangeset_free, which accepts NULL.
 *
 * Threads: functions that take a const rangeset only read, so any number of
 * threads can call them at the same time. A change needs exclusive access.
 */
#ifndef RANGESET_H
#define RANGESET_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct rangeset rangeset;

/* 0 is never a valid ID. A set doesn't reuse IDs, even after rangeset_clear.
 * Each set has its own IDs, so don't use an ID from one set with another. */
typedef uint64_t rangeset_id;

/* What an endpoint does when text is inserted exactly at its position. By
 * default it stays, so the new text goes after it. With a flag, it moves to the
 * end of the new text. */
enum { RANGESET_START_MOVES = 1, RANGESET_END_MOVES = 2 };

typedef struct rangeset_range {
    size_t start, end; /* start <= end */
    uint64_t data;     /* Yours. The set never uses it. */
    rangeset_id id;
    unsigned flags;
} rangeset_range;

/* Memory functions. alloc returns memory aligned for any object type, or NULL
 * on failure. free receives the size that was passed to alloc. */
typedef struct rangeset_allocator {
    void *(*alloc)(void *ctx, size_t size);
    void (*free)(void *ctx, void *ptr, size_t size);
    void *ctx;
} rangeset_allocator;

/* Create an empty set. Pass NULL to use malloc and free. The allocator struct is
 * copied. Returns NULL if the allocation fails. */
rangeset *rangeset_new(const rangeset_allocator *allocator);
void rangeset_free(rangeset *rs);

/* Remove every range. The set keeps its memory, to use again. */
void rangeset_clear(rangeset *rs);

/* The number of ranges in the set. */
size_t rangeset_count(const rangeset *rs);

/* Add a range. This is fast if the range starts at or after all the others. If
 * not, the ranges after it have to move, so sort a long list by start before you
 * add it. Returns 0 and changes nothing if end < start, a flag is unknown,
 * or memory runs out. */
rangeset_id rangeset_add(rangeset *rs, size_t start, size_t end, unsigned flags,
                         uint64_t data);

/* Remove a range, or give it a new start and end. These return false and change
 * nothing if the set has no range with this ID. rangeset_move also returns false
 * if end < start. Neither one allocates memory. */
bool rangeset_remove(rangeset *rs, rangeset_id id);
bool rangeset_move(rangeset *rs, rangeset_id id, size_t start, size_t end);

/* Report an edit: the old_n units of text from start were replaced with new_n
 * units. For an insertion, old_n is 0. For a deletion, new_n is 0.
 *
 * Each endpoint follows the first rule that matches its position:
 *   At start, when old_n is 0: stays, or moves to start + new_n if its flag is
 *     set.
 *   At or before start: stays.
 *   At or after start + old_n: shifts by new_n - old_n.
 *   Inside the replaced text: moves to start, or to start + new_n if its flag is
 *     set.
 * If a range's end would then be before its start, the range becomes empty at its
 * new start.
 *
 * A range that exactly covers the replaced text covers the new text afterward.
 * That isn't always true if you report a deletion and then an insertion, so
 * report a replacement as one edit.
 *
 * This never fails or allocates memory. Every new position has to fit in a size_t.
 * If one doesn't, it wraps around, and the set can return wrong ranges from then
 * on. So don't use SIZE_MAX to mean the end of the text. */
void rangeset_edit(rangeset *rs, size_t start, size_t old_n, size_t new_n);

/* Copy a range to *out. Returns false and leaves *out alone if the set has no
 * range with this ID. */
bool rangeset_get(const rangeset *rs, rangeset_id id, rangeset_range *out);

/* Find the ranges that touch the window from start to end, which are those with
 * range.start <= end && range.end >= start. Copy up to max of them to out,
 * ordered by their start. Ranges with the same start are in no particular order.
 *
 * Returns the number of ranges that touch the window, which can be more than
 * max. Returns 0 if end < start. If max is 0, out can be NULL. */
size_t rangeset_query(const rangeset *rs, size_t start, size_t end,
                      rangeset_range *out, size_t max);

#ifdef __cplusplus
}
#endif

#endif
