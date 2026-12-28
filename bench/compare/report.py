"""Check or time every implementation: report.py BUILD_DIRECTORY [MODE]

MODE is a task name, memory, or test. Without it, time every task.
"""
import concurrent.futures
import os
import statistics
import subprocess
import sys

import tasks

NATIVE = ["rangeset", "neovim", "emacs", "atom", "fresh"]
SCRIPTS = ["vscode", "codemirror"]

# These can't follow the edit rule that the task needs. See README.md.
UNSUPPORTED = {
    ("atom", "edit_between_adjacent"),
    ("fresh", "type_at_range_end"),
    ("fresh", "rename"),
}
# Ranges that overlap are nested, and 10,000 levels overflow its stack.
TOO_DEEP = {("codemirror", "long_ranges", 100_000)}
# These return the wrong ranges, so their times mean nothing. See README.md.
KNOWN_WRONG = {("fresh", "long_ranges")}

build = sys.argv[1]
mode = sys.argv[2] if len(sys.argv) > 2 else ""


def replay(name, action, task, n):
    command = [f"{build}/replay-{name}"]
    if name in SCRIPTS:
        command = ["node", "--expose-gc", f"{build}/replay.mjs", name]
    command += [action, f"{build}/traces/{task}-{n}.trace"]
    result = subprocess.run(command, capture_output=True, text=True)
    if result.returncode != 0:
        sys.exit(f"{' '.join(command)} failed:\n{result.stderr}")
    return result.stdout


def can_run(name, task, n):
    return (name, task) not in UNSUPPORTED and (name, task, n) not in TOO_DEEP


def first_difference(expected, actual):
    query = ""
    expected, actual = expected.splitlines(), actual.splitlines()
    for a, b in zip(expected + ["(end)"], actual + ["(end)"]):
        if a != b:
            return f"after '{query}': expected '{a}', got '{b}'"
        if a.startswith("query"):
            query = a
    return None


def test():
    jobs = [
        (name, task.__name__, n)
        for task in tasks.TASKS
        for n in tasks.COUNTS
        for name in NATIVE + SCRIPTS
        if can_run(name, task.__name__, n)
    ]
    with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as pool:
        differences = list(
            pool.map(
                lambda job: first_difference(
                    replay("reference", "check", *job[1:]),
                    replay(job[0], "check", *job[1:]),
                ),
                jobs,
            )
        )
    wrong = {}
    for (name, task, n), difference in zip(jobs, differences):
        if difference:
            wrong.setdefault((name, task), f"{name} {task} {n}: {difference}")
    failed = False
    for pair, message in wrong.items():
        expected = pair in KNOWN_WRONG
        failed = failed or not expected
        print("known: " if expected else "WRONG: ", message)
    for name, task in KNOWN_WRONG - wrong.keys():
        failed = True
        print(f"{name} {task} is in KNOWN_WRONG, but it agrees")
    agree = sum(d is None for d in differences)
    print(f"{agree} of {len(jobs)} comparisons agree with the reference")
    sys.exit(failed)


def table(names, rows, first):
    print(f"| {first} |" + "".join(f" {name} |" for name in names))
    print("|---|" + "---|" * len(names))
    for label, cells in rows:
        print(f"| {label} |" + "".join(f" {cell} |" for cell in cells), flush=True)
    print()


def microseconds(name, task, n):
    if (name, task) in KNOWN_WRONG or not can_run(name, task, n):
        return "–"
    us = float(replay(name, "time", task, n)) / 1000
    return f"{us:,.0f} µs" if us >= 10 else f"{us:.1f} µs"


def times(only):
    chosen = [t.__name__ for t in tasks.TASKS if only in ("", t.__name__)]
    if not chosen:
        sys.exit(f"no task is called {only}")
    for names in filter(None, [NATIVE, SCRIPTS]):
        for n in tasks.COUNTS:
            print(f"{n:,} ranges:\n")
            rows = ((t, [microseconds(name, t, n) for name in names]) for t in chosen)
            table(names, ((f"`{t}`", cells) for t, cells in rows), "Task")


def bytes_for_each(name, n):
    # Node.js sometimes frees unrelated memory during the measurement.
    runs = 7 if name in SCRIPTS else 1
    values = [int(replay(name, "memory", "type_and_redraw", n)) for _ in range(runs)]
    return statistics.median(values)


def memory():
    for names in filter(None, [NATIVE, SCRIPTS]):
        rows = (
            (
                f"{n:,}",
                [bytes_for_each(name, n) for name in names],
            )
            for n in tasks.COUNTS
        )
        table(names, rows, "Ranges")


if mode == "test":
    test()
elif mode == "memory":
    memory()
else:
    times(mode)
