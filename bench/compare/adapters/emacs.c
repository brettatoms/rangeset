/* The interval tree that Emacs uses for overlays. Like Emacs, this allocates each
 * node separately. Emacs frees them when it collects garbage, so this frees them
 * at the end, outside of the timed part. */
#include "itree.h"

#include "../adapter.h"

const int adapter_uses_lines = 0;

typedef struct entry {
    struct itree_node node;
    struct entry *next; /* In a list of everything to free. */
} entry;

typedef struct {
    struct itree_tree *tree;
    entry **entries; /* From the benchmark's IDs. */
    entry *all;
} set;

void *adapter_new(uint32_t max_ids) {
    set *s = malloc(sizeof *s);
    s->tree = itree_create();
    s->entries = malloc(max_ids * sizeof *s->entries);
    s->all = NULL;
    return s;
}

void adapter_free(void *p) {
    set *s = p;
    itree_clear(s->tree);
    itree_destroy(s->tree);
    while (s->all != NULL) {
        entry *next = s->all->next;
        free(s->all);
        s->all = next;
    }
    free(s->entries);
    free(s);
}

void adapter_add(void *p, uint32_t id, int64_t start, int64_t end,
                 unsigned flags) {
    set *s = p;
    entry *e = malloc(sizeof *e);
    itree_node_init(&e->node, flags & BENCH_START_MOVES, flags & BENCH_END_MOVES,
                    (void *)(uintptr_t)id);
    itree_insert(s->tree, &e->node, start, end);
    e->next = s->all;
    s->all = e;
    s->entries[id] = e;
}

void adapter_remove(void *p, uint32_t id) {
    set *s = p;
    itree_remove(s->tree, &s->entries[id]->node);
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
                                     (uint32_t)(uintptr_t)node->data};
    }
    return n;
}
