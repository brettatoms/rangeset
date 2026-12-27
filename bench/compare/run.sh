#!/bin/sh
# Compare rangeset with the structures that text editors use for ranges.
#
#   ./run.sh           run all the timings
#   ./run.sh TASK      run the timings for one task, such as rename
#   ./run.sh memory    report the memory for each range
#   ./run.sh test      check that the implementations find the right ranges
set -eu
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
build=$root/build/compare
cc=${CC:-cc}
mkdir -p "$build"

"$cc" -std=c11 -O2 -Wall -Wextra -c "$here/replay.c" -o "$build/replay.o"

"$cc" -std=c11 -O2 -Wall -Wextra "$here/adapters/reference.c" "$build/replay.o" \
    -o "$build/replay-reference"
"$cc" -std=c11 -O2 -Wall -Wextra "$here/adapters/rangeset.c" "$root/rangeset.c" \
    "$build/replay.o" -o "$build/replay-rangeset"

python3 "$here/tasks.py" "$build/traces"
exec python3 "$here/report.py" "$build" "$@"
