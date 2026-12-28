/* Replays a trace from tasks.py on one implementation.
 *
 *   replay check TRACE   print the ranges that each query finds, and at the end
 *                        every range
 *   replay time TRACE    print the best time for the timed part, in ns
 *   replay memory TRACE  print the bytes for each range before the timed part
 */
#define _DEFAULT_SOURCE
#define _DARWIN_C_SOURCE
#include "adapter.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef __APPLE__
#include <malloc/malloc.h>
/* CLOCK_MONOTONIC counts whole microseconds on macOS. */
#define CLOCK CLOCK_UPTIME_RAW
#else
#include <malloc.h>
#define CLOCK CLOCK_MONOTONIC
#endif

#define MIN_ROUNDS 5
#define MIN_NS 200e6
#define EVERYTHING ((int64_t)1 << 30)

enum { ADD, REMOVE, EDIT, QUERY, CLEAR, START };

typedef struct {
    int64_t op, a, b, c, d;
} record;

static record *trace;    /* With the positions that the adapter needs. */
static record *original; /* With offsets. */
static size_t length, timed_part;
static uint32_t max_ids;
static bench_range *out;
static volatile size_t sink;

static double now_ns(void) {
    struct timespec t;
    clock_gettime(CLOCK, &t);
    return (double)t.tv_sec * 1e9 + (double)t.tv_nsec;
}

static size_t heap_bytes(void) {
#ifdef __APPLE__
    malloc_statistics_t s;
    malloc_zone_statistics(NULL, &s);
    return s.size_in_use;
#else
    struct mallinfo2 s = mallinfo2();
    return s.uordblks + s.hblkhd;
#endif
}

static void load(const char *path) {
    FILE *f = fopen(path, "rb");
    if (f == NULL || fseek(f, 0, SEEK_END) != 0) {
        perror(path);
        exit(2);
    }
    length = (size_t)ftell(f) / sizeof(record);
    rewind(f);
    trace = malloc(length * sizeof(record));
    if (trace == NULL || fread(trace, sizeof(record), length, f) != length) exit(2);
    fclose(f);
    for (size_t i = 0; i < length; i++) {
        if (trace[i].op == ADD && trace[i].a >= max_ids)
            max_ids = (uint32_t)trace[i].a + 1;
        if (trace[i].op == START) timed_part = i + 1;
    }
    out = malloc(max_ids * sizeof *out);
    if (out == NULL) exit(2);
}

/* The offset of each line's first character. */
#define LINE 40
#define LINES (2100000 / LINE)
static int64_t lines[LINES];

static void reset_lines(void) {
    for (int64_t i = 0; i < LINES; i++) lines[i] = i * LINE;
}

static int64_t to_position(int64_t offset) {
    int64_t lo = 0, hi = LINES;
    while (hi - lo > 1) {
        int64_t mid = (lo + hi) / 2;
        if (lines[mid] <= offset)
            lo = mid;
        else
            hi = mid;
    }
    return lo << 32 | (offset - lines[lo]);
}

static int64_t to_offset(int64_t position) {
    return lines[position >> 32] + (position & INT32_MAX);
}

static void edit_lines(record r) {
    for (int64_t i = to_position(r.a) >> 32; ++i < LINES;) lines[i] += r.c - r.b;
}

/* Replace offsets with lines and columns, before anything is timed. */
static void convert(void) {
    original = trace;
    if (!adapter_uses_lines) return;
    trace = malloc(length * sizeof(record));
    if (trace == NULL) exit(2);
    reset_lines();
    for (size_t i = 0; i < length; i++) {
        record r = trace[i] = original[i];
        if (r.op == ADD) {
            trace[i].b = to_position(r.b);
            trace[i].c = to_position(r.c);
        } else if (r.op == EDIT) {
            trace[i].a = to_position(r.a);
            edit_lines(r);
        } else if (r.op == QUERY) {
            trace[i].a = to_position(r.a);
            trace[i].b = to_position(r.b);
        }
    }
    reset_lines();
}

static int by_id(const void *a, const void *b) {
    uint32_t x = ((const bench_range *)a)->id, y = ((const bench_range *)b)->id;
    return (x > y) - (x < y);
}

static void print_query(void *set, int64_t start, int64_t end) {
    size_t n = adapter_uses_lines
                   ? adapter_query(set, to_position(start), to_position(end), out)
                   : adapter_query(set, start, end, out);
    if (adapter_uses_lines) {
        for (size_t i = 0; i < n; i++) {
            out[i].start = to_offset(out[i].start);
            out[i].end = to_offset(out[i].end);
        }
    }
    qsort(out, n, sizeof *out, by_id);
    printf("query %" PRId64 " %" PRId64 "\n", start, end);
    for (size_t i = 0; i < n; i++)
        printf("%" PRIu32 " %" PRId64 " %" PRId64 "\n", out[i].id, out[i].start,
               out[i].end);
}

static void replay(void *set, size_t from, size_t to, int print) {
    for (size_t i = from; i < to; i++) {
        record r = trace[i];
        switch (r.op) {
        case ADD: adapter_add(set, (uint32_t)r.a, r.b, r.c, (unsigned)r.d); break;
        case REMOVE: adapter_remove(set, (uint32_t)r.a); break;
        case EDIT:
            adapter_edit(set, r.a, r.b, r.c);
            if (print && adapter_uses_lines) edit_lines(original[i]);
            break;
        case CLEAR: adapter_clear(set); break;
        case QUERY:
            if (print)
                print_query(set, original[i].a, original[i].b);
            else
                sink = adapter_query(set, r.a, r.b, out);
            break;
        }
    }
}

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    load(argv[2]);
    convert();
    if (strcmp(argv[1], "check") == 0) {
        void *set = adapter_new(max_ids);
        replay(set, 0, length, 1);
        print_query(set, 0, EVERYTHING);
        adapter_free(set);
    } else if (strcmp(argv[1], "time") == 0) {
        double best = 1e18, total = 0;
        for (int round = 0; round < MIN_ROUNDS || total < MIN_NS; round++) {
            double begin = now_ns();
            void *set = adapter_new(max_ids);
            replay(set, 0, timed_part, 0);
            double start = now_ns();
            replay(set, timed_part, length, 0);
            double end = now_ns();
            adapter_free(set);
            if (end - start < best) best = end - start;
            total += end - begin;
        }
        printf("%.0f\n", best);
    } else if (strcmp(argv[1], "memory") == 0) {
        size_t before = heap_bytes();
        void *set = adapter_new(max_ids);
        replay(set, 0, timed_part, 0);
        size_t after = heap_bytes();
        printf("%.0f\n", (double)(after - before) /
                             (double)adapter_query(
                                 set, 0, adapter_uses_lines ? INT64_MAX : EVERYTHING,
                                 out));
        adapter_free(set);
    } else {
        return 2;
    }
    return 0;
}
