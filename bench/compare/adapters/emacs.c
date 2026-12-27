/* The interval tree that Emacs uses for overlays. */
#include "itree.h"

#include "../adapter.h"

typedef struct {
    struct itree_tree *tree;
    struct itree_node *nodes; /* From the benchmark's IDs. */
} set;

void *adapter_new(uint32_t max_ids) {
    set *s = malloc(sizeof *s);
    s->tree = itree_create();
    s->nodes = malloc(max_ids * sizeof *s->nodes);
    return s;
}

void adapter_free(void *p) {
    set *s = p;
    itree_destroy(s->tree);
    free(s->nodes);
    free(s);
}

void adapter_add(void *p, uint32_t id, int64_t start, int64_t end,
                 unsigned flags) {
    set *s = p;
    itree_node_init(&s->nodes[id], flags & BENCH_START_MOVES,
                    flags & BENCH_END_MOVES, NULL);
    itree_insert(s->tree, &s->nodes[id], start, end);
}

void adapter_remove(void *p, uint32_t id) {
    set *s = p;
    itree_remove(s->tree, &s->nodes[id]);
}

void adapter_clear(void *p) {
    set *s = p;
    itree_clear(s->tree);
}

void adapter_edit(void *p, int64_t start, int64_t old_n, int64_t new_n) {
    set *s = p;
    itree_delete_gap(s->tree, start, old_n);
    itree_insert_gap(s->tree, start, new_n, false);
}

size_t adapter_query(void *p, int64_t start, int64_t end, bench_range *out) {
    set *s = p;
    size_t n = 0;
    struct itree_node *node;
    ITREE_FOREACH (node, s->tree, start - 1, end + 1, ASCENDING) {
        if (node->begin <= end && node->end >= start)
            out[n++] = (bench_range){node->begin, node->end,
                                     (uint32_t)(node - s->nodes)};
    }
    return n;
}
