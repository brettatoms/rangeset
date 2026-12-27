/* Unit tests. Each test runs in turn and reports every failed check. */
#include "heap.h"

static int failures;

#define CHECK(cond)                                                       \
    do {                                                                  \
        if (!(cond)) {                                                    \
            printf("  %s:%d: failed: %s\n", __FILE__, __LINE__, #cond);   \
            failures++;                                                   \
        }                                                                 \
    } while (0)

static rangeset *new_set(void) {
    rangeset *rs = rangeset_new(NULL);
    REQUIRE(rs != NULL);
    return rs;
}

static int is(const rangeset *rs, rangeset_id id, size_t start, size_t end) {
    rangeset_range r;
    return rangeset_get(rs, id, &r) && r.id == id && r.start == start &&
           r.end == end;
}

static void ranges_are_stored(void) {
    rangeset *rs = new_set();
    CHECK(rangeset_count(rs) == 0);
    rangeset_id a = rangeset_add(rs, 5, 9, RANGESET_END_MOVES, 42);
    rangeset_range r;
    CHECK(a != 0 && rangeset_count(rs) == 1);
    CHECK(rangeset_get(rs, a, &r));
    CHECK(r.start == 5 && r.end == 9 && r.data == 42);
    CHECK(r.id == a && r.flags == RANGESET_END_MOVES);
    CHECK(!rangeset_get(rs, 0, &r) && !rangeset_get(rs, a + 1, &r));
    rangeset_free(rs);
    rangeset_free(NULL);
}

static void invalid_ranges_are_refused(void) {
    rangeset *rs = new_set();
    CHECK(rangeset_add(rs, 5, 4, 0, 0) == 0);
    CHECK(rangeset_add(rs, 4, 5, 4, 0) == 0); /* An unknown flag. */
    CHECK(rangeset_count(rs) == 0);
    rangeset_free(rs);
}

static void queries_find_what_touches_the_window(void) {
    rangeset *rs = new_set();
    rangeset_id c = rangeset_add(rs, 30, 40, 0, 0); /* Not in order. */
    rangeset_id a = rangeset_add(rs, 0, 100, 0, 0);
    rangeset_id b = rangeset_add(rs, 10, 20, 0, 0);
    rangeset_range out[3];
    CHECK(rangeset_query(rs, 20, 30, out, 3) == 3);
    CHECK(out[0].id == a && out[1].id == b && out[2].id == c);
    CHECK(rangeset_query(rs, 21, 29, out, 3) == 1 && out[0].id == a);
    CHECK(rangeset_query(rs, 101, SIZE_MAX, out, 3) == 0);
    out[1].id = 77;
    CHECK(rangeset_query(rs, 20, 30, out, 1) == 3); /* Counts them all. */
    CHECK(out[0].id == a && out[1].id == 77);
    CHECK(rangeset_query(rs, 20, 30, NULL, 0) == 3);
    CHECK(rangeset_query(rs, 60, 50, out, 3) == 0); /* Not a window. */
    rangeset_free(rs);
}

static void clearing_removes_every_range(void) {
    rangeset *rs = new_set();
    rangeset_id a = rangeset_add(rs, 1, 2, 0, 0);
    rangeset_range r;
    rangeset_clear(rs);
    CHECK(rangeset_count(rs) == 0 && !rangeset_get(rs, a, &r));
    CHECK(rangeset_query(rs, 0, SIZE_MAX, NULL, 0) == 0);
    rangeset_free(rs);
}

static void removed_ids_stay_invalid(void) {
    rangeset *rs = new_set();
    rangeset_id a = rangeset_add(rs, 1, 2, 0, 0);
    rangeset_id b = rangeset_add(rs, 3, 4, 0, 0);
    CHECK(rangeset_remove(rs, a) && !rangeset_remove(rs, a));
    CHECK(rangeset_count(rs) == 1 && is(rs, b, 3, 4));
    rangeset_clear(rs);
    rangeset_id c = rangeset_add(rs, 5, 6, 0, 0);
    rangeset_range r;
    CHECK(c != a && c != b);
    CHECK(!rangeset_get(rs, b, &r) && !rangeset_remove(rs, b));
    CHECK(!rangeset_move(rs, b, 0, 0) && is(rs, c, 5, 6));
    rangeset_free(rs);
}

static void moving_keeps_everything_else(void) {
    rangeset *rs = new_set();
    rangeset_id a = rangeset_add(rs, 10, 11, RANGESET_START_MOVES, 7);
    rangeset_id b = rangeset_add(rs, 20, 21, 0, 8);
    rangeset_id c = rangeset_add(rs, 30, 31, 0, 9);
    rangeset_range out[3];
    CHECK(rangeset_move(rs, a, 25, 26)); /* Later. */
    CHECK(rangeset_query(rs, 0, 99, out, 3) == 3);
    CHECK(out[0].id == b && out[1].id == a && out[2].id == c);
    CHECK(out[1].start == 25 && out[1].end == 26);
    CHECK(out[1].data == 7 && out[1].flags == RANGESET_START_MOVES);
    CHECK(rangeset_move(rs, c, 0, 50)); /* Earlier. */
    CHECK(rangeset_query(rs, 0, 99, out, 3) == 3);
    CHECK(out[0].id == c && out[1].id == b && out[2].id == a);
    CHECK(is(rs, c, 0, 50) && out[0].data == 9);
    CHECK(!rangeset_move(rs, a, 5, 4) && is(rs, a, 25, 26));
    rangeset_free(rs);
}

#define MANY 100

/* Fail each allocation in turn while a set grows. */
static void failed_allocations_change_nothing(void) {
    size_t failed = 1;
    for (size_t n = 1; failed > 0; n++) {
        test_heap heap = {0, 0, 0, 0, 0};
        rangeset_allocator a = heap_allocator(&heap);
        heap.fail_in = n;
        rangeset *rs = rangeset_new(&a);
        if (rs == NULL) rs = rangeset_new(&a);
        REQUIRE(rs != NULL);
        rangeset_id ids[MANY];
        for (size_t i = 0; i < MANY; i++) {
            size_t start = MANY - i; /* Each range goes before the others. */
            ids[i] = rangeset_add(rs, start, start + 5, 0, i);
            if (ids[i] == 0) {
                CHECK(rangeset_count(rs) == i);
                for (size_t j = 0; j < i; j++)
                    CHECK(is(rs, ids[j], MANY - j, MANY - j + 5));
                ids[i] = rangeset_add(rs, start, start + 5, 0, i);
            }
            CHECK(ids[i] != 0);
        }
        for (size_t i = 0; i < MANY; i++)
            CHECK(is(rs, ids[i], MANY - i, MANY - i + 5));
        rangeset_free(rs);
        REQUIRE(heap.live_blocks == 0 && heap.live_bytes == 0);
        failed = heap.failures;
        CHECK(n > 1 || failed == 1);
    }
}

#define RUN(test)                                    \
    do {                                             \
        int before = failures;                       \
        test();                                      \
        printf("%s %s\n", failures == before ? "ok  " : "FAIL", #test); \
        fflush(stdout);                              \
    } while (0)

int main(void) {
    RUN(ranges_are_stored);
    RUN(invalid_ranges_are_refused);
    RUN(queries_find_what_touches_the_window);
    RUN(clearing_removes_every_range);
    RUN(removed_ids_stay_invalid);
    RUN(moving_keeps_everything_else);
    RUN(failed_allocations_change_nothing);
    if (failures > 0) printf("%d checks failed\n", failures);
    return failures > 0;
}
