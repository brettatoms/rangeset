"""Time rangeset with different compilers and flags.

Usage: flags.py COMMAND...

Each COMMAND is a compiler with its flags, such as "gcc -O2 -march=x86-64-v2".
Every result is compared with the first one. The builds take turns, so that a slow
moment on a shared machine doesn't affect only one of them.
"""
import os
import shlex
import subprocess
import sys

import tasks

COUNTS = [1_000, 10_000]
ROUNDS = 5

here = os.path.dirname(os.path.abspath(__file__))
root = os.path.dirname(os.path.dirname(here))
build = f"{root}/build/flags"
traces = f"{build}/traces"


def run(command):
    return subprocess.run(command, check=True, capture_output=True, text=True).stdout


def compile_replay(compiler, name, sources):
    run([*shlex.split(compiler), "-std=c11", *sources, f"{here}/replay.c", "-o", name])
    return name


def main():
    commands = sys.argv[1:]
    if not commands:
        sys.exit(__doc__)
    os.makedirs(build, exist_ok=True)
    run([sys.executable, "-B", f"{here}/tasks.py", traces])
    adapters = f"{here}/adapters"
    reference = compile_replay("cc -O2", f"{build}/reference", [f"{adapters}/reference.c"])
    programs = [
        compile_replay(c, f"{build}/{i}", [f"{adapters}/rangeset.c", f"{root}/rangeset.c"])
        for i, c in enumerate(commands)
    ]

    names = [task.__name__ for task in tasks.TASKS]
    for name in names:
        for n in COUNTS:
            trace = f"{traces}/{name}-{n}.trace"
            expected = run([reference, "check", trace])
            for command, program in zip(commands, programs):
                if run([program, "check", trace]) != expected:
                    sys.exit(f"{command}: wrong ranges in {name} with {n} ranges")

    for n in COUNTS:
        print(f"{n:,} ranges, in µs. The percentages compare with the first column.\n")
        print("| Task |" + "".join(f" `{c}` |" for c in commands))
        print("|---|" + "---|" * len(commands))
        for name in names:
            best = [float("inf")] * len(programs)
            for _ in range(ROUNDS):
                for i, program in enumerate(programs):
                    ns = float(run([program, "time", f"{traces}/{name}-{n}.trace"]))
                    best[i] = min(best[i], ns / 1000)
            cells = [f"{best[0]:,.1f}"]
            cells += [f"{b:,.1f} ({100 * (b / best[0] - 1):+.0f}%)" for b in best[1:]]
            print(f"| `{name}` | " + " | ".join(cells) + " |", flush=True)
        print()


if __name__ == "__main__":
    main()
