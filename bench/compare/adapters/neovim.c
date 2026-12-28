/* Neovim's marktree, which stores extmarks. A range is a pair of
 * marks, and a cursor is a single mark. */
#include "klib/kvec.h"
#include "nvim/marktree.h"

#include "../adapter.h"

#define NS 0

const int adapter_uses_lines = 1;

static int row(int64_t position) {
    return (int)(position >> 32);
}

static int column(int64_t position) {
    return (int)(position & INT32_MAX);
}

static int64_t packed(MTPos pos) {
    return (int64_t)pos.row << 32 | pos.col;
}

void *adapter_new(uint32_t max_ids) {
    (void)max_ids;
    return calloc(1, sizeof(MarkTree));
}

void adapter_free(void *set) {
    marktree_clear(set);
    free(set);
}

void adapter_clear(void *set) {
    marktree_clear(set);
}

void adapter_add(void *set, uint32_t id, int64_t start, int64_t end,
                 unsigned flags) {
    MTKey key = {.pos = {row(start), column(start)},
                 .ns = NS,
                 .id = id + 1,
                 .flags = mt_flags(flags & BENCH_START_MOVES, false, false, false),
                 .decor_data = {.hl = DECOR_HIGHLIGHT_INLINE_INIT}};
    if (start == end)
        marktree_put(set, key, -1, -1, false);
    else
        marktree_put(set, key, row(end), column(end), flags & BENCH_END_MOVES);
}

void adapter_remove(void *set, uint32_t id) {
    MarkTreeIter itr[1];
    marktree_lookup(set, mt_lookup_id(NS, id + 1, false), itr);
    uint64_t other = marktree_del_itr(set, itr, false);
    if (other != 0) {
        marktree_lookup(set, other, itr);
        marktree_del_itr(set, itr, false);
    }
}

void adapter_edit(void *set, int64_t start, int64_t old_n, int64_t new_n) {
    marktree_splice(set, row(start), column(start), 0, (int)old_n, 0, (int)new_n);
}

/* Collect the ranges that started earlier, and then the ones that start in the
 * window, as Neovim's documentation for marktree_itr_get_overlap says. */
size_t adapter_query(void *set, int64_t start, int64_t end, bench_range *out) {
    size_t n = 0;
    MarkTreeIter itr[1];
    int from = column(start) > 0 ? column(start) - 1 : 0;
    if (!marktree_itr_get_overlap(set, row(start), from, itr)) return 0;
    MTPair pair;
    while (marktree_itr_step_overlap(set, itr, &pair)) {
        if (packed(pair.end_pos) >= start)
            out[n++] = (bench_range){packed(pair.start.pos), packed(pair.end_pos),
                                     pair.start.id - 1};
    }
    for (; marktree_itr_valid(itr); marktree_itr_next(set, itr)) {
        MTKey key = marktree_itr_current(itr);
        int64_t first = packed(key.pos), last = first;
        if (first > end) break;
        if (mt_end(key)) continue;
        if (mt_paired(key))
            last = packed(marktree_lookup(set, mt_lookup_id(NS, key.id, true), NULL).pos);
        if (last >= start)
            out[n++] = (bench_range){first, last, key.id - 1};
    }
    return n;
}
