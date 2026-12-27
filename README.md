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
- Add ranges in order of their start when you can. Adding one before others is slower.
- Every position has to fit in a `size_t`, before and after each edit. Don't use
  `SIZE_MAX` to mean the end of the text.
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
the ranges one by one. That's simple and compact, and with 100 ranges it's faster than
the trees in most tasks. With 1,000 or more, the trees are faster in most tasks.

The following table compares it with the structures in other editors, with 10,000
ranges. Lower is better:

| Task | rangeset | Neovim | Emacs | Atom | fresh |
|---|---|---|---|---|---|
| `type_and_redraw` | 436 µs | 36 µs | 22 µs | 431 µs | 31 µs |
| `type_at_start` | 357 µs | 36 µs | 18 µs | 383 µs | 33 µs |
| `type_at_range_end` | 436 µs | 37 µs | 23 µs | 436 µs | – |
| `edit_between_adjacent` | 376 µs | 38 µs | 30 µs | – | 37 µs |
| `rename` | 294 µs | 19 µs | 31 µs | 217 µs | – |
| `replace_all` | 8,795 µs | 464 µs | 983 µs | 2,256 µs | 113,498 µs |
| `many_cursors` | 5,532 µs | 368 µs | 556 µs | 1,593 µs | 460 µs |
| `refresh` | 116 µs | 1,576 µs | 681 µs | 4,105 µs | 1,556 µs |
| `refresh_unsorted` | 12,420 µs | 3,308 µs | 543 µs | 6,835 µs | 1,767 µs |
| `add_and_remove` | 6,832 µs | 561 µs | 65 µs | 871 µs | 581 µs |
| `long_ranges` | 687 µs | 2,431 µs | 2,817 µs | 43,034 µs | – |
| `page_through` | 1,280 µs | 241 µs | 92 µs | 1,653 µs | 192 µs |

- **Typing** takes about 4 µs for each character, including finding the ranges on the
  screen. The trees in Neovim and Emacs take less than 0.4 µs. A person can't notice
  either one, because a screen that refreshes 120 times a second has 8,300 µs for each
  frame.
- **Many edits at the same time** are the weak spot. 3,240 replacements take about
  8,800 µs, which is longer than one frame.
- **Replacing every range**, as when new diagnostics arrive, is 6 to 35 times faster
  than in the trees if you add the ranges in order. In random order, it's 2 to 23 times
  slower than in the trees, so sort a long list by start before you add it.
- **Long ranges** that overlap are at least 3 times faster than in the trees.
- **Memory** is about 60 bytes for each range, compared with 80 in Emacs and 280 in
  Neovim.

With 1,000 ranges, rangeset is 8 times faster or more in every task.
[bench/compare](bench/compare/README.md) has all the results, explains the dashes, and
shows how to repeat the benchmark.

To choose a structure, consider the following:

- **rangeset** suits editors with up to about 10,000 ranges of each kind, and ones that
  often replace all of them with a sorted list.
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
