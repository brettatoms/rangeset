# rangeset

A small library for text editors, written in C11. It keeps ranges of text in the
right place while the text changes. Use it for diagnostics, search matches, folds,
snippets, bookmarks, and extra cursors.

It works with any way of storing text, because it never sees the text. You tell it
what changed, and it moves the ranges.

## Add rangeset to a project

Copy `rangeset.h` and `rangeset.c` into your project and compile them. They need only
the C standard library. To build a static library instead, run `make`. The header
also works from C++.

## Example

The following program moves a problem marker when a variable gets a shorter name:

```c
#include "rangeset.h"
#include <stdio.h>

int main(void) {
    /* The text is "let total = count;", and a tool reports a problem with
     * "count", which is at 12 to 17. */
    rangeset *problems = rangeset_new(NULL);
    if (problems == NULL) return 1;
    rangeset_id id = rangeset_add(problems, 12, 17, 0, 0);
    if (id == 0) return 1;

    /* A person renames "total" to "sum": 5 bytes at 4 become 3 bytes. */
    rangeset_edit(problems, 4, 5, 3);

    /* Find the problems in the first 80 bytes, for example to draw them. */
    rangeset_range found[16];
    size_t n = rangeset_query(problems, 0, 80, found, 16);
    for (size_t i = 0; i < n && i < 16; i++)
        printf("%zu to %zu\n", found[i].start, found[i].end); /* 10 to 15 */

    rangeset_free(problems);
    return 0;
}
```

The header file documents every function.

## What happens at the edges of an edit

An edit replaces the text from `start` to `start + old_n` with `new_n` units. Each end
of a range follows the first rule that matches its position:

| Position | Result |
|---|---|
| At `start`, when `old_n` is 0 | Stays, or moves to `start + new_n` if its flag is set |
| At or before `start` | Stays |
| At or after `start + old_n` | Shifts by `new_n - old_n` |
| Inside the replaced text | Moves to `start`, or to `start + new_n` if its flag is set |

The flags are `RANGESET_START_MOVES` and `RANGESET_END_MOVES`. They let you choose what
happens when a person types at the edge of a range:

| Flags | Text typed at the start | Text typed at the end | Example |
|---|---|---|---|
| None | Goes inside | Stays outside | |
| `RANGESET_START_MOVES` | Stays outside | Stays outside | A diagnostic |
| `RANGESET_END_MOVES` | Goes inside | Goes inside | A field in a snippet |
| Both | Stays outside | Goes inside | |

A range that exactly covers the replaced text covers the new text afterward. That
isn't always true if you report a deletion and then an insertion, so report a
replacement as one edit.

## Behavior to know about

- Positions can count bytes, characters, or anything else. Always count the same
  thing.
- An anchor, such as a bookmark or a cursor, is a range with the same start and end.
  To keep it before text that's typed there, pass no flags. To keep it after that
  text, pass both.
- A position that would be more than `SIZE_MAX` becomes `SIZE_MAX`. You can use
  `SIZE_MAX` for a range that goes to the end of the text, but if you delete text before
  it, that end moves back too.
- No argument can break a set. An ID that isn't in the set, or not any more, is refused.
- Use one set for each kind of range, and report each edit to every set. Clearing one
  kind is then a single call.
- Ranges with the same start come back in no particular order. If the order matters
  when you draw them, sort them by a priority that you keep in `data`.
- A query also returns ranges that only touch the edge of the window.
- If you delete text and undo it, ranges that were inside the text stay empty. An
  editor can save them before the deletion.
- `rangeset_edit` never fails and never allocates memory. `rangeset_move` works even if
  memory runs out.
- There's no locking. Any number of threads can read at the same time, but a change
  needs exclusive access.

## Performance

rangeset keeps ranges in blocks of up to 32, in order. An edit changes one number for
all the later ranges, and updates only the blocks that it touches.

The following table compares it with the structures in other editors, with 10,000
ranges. Lower is better:

| Task | rangeset | Neovim | Emacs | Atom | fresh |
|---|---|---|---|---|---|
| `type_and_redraw` | 11 µs | 29 µs | 24 µs | 419 µs | 32 µs |
| `type_at_start` | 9.6 µs | 28 µs | 19 µs | 373 µs | 32 µs |
| `type_at_range_end` | 8.4 µs | 30 µs | 25 µs | 437 µs | – |
| `edit_between_adjacent` | 13 µs | 31 µs | 32 µs | – | 36 µs |
| `rename` | 8.0 µs | 14 µs | 33 µs | 216 µs | – |
| `replace_all` | 230 µs | 274 µs | 1,034 µs | 2,328 µs | 109,596 µs |
| `many_cursors` | 142 µs | 251 µs | 597 µs | 1,599 µs | 467 µs |
| `refresh` | 285 µs | 1,604 µs | 802 µs | 4,096 µs | 1,540 µs |
| `refresh_unsorted` | 783 µs | 3,094 µs | 730 µs | 6,645 µs | 1,726 µs |
| `add_and_remove` | 163 µs | 509 µs | 71 µs | 783 µs | 562 µs |
| `long_ranges` | 428 µs | 2,445 µs | 2,923 µs | 42,834 µs | – |
| `page_through` | 49 µs | 238 µs | 96 µs | 1,558 µs | 191 µs |

These are times for a whole task, such as typing 100 characters and finding the ranges
on the screen after each one. [bench/compare](bench/compare/README.md) explains the
tasks and the dashes, has the results for 100 to 100,000 ranges, and shows how to repeat
the benchmark. In all of them together:

- **rangeset is the fastest** of the C, C++, and Rust projects in 39 of 48 results.
- **Adding and removing single ranges in random order** is the weak spot. Emacs's tree
  is about 2 times faster, and 10 times faster with 100,000 ranges. There, rangeset
  takes about 1.2 µs to remove a range and add another one.
- **Memory** is 60 to 89 bytes for each range, which is the least of these projects.

A set with a single range uses 1.5 KB, and one with 33 ranges uses 4 KB.

### Choose build flags

`-O2` is a good default everywhere. On x86-64, other flags can help or hurt, depending
on the compiler:

| Compiler | Flags | Effect compared with `-O2` |
|---|---|---|
| Clang | `-O2 -march=x86-64-v3` | Edits take 30% to 52% less time |
| Clang | `-O2 -march=x86-64-v2` | Edits take 12% to 30% less time |
| Clang | `-O3` | No consistent difference |
| GCC | `-O2 -march=x86-64-v3` | No difference |
| GCC | `-O2 -march=x86-64-v2` | Most edits are slower, by up to 81% |
| GCC | `-O3` | Adding and removing ranges takes 8% to 21% less time, but `many_cursors` takes 23% to 28% more |

- **If every machine that runs your program has AVX2,** use Clang with
  `-O2 -march=x86-64-v3`. The program doesn't run on processors without AVX2.
- **If you use GCC,** don't add `-march=x86-64-v2`.
- **On an Apple M3,** `-O3` makes no difference with Apple's Clang.

These results are for 1,000 and 10,000 ranges, on GitHub's machines. The `-march` results
at `-O2` come from an AMD EPYC 9V74 and an Intel Xeon 6975P-C, and the `-O3` results come
from the Intel one only. Other processors and compiler versions can differ. To measure
your own, use [`flags.py`](bench/compare/README.md).

## Design tradeoffs

rangeset aims to be the fastest in its class and to work everywhere. It doesn't fully meet
these goals in the following cases:

- **Adding and removing single ranges in random order is slower than in Emacs's tree,** by 2
  to 10 times. Ranges are in sorted blocks, so a change moves the other ranges in its block.
  In return, ranges that are used together are next to each other in memory, which makes
  edits and queries fast. If you replace all the ranges of one kind, clear the set and add
  them in order.
- **There's no SIMD code.** The loops are simple enough for compilers to use SIMD on their
  own, and the effect depends on the [build flags](#choose-build-flags). Handwritten SIMD
  hasn't been tried.
- **Small sets use more memory for each range,** because a block has room for 32. A set with a
  single range uses 1.5 KB.
- **Windows is untested.** The code compiles for Windows with Zig's C compiler, but the tests
  haven't run there. Microsoft's compiler hasn't been tried.

## License

rangeset is available under the [MIT license](LICENSE). The benchmark downloads code
from other projects. For their licenses, see
[bench/compare](bench/compare/README.md).

## Development

To run the tests, the sanitizers, the C++ check, and the static analyzer, run
`make check`. To fuzz for 60 seconds, run `make fuzz`. Fuzzing needs a version of Clang
that includes libFuzzer, which Apple's version doesn't. On Linux, you can also run
`make valgrind`.

The tests run twice with sanitizers: with normal blocks, and with blocks of 4 ranges,
which split and merge all the time. After each step of the random test, a function
verifies the whole structure.

The fuzzer and the random test share `test/model.h`, which compares every query with a
plain list after each operation.
