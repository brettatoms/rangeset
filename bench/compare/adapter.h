/* adapter.h - what replay.c needs from each implementation. */
#ifndef BENCH_ADAPTER_H
#define BENCH_ADAPTER_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { BENCH_START_MOVES = 1, BENCH_END_MOVES = 2 };

typedef struct bench_range {
    int64_t start, end;
    uint32_t id;
} bench_range;

/* Whether the project stores lines and columns. If so, each position is a line in
 * the upper 32 bits and a column in the lower ones. Each line has 40 characters at
 * first, and no edit crosses the end of a line. */
extern const int adapter_uses_lines;

/* IDs are below max_ids. Flags have the same meaning as in rangeset.h. An
 * adapter whose project can't express them uses the nearest setting, and
 * report.py leaves it out of the tasks where that matters. */
void *adapter_new(uint32_t max_ids);
void adapter_free(void *set);
void adapter_add(void *set, uint32_t id, int64_t start, int64_t end,
                 unsigned flags);
void adapter_remove(void *set, uint32_t id);
void adapter_edit(void *set, int64_t start, int64_t old_n, int64_t new_n);
void adapter_clear(void *set);

/* Write the ranges that touch the window, with their current positions, in any
 * order. A range that only touches its edge counts. If a project's query leaves
 * those out, make the window 1 unit larger on each side and filter the results.
 * out has room for max_ids ranges. Returns how many there are. */
size_t adapter_query(void *set, int64_t start, int64_t end, bench_range *out);

#ifdef __cplusplus
}
#endif

#endif
