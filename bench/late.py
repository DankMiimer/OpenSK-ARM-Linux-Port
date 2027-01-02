"""Why did pictures come late? From the trace of a round as a player has it (trace.txt, gles/kes_trace.c): python bench/late.py FOLDER_OF_A_JOB [-v]

A picture is late when the one before it stayed on the screen for a refresh more than its turn. Three at most are on their way at once, so what
is to blame can lie a few pictures back: whoever needed longer than a turn, counted over the last four. The engine: from the time it could go on to the
next picture's end; the drawing: the thread that talks to the driver; the chip: what it has worked from one picture to the next."""
import pathlib
import sys

import numpy as np

NAMES = ("engine", "drawing", "chip", "between")


def read(f):
    with open(f) as h:
        names = h.readline().strip().split(",")
        a = np.array([[int(x) for x in l.split(",")] for l in h if l.count(",") == len(names) - 1], dtype=np.float64)
    return {k: a[:, i] for i, k in enumerate(names)}


def routes(job):
    """{route: the numbers of its pictures}"""
    out = {}
    for f in sorted(pathlib.Path(job).glob("bench_*_frames.csv")):
        with open(f) as h:
            l = [x for x in h if not x.startswith("#")]
        k = l[0].strip().split(",")
        if "kes_pic" in k:
            n = [int(float(x.split(",")[k.index("kes_pic")])) for x in l[1:] if x.strip()]
            out[f.name[6:-11]] = (n[0] + 4, n[-1]) # (the first ones come out of the loading)
    return out


def look(t, first, last):
    w = (t["picture"] >= first - 5) & (t["picture"] <= last) & (t["shown"] > 0)
    t = {k: v[w] for k, v in t.items()}
    n = len(t["picture"])
    if n < 20:
        return None
    every = np.median(t["every"])
    ms = lambda v: v / 1e3
    engine = np.r_[0, t["asked"][1:] - t["sent"][:-1]]
    drawing = t["work"]
    chip = np.r_[0, np.diff(t["chip"]) % 2**32]
    fps = (t["look"].astype(np.int64) >> 16) & 255
    turn = np.maximum(1e6 / np.maximum(fps, 1), every)
    up = t["up"].copy()
    for i in range(1, n): # two done within one refresh: the second goes up with the next
        if up[i] < up[i - 1] + 0.5 * every:
            up[i] = up[i - 1] + every
    stay = np.r_[0, np.diff(up)] / every
    late = np.where((stay > np.ceil(turn / every - 0.1) + 0.5) & (t["picture"] >= first))[0]
    over = np.stack([np.maximum(x - turn, 0) for x in (engine, drawing, chip)])
    why = np.zeros(4, int)
    rows = []
    for i in late:
        s = over[:, max(0, i - 3):i + 1].sum(1)
        j = int(s.argmax()) if s.max() > 300 else 3
        why[j] += 1
        rows.append((int(t["picture"][i]), stay[i], NAMES[j], [[round(ms(x[k]), 1) for x in (engine, drawing, chip)] for k in range(max(0, i - 3), i + 1)]))
    seconds = (up[-1] - up[5]) / 1e6
    return {"n": n - 5, "late": len(late), "why": why, "rows": rows, "fps": (n - 6) / seconds, "screen": 1e6 / every, "engine": ms(np.median(engine[5:])), "drawing": ms(np.median(drawing)), "chip": ms(np.median(chip)),
            "95": [ms(np.percentile(x[5:], 95)) for x in (engine, drawing, chip)], "clock": float(np.mean((t["look"].astype(np.int64) >> 24) & 255)), "behind": ms(np.median(t["up"] - t["asked"]))}


def show(job, much=False):
    job = pathlib.Path(job)
    if not (job / "trace.txt").exists():
        return
    t = read(job / "trace.txt")
    print("%-26s %6s %6s %6s   %-34s %-22s %-18s %5s %6s" % ("", "fps", "late", "%", "late because of", "ms, median", "ms, 19 of 20 below", "clock", "to see"))
    print("%-26s %6s %6s %6s   %7s %8s %6s %8s   %6s %7s %5s  %5s %6s %5s" % (("", "", "", "") + NAMES + ("engine", "draw", "chip") * 2))
    all_ = np.zeros(6)
    for name, (a, b) in routes(job).items():
        r = look(t, a, b)
        if not r:
            continue
        print("%-26s %6.1f %6d %6.1f   %7d %8d %6d %8d   %6.1f %7.1f %5.1f  %5.1f %6.1f %5.1f %5.0f %6.0f" % (name[:26], r["fps"], r["late"], 100 * r["late"] / r["n"], *r["why"], r["engine"], r["drawing"], r["chip"], *r["95"], r["clock"], r["behind"]))
        all_ += [r["n"], r["late"], *r["why"]]
        if much:
            for p, stay, why, x in r["rows"][:12]:
                print("      picture %d: up for %.0f refreshes, %s | engine, drawing, chip of it and the three before: %s" % (p, stay, why, "  ".join("%s %s %s" % tuple(y) for y in x[::-1])))
    if all_[0]:
        print("%-26s %6s %6d %6.2f   %7d %8d %6d %8d   the screen: %.2f a second" % ("all", "", all_[1], 100 * all_[1] / all_[0], *all_[2:], 1e6 / np.median(t["every"][t["every"] > 0])))


if __name__ == "__main__":
    for x in sys.argv[1:]:
        if x != "-v":
            print(pathlib.Path(x).name)
            show(x, "-v" in sys.argv)