# Compare rangeset with the structures in text editors

This benchmark replays the same editing tasks on several structures that keep
ranges in the right place while text changes.

| Name | Structure | Language | License |
|---|---|---|---|
| rangeset | Sorted arrays | C | MIT |
| [Neovim](https://github.com/neovim/neovim) 0.13.0, `marktree.c` | B-tree | C | Apache-2.0 and Vim |
| [Emacs](https://github.com/emacs-mirror/emacs) 31.1, `itree.c` | Red-black tree | C | GPL-3.0-or-later |
| [Atom's superstring](https://github.com/atom/superstring), commit `6732087`, `MarkerIndex` | Randomized tree | C++ | MIT |
| [fresh](https://github.com/sinelaw/fresh) 0.4.0, `marker_tree.rs` | Balanced tree | Rust | GPL-2.0 |
| [VS Code](https://github.com/microsoft/vscode) 1.151.1, `intervalTree.ts` | Red-black tree | TypeScript | MIT |
| [CodeMirror](https://github.com/codemirror/state) 6.6.0, `RangeSet` | Layers of chunks that never change | TypeScript | MIT |

The benchmark downloads this code. The rangeset library doesn't use any of it, and
each project runs in its own program.

## Run the benchmark

You need C and C++ compilers, Rust, Node.js with npm, Python 3, Git, and `curl`.

```sh
./run.sh           # All the timings, about 3 minutes
./run.sh rename    # One task
./run.sh memory    # The memory for each range
./run.sh test      # Check that each project finds the right ranges
```

To get stable results, close other programs first.

## Tasks

The text has 2,000,000 characters. Each range covers 8 characters, and the ranges
are spread evenly.

| Task | What it does |
|---|---|
| `type_and_redraw` | Types 100 characters in the middle of the text. After each one, it finds the ranges on a screen of 50 lines. |
| `type_at_start` | Does the same at the start of the text. |
| `type_at_range_end` | Does the same at the end of a range that grows, such as a field in a snippet. |
| `edit_between_adjacent` | Inserts a character at each of 100 places where one range ends and the next starts, such as colored words. Redraws after each one. With 100 ranges, there are only 99 places. |
| `rename` | Replaces the exact text of 100 ranges, such as the uses of a symbol. |
| `replace_all` | Makes 3,240 replacements between ranges. |
| `many_cursors` | Types 20 characters at each of 100 cursors, which are ranges too. |
| `refresh` | Removes every range and adds them again in order, as when new diagnostics arrive. |
| `refresh_unsorted` | Does the same in random order. |
| `add_and_remove` | Removes a random range and adds one, 1,000 times. |
| `long_ranges` | Does the same as `type_and_redraw`, with 10% more ranges that cover most of the text. |
| `page_through` | Shows every screen of the text. |

## Results

Measured on December 27, 2026, on an Apple M3. Lower is better.

100 ranges:

| Task | rangeset | Neovim | Emacs | Atom | fresh |
|---|---|---|---|---|---|
| `type_and_redraw` | 4.8 µs | 9.8 µs | 11 µs | 59 µs | 8.8 µs |
| `type_at_start` | 4.0 µs | 9.9 µs | 9.2 µs | 42 µs | 8.2 µs |
| `type_at_range_end` | 4.8 µs | 9.7 µs | 13 µs | 64 µs | – |
| `edit_between_adjacent` | 5.2 µs | 12 µs | 16 µs | – | 12 µs |
| `rename` | 3.2 µs | 6.9 µs | 20 µs | 28 µs | – |
| `replace_all` | 98 µs | 200 µs | 522 µs | 869 µs | 1,326 µs |
| `many_cursors` | 97 µs | 150 µs | 358 µs | 795 µs | 173 µs |
| `refresh` | 0.5 µs | 9.5 µs | 2.7 µs | 30 µs | 8.7 µs |
| `refresh_unsorted` | 3.0 µs | 15 µs | 1.5 µs | 37 µs | 7.8 µs |
| `add_and_remove` | 91 µs | 267 µs | 23 µs | 356 µs | 245 µs |
| `long_ranges` | 6.4 µs | 27 µs | 42 µs | 208 µs | – |
| `page_through` | 23 µs | 33 µs | 19 µs | 168 µs | 20 µs |

1,000 ranges:

| Task | rangeset | Neovim | Emacs | Atom | fresh |
|---|---|---|---|---|---|
| `type_and_redraw` | 43 µs | 15 µs | 14 µs | 125 µs | 11 µs |
| `type_at_start` | 33 µs | 15 µs | 12 µs | 97 µs | 11 µs |
| `type_at_range_end` | 43 µs | 15 µs | 15 µs | 130 µs | – |
| `edit_between_adjacent` | 40 µs | 17 µs | 19 µs | – | 16 µs |
| `rename` | 29 µs | 13 µs | 23 µs | 58 µs | – |
| `replace_all` | 855 µs | 339 µs | 753 µs | 1,496 µs | 11,012 µs |
| `many_cursors` | 580 µs | 223 µs | 452 µs | 1,046 µs | 264 µs |
| `refresh` | 7.0 µs | 122 µs | 48 µs | 360 µs | 120 µs |
| `refresh_unsorted` | 116 µs | 202 µs | 21 µs | 530 µs | 120 µs |
| `add_and_remove` | 538 µs | 378 µs | 29 µs | 553 µs | 344 µs |
| `long_ranges` | 56 µs | 204 µs | 287 µs | 2,174 µs | – |
| `page_through` | 143 µs | 76 µs | 27 µs | 385 µs | 44 µs |

10,000 ranges:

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

100,000 ranges:

| Task | rangeset | Neovim | Emacs | Atom | fresh |
|---|---|---|---|---|---|
| `type_and_redraw` | 4,481 µs | 253 µs | 82 µs | 3,344 µs | 119 µs |
| `type_at_start` | 3,619 µs | 258 µs | 80 µs | 3,236 µs | 122 µs |
| `type_at_range_end` | 4,439 µs | 250 µs | 82 µs | 3,331 µs | – |
| `edit_between_adjacent` | 4,201 µs | 237 µs | 89 µs | – | 130 µs |
| `rename` | 3,161 µs | 40 µs | 52 µs | 1,739 µs | – |
| `replace_all` | 92,684 µs | 945 µs | 1,664 µs | 5,433 µs | 1,121,329 µs |
| `many_cursors` | 57,463 µs | 543 µs | 793 µs | 3,590 µs | 986 µs |
| `refresh` | 1,671 µs | 19,514 µs | 12,179 µs | 42,596 µs | 26,888 µs |
| `refresh_unsorted` | 1,376,067 µs | 45,033 µs | 10,004 µs | 103,061 µs | 24,083 µs |
| `add_and_remove` | 68,327 µs | 1,486 µs | 128 µs | 2,141 µs | 943 µs |
| `long_ranges` | 6,698 µs | 26,547 µs | 27,638 µs | 1,799,568 µs | – |
| `page_through` | 13,361 µs | 2,275 µs | 595 µs | 15,397 µs | 993 µs |

The TypeScript projects run in Node.js 26.15.1. Because the language is different,
compare them with each other, not with the projects in the preceding tables.

100 ranges:

| Task | VS Code | CodeMirror |
|---|---|---|
| `type_and_redraw` | 22 µs | 174 µs |
| `type_at_start` | 16 µs | 226 µs |
| `type_at_range_end` | 32 µs | 177 µs |
| `edit_between_adjacent` | 72 µs | 176 µs |
| `rename` | 34 µs | 178 µs |
| `replace_all` | 590 µs | 6,079 µs |
| `many_cursors` | 623 µs | 7,923 µs |
| `refresh` | 9.6 µs | 3.8 µs |
| `refresh_unsorted` | 4.8 µs | 7.5 µs |
| `add_and_remove` | 102 µs | 36 µs |
| `long_ranges` | 135 µs | 267 µs |
| `page_through` | 87 µs | 29 µs |

1,000 ranges:

| Task | VS Code | CodeMirror |
|---|---|---|
| `type_and_redraw` | 36 µs | 564 µs |
| `type_at_start` | 23 µs | 566 µs |
| `type_at_range_end` | 43 µs | 566 µs |
| `edit_between_adjacent` | 102 µs | 522 µs |
| `rename` | 34 µs | 439 µs |
| `replace_all` | 922 µs | 15,352 µs |
| `many_cursors` | 795 µs | 10,692 µs |
| `refresh` | 142 µs | 39 µs |
| `refresh_unsorted` | 66 µs | 121 µs |
| `add_and_remove` | 107 µs | 111 µs |
| `long_ranges` | 1,294 µs | 1,598 µs |
| `page_through` | 158 µs | 51 µs |

10,000 ranges:

| Task | VS Code | CodeMirror |
|---|---|---|
| `type_and_redraw` | 59 µs | 648 µs |
| `type_at_start` | 44 µs | 674 µs |
| `type_at_range_end` | 65 µs | 644 µs |
| `edit_between_adjacent` | 120 µs | 598 µs |
| `rename` | 52 µs | 532 µs |
| `replace_all` | 1,327 µs | 17,533 µs |
| `many_cursors` | 1,078 µs | 12,048 µs |
| `refresh` | 2,038 µs | 518 µs |
| `refresh_unsorted` | 1,422 µs | 2,109 µs |
| `add_and_remove` | 147 µs | 553 µs |
| `long_ranges` | 23,147 µs | 12,020 µs |
| `page_through` | 383 µs | 178 µs |

100,000 ranges:

| Task | VS Code | CodeMirror |
|---|---|---|
| `type_and_redraw` | 230 µs | 1,507 µs |
| `type_at_start` | 228 µs | 1,636 µs |
| `type_at_range_end` | 242 µs | 1,511 µs |
| `edit_between_adjacent` | 318 µs | 1,464 µs |
| `rename` | 139 µs | 1,416 µs |
| `replace_all` | 2,147 µs | 40,953 µs |
| `many_cursors` | 1,531 µs | 29,719 µs |
| `refresh` | 28,492 µs | 6,610 µs |
| `refresh_unsorted` | 25,397 µs | 29,480 µs |
| `add_and_remove` | 638 µs | 4,515 µs |
| `long_ranges` | 272,416 µs | – |
| `page_through` | 2,330 µs | 1,847 µs |

Bytes of memory for each range:

| Ranges | rangeset | Neovim | Emacs | Atom | fresh |
|---|---|---|---|---|---|
| 100 | 61 | 263 | 82 | 582 | 170 |
| 1,000 | 57 | 260 | 82 | 562 | 190 |
| 10,000 | 62 | 278 | 80 | 553 | 171 |
| 100,000 | 51 | 266 | 80 | 537 | 163 |

| Ranges | VS Code | CodeMirror |
|---|---|---|
| 100 | 610 | 296 |
| 1,000 | 412 | 196 |
| 10,000 | 238 | 110 |
| 100,000 | 219 | 100 |

To read these numbers correctly, note the following:

- A dash means that the project can't do the task, or that it does it wrong:
  - **Atom** always moves exactly one end of a range when you type at its edge.
    `edit_between_adjacent` needs both ends to stay.
  - **fresh** moves both ends or neither. `type_at_range_end` and `rename` need only
    the end to move. In `long_ranges`, fresh loses track of where some long ranges
    end.
  - **CodeMirror** puts each overlapping range in another layer. In `long_ranges`
    with 100,000 ranges, 10,000 layers overflow the stack.
- Every time is for the whole task, not for one edit. A screen that refreshes 120
  times a second has 8,300 µs for each frame.
- All the text is on one line. Neovim and Atom store lines and columns, and Neovim
  can stop early when an edit doesn't add or remove a line, because later lines don't
  change. Here it never can. In a rough trial with short lines, Neovim took 20% to 40%
  less time for the tasks that edit text.
- The Emacs adapter allocates all its nodes in advance, so its times leave out the
  memory allocation that Emacs does for each overlay.
- Emacs's tree and fresh have no single operation for a replacement, so they do a
  deletion and then an insertion.
- The other projects do more than rangeset. Neovim counts the kinds of marks in
  each part of the tree, and stores 16 bytes of style with each end of a range. Atom
  reports which markers an edit affected. A CodeMirror set never changes, so old
  versions stay valid.
- CodeMirror's API takes changes in groups. In `add_and_remove`, it makes all 1,000
  changes at the same time, and the others make them one by one.
- The memory for rangeset, Emacs, Atom, fresh, and VS Code includes anything that the
  adapter needs to find a range by its ID. For rangeset, that's 8 bytes.
- `run.sh test` compares every query with a plain array that follows the rules one
  range at a time.
