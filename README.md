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
- Use one set for each kind of range, and report each edit to every set. Clearing one
  kind is then a single call.
- Ranges with the same start come back in no particular order. If the order matters
  when you draw them, sort them by a priority that you keep in `data`.
- A query also returns ranges that only touch the edge of the window.
- If you delete text and undo it, ranges that were inside the text stay empty. An
  editor can save them before the deletion.
- `rangeset_edit` never fails and never allocates memory.
- There's no locking. Any number of threads can read at the same time, but a change
  needs exclusive access.

## Performance

rangeset keeps ranges in sorted arrays. Every edit, query, and lookup by ID looks at
the ranges one by one. That's simple and compact, and it's fast enough for thousands
of ranges, but a tree is faster when there are more.

The following table compares it with the structures in other editors, with 10,000
ranges. Lower is better:

| Task | rangeset | Neovim | Emacs | Atom | fresh |
|---|---|---|---|---|---|
| `type_and_redraw` | 406 µs | 37 µs | 22 µs | 452 µs | 31 µs |
| `type_at_start` | 354 µs | 36 µs | 19 µs | 374 µs | 33 µs |
| `type_at_range_end` | 436 µs | 36 µs | 23 µs | 437 µs | – |
| `edit_between_adjacent` | 377 µs | 38 µs | 30 µs | – | 36 µs |
| `rename` | 307 µs | 20 µs | 31 µs | 228 µs | – |
| `replace_all` | 8,782 µs | 469 µs | 1,046 µs | 2,263 µs | 111,630 µs |
| `many_cursors` | 5,524 µs | 366 µs | 587 µs | 1,580 µs | 463 µs |
| `refresh` | 116 µs | 1,573 µs | 684 µs | 4,053 µs | 1,485 µs |
| `add_and_remove` | 6,726 µs | 531 µs | 60 µs | 819 µs | 566 µs |
| `long_ranges` | 687 µs | 2,433 µs | 2,799 µs | 43,028 µs | – |
| `page_through` | 1,282 µs | 258 µs | 96 µs | 1,643 µs | 194 µs |

- **Typing** takes about 4 µs for each character, including finding the ranges on the
  screen. The trees in Neovim and Emacs take less than 0.4 µs. A person can't notice
  either one, because a screen that refreshes 120 times a second has 8,300 µs for each
  frame.
- **Many edits at the same time** are the weak spot. 3,240 replacements take about
  8,800 µs, which is longer than one frame.
- **Replacing every range**, as when new diagnostics arrive, is 6 to 35 times faster
  than in the trees. Long ranges that overlap are also faster.
- **Memory** is about 60 bytes for each range, compared with 80 in Emacs and 280 in
  Neovim.

With 1,000 ranges, everything except memory is about 10 times faster.
[bench/compare](bench/compare/README.md) has all the results, explains the dashes, and
shows how to repeat the benchmark.

To choose a structure, consider the following:

- **rangeset** suits editors with up to about 10,000 ranges of each kind, and ones that
  replace all of them often.
- **A tree** suits editors that keep 100,000 ranges or more, or that make thousands of
  edits in one command.

## License

rangeset is available under the [MIT license](LICENSE). The benchmark downloads code
from other projects. For their licenses, see
[bench/compare](bench/compare/README.md).

## Development

To run the tests, the sanitizers, the C++ check, and the static analyzer, run
`make check`. To fuzz for 60 seconds, run `make fuzz`. Fuzzing needs a version of Clang
that includes libFuzzer, which Apple's version doesn't. On Linux, you can also run
`make valgrind`.

The fuzzer and the random test share `test/model.h`, which compares every query with a
plain list after each operation.
