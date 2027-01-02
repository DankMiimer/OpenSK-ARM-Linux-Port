#!/usr/bin/env python3
"""The test bench: one command from the PC (the handheld's half is runner.sh).

  bench.py setup DEVICE                         the scripts go to the handheld
  bench.py put DEVICE NAME=FILE ...             programs
  bench.py run DEVICE -p A,B [-r ROUTES] ...    plays routes of the engine's with each, in turn, and compares them
  bench.py script DEVICE -p A FILE ...          plays a script (docs/VITA_AUTOMATION.md), its "shot NAME" are the pictures
  bench.py walk DEVICE -p A FILE ...            starts it as a player does and presses buttons (walks/menus.txt), with pictures on the way
  bench.py micro DEVICE -p A                    what a draw costs the processor there, by what changes between two (gles/kes_micro.c)
  bench.py show RESULT ...                      the table again

A program can come with settings of its own: -p v2,v2+KES_AA=0,v2+gfx_governor.txt=0 compares those.

Two ways to run routes. "cost" gives every run the very same work: a fixed step, a fixed size, nothing that adapts. What counts are the
milliseconds of a picture: of the game's thread, of the drawing thread and of the graphics chip. All three have to stay under 16.7 for
60 pictures a second, 25 for 40. "play" is what a player gets: real time, and everything adapts.
Handhelds are described in devices.json next to this file (devices.example.json); that file stays on your PC."""
import argparse
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tarfile
import threading
import time

import numpy as np

import late

HERE = pathlib.Path(__file__).resolve().parent


class Ssh:
    def __init__(self, c):
        self.c, self.folder = c, c["folder"]
        own = pathlib.Path(os.environ.get("SystemRoot", "")) / "System32/OpenSSH/ssh.exe" # Windows' own: the one of Git Bash fails now and then
        self.base = [str(own) if os.name == "nt" and own.exists() else "ssh", "-o", "BatchMode=yes", "-o", "ConnectTimeout=8", "-o", "ServerAliveInterval=10"] + c.get("options", []) + [c["host"]]

    def run(self, line, data=None, check=True, timeout=900):
        for again in range(12):
            r = subprocess.run(self.base + [line], input=data, capture_output=True, timeout=timeout)
            if r.returncode != 255: # ssh's own: the network was away for a moment
                break
            time.sleep(5)
        if check and r.returncode:
            raise SystemExit("%s: %s\n%s" % (self.c["host"], line[:120], (r.stdout + r.stderr).decode(errors="replace")[-800:]))
        return r.stdout

    def write(self, files):  # {path under the folder: bytes}, in this order
        import io
        b = io.BytesIO()
        with tarfile.open(fileobj=b, mode="w:gz", compresslevel=1) as t:
            for name, data in files.items():
                i = tarfile.TarInfo(name)
                i.size, i.mode, i.mtime = len(data), 0o755, int(time.time())
                t.addfile(i, io.BytesIO(data))
        self.run("mkdir -p '%s' && tar xzf - -C '%s'" % (self.folder, self.folder), b.getvalue())

    def clean(self, names):
        """an earlier round of the same name may have left something: its results would be taken for the new ones"""
        if "yes" in self.alive():
            raise SystemExit("a round is still running there")
        self.run("cd '%s' && rm -f jobs/stop && for n in %s; do rm -rf jobs/$n results/$n; done" % (self.folder, " ".join(names)))

    def begin(self):
        once = "%x" % time.time_ns() # (asked twice when the answer was lost: started once all the same)
        self.run("cd '%s' && { [ \"$(cat begun 2>/dev/null)\" = %s ] || { echo %s > begun; rm -f front.log; (setsid nohup bash '%s' > front.log 2>&1 < /dev/null &) ; } ; }"
                 % (self.folder, once, once, self.c["front"]))

    def done(self, names):
        out = self.run("cd '%s/results' 2>/dev/null && for n in %s; do [ -f $n/done ] && echo \"$n $(cat $n/done)\"; done; true" % (self.folder, " ".join(names))).decode()
        return dict(l.split(" ", 1) for l in out.splitlines() if " " in l)

    def alive(self):
        return self.run("p=$(cat '%s/runner.pid' 2>/dev/null); [ -n \"$p\" ] && kill -0 $p 2>/dev/null && echo yes; tail -n 3 '%s/front.log'" % (self.folder, self.folder), check=False).decode()

    def busy(self): # the runner, or what puts the menu back behind it
        return "yes" in self.alive() or "yes" in self.run("pgrep -f '[%s]%s' > /dev/null && echo yes" % (self.c["front"][0], self.c["front"][1:]), check=False).decode()

    def fetch(self, name, to):
        data = self.run("cd '%s/results' && tar czf - '%s'" % (self.folder, name))
        import io
        with tarfile.open(fileobj=io.BytesIO(data)) as t:
            t.extractall(to, filter="data")
        self.run("rm -rf '%s/results/%s'" % (self.folder, name))

    def names(self, start):
        return sorted(set(self.run("cd '%s' && ls jobs results | grep '^%s-[0-9]' ; true" % (self.folder, start)).decode().split()))

    def finish(self):
        for _ in range(60):
            if "front: ended" in self.run("cat '%s/front.log'" % self.folder, check=False).decode():
                break
            time.sleep(2)
        print(self.run("cat '%s/front.log'" % self.folder, check=False).decode().strip())


class Share:
    """A folder in the network, and "Skyrim Bench" running on the handheld: started there by hand."""
    def __init__(self, c):
        self.folder = pathlib.Path(c["folder"])

    def write(self, files):
        for name, data in files.items():
            to = self.folder / name
            to.parent.mkdir(parents=True, exist_ok=True)
            part = to.with_name(to.name + ".part")
            part.write_bytes(data)
            part.replace(to)

    def clean(self, names):
        for n in names:
            for where in "jobs", "results":
                shutil.rmtree(self.folder / where / n, ignore_errors=True)

    def begin(self):
        if not self.alive():
            print('Waiting for "Skyrim Bench" to be started on the handheld (Ports).', flush=True)

    def done(self, names):
        r = {}
        for n in names:
            try:
                r[n] = (self.folder / "results" / n / "done").read_text().strip()
            except OSError:
                pass
        return r

    def alive(self):
        return "yes" if (self.folder / "runner.pid").exists() else ""

    def busy(self): # it is there all the time and takes what comes
        return False

    def fetch(self, name, to):
        shutil.copytree(self.folder / "results" / name, to / name, dirs_exist_ok=True)
        shutil.rmtree(self.folder / "results" / name, ignore_errors=True)

    def names(self, start):
        return sorted({p.name for w in ("jobs", "results") for p in (self.folder / w).glob(start + "-[0-9]*")})

    def finish(self):
        pass


def device(name):
    f = HERE / "devices.json"
    if not f.exists():
        raise SystemExit("devices.json is missing: see devices.example.json")
    all_ = json.loads(f.read_text(encoding="utf-8"))
    c = {**all_.get("all", {}), **all_[name]}
    return c, (Share if c["kind"] == "share" else Ssh)(c)


def lf(p):
    return pathlib.Path(p).read_bytes().replace(b"\r\n", b"\n")


def setup(a):
    c, d = device(a.device)
    files = {"runner.sh": lf(HERE / "runner.sh"), "wait.py": lf(HERE / "wait.py"), "grab.py": lf(HERE / "grab.py"),
             "Skyrim.sh": lf(HERE.parent / "port" / "Skyrim.sh"),
             "settings.sh": lf(HERE.parent / "port" / "settings.sh")}
    if c.get("front_from"):
        files[c["front"]] = lf(HERE / c["front_from"])
    d.write(files)
    print("the scripts are there")


def put(a):
    _, d = device(a.device)
    for x in a.programs:
        name, path = x.split("=", 1)
        d.write({"programs/" + name: pathlib.Path(path).read_bytes()})
        print(name, "is there")


def routes_of(c, want):
    """name of a folder (perf60), or names of routes with or without the number before them, separated by commas"""
    bench = pathlib.Path(c["engine"]) / "bench"
    out = []
    for w in want.split(","):
        if (bench / ("routes_" + w)).is_dir():
            out += sorted((bench / ("routes_" + w)).glob("*.route"))
            continue
        found = [p for f in ("routes_perf60", "routes_intense", "routes", "routes_mq_world", "routes_full") for p in sorted((bench / f).glob("*.route")) if w in p.stem]
        own = sorted((HERE / "routes").glob("*%s*.route" % w))
        if not found and not own:
            raise SystemExit("no route " + w)
        out.append((own + found)[0])
    return out


class Turn:
    """One round at a time on a handheld: who comes later waits until those before are done. A file for each, touched while it lives."""
    def __init__(self, out):
        self.folder = out.parent / ".waiting"
        self.folder.mkdir(parents=True, exist_ok=True)
        self.file = self.folder / ("%d-%d" % (time.time_ns(), os.getpid()))
        self.file.write_text(out.name)
        self.stop = threading.Event()
        threading.Thread(target=self.live, daemon=True).start()

    def live(self):
        while not self.stop.wait(10):
            self.file.write_text(self.file.read_text())

    def before(self):
        names = []
        for f in sorted(self.folder.iterdir()):
            if f.name >= self.file.name:
                break
            try:
                if time.time() - f.stat().st_mtime > 120: # (ended without a word)
                    f.unlink()
                else:
                    names.append(f.read_text())
            except OSError:
                pass
        return names

    def wait(self, d):
        said = None
        while True:
            names = self.before()
            if not names and d.busy():
                names = ["a round that runs there"]
            if not names:
                return
            if names != said:
                print("waiting for", ", ".join(names), flush=True)
                said = names
            time.sleep(10)

    def done(self):
        self.stop.set()
        self.file.unlink(missing_ok=True)


def send(a, c, d, jobs, out):
    """jobs: [(name, [lines of job.txt], {files})]"""
    out.mkdir(parents=True, exist_ok=True)
    turn = Turn(out)
    try:
        turn.wait(d)
        send_now(d, jobs, out)
    finally:
        turn.done()


def send_now(d, jobs, out):
    d.clean([j[0] for j in jobs])
    for name, lines, files in jobs:
        d.write({"jobs/%s/files/%s" % (name, k): v for k, v in files.items()} | {"jobs/%s/job.txt" % name: ("\n".join(lines) + "\n").encode()})
        d.write({"jobs/%s/ready" % name: b"1\n"})
    d.begin()
    wait_for([j[0] for j in jobs], d, out)


def wait_for(left, d, out):
    quiet, t0 = 0, time.time()
    while left:
        time.sleep(4)
        for n, how in d.done(left).items():
            d.fetch(n, out)
            left.remove(n)
            print("%5.0f s  %-28s %s" % (time.time() - t0, n, how), flush=True)
            quiet = 0
        if left and "yes" not in d.alive():
            quiet += 1
            if isinstance(d, Ssh) and quiet > 12:
                print("the runner is gone:", d.alive().strip())
                break
    d.finish()
    return not left


def collect(a):
    """a round this PC no longer waits for"""
    c, d = device(a.device)
    out = pathlib.Path(c.get("results", HERE / "results")) / a.device / a.name
    out.mkdir(parents=True, exist_ok=True)
    wait_for(d.names(a.name), d, out)
    show_one(out)


def common(a):
    lines = ["data " + a.data, "seconds %d" % a.seconds]
    for s in a.set or []:
        lines.append("set " + s)
    return lines


def files_of(a):
    files = {}
    for f in a.file or []:
        k, v = f.split("=", 1)
        files[k] = (pathlib.Path(v[1:]).read_bytes() if v.startswith("@") else (v.replace("\\n", "\n") + "\n").encode())
    return files


def label(p):  # NAME+KES_X=1+file.txt=0 as the name of a folder
    return re.sub(r"[^A-Za-z0-9._]+", "_", p.replace("KES_", "").replace(".txt", "")).strip("_")


def variant(p, lines, files):
    """a program, and settings that only this one gets: NAME+KES_X=1 (the environment), NAME+gov_auto.txt=0 (a file)"""
    name, *more = p.split("+")
    lines, files = ["program " + name] + lines, dict(files)
    for m in more:
        k, v = m.split("=", 1)
        if re.match(r"(KES|OSK)_", k):
            lines = [x for x in lines if not x.startswith("set %s=" % k)] + ["set " + m]
        else:
            files[k] = v.replace(";", "\n").encode() + b"\n"
    return lines, files


def run(a):
    c, d = device(a.device)
    programs, paths = a.programs.split(","), routes_of(c, a.routes)
    text = ""
    for p in paths:
        t = lf(p).decode()
        t = re.sub(r"(?m)^dt .*$", "dt %.7f" % (1 / a.step) if a.mode == "cost" else "dt 0", t)
        if a.short:
            t = re.sub(r"(?m)^duration (\S+)", lambda m: "duration %g" % min(float(m[1]), a.short), t)
        text += t + "\n"
    lines, files = common(a), {"route.txt": text.encode()}
    if a.mode == "cost":
        files["graphics.txt"] = b"quality %d\nlimit %s\nrate 1\n" % (a.quality, b"60" if a.steady else b"none")
        if not a.steady:
            files["gov_auto.txt"] = b"0\n" # nothing is left out
        lines += ["clocks full", "set KES_BENCH=1", "set KES_SIZE=%d" % (a.size or 100), "set KES_AA=%d" % (0 if a.edges == 0 else 4)]
    else:
        files["graphics.txt"] = b"quality %d\nlimit %s\nrate 1\n" % (a.quality, a.limit.encode())
        lines.append("set KES_TRACE=@DATA@/trace.txt")
        if a.size: # without, it is the program that chooses, as for a player
            lines.append("set KES_SIZE=%d" % a.size)
        if a.edges is not None:
            lines.append("set KES_AA=%d" % (4 if a.edges else 0))
    lines.append("set KES_READY=1") # a player has seen the title before, and the programs are fetched meanwhile
    lines.append("set KES_STATS=60")
    if a.shots:
        files["route_shots.txt"] = a.shots.replace(",", "\n").encode() + b"\n"
    files |= files_of(a)
    if a.prof:
        lines.append("set KES_PROF=@DATA@/prof.txt")
    order = []
    for k in range(a.rounds):
        order += [(p, k) for p in (programs if k % 2 == 0 else programs[::-1])]
    jobs = [("%s-%02d-%s-%d" % (a.name, i, label(p), k), *variant(p, lines, files)) for i, (p, k) in enumerate(order)]
    out = pathlib.Path(a.out or c.get("results", HERE / "results")) / a.device / a.name
    if out.exists():
        shutil.rmtree(out)
    send(a, c, d, jobs, out)
    (out / "run.json").write_text(json.dumps({k: v for k, v in vars(a).items() if k != "do"}, indent=1))
    show_one(out)


def script(a):
    c, d = device(a.device)
    lines, files = common(a), {"script.txt": lf(a.script), "graphics.txt": b"quality %d\nlimit %s\nrate 1\n" % (a.quality, a.limit.encode())} | files_of(a)
    if a.saves:
        lines.append("saves " + a.saves.replace(",", " "))
    lines.append("set KES_STATS=60")
    jobs = [("%s-%02d-%s-0" % (a.name, i, label(p)), *variant(p, lines, files)) for i, p in enumerate(a.programs.split(","))]
    out = pathlib.Path(a.out or c.get("results", HERE / "results")) / a.device / a.name
    if out.exists():
        shutil.rmtree(out)
    send(a, c, d, jobs, out)
    print(out)


BUTTONS = {"select": 1, "l3": 2, "r3": 4, "start": 8, "up": 0x10, "right": 0x20, "down": 0x40, "left": 0x80, "lt": 0x100, "rt": 0x200, "lb": 0x400, "rb": 0x800,
           "y": 0x1000, "b": 0x2000, "a": 0x4000, "x": 0x8000}


def black_but(f):
    """is there anything to be seen in this picture (P6)"""
    return max(f.read_bytes().split(b"\n", 3)[3], default=0) > 24


def eye_told(out):
    """The engine notes every 900 pictures how bright the scene is; -1: it was not measured, and then dark places go black."""
    for f in sorted(out.glob("*/log.txt")):
        v = re.findall(r"auto-exposure luma (-?[\d.]+)", f.read_text(errors="replace"))
        if sum(x.startswith("-") for x in v) * 2 > len(v):
            print("NO EYE: the brightness of the scene is not measured,", f.parent.name)


def walk(a):
    c, d = device(a.device)
    steps = []
    for l in lf(a.script).decode().splitlines():
        w = l.split("#")[0].split()
        if w and w[0] == "press":  # names, several at once with +
            w[1] = "%x" % sum(BUTTONS[b] for b in w[1].split("+"))
        if w:
            steps.append(" ".join(w))
    lines, files = common(a), {"walk.txt": ("\n".join(steps) + "\n").encode(), "graphics.txt": b"quality %d\nlimit %s\nrate 1\n" % (a.quality, a.limit.encode())} | files_of(a)
    if a.saves:
        lines.append("saves " + a.saves.replace(",", " "))
    lines.append("set KES_STATS=60")
    jobs = [("%s-%02d-%s-0" % (a.name, i, label(p)), *variant(p, lines, files)) for i, p in enumerate(a.programs.split(","))]
    out = pathlib.Path(a.out or c.get("results", HERE / "results")) / a.device / a.name
    if out.exists():
        shutil.rmtree(out)
    send(a, c, d, jobs, out)
    eye_told(out)
    for f in sorted([*out.glob("*/shot_*.ppm"), *out.glob("*/grab_*.ppm")]):
        if not black_but(f):
            print("BLACK:", f.parent.name, f.name)  # (the title of the RG DS was, for a whole version, and was taken for a fault of the pictures)
    print(out)


def micro(a):
    c, d = device(a.device)
    jobs = [("%s-%02d-%s-0" % (a.name, i, label(p)), *variant(p, common(a) + ["clocks full", "set KES_MICRO=1"], files_of(a))) for i, p in enumerate(a.programs.split(","))]
    out = pathlib.Path(a.out or c.get("results", HERE / "results")) / a.device / a.name
    if out.exists():
        shutil.rmtree(out)
    send(a, c, d, jobs, out)
    for f in sorted(out.glob("*/log.txt")):
        print("\n" + f.parent.name)
        print("\n".join(l[7:] for l in f.read_text(errors="replace").splitlines() if l.startswith("micro: ") and "extensions" not in l))


# ---- numbers ----
COLS = [("kes_game_us", 1e-3, "game"), ("kes_draw_us", 1e-3, "draw"), ("kes_chip_us", 1e-3, "chip"), ("kes_all_us", 1e-3, "all cpu"), ("frame_ms", 1, "frame"), ("draw_calls", 1, "draws"),
        ("triangles", 1e-3, "k tris"), ("kes_size", 1, "size"), ("kes_edges", 1, "edges")]


def read(f):
    with open(f, encoding="utf-8") as h:
        first = h.readline()
        while first.startswith("#"):
            first = h.readline()
        names = first.strip().split(",")
        rows = [[float(x) if x not in ("", "nan") else 0.0 for x in l.strip().split(",")] for l in h if l.strip() and not l.startswith("#")]
    n = min(map(len, rows)) if rows else 0
    return {k: np.array([r[i] for r in rows]) for i, k in enumerate(names[:n])}


def load(out):
    """{route: {program: [run, ...]}}"""
    r = {}
    for j in sorted(p for p in out.iterdir() if p.is_dir()):
        m = re.match(r".*-\d\d-(.+)-\d+$", j.name)
        for f in sorted(j.glob("bench_*_frames.csv")):
            r.setdefault(f.name[6:-11], {}).setdefault(m[1] if m else j.name, []).append(read(f))
    return r


def show_one(out):
    data = load(out)
    if not data:
        print("no numbers in", out)
        return
    programs = sorted({p for v in data.values() for p in v}, key=lambda p: min(j.name for j in out.iterdir() if "-%s-" % p in j.name))
    info = json.loads((out / "run.json").read_text()) if (out / "run.json").exists() else {}
    play = info.get("mode") == "play"
    print("\n%s: %s" % (out.name, "as a player has it" if play else "the same work for all, milliseconds of a picture"))
    head = ["frame", "game", "draw", "chip", "all cpu", "draws", "k tris"] if not play else ["fps", "low 5%", "game", "draw", "chip", "size", "edges", "draws"]
    print("%-26s %-16s" % ("", "") + "".join("%9s" % h for h in head) + "     slowest 5%: game draw chip")
    total = {}
    for route, v in data.items():
        for p in programs:
            runs = v.get(p)
            if not runs:
                continue
            n = min(len(x["frame_ms"]) for x in runs)
            at = {label: np.mean([x[c][1:n] * k for x in runs], axis=0) for c, k, label in COLS if c in runs[0]}
            means = {k: float(np.mean(w)) for k, w in at.items()}
            if play:
                t = np.concatenate([x["frame_ms"][1:] for x in runs])
                sec = [1000 * len(w) / w.sum() for x in runs for w in np.array_split(x["frame_ms"][1:], max(1, int(x["frame_ms"].sum() / 1000)))]
                means["fps"], means["low 5%"] = 1000 * len(t) / t.sum(), float(np.percentile(sec, 5))
            spread = {k: float(np.ptp([np.mean(x[c][1:n]) * f for x in runs])) for c, f, k in COLS if c in runs[0]}
            total.setdefault(p, []).append((means, spread))
            print("%-26s %-16s" % (route[:26], p[-16:]) + "".join("%9.1f" % means.get(h, 0) for h in head)
                  + "     %15.1f %4.1f %4.1f" % tuple(np.percentile(at[k], 95) if k in at else 0 for k in ("game", "draw", "chip")))
    print()
    for p in programs:
        m = {h: np.mean([x[0].get(h, 0) for x in total[p]]) for h in head}
        print("%-26s %-16s" % ("all", p[-16:]) + "".join("%9.1f" % m[h] for h in head))
    if play:
        for j in sorted(p for p in out.iterdir() if (p / "trace.txt").exists()):
            print("\n" + j.name)
            late.show(j)
    if len(programs) > 1 and not play:
        a = total[programs[0]]
        for p in programs[1:]:
            b = total[p]
            if len(a) != len(b):
                continue
            line = []
            for h in head:
                diff = np.mean([y[0].get(h, 0) - x[0].get(h, 0) for x, y in zip(a, b)])
                noise = np.mean([max(x[1].get(h, 0), y[1].get(h, 0)) for x, y in zip(a, b)]) / np.sqrt(len(a))
                line.append("%+.2f±%.2f" % (diff, noise))
            print("%-26s %-16s" % ("against " + programs[0][:16], p[-16:]) + "".join(" %11s" % x for x in line))


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    s = p.add_subparsers(required=True)
    q = s.add_parser("setup"); q.add_argument("device"); q.set_defaults(do=setup)
    q = s.add_parser("put"); q.add_argument("device"); q.add_argument("programs", nargs="+"); q.set_defaults(do=put)
    for name, do in (("run", run), ("script", script), ("walk", walk), ("micro", micro)):
        q = s.add_parser(name)
        q.add_argument("device")
        q.add_argument("-p", "--programs", required=True)
        q.add_argument("-n", "--name", default=name)
        q.add_argument("-o", "--out")
        q.add_argument("-q", "--quality", type=int, default=10)
        q.add_argument("--steady", action="store_true", help="in cost mode: with the rules of the limit 60 (what is left out); KES_DRAWS=1 for as much as there ever is")
        q.add_argument("-l", "--limit", default="auto")
        q.add_argument("-s", "--set", action="append", help="KES_X=VALUE")
        q.add_argument("-f", "--file", action="append", help="NAME=TEXT or NAME=@FILE, into the data folder")
        q.add_argument("--data", default="data")
        q.add_argument("--seconds", type=int, default=900)
        q.set_defaults(do=do)
        if do is run:
            q.add_argument("-r", "--routes", default="perf60")
            q.add_argument("-m", "--mode", choices=["cost", "play"], default="cost")
            q.add_argument("-k", "--rounds", type=int, default=2)
            q.add_argument("--step", type=float, default=40, help="pictures to a second of the game's (cost)")
            q.add_argument("--short", type=float, default=0, help="at most so many of its seconds a route")
            q.add_argument("--size", type=int, help="percent; cost mode: 100 if not said, play: what the program chooses")
            q.add_argument("--edges", type=int, help="1 smooth, 0 not; as --size")
            q.add_argument("--shots", help="numbers of frames")
            q.add_argument("--prof", action="store_true")
        elif do in (script, walk):
            q.add_argument("script")
            q.add_argument("--saves")
    q = s.add_parser("collect"); q.add_argument("device"); q.add_argument("name"); q.set_defaults(do=collect)
    q = s.add_parser("show"); q.add_argument("results", nargs="+"); q.set_defaults(do=lambda a: [show_one(pathlib.Path(x)) for x in a.results])
    a = p.parse_args()
    a.do(a)


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    main()