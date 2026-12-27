"""Prepare Neovim's marktree.c to compile by itself.

Usage: neovim_prepare.py NEOVIM_DIRECTORY OUTPUT_DIRECTORY

It copies marktree.c without its debugging functions, and the parts of the hash
map that marktree.c uses. It writes the prototypes that Neovim's build
generates, and replaces the other headers with neovim_shim.h.
"""
import os
import re
import sys

source, out = sys.argv[1:]
here = os.path.dirname(os.path.abspath(__file__))


def read(path):
    with open(f"{source}/src/{path}") as f:
        return f.read()


def write(path, text):
    os.makedirs(os.path.dirname(f"{out}/{path}"), exist_ok=True)
    with open(f"{out}/{path}", "w") as f:
        f.write(text)


def between(text, start, end):
    """The text from start up to end."""
    i = text.index(start)
    return text[i : text.index(end, i)]


with open(f"{here}/neovim_shim.h") as f:
    write("nvim/shim.h", f.read())
write("uv.h", "")
for name in """
    api/private/defs api/private/helpers assert_defs decoration_defs garray
    garray_defs highlight_defs macros_defs memory os/os_defs pos_defs
    statusline_defs types_defs
""".split():
    write(f"nvim/{name}.h", '#include "nvim/shim.h"\n')
for path in """
    klib/kvec.h nvim/marktree.h nvim/marktree_defs.h nvim/map_key_impl.c.h
    nvim/map_value_impl.c.h
""".split():
    write(path, read(path))

marktree = read("nvim/marktree.c").split("// for unit test\nvoid marktree_put_test")[0]
write("marktree.c", marktree)

# A definition starts in column 0, and its { is on a line of its own.
prototypes = {True: "", False: ""}
for match in re.finditer(r"^([A-Za-z][^;{}#]*?\))[^;{}()]*\n\{$", marktree, re.M):
    text = match[1]
    prototypes[text.startswith("static")] += text + ";\n"
write("marktree.h.generated.h", prototypes[False])
write("marktree.c.generated.h", prototypes[True])

defs = read("nvim/map_defs.h")
defs = defs[: defs.index("// when used as a key, String")] + defs[
    defs.index("#define Set(type)") :
]
kept = {
    "KEY_DECLS": ["(ptr_t)", "(uint64_t)"],
    "MAP_DECLS": ["(ptr_t, ptr_t)", "(uint64_t, ptr_t)", "(uint64_t, MTDamagePair)"],
    "static const": [" ptr_t value_init_ptr_t = NULL;", " MTDamagePair value_init"],
    "MH_DECLS": [],
    "typedef Map(": [],
    "void pmap_del2": [],
}
lines = []
for line in defs.splitlines():
    start = next((k for k in kept if line.startswith(k)), None)
    if start and not any(line[len(start) :].startswith(k) for k in kept[start]):
        continue
    lines.append(line)
write("nvim/map_defs.h", '#include "klib/kvec.h"\n' + "\n".join(lines) + "\n")

source_map = read("nvim/map.c")
parts = ['#include "nvim/map_defs.h"\n']
parts.append(between(source_map, "#define equal_simple", "#define hash_uint32_t"))
parts.append("#define hash_ptr_t(key) hash_uint64_t((uint64_t)(key))\n")
parts.append("#define equal_ptr_t equal_simple\n")
parts.append(between(source_map, "#define UPPER_FILL", "#define KEY_NAME(x) x##int\n"))
for key, values in [("ptr_t", ["ptr_t"]), ("uint64_t", ["ptr_t", "MTDamagePair"])]:
    parts.append(f'#define KEY_NAME(x) x##{key}\n#include "nvim/map_key_impl.c.h"\n')
    for value in values:
        parts.append(f"#define VAL_NAME(x) quasiquote(x, {value})\n")
        parts.append('#include "nvim/map_value_impl.c.h"\n#undef VAL_NAME\n')
    parts.append("#undef KEY_NAME\n")
write("map.c", "".join(parts))
