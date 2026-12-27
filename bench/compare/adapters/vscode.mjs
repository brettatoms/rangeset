// The interval tree that VS Code uses for decorations.
import { IntervalNode, IntervalTree } from "vscode-interval-tree";

// VS Code's TrackedRangeStickiness for each combination of our flags.
const stickiness = [
  2, // GrowsOnlyWhenTypingBefore: both ends stay.
  1, // NeverGrowsWhenTypingAtEdges: the start moves.
  0, // AlwaysGrowsWhenTypingAtEdges: the end moves.
  3, // GrowsOnlyWhenTypingAfter: both ends move.
];

export class VSCode {
  constructor() {
    this.clear();
  }

  clear() {
    this.tree = new IntervalTree();
    this.nodes = [];
    this.version = 1;
  }

  add(id, start, end, flags) {
    const node = new IntervalNode(id, start, end);
    node.setOptions({
      stickiness: stickiness[flags],
      className: null,
      glyphMarginClassName: null,
      collapseOnReplaceEdit: false,
      affectsFont: false,
    });
    this.nodes[id] = node;
    this.tree.insert(node);
  }

  remove(id) {
    this.tree.delete(this.nodes[id]);
    this.nodes[id] = undefined;
  }

  edit(start, oldN, newN) {
    this.version++;
    this.tree.acceptReplace(start, oldN, newN, false);
  }

  query(start, end) {
    return this.tree
      .intervalSearch(start, end, 0, false, false, this.version, false)
      .map((node) => ({
        id: node.id,
        start: node.cachedAbsoluteStart,
        end: node.cachedAbsoluteEnd,
      }));
  }
}
