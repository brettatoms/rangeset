# Compare rangeset with the structures in text editors

This benchmark replays the same editing tasks on several structures that keep
ranges in the right place while text changes.

| Name | Structure | Language | License |
|---|---|---|---|
| rangeset | Sorted blocks | C | MIT |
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

To compare compilers and flags for rangeset alone, pass them to `flags.py`. It needs
only Python and the compilers:

```sh
python3 -B flags.py "gcc -O2" "gcc -O2 -march=x86-64-v2"
```

The workflow **Benchmark on x86-64** runs this script on GitHub. It runs only when you
start it.

## Tasks

The text has 2,000,000 characters, in lines of 40. Each range covers 8 characters, and the ranges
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
| `type_and_redraw` | 6.0 µs | 8.0 µs | 12 µs | 59 µs | 8.6 µs |
| `type_at_start` | 5.3 µs | 5.8 µs | 9.9 µs | 42 µs | 8.1 µs |
| `type_at_range_end` | 6.0 µs | 6.5 µs | 13 µs | 67 µs | – |
| `edit_between_adjacent` | 6.9 µs | 9.7 µs | 16 µs | – | 12 µs |
| `rename` | 4.4 µs | 5.0 µs | 20 µs | 30 µs | – |
| `replace_all` | 136 µs | 111 µs | 525 µs | 883 µs | 1,331 µs |
| `many_cursors` | 104 µs | 113 µs | 355 µs | 813 µs | 181 µs |
| `refresh` | 2.0 µs | 9.9 µs | 3.3 µs | 30 µs | 8.7 µs |
| `refresh_unsorted` | 3.4 µs | 14 µs | 1.8 µs | 35 µs | 8.1 µs |
| `add_and_remove` | 63 µs | 248 µs | 31 µs | 335 µs | 243 µs |
| `long_ranges` | 12 µs | 23 µs | 42 µs | 209 µs | – |
| `page_through` | 17 µs | 38 µs | 19 µs | 165 µs | 20 µs |

1,000 ranges:

| Task | rangeset | Neovim | Emacs | Atom | fresh |
|---|---|---|---|---|---|
| `type_and_redraw` | 6.6 µs | 10 µs | 15 µs | 136 µs | 11 µs |
| `type_at_start` | 5.9 µs | 10 µs | 11 µs | 98 µs | 11 µs |
| `type_at_range_end` | 6.5 µs | 11 µs | 16 µs | 131 µs | – |
| `edit_between_adjacent` | 9.2 µs | 13 µs | 22 µs | – | 16 µs |
| `rename` | 5.8 µs | 8.9 µs | 25 µs | 58 µs | – |
| `replace_all` | 171 µs | 202 µs | 757 µs | 1,519 µs | 10,728 µs |
| `many_cursors` | 108 µs | 171 µs | 442 µs | 1,062 µs | 267 µs |
| `refresh` | 22 µs | 131 µs | 55 µs | 369 µs | 119 µs |
| `refresh_unsorted` | 43 µs | 200 µs | 30 µs | 511 µs | 120 µs |
| `add_and_remove` | 73 µs | 351 µs | 40 µs | 529 µs | 337 µs |
| `long_ranges` | 51 µs | 194 µs | 288 µs | 2,141 µs | – |
| `page_through` | 21 µs | 72 µs | 28 µs | 377 µs | 44 µs |

10,000 ranges:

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

100,000 ranges:

| Task | rangeset | Neovim | Emacs | Atom | fresh |
|---|---|---|---|---|---|
| `type_and_redraw` | 22 µs | 238 µs | 83 µs | 3,239 µs | 118 µs |
| `type_at_start` | 23 µs | 237 µs | 83 µs | 3,201 µs | 122 µs |
| `type_at_range_end` | 22 µs | 240 µs | 83 µs | 3,966 µs | – |
| `edit_between_adjacent` | 26 µs | 222 µs | 90 µs | – | 134 µs |
| `rename` | 11 µs | 36 µs | 46 µs | 2,049 µs | – |
| `replace_all` | 307 µs | 767 µs | 1,426 µs | 6,126 µs | 1,137,463 µs |
| `many_cursors` | 195 µs | 408 µs | 791 µs | 3,645 µs | 1,028 µs |
| `refresh` | 3,909 µs | 20,098 µs | 10,240 µs | 48,753 µs | 26,724 µs |
| `refresh_unsorted` | 13,723 µs | 43,923 µs | 11,576 µs | 104,505 µs | 25,202 µs |
| `add_and_remove` | 1,238 µs | 1,498 µs | 124 µs | 2,361 µs | 1,080 µs |
| `long_ranges` | 4,816 µs | 26,801 µs | 28,631 µs | 1,830,615 µs | – |
| `page_through` | 184 µs | 2,236 µs | 653 µs | 15,623 µs | 1,177 µs |

The TypeScript projects run in Node.js 26.15.1. Because the language is different,
compare them with each other, not with the projects in the preceding tables.

100 ranges:

| Task | VS Code | CodeMirror |
|---|---|---|
| `type_and_redraw` | 22 µs | 185 µs |
| `type_at_start` | 16 µs | 240 µs |
| `type_at_range_end` | 32 µs | 185 µs |
| `edit_between_adjacent` | 72 µs | 189 µs |
| `rename` | 34 µs | 185 µs |
| `replace_all` | 599 µs | 6,198 µs |
| `many_cursors` | 625 µs | 8,005 µs |
| `refresh` | 10 µs | 3.8 µs |
| `refresh_unsorted` | 5.6 µs | 7.5 µs |
| `add_and_remove` | 96 µs | 36 µs |
| `long_ranges` | 136 µs | 266 µs |
| `page_through` | 87 µs | 29 µs |

1,000 ranges:

| Task | VS Code | CodeMirror |
|---|---|---|
| `type_and_redraw` | 38 µs | 607 µs |
| `type_at_start` | 24 µs | 611 µs |
| `type_at_range_end` | 43 µs | 608 µs |
| `edit_between_adjacent` | 109 µs | 561 µs |
| `rename` | 37 µs | 475 µs |
| `replace_all` | 965 µs | 15,594 µs |
| `many_cursors` | 842 µs | 10,799 µs |
| `refresh` | 152 µs | 42 µs |
| `refresh_unsorted` | 70 µs | 130 µs |
| `add_and_remove` | 114 µs | 120 µs |
| `long_ranges` | 1,362 µs | 1,687 µs |
| `page_through` | 167 µs | 55 µs |

10,000 ranges:

| Task | VS Code | CodeMirror |
|---|---|---|
| `type_and_redraw` | 65 µs | 683 µs |
| `type_at_start` | 44 µs | 700 µs |
| `type_at_range_end` | 70 µs | 686 µs |
| `edit_between_adjacent` | 129 µs | 637 µs |
| `rename` | 53 µs | 557 µs |
| `replace_all` | 1,412 µs | 17,532 µs |
| `many_cursors` | 1,140 µs | 12,254 µs |
| `refresh` | 2,234 µs | 552 µs |
| `refresh_unsorted` | 1,575 µs | 2,103 µs |
| `add_and_remove` | 168 µs | 552 µs |
| `long_ranges` | 21,980 µs | 12,261 µs |
| `page_through` | 410 µs | 184 µs |

100,000 ranges:

| Task | VS Code | CodeMirror |
|---|---|---|
| `type_and_redraw` | 234 µs | 1,512 µs |
| `type_at_start` | 228 µs | 1,638 µs |
| `type_at_range_end` | 243 µs | 1,516 µs |
| `edit_between_adjacent` | 313 µs | 1,465 µs |
| `rename` | 139 µs | 1,449 µs |
| `replace_all` | 2,204 µs | 41,764 µs |
| `many_cursors` | 1,521 µs | 31,117 µs |
| `refresh` | 27,652 µs | 6,875 µs |
| `refresh_unsorted` | 25,906 µs | 29,564 µs |
| `add_and_remove` | 706 µs | 4,471 µs |
| `long_ranges` | 272,858 µs | – |
| `page_through` | 2,433 µs | 1,759 µs |

Bytes of memory for each range:

| Ranges | rangeset | Neovim | Emacs | Atom | fresh |
|---|---|---|---|---|---|
| 100 | 89 | 263 | 106 | 582 | 170 |
| 1,000 | 62 | 260 | 104 | 562 | 190 |
| 10,000 | 64 | 278 | 104 | 553 | 171 |
| 100,000 | 60 | 266 | 104 | 537 | 163 |

| Ranges | VS Code | CodeMirror |
|---|---|---|
| 100 | 610 | 296 |
| 1,000 | 412 | 196 |
| 10,000 | 239 | 110 |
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
- Neovim and Atom store lines and columns, and the others store offsets. The benchmark
  converts the positions in advance, so the times leave that out. No task adds or
  removes a line. That helps Neovim, which can then stop at the end of the line.
- Emacs allocates memory for each overlay, and frees it later, when it collects
  garbage. The benchmark leaves out the time to free it.
- Emacs's tree and fresh have no single operation for a replacement, so they do a
  deletion and then an insertion.
- The other projects do more than rangeset. Neovim counts the kinds of marks in
  each part of the tree, and stores 16 bytes of style with each end of a range. Atom
  reports which markers an edit affected. A CodeMirror set never changes, so old
  versions stay valid.
- CodeMirror's API takes changes in groups. In `add_and_remove`, it makes all 1,000
  changes at the same time, and the others make them one by one.
- The memory for rangeset, Emacs, Atom, fresh, and VS Code includes anything that the
  adapter needs to find a range by its ID, or to free it. For rangeset, that's 8 bytes.
  For Emacs, it's 16.
- `run.sh test` compares every query with a plain array that follows the rules one
  range at a time.
