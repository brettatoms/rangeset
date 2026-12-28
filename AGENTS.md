# rangeset

Keeps ranges of text in the right place while the text changes. It's one of
the separate C libraries of the [libeditor](https://github.com/libeditor) organization. Each
one works without the others, and programs combine the ones that they need.

If this repository is in a directory with the other libraries, read `../AGENTS.md` first. It
has the design goals for all of them: the best performance and text quality in their class,
complete Unicode support, few dependencies, and portable code.

If a change makes this library miss one of these goals, or meet one that it missed, update
"Design tradeoffs" in `README.md` in the same commit.

- To run the tests, sanitizers, C++ check, and static analyzer, run `make check`.
- To compare it with other editors, use `bench/compare`.
- The library never sees the text. The caller reports each edit.
