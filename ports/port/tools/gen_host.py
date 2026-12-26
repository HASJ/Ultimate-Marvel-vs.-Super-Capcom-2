"""Write the C a host build needs for what the game's objects use and no object defines.

usage: gen_host.py DECOMP NM OUTDIR --game-objs=FILE --host-objs=FILE [--program=arcade|dc] [--prefix=NAME]
                   [--underscore] [--ram-base=ADDRESS]

The two files are response files that the build writes (gen_host_game.rsp, gen_host_host.rsp): the object paths of
the game and of the host's libraries in this link, one per line. No folder is scanned.

- the program's data, or a fixed RAM buffer: its address (host_defsyms.rsp). The program image is loaded
  there, and its words that point at the C's routines or data are relocated (pointers.tsv);
- a routine: a stub that says once that it was called. A stub whose value the game uses stops the build
  unless port/data/stub_values.tsv says why its 0 is right.
The Dreamcast's addresses are masked to the RAM's. With --ram-base (the host's place of the RAM, by default
0x0C000000) every address in the RAM moves with it, and so does every address word in the data that pointers.tsv
lists and that stays a RAM address. With --prefix the program's kept names take the prefix
(host_rename.txt), as the linker takes a local absolute name for 0. No ROM data is written.
"""
import bisect
import re
import subprocess
import sys
from pathlib import Path


class Program:
    """[start, end) ranges of its code and initialised data, and the decomp's files that describe it."""

    def __init__(self, name, symbols, pointers, sub, code, data, start, end):
        self.name, self.symbols, self.pointers, self.sub, self.code, self.data, self.start, self.end = (
            name, symbols, pointers, sub, code, data, start, end)

    def is_code(self, a):
        return any(lo <= a < hi for lo, hi in self.code)

    def is_data(self, a):
        return any(lo <= a < hi for lo, hi in self.data)


PROGRAMS = {
    # P and PSG; C, CSG, D and DSG; B, BX and BSG and the stack
    "arcade": Program("arcade", "symbols.txt", "pointers.tsv", "mvc2.sub",
                      [(0x0C000000, 0x0C227460)], [(0x0C227460, 0x0C269AF4)],
                      0x0C000000, 0x0C3FC000),
    # strt1's head, P, C and D; PSG, CSG and DSG; the stack, B, B$32 and BSG
    "dc": Program("Dreamcast", "symbols_dc.txt", "pointers_dc.tsv", "mvc2dc.sub",
                  [(0x8C010080, 0x8C132790), (0x8C1742C0, 0x8C1C3F24)],
                  [(0x8C010000, 0x8C010080), (0x8C132790, 0x8C1742C0), (0x8C1C3F24, 0x8C1C9D99)],
                  0x8C010000, 0x8C3539B0),
}
# spr_tbl.src's, in the code section
DATA_IN_CODE = {"spr_cnt_tbl", "spr_set_cnt_tbl"}
RAM_MASK = 0x1FFFFFFF      # any of the SH-4's mirrors of main RAM
SH4_RAM = 0x0C000000
# the host's C library has these
LIBC = {"memset", "memcpy", "memmove", "memcmp", "strcpy", "strncpy", "strlen", "strcmp", "strncmp", "strcat",
        "sprintf", "vsprintf", "printf", "sqrtf", "sinf", "cosf", "fabsf", "sqrt", "sin", "cos", "atan2f",
        "rand", "srand", "abs", "atoi", "strchr", "memchr", "floorf", "powf"}


def read_symbols(path):
    """({global name: address}, every address a symbol starts at, statics too)."""
    out, starts = {}, set()
    for line in open(path):
        p = line.split()
        if len(p) >= 2 and re.fullmatch(r"[0-9A-Fa-f]{8}", p[0]):
            starts.add(int(p[0], 16))
            if len(p) == 2:  # a third column names the module of a static
                out.setdefault(p[1], int(p[0], 16))
    return out, starts


def read_defines(path):
    """{name: address} of the link's define _name(ADDRESS)."""
    return {m[1]: int(m[2], 16) for m in re.finditer(r"^define _(\w+)\(([0-9A-Fa-f]+)\)", open(path).read(), re.M)}


def address_of(name, syms):
    if name in syms:
        return syms[name]
    m = re.fullmatch(r"(?:unk|func|loc)_([0-9A-F]{8})", name)
    return int(m[1], 16) if m else None


def read_objects(path):
    """The object paths of a response file the build wrote (one per line): the objects of the link, and no
    others. A folder scan would also read the objects a renamed or deleted source left behind."""
    return [l.strip() for l in open(path) if l.strip()]


def run_nm(nm, objs, out):
    """nm -S, the objects in a response file: their paths can pass a command line's length"""
    rsp = out / "nm_objects.rsp"
    rsp.write_text("".join('"%s"\n' % o.replace("\\", "\\\\").replace('"', '\\"') for o in objs), newline="\n")
    return subprocess.run([nm, "-S", "@" + str(rsp)], capture_output=True, text=True, check=True).stdout.splitlines()


def read_nm(lines, underscore):
    """({defined name: size or None}, undefined names), without the i686 leading underscore."""
    defined, undefined = {}, set()
    for line in lines:
        p = line.split()
        if len(p) < 2:
            continue
        kind, name = p[-2], p[-1]
        if underscore and name.startswith("_"):
            name = name[1:]
        if kind == "U":
            undefined.add(name)
        elif not kind.isupper():  # a static
            continue
        elif kind != "C" or name not in defined:  # a common's size is its length
            size = int(p[1], 16) if len(p) == 4 else int(p[0], 16) if kind == "C" and len(p) == 3 else None
            defined[name] = size
    return defined, undefined - set(defined)


def write_changed(path, text):
    """Only when it changed: ninja then leaves what is compiled from it (the command has restat), as for most edits."""
    old = path.read_bytes() if path.is_file() else None
    if old != text.encode("utf-8"):
        path.write_text(text, encoding="utf-8", newline="\n")


def values_used(srcs):
    """{routine: its first use} for the routines whose value some caller takes: assigns, tests, returns or
    passes on."""
    pat = re.compile(r"(?:[=(!,?:]|&&|\|\||\breturn)\s*(\w+)\s*\(")
    used = {}
    for src in srcs:
        for i, line in enumerate(open(src, errors="replace"), 1):
            for n in pat.findall(line):
                used.setdefault(n, "%s:%d" % (src.name, i))
    return used


def value_stubs(decomp, prog, funcs):
    """The stubs whose value the program's C uses that port/data/stub_values.tsv does not account for."""
    srcs = sorted((decomp / "src").glob("*.c"))
    if prog.name == "Dreamcast":
        srcs = [f for f in srcs if not (decomp / "src/dc" / f.name).is_file()] + sorted((decomp / "src/dc").glob("*.c"))
    known = {l.split("\t")[0] for l in open(Path(__file__).resolve().parent.parent / "data" / "stub_values.tsv")}
    names = [n for n in funcs if n not in known]
    # only the files that hold one of the names are read line by line
    texts = ((f, f.read_text(errors="replace")) for f in srcs)
    used = values_used([f for f, text in texts if any(n in text for n in names)])
    return [(n, used[n]) for n in names if n in used]


def listed_names(path):
    """The names of a list file of port/data (name<TAB>reason, as stub_values.tsv)."""
    return {l.split("\t")[0] for l in open(path) if l.strip()}


def unlisted_names(program, funcs, data, fixed):
    """The lines that name each stub, data name or fixed buffer which port/data/stubs_<program>.tsv or
    bound_<program>.tsv does not list. A program with no list file is not checked. A listed name that is no
    longer needed is not reported: it leaves the file when the code that needed it goes."""
    data_dir = Path(__file__).resolve().parent.parent / "data"
    stubs, bound = data_dir / f"stubs_{program}.tsv", data_dir / f"bound_{program}.tsv"
    if not (stubs.is_file() and bound.is_file()):
        return []
    known_stubs, known_bound = listed_names(stubs), listed_names(bound)
    return (["  %s  (a routine nothing defines: stubs_%s.tsv)" % (n, program) for n in funcs if n not in known_stubs]
            + ["  %s  (data or a fixed buffer the image holds: bound_%s.tsv)" % (n, program)
               for n in sorted({**data, **fixed}) if n not in known_bound])


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    decomp, nm, out = Path(args[0]), args[1], Path(args[2])
    opts = dict(a[2:].split("=", 1) for a in sys.argv[1:] if a.startswith("--") and "=" in a)
    game_objs, host_objs = read_objects(opts["game-objs"]), read_objects(opts["host-objs"])
    prog = PROGRAMS[opts.get("program", "arcade")]
    shift = int(opts.get("ram-base", hex(SH4_RAM)), 0) - SH4_RAM

    def ram(a):
        """where the host has the RAM address a"""
        return (a & RAM_MASK) + shift
    out.mkdir(parents=True, exist_ok=True)
    syms, starts = read_symbols(decomp / prog.symbols)
    defines = read_defines(decomp / prog.sub)
    underscore = "--underscore" in sys.argv
    game_names = run_nm(nm, game_objs, out)
    defined, missing = read_nm(game_names + run_nm(nm, host_objs, out), underscore)
    _, game_missing = read_nm(game_names, underscore)   # what the game itself uses
    missing &= game_missing

    # the host's symbols, by the program's address
    data, funcs, fixed = {}, [], {}
    for n in sorted(missing):
        a = defines.get(n, address_of(n, syms))
        if n.startswith("host_") or n.startswith("__") or n in LIBC:   # __: the compiler's helpers (__aeabi_idiv)
            continue
        if n in DATA_IN_CODE:
            data[n] = a
        elif a is None or n.startswith("func_") or prog.is_code(a) and not n.startswith("unk_"):  # unk_ is data
            funcs.append(n)
        elif not prog.start <= a < prog.end:
            fixed[n] = a
        else:
            data[n] = a
    unlisted = unlisted_names(opts.get("program", "arcade"), funcs, data, fixed)
    if unlisted:
        sys.exit("gen_host: the game uses names that nothing defines and that port/data lists do not name. A name "
                 "lost from src/ would otherwise become a silent stub, or data read from a stub. Define it, or "
                 "list it with its reason in the file named:\n" + "\n".join(unlisted))

    # the words of the program's data that point at what the host defines; those into data left in place stay
    owners = sorted((a, n) for n, a in syms.items())
    named = set(syms.values())
    owners += [(a, None) for a in starts if a not in named]   # statics: no name to resolve
    owners.sort(key=lambda x: (x[0], x[1] is None))
    okeys = [a for a, _ in owners]

    def target(v):
        """(host symbol, offset) for the program's address v, or None when it stays."""
        if not (prog.is_code(v) or prog.is_data(v)):
            return None
        i = bisect.bisect_right(okeys, v) - 1
        if i < 0:
            return None
        a, n = owners[i]
        if n is None:
            return "static", 0
        if n in defined or n in funcs:
            return n, v - a
        if prog.is_code(v):
            return "static", 0
        return None

    # masked to the RAM's address all the same, and moved with it
    relocs, extern, statics, masked = [], set(), 0, 0
    pointers = decomp / prog.pointers
    for line in open(pointers if pointers.is_file() else decomp / "build" / prog.pointers):
        p = line.split()
        if len(p) != 2:
            continue
        at, v = int(p[0], 16), int(p[1], 16)
        if not prog.is_data(at):
            continue
        t = target(v)
        if t is None or t[0] == "static":
            statics += t is not None
            if v & RAM_MASK != v or shift:
                relocs.append((ram(at), None, ram(v)))
                masked += 1
            continue
        relocs.append((ram(at), t[0], t[1]))
        extern.add(t[0])

    c = [f"/* generated by port/tools/gen_host.py: the address words in the {prog.name} program's data that point at",
         "   what the host defines itself */", '#include "naomi_host.h"', ""]
    for n in sorted(extern):
        c.append(f"extern char {n}[];")
    c += ["", "const HOST_RELOC host_reloc[] = {"]
    for at, t, toff in sorted(relocs, key=lambda r: r[0]):
        if t is None:
            c.append(f"    {{ (char *){at:#010x}, (char *){toff:#010x} }},")
        else:
            c.append(f"    {{ (char *){at:#010x}, {t} + {toff:#x} }},")
    c += ["    { 0, 0 }", "};", ""]
    write_changed(out / "host_data.c", "\n".join(c))

    unchecked = value_stubs(decomp, prog, funcs)
    if unchecked:
        sys.exit("gen_host: the game uses the value of these stubs, which return 0; implement them, or say in "
                 "port/data/stub_values.tsv why 0 is right:\n" + "\n".join("  %s  (%s)" % u for u in unchecked))

    s = ["/* generated by port/tools/gen_host.py: library routines the port does not implement yet */",
         '#include "naomi_host.h"', ""]
    for n in funcs:
        s.append(f"int {n}( void ) {{ host_stub( \"{n}\" ) ; return 0 ; }}")
    write_changed(out / "host_stubs.c", "\n".join(s) + "\n")

    pre = "_" if "--underscore" in sys.argv else ""
    prefix = opts["prefix"] + "." if "prefix" in opts else ""
    places = sorted({**data, **fixed}.items())
    d = [f"-Wl,--defsym,{pre}{prefix}{n}={ram(a):#x}" for n, a in places]
    write_changed(out / "host_defsyms.rsp", "\n".join(d) + "\n")
    if prefix:
        write_changed(out / "host_rename.txt", "".join(f"{pre}{n} {pre}{prefix}{n}\n" for n, _ in places))
    print(f"gen_host: {len(data)} data symbols in place, {len(relocs) - masked} relocations ({statics} to statics "
          f"left), {len(fixed)} fixed buffers, {len(funcs)} stubbed routines"
          + (f", {masked} words {'moved' if shift else 'masked'} to the RAM" if masked else ""))


if __name__ == "__main__":
    main()
