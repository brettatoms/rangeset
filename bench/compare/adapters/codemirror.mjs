// CodeMirror's RangeSet, which stores decorations. A set never changes. Each
// operation makes a new one that shares most of its parts. The API takes changes
// in groups, so this collects the ranges to add and remove until they matter.
import { ChangeSet, RangeSet, RangeValue } from "@codemirror/state";

class Value extends RangeValue {
  constructor(id, flags) {
    super();
    this.id = id;
    this.startSide = flags & 1 ? 1 : -1;
    this.endSide = flags & 2 ? 1 : -1;
  }
}

export class CodeMirror {
  constructor() {
    this.length = 2_001_000; // The benchmark's text.
    this.clear();
  }

  clear() {
    this.set = RangeSet.empty;
    this.added = new Map();
    this.removed = new Set();
  }

  add(id, start, end, flags) {
    this.added.set(id, new Value(id, flags).range(start, end));
  }

  remove(id) {
    if (!this.added.delete(id)) this.removed.add(id);
  }

  flush() {
    if (this.added.size === 0 && this.removed.size === 0) return;
    const removed = this.removed;
    this.set = this.set.update({
      add: [...this.added.values()],
      sort: true,
      filter: removed.size > 0 ? (from, to, value) => !removed.has(value.id) : undefined,
    });
    this.added = new Map();
    this.removed = new Set();
  }

  edit(start, oldN, newN) {
    this.flush();
    const change = { from: start, to: start + oldN, insert: "x".repeat(newN) };
    this.set = this.set.map(ChangeSet.of(change, this.length));
    this.length += newN - oldN;
  }

  query(start, end) {
    this.flush();
    const found = [];
    this.set.between(start, end, (from, to, value) => {
      found.push({ id: value.id, start: from, end: to });
    });
    return found;
  }
}
