/* Unit tests. Each test runs in turn and reports every failed check.
 *
 * Usage: test [RUNS]. RUNS sets the length of the random test, for slow tools
 * such as Valgrind.
 */
#include "model.h"

static int failures;
static long random_runs = 300;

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

static void unknown_ids_are_refused(void) {
    rangeset *rs = new_set();
    rangeset_id removed = rangeset_add(rs, 1, 2, 0, 0);
    rangeset_add(rs, 3, 4, 0, 0);
    rangeset_add(rs, 5, 6, 0, 0);
    rangeset_remove(rs, removed);
    size_t found = 0;
    rangeset_range r;
    for (uint64_t high = 0; high < 10; high++)
        for (uint64_t low = 0; low < 10; low++)
            found += rangeset_get(rs, high << 32 | low, &r);
    CHECK(found == 2);
    CHECK(!rangeset_get(rs, UINT64_MAX, &r) && !rangeset_remove(rs, UINT64_MAX));
    rangeset_free(rs);
}

static int compare_ids(const void *a, const void *b) {
    rangeset_id x = *(const rangeset_id *)a, y = *(const rangeset_id *)b;
    return (x > y) - (x < y);
}

static void ids_are_never_repeated(void) {
    rangeset *rs = new_set();
    static rangeset_id ids[1000];
    for (size_t i = 0; i < 1000; i++) {
        if (i % 100 == 99) rangeset_clear(rs);
        ids[i] = rangeset_add(rs, i, i, 0, 0);
        CHECK(ids[i] != 0);
        if (i % 3 != 0) CHECK(rangeset_remove(rs, ids[i]));
    }
    qsort(ids, 1000, sizeof ids[0], compare_ids);
    for (size_t i = 1; i < 1000; i++) CHECK(ids[i - 1] != ids[i]);
    rangeset_free(rs);
}

static void moving_works_without_memory(void) {
    test_heap heap = {.calls = 0};
    rangeset_allocator a = heap_allocator(&heap);
    rangeset *rs = rangeset_new(&a);
    REQUIRE(rs != NULL);
    static rangeset_id ids[1000];
    for (size_t i = 0; i < 1000; i++)
        CHECK((ids[i] = rangeset_add(rs, i * 10, i * 10 + 5, 0, i)) != 0);
    heap.fail_all = true;
    for (size_t round = 1; round < 3; round++) {
        for (size_t i = 0; i < 1000; i++) {
            size_t to = i * 7919 * round % 10007;
            CHECK(rangeset_move(rs, ids[i], to, to + round));
        }
        for (size_t i = 0; i < 1000; i++) {
            size_t to = i * 7919 * round % 10007;
            CHECK(is(rs, ids[i], to, to + round));
        }
    }
    CHECK(heap.failures > 0);
    rangeset_check(rs);
    rangeset_free(rs);
    REQUIRE(heap.live_blocks == 0);
}

static void a_smaller_set_reuses_its_memory(void) {
    test_heap heap = {.calls = 0};
    rangeset_allocator a = heap_allocator(&heap);
    rangeset *rs = rangeset_new(&a);
    REQUIRE(rs != NULL);
    static rangeset_id ids[10000];
    for (size_t i = 0; i < 10000; i++) ids[i] = rangeset_add(rs, i, i, 0, 0);
    size_t bytes = heap.live_bytes;
    for (size_t i = 0; i < 10000; i++)
        if (i % 100 != 0) CHECK(rangeset_remove(rs, ids[i]));
    rangeset_check(rs);
    for (size_t i = 0; i < 5000; i++)
        CHECK(rangeset_add(rs, i * 7919 % 10007, 20000, 0, 0) != 0);
    CHECK(rangeset_count(rs) == 5100 && heap.live_bytes == bytes);
    rangeset_check(rs);
    rangeset_free(rs);
}

/* Each of these has to leave blocks that are full enough. */
static void any_order_of_adding_is_compact(void) {
    for (size_t order = 0; order < 4; order++) {
        for (size_t in_order = 0; in_order <= 65; in_order++) {
            rangeset *rs = new_set();
            for (size_t i = 0; i < in_order; i++) rangeset_add(rs, i, i, 0, 0);
            for (size_t i = 0; i < 300; i++) {
                size_t inner = i % 2 == 0 ? i : 1000 - i;
                size_t starts[] = {1000 - i, 1000 + i, inner, 500};
                CHECK(rangeset_add(rs, starts[order], 2000, 0, 0) != 0);
            }
            rangeset_check(rs);
            rangeset_free(rs);
        }
    }
}

/* Some editors use SIZE_MAX for a range that goes to the end of the text. */
static void ranges_to_the_end_stay_there(void) {
    rangeset *rs = new_set();
    static rangeset_id ids[1000];
    for (size_t i = 0; i < 1000; i++)
        ids[i] = rangeset_add(rs, i * 10, i % 100 == 0 ? SIZE_MAX : i * 10 + 5, 0, 0);
    for (size_t k = 0; k < 100; k++) rangeset_edit(rs, 5005, 0, 2);
    rangeset_check(rs);
    for (size_t i = 0; i < 1000; i++) {
        size_t shift = i > 500 ? 200 : 0;
        size_t end = i % 100 == 0 ? SIZE_MAX : i * 10 + 5 + shift;
        CHECK(is(rs, ids[i], i * 10 + shift, end));
    }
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

#define S RANGESET_START_MOVES
#define E RANGESET_END_MOVES
static const struct {
    size_t start, end;
    unsigned flags;
    size_t pos, old_n, new_n;
    size_t want_start, want_end;
} rules[] = {
    /* Insert 3 units at 5. */
    {5, 5, 0, 5, 0, 3, 5, 5},         {5, 5, S | E, 5, 0, 3, 8, 8},
    {5, 5, E, 5, 0, 3, 5, 8},         {5, 5, S, 5, 0, 3, 8, 8},
    {5, 9, 0, 5, 0, 3, 5, 12},        {5, 9, S, 5, 0, 3, 8, 12},
    {2, 5, 0, 5, 0, 3, 2, 5},         {2, 5, E, 5, 0, 3, 2, 8},
    {2, 4, S | E, 5, 0, 3, 2, 4},     {6, 9, 0, 5, 0, 3, 9, 12},
    /* Replace 10 to 16 with 4 units. */
    {10, 16, 0, 10, 6, 4, 10, 14},    {10, 16, S, 10, 6, 4, 10, 14},
    {10, 16, E, 10, 6, 4, 10, 14},    {10, 16, S | E, 10, 6, 4, 10, 14},
    {10, 10, S | E, 10, 6, 4, 10, 10}, {16, 16, 0, 10, 6, 4, 14, 14},
    {12, 13, 0, 10, 6, 4, 10, 10},    {12, 13, S | E, 10, 6, 4, 14, 14},
    {12, 13, S, 10, 6, 4, 14, 14},    {12, 13, E, 10, 6, 4, 10, 14},
    {12, 20, 0, 10, 6, 4, 10, 18},    {12, 20, S, 10, 6, 4, 14, 18},
    {4, 12, 0, 10, 6, 4, 4, 10},      {4, 12, E, 10, 6, 4, 4, 14},
    /* Delete 10 to 16. */
    {12, 20, S | E, 10, 6, 0, 10, 14}, {17, 18, 0, 10, 6, 0, 11, 12},
    /* Change nothing. */
    {5, 5, S | E, 5, 0, 0, 5, 5},
    /* Delete to the end, however far that is. */
    {20, 30, 0, 10, SIZE_MAX - 10, 0, 10, 10},
    {20, 30, 0, 10, SIZE_MAX, 0, 10, 10},
    {20, SIZE_MAX, 0, 10, SIZE_MAX, 5, 10, 10},
    {SIZE_MAX, SIZE_MAX, S | E, 10, SIZE_MAX, 5, 15, 15},
    {20, SIZE_MAX, 0, 10, SIZE_MAX - 9, 5, 10, 10},
    /* Here, SIZE_MAX is just after the replaced text. */
    {20, SIZE_MAX, 0, 10, SIZE_MAX - 10, 5, 10, 15},
    /* Positions stop at SIZE_MAX. */
    {5, SIZE_MAX, 0, 0, 0, 3, 8, SIZE_MAX},
    {SIZE_MAX - 1, SIZE_MAX, 0, 0, 0, 3, SIZE_MAX, SIZE_MAX},
    {5, 5, S | E, 5, 0, SIZE_MAX, SIZE_MAX, SIZE_MAX},
    {20, 30, 0, 10, 5, SIZE_MAX, SIZE_MAX, SIZE_MAX},
    {3, 30, 0, 10, 5, SIZE_MAX, 3, SIZE_MAX},
    /* Nothing is after SIZE_MAX. */
    {5, 9, 0, SIZE_MAX, 1, 3, 5, 9},
    {5, SIZE_MAX, S | E, SIZE_MAX, 0, 3, 5, SIZE_MAX},
};

static void every_edit_rule_holds(void) {
    for (size_t i = 0; i < sizeof rules / sizeof rules[0]; i++) {
        rangeset *rs = new_set();
        rangeset_id id =
            rangeset_add(rs, rules[i].start, rules[i].end, rules[i].flags, 0);
        rangeset_edit(rs, rules[i].pos, rules[i].old_n, rules[i].new_n);
        if (!is(rs, id, rules[i].want_start, rules[i].want_end))
            printf("  in rules[%zu]:\n", i);
        CHECK(is(rs, id, rules[i].want_start, rules[i].want_end));
        rangeset_free(rs);
    }
}

/* A range that moves can pass one that stays. The set has to notice. */
static void ties_stay_in_order(void) {
    for (int stay_first = 0; stay_first < 2; stay_first++) {
        rangeset *rs = new_set();
        rangeset_id stay = 0, move = 0;
        if (stay_first) stay = rangeset_add(rs, 5, 5, 0, 0);
        move = rangeset_add(rs, 5, 5, S | E, 0);
        if (!stay_first) stay = rangeset_add(rs, 5, 5, 0, 0);
        rangeset_edit(rs, 5, 0, 3);
        rangeset_edit(rs, 6, 0, 2);
        CHECK(is(rs, stay, 5, 5) && is(rs, move, 10, 10));
        rangeset_range out[2];
        CHECK(rangeset_query(rs, 0, 99, out, 2) == 2 && out[0].id == stay);
        rangeset_free(rs);
    }
}

#define MANY 100

/* Fail each allocation in turn while a set grows. */
static void failed_allocations_change_nothing(void) {
    size_t failed = 1;
    for (size_t n = 1; failed > 0; n++) {
        test_heap heap = {.calls = 0};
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

static void random_operations_match_the_model(void) {
    uint64_t x = 0x9E3779B97F4A7C15u;
    static uint8_t data[4096];
    for (long run = 0; run < random_runs; run++) {
        for (size_t i = 0; i < sizeof data; i++) {
            x ^= x << 13;
            x ^= x >> 7;
            x ^= x << 17;
            data[i] = (uint8_t)(x >> 32);
        }
        model_run(data, sizeof data);
    }
}

#define RUN(test)                                    \
    do {                                             \
        int before = failures;                       \
        test();                                      \
        printf("%s %s\n", failures == before ? "ok  " : "FAIL", #test); \
        fflush(stdout);                              \
    } while (0)

int main(int argc, char **argv) {
    if (argc > 1) random_runs = strtol(argv[1], NULL, 10);
    RUN(ranges_are_stored);
    RUN(invalid_ranges_are_refused);
    RUN(queries_find_what_touches_the_window);
    RUN(clearing_removes_every_range);
    RUN(removed_ids_stay_invalid);
    RUN(unknown_ids_are_refused);
    RUN(ids_are_never_repeated);
    RUN(moving_keeps_everything_else);
    RUN(moving_works_without_memory);
    RUN(a_smaller_set_reuses_its_memory);
    RUN(any_order_of_adding_is_compact);
    RUN(ranges_to_the_end_stay_there);
    RUN(every_edit_rule_holds);
    RUN(ties_stay_in_order);
    RUN(failed_allocations_change_nothing);
    RUN(random_operations_match_the_model);
    if (failures > 0) printf("%d checks failed\n", failures);
    return failures > 0;
}
