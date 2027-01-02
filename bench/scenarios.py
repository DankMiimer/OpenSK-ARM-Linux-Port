#!/usr/bin/env python3
"""The engine's own in-game scenarios (fights, quests, people's days: tests/ingame_*.cpp), played on the PC without a picture, with the
port's changed copies of the engine's files and with the plain engine beside it.

  scenarios.py --engine SRC --host BUILD --data DATA --out DIR [--only 6,17-20] [--dice 4] [--jobs 12] [--again]

SRC is the OpenSK-Vita source, BUILD a build of its host tests (cmake with the preset for the PC; test_ingame_quests_parity must be
built), DATA converted game data. A scenario that misses says little by itself: fights are thrown with dice, and the plain engine misses
some too. So each is played with several dice, by both, and the table says which scenarios miss more often with the port's files.
What was played stays in DIR: a second run plays only what the changes since then touch (the whole of it, when the program changed);
--again plays everything.

Which change is it? --without "game/physics.c:5-10 app/app_grab.inc.h" (more than once if you like) plays a further program without
these changes of gles/screen.py (the numbers count the file's list there, from 0; no numbers: all of the file's)."""
import argparse
import concurrent.futures as cf
import hashlib
import json
import os
import pathlib
import re
import runpy
import subprocess
import sys
import time

REPO = pathlib.Path(__file__).resolve().parent.parent
TEST = "tests/test_ingame_quests_parity"
ALL = "1-55,60,61"
STUB = r'''#include <stdlib.h>
int kes_env(const char *n, int d) { const char *e = getenv(n); return e && *e ? atoi(e) : d; }
float kes_aspect(void) { return 960.f / 544.f; }
float kes_ui_height(void) { return 544.f; }
int kes_soft(void) { return 0; }
int kes_fps_own(void) { return 40; }
int kes_size_take(unsigned w, unsigned h) { (void)w, (void)h; return 0; }
void kes_mesh_order(void *indices, unsigned n) { (void)indices, (void)n; }
'''
DICE = '''#include <stdlib.h>
__attribute__((constructor)) static void kes_seed(void) { const char *s = getenv("SEED"); if (s && atoi(s)) s_cbt_rng ^= (u32)atoi(s) * 2654435761u; }
'''
DICE_AT = "static u32 s_cbt_rng = 0x51A9C3E7u;\n"


def numbers(text):
    out = []
    for part in text.split(","):
        lo, _, hi = part.partition("-")
        out += range(int(lo), int(hi or lo) + 1)
    return out


def left_out(text):
    out = {}
    for part in text.split():
        name, _, r = part.partition(":")
        lo, _, hi = r.partition("-")
        out.setdefault(name, set()).update(range(int(lo), int(hi or lo) + 1) if r else range(9999))
    return out


def copies(up, gen, plain, without):
    """The changed copies of the engine's files, as gles/screen.py makes them, and dice that can be set."""
    m = runpy.run_path(str(REPO / "gles/screen.py"))
    files = {} if plain else dict(m["FILES"])
    files.setdefault("combat/combat.c", [])
    for name, changes in files.items():
        text = (up / "engine" / name).read_text(encoding="utf-8")
        for i, (old, new, times) in enumerate(changes):
            if i in without.get(name, ()):
                continue
            if old is m["END"]:
                text += new
                continue
            if text.count(old) != times:
                sys.exit("%s: %r is there %d times, not %d" % (name, old.strip()[:90], text.count(old), times))
            text = text.replace(old, new)
        if name == "combat/combat.c":
            if text.count(DICE_AT) != 1:
                sys.exit("combat/combat.c: its dice are not where they were")
            text = text.replace(DICE_AT, DICE_AT + DICE)
        if name.split("/")[0] in ("gfx", "audio", "ui", "swf", "hud") or name.startswith("app/vita"):
            continue  # not in the test program
        o = gen / name
        o.parent.mkdir(parents=True, exist_ok=True)
        o.write_text(("" if plain else '#include "kes_screen.h"\n') + '#line 1 "%s"\n' % name + text, encoding="utf-8", newline="\n")


def build(up, host, out, cache, plain, without):
    gen = out / "gen"
    subprocess.run(["rm", "-rf", str(out)])
    gen.mkdir(parents=True)
    copies(up, gen, plain, without)
    cmds = subprocess.run(["ninja", "-t", "commands", TEST], cwd=host, capture_output=True, text=True, check=True).stdout.splitlines()
    link, by = cmds[-1], {}
    for c in cmds:
        m = re.search(r" -o (\S+) -c (\S+)$", c)
        if m:
            by.setdefault(m.group(2), []).append((m.group(1), c))
    extra = " -I%s -I%s/gles -I%s/engine/quest" % (gen, REPO, up)
    jobs, front = [], []
    for f in sorted(gen.rglob("*.c")):
        rel = f.relative_to(gen)
        objs = by.get(str(up / "engine" / rel))
        if not objs:
            continue
        own = [o for o in objs if o[0].startswith("tests/")]
        o, c = (own or objs)[0]
        mine = out / (str(rel).replace("/", "_") + ".o")
        c = re.sub(r" -MD .*$", "", c).replace("/usr/bin/cc ", "/usr/bin/cc" + extra + " -I%s " % (up / "engine" / rel).parent, 1)
        jobs.append("%s -w -Werror=implicit-function-declaration -o %s -c %s" % (c, mine, f))
        if own:
            link = link.replace(" " + o + " ", " %s " % mine)
        else:
            front.append(str(mine))
    (out / "stub.c").write_text(STUB)
    for c in [] if plain else [REPO / "gles/kes_talk.c", out / "stub.c"]:
        mine = out / (c.stem + ".o")
        front.append(str(mine))
        jobs.append("cc -DOSK_HOST=1 -D_GNU_SOURCE=1 -O2 -w%s -I%s/engine -I%s/shared/include -o %s -c %s" % (extra, up, up, mine, c))
    headers = hashlib.sha1(b"".join(p.read_bytes() for p in sorted((REPO / "gles").glob("*.h")) + sorted(gen.rglob("*.h")))).hexdigest()

    def compile_(job):
        src, obj = job.rsplit(" -c ", 1)[1], re.search(r" -o (\S+) -c ", job).group(1)
        key = cache / hashlib.sha1((job.replace(str(out), "OUT") + headers).encode() + pathlib.Path(src).read_bytes()).hexdigest()
        if not key.exists():
            r = subprocess.run(job, shell=True, cwd=host, capture_output=True, text=True)
            if r.returncode:
                return src, "\n".join(l for l in r.stderr.splitlines() if "error" in l)[:1500] or r.stderr[-800:]
            subprocess.run(["cp", obj, key])
        else:
            subprocess.run(["cp", key, obj])
        return src, ""

    with cf.ThreadPoolExecutor(os.cpu_count() // 2 or 1) as p:
        bad = [(s, e) for s, e in p.map(compile_, jobs) if e]
    for s, e in bad:
        print("==", s, "\n" + e)
    if bad:
        sys.exit("%d files do not compile" % len(bad))
    r = subprocess.run(["bash", "-c", link.replace("-o " + TEST, "-o %s/ingame " % out + " ".join(front))], cwd=host, capture_output=True, text=True)
    if r.returncode:
        sys.exit("linking: " + r.stderr[-1500:])
    return out / "ingame"


def play(program, n, dice, data, folder, limit):
    log = folder / ("%d_%d.log" % (n, dice))
    work = folder / ("%d_%d.d" % (n, dice))
    work.mkdir(parents=True, exist_ok=True)
    t = time.time()
    with open(log, "wb") as f:
        try:
            code = subprocess.run([str(program), "--scenario", str(n), "--data", str(data)], cwd=work, stdout=f, stderr=subprocess.STDOUT,
                                  env=dict(os.environ, SEED=str(dice)), timeout=limit).returncode
        except subprocess.TimeoutExpired:
            code = "too long"
    subprocess.run(["rm", "-rf", str(work)])
    text = log.read_text(errors="replace")
    fails = re.findall(r"^ *FAIL:? *(.*)$", text, re.M)
    if code not in (0, 1) or (code and not fails):
        fails.append("ended with %s" % code)
    return {"fails": fails, "ok": len(re.findall(r"^ *(?:PASS|ok)\b", text, re.M | re.I)), "s": round(time.time() - t)}


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for a in ("engine", "host", "data", "out"):
        p.add_argument("--" + a, required=True, type=lambda s: pathlib.Path(s).expanduser().resolve())
    p.add_argument("--only", default=ALL)
    p.add_argument("--dice", type=int, default=3)
    p.add_argument("--jobs", type=int, default=max(1, (os.cpu_count() or 2) - 2))
    p.add_argument("--limit", type=int, default=2400)
    p.add_argument("--again", action="store_true")
    p.add_argument("--without", action="append", default=[])
    a = p.parse_args()
    cache = a.out / "cache"
    cache.mkdir(parents=True, exist_ok=True)
    todo, results = [], {}
    others = {"without%d" % (i + 1): w for i, w in enumerate(a.without)}
    for who in ("port", "plain", *others):
        program = build(a.engine, a.host, a.out / who, cache, who == "plain", left_out(others.get(who, "")))
        # the program without the folder it was made in: what was played with the same one counts
        sha = hashlib.sha1(b"".join(o.read_bytes() for o in sorted((a.out / who).glob("*.o")))).hexdigest()[:12]
        known = a.out / ("played-%s-%s.json" % (who, sha))
        results[who] = (known, json.loads(known.read_text()) if known.exists() and not a.again else {})
        logs = a.out / ("logs-" + who)
        logs.mkdir(exist_ok=True)
        todo += [(who, program, n, d, logs) for n in numbers(a.only) for d in range(a.dice) if "%d_%d" % (n, d) not in results[who][1]]
        print("%s: %s %s" % (who, sha, others.get(who, "")), flush=True)
    todo.sort(key=lambda t: (t[3], t[2], t[0]))
    t0 = time.time()
    with cf.ThreadPoolExecutor(a.jobs) as pool:
        runs = {pool.submit(play, t[1], t[2], t[3], a.data, t[4], a.limit): t for t in todo}
        for i, f in enumerate(cf.as_completed(runs)):
            who, _, n, d, _ = runs[f]
            known, done = results[who]
            done["%d_%d" % (n, d)] = f.result()
            known.write_text(json.dumps(done, indent=0))
            if (i + 1) % 40 == 0:
                print("%d of %d, %d min" % (i + 1, len(todo), (time.time() - t0) / 60), flush=True)
    worse, looked = 0, {}
    for l in pathlib.Path(__file__).with_name("scenarios_known.txt").read_text(encoding="utf-8").splitlines():
        if l[:1].isdigit():
            looked.setdefault(int(l.split(" ", 1)[0]), []).append(l.split(" ", 1)[1].strip())
    print("\n%-9s %-16s %-16s %s" % ("scenario", "port misses", "plain misses", "  ".join(others)))
    for n in numbers(a.only):
        r = {w: [results[w][1]["%d_%d" % (n, d)] for d in range(a.dice)] for w in results}
        miss = {w: sum(1 for x in r[w] if x["fails"]) for w in r}
        if not any(miss.values()):
            continue
        mark = miss["port"] > miss["plain"]
        worse += mark
        print("%-9d %d of %-11d %d of %-11d %s%s" % (n, miss["port"], a.dice, miss["plain"], a.dice, "".join("%-10d" % miss[w] for w in others), "<-- look" if mark else ""))
        seen = {}
        for w in ("port", "plain"):
            for x in r[w]:
                for l in {re.sub(r"-?\d+(\.\d+)?", "N", l)[:140]: 1 for l in x["fails"]}:
                    seen.setdefault(l, {"port": 0, "plain": 0})[w] += 1
        for l, c in sorted(seen.items(), key=lambda s: s[1]["plain"] - s[1]["port"])[:5]:
            print("            %d | %d  %s" % (c["port"], c["plain"], l))
        for l in looked.get(n, ()):
            print("            looked into before: " + l)
    print("\n%d scenarios, %d dice each, %d min; %d miss more often with the port" % (len(numbers(a.only)), a.dice, (time.time() - t0) / 60, worse))
    sys.exit(1 if worse else 0)


if __name__ == "__main__":
    main()
