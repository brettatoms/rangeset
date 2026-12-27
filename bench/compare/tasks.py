"""Write the benchmark tasks as trace files: tasks.py OUTPUT_DIRECTORY

Each record is five little-endian int64 values, an operation and its arguments:
  0 add     ID, start, end, flags
  1 remove  ID
  2 edit    start, old length, new length
  3 query   start, end
  4 clear
  5 start the timer
"""
import array
import os
import random
import sys

TEXT = 2_000_000
WINDOW = 2_000  # 50 lines of 40.
COUNTS = [100, 1_000, 10_000, 100_000]
START_MOVES, END_MOVES = 1, 2


class Trace:
    def __init__(self):
        self.values = array.array("q")

    def record(self, op, a=0, b=0, c=0, d=0):
        self.values.extend((op, a, b, c, d))

    def add(self, i, start, end, flags=0):
        self.record(0, i, start, end, flags)

    def remove(self, i):
        self.record(1, i)

    def edit(self, start, old_n, new_n):
        self.record(2, start, old_n, new_n)

    def query(self, start, end):
        self.record(3, start, end)

    def clear(self):
        self.record(4)

    def start(self):
        self.record(5)

    def query_around(self, pos):
        self.query(max(0, pos - WINDOW // 2), pos + WINDOW // 2)

    def add_ranges(self, n, flags=0):
        for i in range(n):
            start = i * (TEXT // n) + 2
            self.add(i, start, start + 8, flags)


def between(pos):
    """A nearby position that isn't in or next to a range from add_ranges."""
    return pos - pos % 20 + 14


def type_at(t, pos):
    for k in range(100):
        t.edit(pos + k, 0, 1)
        t.query_around(pos + k)


def type_and_redraw(t, n):
    t.add_ranges(n)
    t.start()
    type_at(t, between(TEXT // 2))


def type_at_start(t, n):
    t.add_ranges(n)
    t.start()
    for k in range(100):
        t.edit(between(0) + k, 0, 1)
        t.query(0, WINDOW)


def type_at_range_end(t, n):
    t.add_ranges(n, END_MOVES)
    t.start()
    type_at(t, n // 2 * (TEXT // n) + 10)


def edit_between_adjacent(t, n):
    gap = TEXT // n
    for i in range(n):
        t.add(i, i * gap, (i + 1) * gap)
    t.start()
    first = n // 2 if n > 200 else 1
    for k in range(min(100, n - 1)):
        pos = (first + k) * gap + k
        t.edit(pos, 0, 1)
        t.query_around(pos)


def rename(t, n):
    t.add_ranges(n, END_MOVES)
    t.start()
    for k in range(100):
        t.edit(k * n // 100 * (TEXT // n) + 2 + 4 * k, 8, 12)
    t.query_around(TEXT // 2)


def replace_all(t, n):
    t.add_ranges(n)
    t.start()
    for k in range(3240):
        t.edit(between(k * (TEXT // 3240)) + 2 * k, 3, 5)
    t.query_around(TEXT // 2)


def many_cursors(t, n):
    t.add_ranges(n)
    cursors = [between(c * (TEXT // 100)) for c in range(100)]
    for c, pos in enumerate(cursors):
        t.add(n + c, pos, pos, START_MOVES | END_MOVES)
    t.start()
    for typed in range(20):
        for c, pos in enumerate(cursors):
            # Each cursor before this one has typed once more than this one.
            t.edit(pos + typed * (c + 1) + c, 0, 1)
        t.query(0, WINDOW)


def refresh(t, n):
    t.add_ranges(n)
    t.start()
    t.clear()
    t.add_ranges(n)


def refresh_unsorted(t, n):
    t.add_ranges(n)
    t.start()
    t.clear()
    order = list(range(n))
    random.Random(1).shuffle(order)
    for i in order:
        start = i * (TEXT // n) + 2
        t.add(i, start, start + 8)


def add_and_remove(t, n):
    t.add_ranges(n)
    t.start()
    rng = random.Random(1)
    present = list(range(n))
    for k in range(1000):
        which = rng.randrange(n)
        t.remove(present[which])
        present[which] = n + k
        start = rng.randrange(n) * (TEXT // n) + 2
        t.add(n + k, start, start + 8)


def long_ranges(t, n):
    t.add_ranges(n)
    for i in range(n // 10):
        t.add(n + i, i * (TEXT // n) + 6, TEXT - i * (TEXT // n) + 6)
    t.start()
    type_at(t, between(TEXT // 2))


def page_through(t, n):
    t.add_ranges(n)
    t.start()
    for start in range(0, TEXT, WINDOW):
        t.query(start, start + WINDOW)


TASKS = [
    type_and_redraw,
    type_at_start,
    type_at_range_end,
    edit_between_adjacent,
    rename,
    replace_all,
    many_cursors,
    refresh,
    refresh_unsorted,
    add_and_remove,
    long_ranges,
    page_through,
]


def main():
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    for task in TASKS:
        for n in COUNTS:
            t = Trace()
            task(t, n)
            if sys.byteorder == "big":
                t.values.byteswap()
            with open(f"{out}/{task.__name__}-{n}.trace", "wb") as f:
                t.values.tofile(f)


if __name__ == "__main__":
    main()
