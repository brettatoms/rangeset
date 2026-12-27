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
cxx=${CXX:-c++}
adapters=$here/adapters
neovim_commit=16d7f0183c8213197910de9c444f7e918d30cf30 # 0.13.0
superstring_commit=6732087fac04cd68d14e93d4f83f246879200ab5
emacs=https://raw.githubusercontent.com/emacs-mirror/emacs/emacs-31.1
fresh=https://static.crates.io/crates/fresh-editor/fresh-editor-0.4.0.crate
mkdir -p "$build"

# Fetch 1 commit of a repository into a directory. More arguments are the only
# directories to fetch.
fetch() {
    repo=$1 commit=$2 dir=$3
    shift 3
    if [ -d "$dir" ]; then return; fi
    rm -rf "$dir.tmp"
    git init --quiet "$dir.tmp"
    git -C "$dir.tmp" remote add origin "https://github.com/$repo"
    git -C "$dir.tmp" sparse-checkout set "$@"
    git -C "$dir.tmp" fetch --quiet --depth 1 --filter=blob:none origin "$commit"
    git -C "$dir.tmp" checkout --quiet FETCH_HEAD
    mv "$dir.tmp" "$dir"
}
fetch neovim/neovim "$neovim_commit" "$build/neovim" src/nvim src/klib
fetch atom/superstring "$superstring_commit" "$build/superstring" src/core

if [ ! -d "$build/emacs" ]; then
    rm -rf "$build/emacs.tmp"
    mkdir "$build/emacs.tmp"
    curl -fsSL -o "$build/emacs.tmp/itree.c" "$emacs/src/itree.c"
    curl -fsSL -o "$build/emacs.tmp/itree.h" "$emacs/src/itree.h"
    : > "$build/emacs.tmp/config.h"
    cp "$adapters/emacs_shim.h" "$build/emacs.tmp/lisp.h"
    mv "$build/emacs.tmp" "$build/emacs"
fi

if [ ! -f "$build/fresh/marker_tree.rs" ]; then
    mkdir -p "$build/fresh"
    curl -fsSL -o "$build/fresh/crate.tar.gz" "$fresh"
    tar xzf "$build/fresh/crate.tar.gz" -C "$build/fresh" --strip-components 3 \
        fresh-editor-0.4.0/src/model/marker_tree.rs
fi

"$cc" -std=c11 -O2 -Wall -Wextra -c "$here/replay.c" -o "$build/replay.o"

"$cc" -std=c11 -O2 -Wall -Wextra "$adapters/reference.c" "$build/replay.o" \
    -o "$build/replay-reference"
"$cc" -std=c11 -O2 -Wall -Wextra "$adapters/rangeset.c" "$root/rangeset.c" \
    "$build/replay.o" -o "$build/replay-rangeset"

flags="-O2 -DNDEBUG -w"
python3 -B "$adapters/neovim_prepare.py" "$build/neovim" "$build/marktree"
"$cc" -std=c11 $flags -I"$build/marktree" "$adapters/neovim.c" \
    "$build/marktree/marktree.c" "$build/marktree/map.c" "$build/replay.o" \
    -o "$build/replay-neovim"

"$cc" -std=c2x $flags -I"$build/emacs" "$adapters/emacs.c" \
    "$build/emacs/itree.c" "$build/replay.o" -o "$build/replay-emacs"

core=$build/superstring/src/core
"$cxx" -std=c++14 $flags -I"$core" "$adapters/atom.cc" "$core/marker-index.cc" \
    "$core/point.cc" "$core/range.cc" "$build/replay.o" -o "$build/replay-atom"

rustc --edition 2021 -C opt-level=3 -C panic=abort --crate-type staticlib \
    "$adapters/fresh.rs" -o "$build/libfresh.a"
"$cc" "$build/replay.o" "$build/libfresh.a" -lm -o "$build/replay-fresh"

python3 -B "$here/tasks.py" "$build/traces"
exec python3 -B "$here/report.py" "$build" "$@"
