/* The interval tree that Emacs uses for overlays. Like Emacs, this allocates each
 * node separately. Emacs frees them later, when it collects garbage. */
#include "itree.h"

#include "../adapter.h"

const int adapter_uses_lines = 0;

typedef struct {
    struct itree_tree *tree;
    struct itree_node **nodes; /* From the benchmark's IDs, or NULL. */
    uint32_t max_ids;
} set;

void *adapter_new(uint32_t max_ids) {
    set *s = malloc(sizeof *s);
    s->tree = itree_create();
    s->nodes = calloc(max_ids, sizeof *s->nodes);
    s->max_ids = max_ids;
    return s;
}

void adapter_clear(void *p) {
    set *s = p;
    itree_clear(s->tree);
    for (uint32_t i = 0; i < s->max_ids; i++) {
        free(s->nodes[i]);
        s->nodes[i] = NULL;
    }
}

void adapter_free(void *p) {
    set *s = p;
    adapter_clear(s);
    itree_destroy(s->tree);
    free(s->nodes);
    free(s);
}

void adapter_add(void *p, uint32_t id, int64_t start, int64_t end,
                 unsigned flags) {
    set *s = p;
    struct itree_node *node = malloc(sizeof *node);
    itree_node_init(node, flags & BENCH_START_MOVES, flags & BENCH_END_MOVES,
                    (void *)(uintptr_t)id);
    itree_insert(s->tree, node, start, end);
    s->nodes[id] = node;
}

void adapter_remove(void *p, uint32_t id) {
    set *s = p;
    itree_remove(s->tree, s->nodes[id]);
    free(s->nodes[id]);
    s->nodes[id] = NULL;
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
                                     (uint32_t)(uintptr_t)node->data};
    }
    return n;
}
