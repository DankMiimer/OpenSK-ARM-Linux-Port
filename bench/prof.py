#!/usr/bin/env python3
"""prof.py PROGRAM PROF.TXT [--thread NAME] [--top 40] [--under FUNCTION]: a table of what KES_PROF has written (gles/kes_prof.c).
PROGRAM is the one before strip. "self": the time in the function, "all": with everything it calls (as far as the frames can be followed)."""
import argparse
import bisect
import collections
import struct
import subprocess
import sys


def symbols(path):
    b = open(path, "rb").read()
    shoff, = struct.unpack_from("<Q", b, 0x28)
    shentsize, shnum, shstr = struct.unpack_from("<HHH", b, 0x3A)
    phoff, = struct.unpack_from("<Q", b, 0x20)
    phentsize, phnum = struct.unpack_from("<HH", b, 0x36)
    sec = [struct.unpack_from("<IIQQQQIIQQ", b, shoff + i * shentsize) for i in range(shnum)]
    load = []
    for i in range(phnum):
        t, _, off, va, _, size = struct.unpack_from("<IIQQQQ", b, phoff + i * phentsize)
        if t == 1:
            load.append((off, off + size, va - off))
    out = []
    for s in sec:
        if s[1] != 2:
            continue
        names = sec[s[6]][4]
        for o in range(s[4], s[4] + s[5], 24):
            name, info, _, _, value, size = struct.unpack_from("<IBBHQQ", b, o)
            if info & 15 == 2 and value:
                out.append((value, size, b[names + name:b.index(b"\0", names + name)].decode()))
    out.sort()
    return out, load


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("program")
    p.add_argument("prof")
    p.add_argument("--thread")
    p.add_argument("--top", type=int, default=40)
    p.add_argument("--everything", action="store_true", help="loading as well, not only what was recorded of the routes")
    p.add_argument("--under", help="only what was called from this function")
    p.add_argument("--lines", help="where in this function, with the program's own line numbers")
    p.add_argument("--addr2line", default="wsl.exe -d Ubuntu aarch64-linux-gnu-addr2line" if sys.platform == "win32" else "aarch64-linux-gnu-addr2line")
    a = p.parse_args()
    syms, load = symbols(a.program)
    starts = [s[0] for s in syms]
    maps, names, samples, rec = [], {}, [], False
    for l in open(a.prof, encoding="utf-8", errors="replace"):
        if l[0] == "T":
            _, tid, name = l.rstrip("\n").split(" ", 2)
            names[int(tid)] = name
        elif l[0] == "M":
            w = l[2:].split()
            lo, hi = (int(x, 16) for x in w[0].split("-"))
            maps.append((lo, hi, int(w[2], 16), w[5] if len(w) > 5 else "?", "x" in w[1]))
        else:
            w = l.split()
            rec |= l[0] == "+"
            samples.append((int(w[0]), [int(x, 16) for x in w[1:]], l[0] == "+"))
    samples = [s[:2] for s in samples if s[2] or a.everything or not rec]
    maps.sort()
    mstart = [m[0] for m in maps]
    memo = {}

    def name(pc):
        if pc in memo:
            return memo[pc]
        i = bisect.bisect_right(mstart, pc) - 1
        r = "?"
        if i >= 0 and pc < maps[i][1]:
            lo, _, off, path, _ = maps[i]
            r = "[%s]" % path.rsplit("/", 1)[-1]
            if path.endswith("/opensk"):
                f = pc - lo + off
                for o, e, d in load:
                    if o <= f < e:
                        k = bisect.bisect_right(starts, f + d) - 1
                        if k >= 0 and f + d < syms[k][0] + max(syms[k][1], 4):
                            r = syms[k][2]
                        break
        memo[pc] = r
        return r

    def own_address(pc):
        i = bisect.bisect_right(mstart, pc) - 1
        f = pc - maps[i][0] + maps[i][2]
        return next((f + d for o, e, d in load if o <= f < e), 0)

    if a.lines:
        at = collections.Counter()
        for _, pcs in samples:
            for i, x in enumerate(pcs):
                if name(x - 4 * (i > 0)) == a.lines:
                    at[own_address(x - 4 * (i > 0))] += 1
                    break
        path = a.program if sys.platform != "win32" else subprocess.run(["wsl.exe", "-d", "Ubuntu", "wslpath", "-a", a.program.replace("\\", "/")], capture_output=True, text=True).stdout.strip()
        keys = list(at)
        out = subprocess.run(a.addr2line.split() + ["-f", "-e", path], input="\n".join(hex(x) for x in keys), capture_output=True, text=True).stdout.split("\n")
        by = collections.Counter()
        for x, f, l in zip(keys, out[::2], out[1::2]): # (the function it was written in, if it has been built into this one)
            by[l.split(" ")[0].strip().rsplit("/", 1)[-1] + ("" if f.strip().split(".")[0] == a.lines.split(".")[0] else "  " + f.strip())] += at[x]
        n = sum(by.values())
        print("%s: %d samples" % (a.lines, n))
        for l, k in by.most_common(a.top):
            print("  %5.1f%%  %s" % (100 * k / n, l))
        return

    per = collections.Counter(t for t, _ in samples)
    whole = len(samples)
    print("%d samples" % whole)
    for t, n in per.most_common(12):
        print("  %-16s %6d %5.1f%%" % (names.get(t, "?"), n, 100 * n / whole), t)
    for t, n in per.most_common(12):
        if a.thread and a.thread not in (names.get(t, "?"), str(t)) or not a.thread and n < 0.04 * whole:
            continue
        own, incl, m = collections.Counter(), collections.Counter(), 0
        for s, pcs in samples:
            if s != t:
                continue
            f = [name(pcs[0])] + [name(x - 4) for x in pcs[1:]]
            f = [x for i, x in enumerate(f) if x != "?" or i == 0]
            if a.under:
                if a.under not in f:
                    continue
                f = f[:f.index(a.under) + 1]
            m += 1
            own[f[0]] += 1
            for x in set(f):
                incl[x] += 1
        print("\n%s (%d): %d samples%s" % (names.get(t, "?"), t, m, " under " + a.under if a.under else ""))
        print("  %-44s %6s %6s      %-44s %6s" % ("by self", "self", "all", "by all", "all"))
        for (x, k), (y, j) in zip(own.most_common(a.top), incl.most_common(a.top)):
            print("  %-44s %5.1f%% %5.1f%%      %-44s %5.1f%%" % (x[:44], 100 * k / m, 100 * incl[x] / m, y[:44], 100 * j / m))


if __name__ == "__main__":
    main()