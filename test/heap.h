/* heap.h - a check that always runs, and an allocator for tests. */
#ifndef RANGESET_TEST_HEAP_H
#define RANGESET_TEST_HEAP_H

#include "../rangeset.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define REQUIRE(cond)                                                          \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "%s:%d: failed: %s\n", __FILE__, __LINE__, #cond); \
            abort();                                                           \
        }                                                                      \
    } while (0)

/* An allocator that can fail on request and that checks sizes and leaks. */
typedef struct {
    size_t live_blocks;
    size_t live_bytes;
    size_t calls;
    size_t fail_in; /* Fail the Nth call from now. 0 means never. */
    size_t failures;
    bool fail_all;
} test_heap;

static void *heap_alloc(void *ctx, size_t size) {
    test_heap *h = ctx;
    h->calls++;
    if (h->fail_all || (h->fail_in > 0 && --h->fail_in == 0)) {
        h->failures++;
        return NULL;
    }
    void *p = malloc(size);
    REQUIRE(p != NULL);
    memset(p, 0xAA, size);
    h->live_blocks++;
    h->live_bytes += size;
    return p;
}

static void heap_free(void *ctx, void *p, size_t size) {
    test_heap *h = ctx;
    REQUIRE(p != NULL);
    REQUIRE(h->live_blocks > 0 && h->live_bytes >= size);
    h->live_blocks--;
    h->live_bytes -= size;
    free(p);
}

static rangeset_allocator heap_allocator(test_heap *h) {
    rangeset_allocator a = {heap_alloc, heap_free, h};
    return a;
}

#endif
