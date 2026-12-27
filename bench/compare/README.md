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
./run.sh           # All the timings, about 2 minutes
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
| `edit_between_adjacent` | Inserts a character at each of 100 places where one range ends and the next starts, such as colored words. Redraws after each one. |
| `rename` | Replaces the exact text of 100 ranges, such as the uses of a symbol. |
| `replace_all` | Makes 3,240 replacements between ranges. |
| `many_cursors` | Types 20 characters at each of 100 cursors, which are ranges too. |
| `refresh` | Removes every range and adds them again, as when new diagnostics arrive. |
| `add_and_remove` | Removes a random range and adds one, 1,000 times. |
| `long_ranges` | Does the same as `type_and_redraw`, with 10% more ranges that cover most of the text. |
| `page_through` | Shows every screen of the text. |

## Results

Measured on December 27, 2026, on an Apple M3. Lower is better.

100 ranges:

| Task | rangeset | Neovim | Emacs | Atom | fresh |
|---|---|---|---|---|---|
| `type_and_redraw` | 4.8 µs | 9.2 µs | 12 µs | 62 µs | 8.8 µs |
| `type_at_start` | 4.0 µs | 9.9 µs | 10 µs | 44 µs | 8.2 µs |
| `type_at_range_end` | 4.8 µs | 9.9 µs | 13 µs | 67 µs | – |
| `edit_between_adjacent` | 5.2 µs | 11 µs | 16 µs | – | 12 µs |
| `rename` | 3.2 µs | 6.9 µs | 20 µs | 30 µs | – |
| `replace_all` | 104 µs | 201 µs | 524 µs | 869 µs | 1,365 µs |
| `many_cursors` | 104 µs | 149 µs | 360 µs | 799 µs | 173 µs |
| `refresh` | 0.5 µs | 10 µs | 2.8 µs | 30 µs | 8.7 µs |
| `add_and_remove` | 98 µs | 267 µs | 25 µs | 357 µs | 244 µs |
| `long_ranges` | 6.3 µs | 27 µs | 45 µs | 210 µs | – |
| `page_through` | 24 µs | 35 µs | 19 µs | 176 µs | 20 µs |

1,000 ranges:

| Task | rangeset | Neovim | Emacs | Atom | fresh |
|---|---|---|---|---|---|
| `type_and_redraw` | 43 µs | 15 µs | 15 µs | 122 µs | 11 µs |
| `type_at_start` | 33 µs | 16 µs | 12 µs | 107 µs | 11 µs |
| `type_at_range_end` | 43 µs | 15 µs | 16 µs | 129 µs | – |
| `edit_between_adjacent` | 40 µs | 16 µs | 21 µs | – | 16 µs |
| `rename` | 29 µs | 13 µs | 25 µs | 59 µs | – |
| `replace_all` | 824 µs | 338 µs | 728 µs | 1,496 µs | 11,024 µs |
| `many_cursors` | 575 µs | 224 µs | 441 µs | 1,036 µs | 270 µs |
| `refresh` | 7.5 µs | 129 µs | 47 µs | 358 µs | 120 µs |
| `add_and_remove` | 538 µs | 352 µs | 31 µs | 549 µs | 337 µs |
| `long_ranges` | 59 µs | 202 µs | 286 µs | 2,155 µs | – |
| `page_through` | 152 µs | 78 µs | 29 µs | 386 µs | 44 µs |

10,000 ranges:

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

100,000 ranges:

| Task | rangeset | Neovim | Emacs | Atom | fresh |
|---|---|---|---|---|---|
| `type_and_redraw` | 4,483 µs | 252 µs | 83 µs | 3,369 µs | 118 µs |
| `type_at_start` | 3,618 µs | 249 µs | 79 µs | 3,335 µs | 122 µs |
| `type_at_range_end` | 4,482 µs | 255 µs | 83 µs | 3,336 µs | – |
| `edit_between_adjacent` | 4,200 µs | 235 µs | 89 µs | – | 129 µs |
| `rename` | 3,159 µs | 38 µs | 52 µs | 1,751 µs | – |
| `replace_all` | 92,700 µs | 937 µs | 1,680 µs | 5,569 µs | 1,123,137 µs |
| `many_cursors` | 57,670 µs | 540 µs | 813 µs | 3,592 µs | 991 µs |
| `refresh` | 1,672 µs | 19,504 µs | 12,186 µs | 42,521 µs | 26,518 µs |
| `add_and_remove` | 68,144 µs | 1,432 µs | 128 µs | 2,203 µs | 1,060 µs |
| `long_ranges` | 6,704 µs | 26,612 µs | 27,739 µs | 1,803,660 µs | – |
| `page_through` | 13,469 µs | 2,245 µs | 590 µs | 14,830 µs | 1,008 µs |

The TypeScript projects run in Node.js 26.15.1. Because the language is different,
compare them with each other, not with the projects in the preceding tables.

100 ranges:

| Task | VS Code | CodeMirror |
|---|---|---|
| `type_and_redraw` | 22 µs | 173 µs |
| `type_at_start` | 17 µs | 225 µs |
| `type_at_range_end` | 32 µs | 182 µs |
| `edit_between_adjacent` | 72 µs | 185 µs |
| `rename` | 34 µs | 173 µs |
| `replace_all` | 597 µs | 6,121 µs |
| `many_cursors` | 610 µs | 8,025 µs |
| `refresh` | 9.9 µs | 3.7 µs |
| `add_and_remove` | 95 µs | 36 µs |
| `long_ranges` | 136 µs | 266 µs |
| `page_through` | 87 µs | 28 µs |

1,000 ranges:

| Task | VS Code | CodeMirror |
|---|---|---|
| `type_and_redraw` | 36 µs | 567 µs |
| `type_at_start` | 23 µs | 566 µs |
| `type_at_range_end` | 40 µs | 566 µs |
| `edit_between_adjacent` | 102 µs | 521 µs |
| `rename` | 34 µs | 440 µs |
| `replace_all` | 918 µs | 15,407 µs |
| `many_cursors` | 784 µs | 10,677 µs |
| `refresh` | 142 µs | 39 µs |
| `add_and_remove` | 108 µs | 111 µs |
| `long_ranges` | 1,319 µs | 2,068 µs |
| `page_through` | 158 µs | 50 µs |

10,000 ranges:

| Task | VS Code | CodeMirror |
|---|---|---|
| `type_and_redraw` | 60 µs | 641 µs |
| `type_at_start` | 44 µs | 663 µs |
| `type_at_range_end` | 66 µs | 683 µs |
| `edit_between_adjacent` | 125 µs | 605 µs |
| `rename` | 53 µs | 542 µs |
| `replace_all` | 1,341 µs | 17,455 µs |
| `many_cursors` | 1,084 µs | 12,120 µs |
| `refresh` | 2,023 µs | 542 µs |
| `add_and_remove` | 158 µs | 554 µs |
| `long_ranges` | 21,989 µs | 12,178 µs |
| `page_through` | 382 µs | 176 µs |

100,000 ranges:

| Task | VS Code | CodeMirror |
|---|---|---|
| `type_and_redraw` | 230 µs | 1,518 µs |
| `type_at_start` | 226 µs | 1,633 µs |
| `type_at_range_end` | 241 µs | 1,530 µs |
| `edit_between_adjacent` | 317 µs | 1,468 µs |
| `rename` | 146 µs | 1,413 µs |
| `replace_all` | 2,142 µs | 42,369 µs |
| `many_cursors` | 1,531 µs | 30,849 µs |
| `refresh` | 28,156 µs | 6,797 µs |
| `add_and_remove` | 662 µs | 4,576 µs |
| `long_ranges` | 269,553 µs | – |
| `page_through` | 2,365 µs | 1,848 µs |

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
| 1,000 | 411 | 196 |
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
