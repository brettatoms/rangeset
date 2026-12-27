// Replays a trace from tasks.py on one TypeScript implementation. It does the
// same as replay.c: replay.mjs NAME check|time|memory TRACE
import { readFileSync } from "node:fs";
import { CodeMirror } from "./adapters/codemirror.mjs";
import { VSCode } from "./adapters/vscode.mjs";

const MIN_ROUNDS = 5;
const MIN_NS = 500e6; // Long enough for the JIT compiler to finish.
const EVERYTHING = 2 ** 30;
const [ADD, REMOVE, EDIT, QUERY, CLEAR, START] = [0, 1, 2, 3, 4, 5];

const [name, action, path] = process.argv.slice(2);
const Implementation = { vscode: VSCode, codemirror: CodeMirror }[name];

const file = readFileSync(path);
const trace = Float64Array.from(
  new BigInt64Array(file.buffer.slice(file.byteOffset, file.byteOffset + file.length)),
  Number,
);
let timedPart = 0;
for (let i = 0; i < trace.length; i += 5) if (trace[i] === START) timedPart = i + 5;

let sink = 0;

function replay(set, from, to, onQuery) {
  for (let i = from; i < to; i += 5) {
    const a = trace[i + 1];
    const b = trace[i + 2];
    const c = trace[i + 3];
    switch (trace[i]) {
      case ADD:
        set.add(a, b, c, trace[i + 4]);
        break;
      case REMOVE:
        set.remove(a);
        break;
      case EDIT:
        set.edit(a, b, c);
        break;
      case CLEAR:
        set.clear();
        break;
      case QUERY:
        if (onQuery) onQuery(set, a, b);
        else sink += set.query(a, b).length;
        break;
    }
  }
  set.flush?.();
}

const lines = [];
function printQuery(set, start, end) {
  lines.push(`query ${start} ${end}`);
  const found = set.query(start, end).sort((a, b) => a.id - b.id);
  for (const range of found) lines.push(`${range.id} ${range.start} ${range.end}`);
}

if (action === "check") {
  const set = new Implementation();
  replay(set, 0, trace.length, printQuery);
  printQuery(set, 0, EVERYTHING);
  process.stdout.write(lines.join("\n") + "\n");
} else if (action === "time") {
  let best = Infinity;
  let total = 0;
  for (let round = 0; round < MIN_ROUNDS || total < MIN_NS; round++) {
    const begin = process.hrtime.bigint();
    const set = new Implementation();
    replay(set, 0, timedPart);
    const start = process.hrtime.bigint();
    replay(set, timedPart, trace.length);
    const end = process.hrtime.bigint();
    best = Math.min(best, Number(end - start));
    total += Number(end - begin);
  }
  console.log(best);
} else if (action === "memory") {
  gc();
  const before = process.memoryUsage().heapUsed;
  const set = new Implementation();
  replay(set, 0, timedPart);
  gc();
  const after = process.memoryUsage().heapUsed;
  console.log(Math.round((after - before) / set.query(0, EVERYTHING).length));
} else {
  process.exitCode = 2;
}
