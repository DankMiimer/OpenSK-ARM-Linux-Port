#!/usr/bin/env python3
"""Makes the game's data from the player's own copy of Skyrim (2011): OpenSK-Vita's converters, then what this port wants besides.
What needs nothing from each other runs side by side.

On a handheld the port's installation screen (gles/kes_install.c) runs it, with the port's folder:
  install.py look PORT                      finds the game's files in the folder and says what there is to do
  install.py run PORT --after keep|delete   does it, or goes on where it was interrupted
On a PC (the game's folder is only read):
  install.py convert SKYRIM_DATA OUT [--pvs] [--threads N]
      --pvs: also what can be seen from where in the walled cities, 40-90 minutes, some speed there

The voices are not converted: the game plays them from "Skyrim - Voices.bsa", which has to be in PORT/game or beside the data.
Python 3.6 or newer. What it prints is for the screen: a word, then its value."""
import ctypes
import os
import queue
import re
import shutil
import signal
import struct
import subprocess
import sys
import threading
import time

ROOT = os.path.dirname(os.path.abspath(__file__))
BIN = os.path.join(ROOT, "bin")
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import convert_all  # noqa: E402

FORMAT = 2  # of what this port does in its own way; higher when a new version of it wants other files
NEWER = {"moves": 1}  # steps that alone have changed since (moves: how creatures move, gait_clips.txt)
MAIN_BYTES, WORK_BYTES = 3900 << 20, 450 << 20  # the data, and what the work takes besides


class Task:
    """`secs`: seconds of one core on an RG34XX SP (Cortex-A53), what the bar and the time left go by. `cores`: how many it uses; 0 when
    it mostly waits for the card. `mb`: its memory. `outs`: what it leaves for the game, `kept`: what only later tasks want."""

    def __init__(self, name, secs, cores, mb, needs, outs="", text="", kept=""):
        self.name, self.secs, self.cores, self.mb, self.needs = name, secs, cores, mb, needs.split()
        self.outs, self.kept, self.text = outs.split(), kept.split(), text
        self.stage = name.split(".")[0]
        self.format = convert_all.STAGE_FORMAT.get(self.stage, 1) if self.stage in convert_all.STAGES else FORMAT + NEWER.get(name, 0)


WORLDS = "world.tamriel world.worlds world.interiors"
WORLDS2 = "world2.tamriel world2.worlds world2.interiors"
ACTORS = "actors actors.npc actors.static"
TASKS = [Task(*x) for x in (
    ("records", 27, 1, 490, "", "records.osk actor_records.osk bookpics.osk", "Items, people, dialogue", "actors_meshes_needed.txt actors_static_needed.txt actors_variants.txt wardrobe_needed.txt"),
    ("scripts", 11, 1, 410, "", "scripts.osk", "Scripts"),
    ("questai", 15, 1, 455, "", "quest_ai.osk", "Quests"),
    ("env", 38, 1, 200, "", "env.osk roomenv.osk sky.osk stars.osk stars_tex.osk skyfx.osk", "Weather, sky and stars", "env_textures_needed.txt"),
    ("land", 10, 1, 150, "", "landhide.osk lights.osk", "Land"),
    ("variants", 8, 1, 150, "", "mesh_variants.txt", "Models"),
    ("world.tamriel", 14, 1, 920, "variants", "", "The world", "meshes_needed.txt textures_needed.txt .work/keys.osk .work/walk_tamriel.txt"),
    ("world.worlds", 43, 1, 500, "variants", "", "The world's cities and caves", "worlds_meshes_needed.txt worlds_textures_needed.txt logs/worlds_list.txt .work/walk_worlds.txt"),
    ("world.interiors", 19, 1, 480, "variants", "", "The insides of houses and dungeons", "interiors_meshes_needed.txt interiors_textures_needed.txt .work/walk_interiors.txt"),
    ("anims", 153, 4, 200, "", "anims.osk", "Animations"),
    ("anims.turn", 12, 1, 60, "", "anims_turn.osk", "Animations"),
    ("anims.more", 12, 1, 150, "", "ragdoll.osk fpcam.osk", "Animations"),
    ("horses", 9, 1, 100, "", "horses.osk", "Horses"),
    ("werewolf", 12, 1, 150, "anims", "werewolf.osk", "Werewolves"),
    ("killmoves", 18, 1, 200, "", "killmoves.osk", "Finishing moves"),
    ("moves", 8, 1, 250, "killmoves", "", "Finishing moves"),
    ("tails", 6, 1, 150, "anims anims.turn horses", "tails.osk", "Animations"),
    ("actors", 18, 2, 350, "anims", "actors.osk", "People and creatures", "actors_textures_referenced.txt"),
    ("actors.npc", 192, 4, 350, "anims records", "actors_npc.osk actors_npc_tex.osk", "People and creatures"),
    ("actors.static", 30, 2, 200, "records", "actors_static.osk actors_static_tex.osk", "Weapons and shields"),
    ("player", 30, 1, 200, "", "player_anims.osk player_skin.osk player_moves.osk arrows.osk bows.osk combatsnd.osk", "The player", "player_textures_referenced.txt"),
    ("doors", 68, 1, 440, "variants", "doors.osk picked.osk", "Doors", "doors_textures_needed.txt"),
    ("signs", 5, 1, 250, "doors " + WORLDS, "", "Signs that swing"),
    ("meshes", 583, 4, 370, WORLDS + " records env actors player doors", "meshes.osk textures.osk", "Models and textures of the world"),
    ("world2.tamriel", 18, 1, 920, "meshes world.tamriel", "world_tamriel.osk", "The world"),
    ("world2.worlds", 46, 1, 500, "meshes world.tamriel", "worlds.osk", "The world's cities and caves"),
    ("world2.interiors", 19, 1, 480, "meshes", "interiors.osk", "The insides of houses and dungeons"),
    ("waters", 4, 1, 150, WORLDS2, "cellwater.osk", "Rivers and lakes"),
    ("lodblk", 110, 4, 250, WORLDS, "meshes_lodblk.osk", "Distant land", "lodblk_needed.txt"),
    ("collision", 45, 3, 200, WORLDS + " records", "collision.osk", "Collision", ".work/still.txt"),
    ("physics", 6, 1, 370, "collision " + WORLDS, "physics.osk", "Loose things"),
    ("navmesh", 22, 1, 620, "world.worlds world2.interiors", "navmesh.osk navroute.osk", "Where people can walk"),
    ("chargen", 22, 2, 250, "anims", "chargen.osk chargen_tex.osk", "Character creation"),
    ("wardrobe", 18, 2, 250, "records player chargen meshes " + ACTORS, "wardrobe.osk wardrobe_tex.osk", "Clothes and armour"),
    ("audio", 33, 4, 500, "", "sounds.osk music.osk voices.osk soundscape.osk", "Sounds and music"),
    ("effects", 4, 1, 150, "", "emittance.osk", "Light effects"),
    ("effects.magic", 57, 1, 460, "records anims meshes", "particles.osk particles_tex.osk magicfx.osk magicfx_tex.osk", "Fire, smoke and magic"),
    ("effects.snow", 84, 1, 750, "meshes " + WORLDS2, "effpal.osk snow.osk snow_tex.osk", "Snow"),
    ("ui", 4, 1, 150, "", "hud.osk menus.osk racemenu.osk", "Menus"),
    ("ui.movies", 25, 1, 150, "", " ".join(m + e for m in convert_all.UI_MOVIES for e in (".oswf", ".oswz")) + " skillsky.osk map.osk", "Menus"),
    ("ui.items", 30, 1, 250, "variants meshes chargen " + ACTORS, "ui_records.osk menu_meshes.osk menu_textures.osk menu_lock.osk menu_lock_tex.osk menu_books.osk "
     "menu_books_tex.osk menu_notes.osk menu_notes_tex.osk menu_particles.osk", "Things in the menus"),
    ("worldmap", 9, 1, 300, "meshes lodblk world2.tamriel", "worldmap.osk", "World map"),
    ("lodsnow", 13, 1, 250, "meshes lodblk", "lodsnow.osk", "Snow on the mountains"),
    ("occmesh", 12, 1, 400, "meshes variants", "occmesh.osk", "What hides what"),
    ("actorlod", 243, 4, 370, "player wardrobe " + ACTORS, "actorlod.osk", "People far away"),
    ("atsolid", 10, 3, 400, "meshes env player wardrobe lodblk effects.magic ui.items " + ACTORS, "atsolid.osk", "Leaves and grass"),
    ("textail", 6, 0, 100, "meshes actors.npc actors.static", "textures_tail.osk", "Textures"),
)]
BY_NAME = {t.name: t for t in TASKS}
# Steps that are only some of what an upstream stage does in one go: which ones, counted as Converter.par gets them
PARTS = {"anims": (0,), "anims.turn": (1,), "anims.more": (2, 3), "actors": (0,), "actors.npc": (1,), "actors.static": (2,), "effects": (0,), "effects.snow": (1,),
         "effects.magic": (2,), "ui": (0, 1, 2), "ui.movies": (3, 4, 5, 6), "ui.items": (7, 8)}
AFTER = {t.name: [u for u in TASKS if t.name in u.needs] for t in TASKS}
WALL = 1000  # seconds all of it takes there


def path_after(t, known={}):
    """seconds from the start of `t` to the end when nothing has to wait for a free core"""
    if t.name not in known:
        known[t.name] = max(1, t.secs) / max(0.5, min(t.cores, 3.2)) + max([path_after(u) for u in AFTER[t.name]] or [0])
    return known[t.name]

GAME = ("Skyrim.esm", "Update.esm", "Skyrim - Animations.bsa", "Skyrim - Interface.bsa", "Skyrim - Meshes.bsa", "Skyrim - Misc.bsa",
        "Skyrim - Sounds.bsa", "Skyrim - Textures.bsa", "Update.bsa")
VOICES = r"skyrim - voices.*\.bsa$"
CITIES = "0x1A26F 0x1691D 0x16BB4 0x16D71 0x37EDF".split()  # Whiterun, Windhelm, Riften, Markarth, Solitude


class Stop(Exception):
    """what the player is told"""


def say(word, *value):
    print(word, *value, flush=True)


# ------------------------------------------------------------------------------------------------------ the game's files
def place_of(name):
    """where a file of the game belongs, None: not needed. Add-ons and mods stay where they are and are not used."""
    low = name.lower()
    for g in GAME:
        if low == g.lower():
            return g
    if re.match(VOICES, low):
        return name
    if re.match(r"(skyrim|update)_[^.]+\.(strings|dlstrings|ilstrings)$", low):
        return os.path.join("Strings", name)
    if re.match(r"translate_[a-z_]+\.txt$", low):
        return os.path.join("Interface", name)
    return None


def film(src, data, put):
    try:
        os.makedirs(data, exist_ok=True)
        if os.path.isfile(src):
            put(src, os.path.join(data, "intro.bik"))
    except OSError as e:
        print("no film before the title:", e.strerror)


def gather(port, game):
    """However the player put them there (the whole folder Skyrim, its Data, or the files alone; on a card that does not tell
    Data from data they are among the port's own): what is needed goes to PORT/game. That is a new name, nothing is copied."""
    special = False
    for folder, dirs, files in os.walk(port):
        depth = os.path.relpath(folder, port).count(os.sep) + (folder != port)
        dirs[:] = [d for d in dirs if depth < 5 and not (depth == 0 and d in ("install", "cache", "licenses")) and not d.startswith(".")]
        for name in files:
            if name.lower() == "bgs_logo.bik":  # the film before the title: played as it is
                film(os.path.join(folder, name), os.path.join(port, "data"), os.replace)
            special |= bool(re.match(r"skyrim - (textures|meshes)\d\.bsa$", name.lower()))
            at = place_of(name)
            if not at:
                continue
            src, dst = os.path.join(folder, name), os.path.join(game, at)
            try:
                if os.path.exists(dst) and os.path.getsize(dst) == os.path.getsize(src):
                    continue
                os.makedirs(os.path.dirname(dst), exist_ok=True)
                os.replace(src, dst)
            except OSError as e:
                raise Stop("%s could not be moved to %s: %s" % (src, game, e.strerror))
    return special


def whole_bsa(path):
    """does the archive reach as far as its own table says?"""
    size = os.path.getsize(path)
    with open(path, "rb") as f:
        magic, version, at, flags, folders, files = struct.unpack("<4s5I", f.read(24))
        if magic != b"BSA\0":
            return False
        if version != 104:
            raise Stop("%s belongs to the Special Edition. This needs Skyrim of 2011." % os.path.basename(path))
        f.seek(at)
        table = f.read(folders * 16)
        if len(table) < folders * 16:
            return False
        end = 0
        for i in range(folders):
            count = struct.unpack_from("<I", table, i * 16 + 8)[0]
            if flags & 1:
                f.read((f.read(1) or b"\0")[0])
            records = f.read(count * 16)
            if len(records) < count * 16:
                return False
            for _, length, offset in struct.iter_unpack("<QII", records):
                end = max(end, offset + (length & 0x3FFFFFFF))
    return end <= size


def whole_esm(path):
    size = os.path.getsize(path)
    with open(path, "rb") as f:
        head = f.read(24)
        if head[:4] != b"TES4":
            return False
        at = 24 + struct.unpack_from("<I", head, 4)[0]
        while at < size:
            f.seek(at)
            head = f.read(24)
            if len(head) < 24 or head[:4] != b"GRUP":
                return False
            at += struct.unpack_from("<I", head, 4)[0]
    return at == size


def names_in(folder):
    return os.listdir(folder) if os.path.isdir(folder) else []


def language(game):
    """the language of the texts: the only one there is, or English"""
    whole = {}
    for n in names_in(os.path.join(game, "Strings")):
        m = re.match(r"skyrim_([^.]+)\.(\w+)$", n, re.I)
        if m:
            whole.setdefault(m.group(1).lower(), set()).add(m.group(2).lower())
    found = [x for x in convert_all.LANGUAGES if len(whole.get(x.lower(), ())) == 3]
    return ("English" if "English" in found else found[0]) if found else None


def check(game, special=False):
    """everything there, and whole? Else what the player has to do"""
    if not os.path.isfile(os.path.join(game, "Skyrim.esm")):
        raise Stop("Copy your Skyrim files into the folder %s.|On your PC, Steam shows them: right-click Skyrim, Manage, Browse local files. "
                   "Copy the folder Data from there.|It has to be Skyrim of 2011, not the Special Edition." % (os.path.basename(os.path.dirname(game)) or "opensk"))
    lang = language(game)
    missing = [n for n in GAME if not os.path.isfile(os.path.join(game, n))]
    if not any(re.match(VOICES, n, re.I) for n in names_in(game)):
        missing.append("Skyrim - Voices.bsa")
    if not lang:
        missing.append("the folder Strings")
    if not any(re.match(r"translate_%s\w*\.txt$" % (lang or ""), n, re.I) for n in names_in(os.path.join(game, "Interface"))):
        missing.append("the folder Interface")
    if missing and special:
        raise Stop("These are the files of the Special Edition. This needs Skyrim of 2011.")
    if missing:
        raise Stop("Some of Skyrim's files are missing. Copy these as well, from Skyrim's folder Data on your PC:|" + ", ".join(missing))
    for n in sorted(names_in(game)):
        path = os.path.join(game, n)
        if os.path.isfile(path):
            try:
                whole = whole_esm(path) if n.lower().endswith(".esm") else whole_bsa(path) if n.lower().endswith(".bsa") else True
            except (struct.error, IndexError):
                whole = False
            if not whole:
                raise Stop("%s was not copied to its end, or is damaged. Copy it again." % n)
    return lang


# ----------------------------------------------------------------------------------------------------------- how far it is
class State:
    """PORT/data/install.txt: what the player chose, and how far it is. Skyrim.sh reads it too."""

    def __init__(self, data):
        self.path, self.data, self.v = os.path.join(data, "install.txt"), data, {}
        try:
            with open(self.path) as f:
                self.v = dict(line.split(None, 1) for line in f.read().splitlines() if " " in line)
        except OSError:
            pass

    def set(self, **v):
        self.v.update({k: str(x) for k, x in v.items()})
        os.makedirs(self.data, exist_ok=True)
        with open(self.path + ".tmp", "w", newline="\n") as f:
            f.writelines("%s %s\n" % x for x in sorted(self.v.items()))
            f.flush()
            os.fsync(f.fileno())
        os.replace(self.path + ".tmp", self.path)

    def drop(self, name):
        if self.v.pop(name, None) is not None:
            self.set()


def format_now():
    return "%d.%d" % (FORMAT, sum(convert_all.STAGE_FORMAT.values()) + sum(NEWER.values()))


def size_of(path):
    try:
        return os.path.getsize(path)
    except OSError:
        return -1


def mark_of(data, name):
    return os.path.join(data, ".stages", name + ".done")


def is_done(data, t):
    mark = mark_of(data, t.name)
    return os.path.isfile(mark) and convert_all.stage_format_done(mark) >= t.format and all(size_of(os.path.join(data, f)) > 0 for f in t.outs)


def to_do(data):
    """the steps that are missing, and what follows from them"""
    todo = {t.name for t in TASKS if not is_done(data, t)}
    before = None
    while before != todo:
        before = set(todo)
        todo |= {u.name for name in before for u in AFTER[name]}
        todo |= {t.name for t in TASKS if t.name not in todo and any(u.name in todo for u in AFTER[t.name]) and any(size_of(os.path.join(data, f)) < 0 for f in t.kept)}
    return todo


def left(data):
    """seconds still to go"""
    todo = [BY_NAME[n] for n in to_do(data)]
    return int(max([WALL * sum(t.secs for t in todo) / sum(t.secs for t in TASKS)] + [path_after(t) for t in todo])) if todo else 0


def bytes_in(folder):
    total = 0
    for at, _, files in os.walk(folder):
        total += sum(max(0, size_of(os.path.join(at, f))) for f in files)
    return total


def space(data):
    """bytes still wanted on the card"""
    return max(WORK_BYTES, MAIN_BYTES + WORK_BYTES - bytes_in(data)) if to_do(data) else 0


def memory(swap=True):
    """MB a program can still get"""
    v = {}
    with open("/proc/meminfo") as f:
        for line in f:
            v[line.split(":")[0]] = int(line.split()[1])
    return (v.get("MemAvailable", v.get("MemFree", 0) + v.get("Cached", 0)) + (v.get("SwapFree", 0) if swap else 0)) // 1024


LITTLE = 1150  # MB: with less the largest steps are ended by the system
SWAP = 1024  # MB


# ------------------------------------------------------------------------------------------------------------ the work
def as_root(*args):
    sudo = [] if os.geteuid() == 0 else (os.environ.get("ESUDO") or "sudo -n").split()
    try:
        return subprocess.run(sudo + list(args), stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.STDOUT).returncode == 0
    except OSError:
        return False


class Swap:
    """What does not fit into the memory of a small handheld goes, while the installation runs, into a file on the game's card; into one on
    the system's own where the kernel wants none on this kind of card (many refuse exFAT); or it is packed, in the memory itself (zram).
    Never through a loop device: under pressure that froze a handheld for good."""

    def __init__(self, folder):
        self.first, self.on = os.path.join(folder, "swap"), None

    def places(self):
        yield self.first
        seen = set()
        with open("/proc/mounts") as f:
            for line in f:
                dev, at, kind, how = line.split()[:4]
                if kind in ("ext3", "ext4") and "rw" in how.split(",") and dev not in seen:
                    seen.add(dev)
                    yield os.path.join(at.replace("\\040", " "), "skyrim-install.swap")

    @staticmethod
    def used():
        with open("/proc/swaps") as f:
            return [x.split("  ")[0].split("\t")[0].replace("\\040", " ").strip() for x in f.read().splitlines()[1:]]

    def take(self, path, mb):
        if as_root("dd", "if=/dev/zero", "of=" + path, "bs=1M", "count=%d" % mb):  # (written, not just reserved: swap wants no holes)
            as_root("chmod", "600", path)
            if as_root("mkswap", path) and as_root("swapon", path):
                return True
        as_root("rm", "-f", path)
        return False

    def make(self):
        if self.on:
            return
        say("step", 0, 0, "This handheld has little memory: a swap file helps out until it is done.")
        for path in self.places():
            try:
                if shutil.disk_usage(os.path.dirname(path)).free < (SWAP + 500) << 20 or not self.take(path, 4):  # a small one shows whether it is taken
                    continue
            except OSError:
                continue
            as_root("swapoff", path)
            if self.take(path, SWAP):
                self.on = path
                break
        else:
            if not os.path.isdir("/sys/block/zram0"):
                as_root("modprobe", "zram")
            if "/dev/zram0" not in self.used() and as_root("sh", "-c", "echo 1 > /sys/block/zram0/reset; echo %dM > /sys/block/zram0/disksize" % SWAP):
                if as_root("mkswap", "/dev/zram0") and as_root("swapon", "-p", "100", "/dev/zram0"):
                    self.on = "/dev/zram0"
        print("install: swap: %s, memory now %d MB" % (self.on or "none to be had", memory()), file=sys.stderr, flush=True)

    def end(self):
        used = self.used()
        if self.on == "/dev/zram0" and as_root("swapoff", self.on):
            as_root("sh", "-c", "echo 1 > /sys/block/zram0/reset")
        for path in self.places():  # also one from a run that was cut off
            if path in used:
                as_root("swapoff", path)
            if os.path.exists(path):
                as_root("rm", "-f", path)
        self.on = None


class Awake:
    """Hours without a button: the system must not go to sleep over it."""

    def __init__(self):
        self.path, self.child = None, None
        if os.path.isdir("/var/run/battery-saver"):  # KNULLI
            try:
                with open("/var/run/battery-saver/skyrim-install.pause", "w") as f:
                    self.path = f.name
            except OSError:
                pass
        if os.path.isdir("/run/systemd/system") and shutil.which("systemd-inhibit"):
            self.child = subprocess.Popen(["systemd-inhibit", "--what=idle:sleep", "--who=Skyrim", "--why=The installation is running", "sleep", "infinity"],
                                          stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    def end(self):
        if self.path:
            os.remove(self.path)
        if self.child:
            self.child.terminate()


class Side(convert_all.Converter):
    """One step at work: upstream's converter with a log of its own, its programs in Work's hands."""

    def __init__(self, work, task, log):
        threads = str(work.threads) if work.threads else ""
        super().__init__({"data": work.game, "out": work.data, "bin": BIN, "lists": os.path.join(ROOT, "tools", "oskc", "lists"), "view": "",
                          "ffmpeg": "", "lang": work.lang, "extra_voices": False, "threads": threads})
        self.work, self.task, self.log = work, task, log
        self.parts = PARTS.get(task.name)

    def par(self, *jobs):
        """What upstream does at the same time is done one after the other: how much runs side by side is Work's to say. Of a stage that is
        cut into steps only this step's part."""
        parts, self.parts = self.parts, None
        for job in [jobs[i] for i in parts] if parts else jobs:
            job(self)

    def scratch(self, name):
        return super().scratch(self.task.name + "-" + name)  # (steps of one stage at the same time)

    def call(self, args, stdout=None):
        args = [str(a) for a in args]
        self.echo("+ " + " ".join(args))
        try:
            return self.work.program(self.task, args, stdout or self.log, self.log)
        except OSError as e:
            self.cannot_run(args[0], e)
            return 127

    def run_tee(self, path, *args):
        try:
            with open(path, "wb") as f:
                self.run(*args, stdout=f)
        finally:
            self.echo("\n".join(self.read_lines(path)))

    def tool(self, name, *args):
        self.run(self.t(name), *args)

    # what upstream does in one go, and what is this port's own
    def world(self, *args):
        self.tool("osk-world", "--lang", self.lang, "--data", self.data, *args)

    def part_land(self):
        for a, name in ("--land-hide", "landhide.osk"), ("--lights", "lights.osk"):
            self.world(a, self.o(name + ".tmp"))
            self.publish(name)

    def part_variants(self):
        self.world("--mesh-variants", self.o("mesh_variants.txt.tmp"))
        self.publish("mesh_variants.txt")

    WHICH = {"tamriel": ("world_tamriel.osk", "--world", "Tamriel", "--whole"), "interiors": ("interiors.osk", "--all-interiors"),
             "worlds": ("worlds.osk", "--all-worlds", "--exclude-worlds", "CWTestHold,CWSiegeTestWorld,FXLightWorldSpace,TestMeganWorld,Tamriel")}

    def first(self, which):
        """which models and textures the worlds want: their sizes are not known yet"""
        name, args = self.WHICH[which][0], self.WHICH[which][1:]
        args += ("--keys", "--walk", self.w + "/walk_" + which + ".txt", "--out", self.o(name + ".tmp"))
        if which == "worlds":
            self.run_tee(self.o("logs/worlds_list.txt"), self.t("osk-world"), "--lang", self.lang, "--data", self.data, *args)
        else:
            self.world(*args)
        if which == "tamriel":
            os.replace(self.o(name + ".tmp"), self.w + "/keys.osk")
        else:
            os.remove(self.o(name + ".tmp"))

    def second(self, which):
        """the worlds, with the models' real sizes"""
        name, args = self.WHICH[which][0], self.WHICH[which][1:]
        S = self.scratch("world2_" + which)
        shutil.copyfile(self.o("mesh_variants.txt"), S + "/mesh_variants.txt")
        args += ("--exclude-pak", self.w + "/keys.osk") if which == "worlds" else ()
        self.world(*(args + ("--mesh-pak", self.o("meshes.osk"), "--out", S + "/" + name)))
        os.replace(S + "/" + name, self.o(name))
        self.rmtree(S)

    def __getattr__(self, name):
        for start, do in ("part_world_", self.first), ("part_world2_", self.second):
            if name.startswith(start):
                return lambda: do(name[len(start):])
        raise AttributeError(name)

    def walks(self):
        """the order in which models and textures are first wanted when one walks through the world: so they lie on the card"""
        return [x for n in ("tamriel", "worlds", "interiors") for x in ("--walk", self.w + "/walk_" + n + ".txt")]

    def part_moves(self):
        """killmoves.osk: getting up on Odahviing, for both; the beat of a dragon's wing to its left and right; how creatures move"""
        S = self.scratch("moves")
        a, man, dragon = "meshes/actors/", "meshes/actors/character/character assets/skeleton.hkx", "meshes/actors/dragon/character assets/skeleton.hkx"
        ride = a + "sharedkillmoves/human&dragon/paired_dragonmount.hkx"
        with open(S + "/pairs.txt", "w", newline="\n") as f:
            f.write("skeleton %s\nproject %s DefaultMale.txt %scharacter\n" % (man, man, a))
            f.write("skeleton %s\nproject %s DragonProject.txt %sdragon\n" % (dragon, dragon, a))
            for side in "left", "right":
                f.write("anim %s %sdragon/animations/ground_wingswipe%s.hkx\n" % (dragon, a, side))
            for line in open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "gait_clips.txt")):  # how creatures move
                if line[0] == "#":
                    continue
                kind, project, *clips = line.split()
                bones = "%s%s/character assets/skeleton.hkx" % (a, kind)
                f.write("skeleton %s\nproject %s %s.txt %s%s\n" % (bones, bones, project, a, kind))
                for c in clips:
                    path = "%s%s/animations/%s.hkx" % (a, kind, c.rstrip("*="))
                    f.write("" if c[-1] == "=" else "anim %s %s\n" % (bones, path))
                    f.write("mirrored %s %s\n" % (bones, path) if c[-1] in "*=" else "")
            f.write("paired |%s|%s|%scharacter/animations/killmoves/dragonmount.hkx\n" % (man, ride, a))
            f.write("paired 2_|%s|%s|%sdragon/animations/killmoves/2_dragonmount.hkx\n" % (dragon, ride, a))
        self.tool("osk-anim", "convert", self.data + "/Skyrim - Animations.bsa", S + "/pairs.osk", S + "/pairs.md", S + "/pairs.txt")
        convert_all.merge_paks(self.o("killmoves.osk.tmp"), [self.o("killmoves.osk"), S + "/pairs.osk"])
        self.publish("killmoves.osk")
        self.rmtree(S)

    def part_signs(self):
        """doors.osk: the signs of shops and inns in parts, with their weights and hinges (osk_hangs.cpp)"""
        S = self.scratch("signs")
        self.tool("osk-hangs", self.data, S + "/hangs.osk", *[self.o(n + "meshes_needed.txt") for n in ("", "worlds_", "interiors_")])
        convert_all.merge_paks(self.o("doors.osk.tmp"), [self.o("doors.osk"), S + "/hangs.osk"])
        self.publish("doors.osk")
        self.rmtree(S)

    def part_pvs(self):
        merge = []
        os.makedirs(self.w + "/pvs", exist_ok=True)
        for c in CITIES:
            path = self.w + "/pvs/" + c + ".osk"
            merge += ["--merge", path]
            if not os.path.isfile(path):
                self.tool("osk-pvs", "--data", self.out + "/", "--world", c, "--out", path, "--threads", self.work.threads or os.cpu_count(), "--cpu")
        self.tool("osk-pvs", *(merge + ["--out", self.o("pvs.osk")]))


class Work:
    def __init__(self, game, data, threads=0, pc=False):
        self.game, self.data, self.lang, self.threads, self.pc = game, data, language(game), threads, pc
        self.swap = None if pc else Swap(ROOT)
        self.alone = False  # one step at a time
        self.lock, self.children, self.ending = threading.Lock(), set(), False
        self.todo, self.running, self.took, self.meant, self.at = set(), {}, 0.0, 0.0, 0.0
        self.cores = threads or os.cpu_count() or 1

    # programs
    def program(self, task, args, out, err):
        with self.lock:
            if self.ending:
                return -signal.SIGTERM
            t = time.time()
            # its threads (oskc/util.cpp): what runs side by side shares the cores, and each more of them takes memory
            env = None if self.pc and not self.threads else dict(os.environ, OSKC_JOBS=str(max(1, min(self.cores, self.threads or self.cores, int(task.cores)))))
            p = subprocess.Popen(args, stdout=out, stderr=err, stdin=subprocess.DEVNULL, env=env)
            self.children.add(p)
        try:  # what the longest chain of steps waits for goes first
            os.setpriority(os.PRIO_PROCESS, p.pid, min(19, os.getpriority(os.PRIO_PROCESS, 0) + self.running.get(task.name, (0, 0))[1]))
        except OSError:
            pass
        _, st, use = os.wait4(p.pid, 0)
        rc = p.returncode = -os.WTERMSIG(st) if os.WIFSIGNALED(st) else os.WEXITSTATUS(st)
        with self.lock:
            self.children.discard(p)
            with open(os.path.join(self.data, "logs", "times.txt"), "a") as f:
                f.write("%-17s %-14s %6.1f s, %6.1f s of a core, %4d MB\n" % (task.name, os.path.basename(args[0]), time.time() - t, use.ru_utime + use.ru_stime, use.ru_maxrss // 1024))
        return rc

    def end(self):
        with self.lock:
            self.ending = True
            for p in self.children:
                p.terminate()

    def failed(self, log, rc):
        text = ""
        try:
            with open(log, encoding="utf-8", errors="replace") as f:
                text = f.read()[-6000:]
        except OSError:
            pass
        if shutil.disk_usage(self.data).free < 60 << 20 or "No space left" in text:
            raise Stop("The card is full. Make some room on it, then start again: it goes on from here.")
        if rc == -signal.SIGKILL:
            raise MemoryError
        last = [x for x in text.splitlines() if x.strip() and not x.startswith(("+ ", "convert_all: "))][-1:]
        raise Stop("This step did not work.|%s|The file %s tells more." % (last[0][:300] if last else "", os.path.relpath(log, os.path.dirname(self.data))))

    # steps
    def job(self, task, over):
        path, rc = os.path.join(self.data, "logs", task.name + ".log"), 0
        with open(path, "w", encoding="utf-8", errors="replace", newline="\n") as log:
            try:
                c = Side(self, task, log)
                mine = task.stage not in convert_all.STAGES or "." in task.name and task.name not in PARTS
                getattr(c, "part_" + task.name.replace(".", "_") if mine else "stage_" + task.stage)()
                for f in task.outs + task.kept:
                    if size_of(os.path.join(self.data, f)) <= 0:
                        log.write("%s is missing\n" % f)
                        rc = 1
                if not rc:
                    with open(mark_of(self.data, task.name), "w", newline="\n") as f:
                        f.write("format %d\n" % task.format)
            except convert_all.StageFail as e:
                rc = e.rc or 1
            except BaseException as e:
                log.write("%s: %s\n" % (type(e).__name__, e))
                rc = -signal.SIGKILL if isinstance(e, MemoryError) else 1
        for d in os.listdir(os.path.join(self.data, ".work")):
            if d.startswith(task.name + "-"):
                shutil.rmtree(os.path.join(self.data, ".work", d), ignore_errors=True)
        over.put((task, rc, path))

    def pick(self, room):
        """the next step to start beside those at work, or None"""
        ready = [BY_NAME[n] for n in self.todo if n not in self.running and not any(x in self.todo for x in BY_NAME[n].needs)]
        now = [BY_NAME[n] for n in self.running]
        if now and self.alone:
            return None
        for t in sorted(ready, key=lambda t: -path_after(t)):
            if not now or (sum(x.mb for x in now) + t.mb <= room and sum(max(0.5, x.cores) for x in now) + t.cores / 4 < self.cores * 1.25):
                return t
        return None

    def language(self):
        """another language: everything anew"""
        path, now = os.path.join(self.data, ".stages", "language"), self.lang + "\n"
        try:
            with open(path) as f:
                was = f.read()
        except OSError:
            was = now
        if was != now:
            for t in TASKS:
                if os.path.isfile(mark_of(self.data, t.name)):
                    os.remove(mark_of(self.data, t.name))
        with open(path, "w", newline="\n") as f:
            f.write(now)

    def everything(self):
        for d in ".stages", ".work", "logs":
            os.makedirs(os.path.join(self.data, d), exist_ok=True)
        self.language()
        self.todo, self.running, self.ending = to_do(self.data), {}, False
        for name in "opensk_manifest.txt", "etc2.txt":
            if self.todo and os.path.isfile(os.path.join(self.data, name)):
                os.remove(os.path.join(self.data, name))
        for name in self.todo:
            if os.path.isfile(mark_of(self.data, name)):
                os.remove(mark_of(self.data, name))
        over, room, bad = queue.Queue(), memory(swap=False) - 100, None
        while self.todo and not (bad and not self.running):
            t = None if bad else self.pick(room)
            if t:
                first = max([path_after(BY_NAME[n]) for n in self.running] or [0])
                self.running[t.name] = (time.time(), 0 if path_after(t) >= first else 5 if path_after(t) >= first / 2 else 9)
                threading.Thread(target=self.job, args=(t, over), daemon=True).start()
                self.tick()
                continue
            try:
                t, rc, log = over.get(timeout=3)
            except queue.Empty:
                self.tick()
                continue
            self.took += time.time() - self.running.pop(t.name)[0]
            if rc and not bad:
                bad = (log, rc)
                self.end()
            elif not rc:
                self.todo.discard(t.name)
                self.meant += t.secs
            self.tick()
        if bad:
            self.failed(*bad)
        self.manifest()
        shutil.rmtree(os.path.join(self.data, ".work"), ignore_errors=True)
        self.tick()

    def manifest(self):
        """what the engine compares with what it reads (engine/app/data_check.c), and what tells the renderer of the textures' kind"""
        with open(os.path.join(self.data, "etc2.txt"), "w", newline="\n") as f:
            f.write("The textures of the paks in this folder are ETC2 (osk_etc2.cpp).\n")
        path, needed = os.path.join(self.data, "opensk_manifest.txt"), [s for s in convert_all.STAGES if s not in convert_all.OPTIONAL_STAGES]
        with open(path + ".tmp", "w", newline="\n") as f:
            f.write("# OpenSK-Vita converted data. Derived from your copy of Skyrim: for your own use, never share it.\n")
            f.write("made %s\nconverters %s\nskyrim_esm_bytes %d\ncomplete yes\n" % (time.strftime("%Y-%m-%d %H:%M:%S"), convert_all.build_id(BIN), os.path.getsize(os.path.join(self.game, "Skyrim.esm"))))
            f.writelines("format %s %d\n" % (s, convert_all.STAGE_FORMAT.get(s, 1)) for s in needed)
            files = {x for s in convert_all.STAGES for x in convert_all.stage_outs(s, False) if x.endswith((".osk", ".oswf", ".oswz"))} | {"letters.osk"}
            f.writelines("file %s %d\n" % (x, size_of(os.path.join(self.data, x))) for x in sorted(files) if size_of(os.path.join(self.data, x)) > 0)
        os.replace(path + ".tmp", path)

    # the bar
    def tick(self):
        now, total = time.time(), sum(t.secs for t in TASKS)
        self.began = getattr(self, "began", now)
        ref = WALL * self.meant / total
        slow = (now - self.began + 200) / (ref + 200)  # how this handheld compares, once some of it is done
        part = 0.0
        for n, (start, _) in list(self.running.items()):
            t = BY_NAME[n]
            x = (now - start) / max(1.0, 1.6 * slow * t.secs / max(1, min(t.cores, self.cores)))
            part += t.secs * (x if x < 0.8 else 1 - 0.2 / (1 + (x - 0.8) * 5))
        slow = min(slow, (now - self.began + 200) / (ref + WALL * part / total + 200))
        rest = sum(BY_NAME[n].secs for n in self.todo) - part
        self.at = max(self.at, 100 * (1 - rest / total))
        wait = [path_after(BY_NAME[n]) - (now - self.running[n][0] if n in self.running else 0) for n in self.todo]
        if self.running:
            say("step", len(TASKS) - len(self.todo) + 1, len(TASKS), BY_NAME[max(self.running, key=lambda n: path_after(BY_NAME[n]))].text)
        say("at", "%.1f" % self.at, int(max([WALL * rest / total] + wait) * slow))

    def until_done(self):
        """what the system ended for want of memory gets a second try, with a swap file and one step at a time"""
        for again in range(3):
            if self.swap and (again or memory() < LITTLE):
                self.swap.make()
            try:
                return self.everything()
            except MemoryError:
                print("install: a step was ended for want of memory", file=sys.stderr, flush=True)
                if self.pc or again == 2:
                    break
                self.alone, self.threads = True, 1 if again else 2
        raise Stop("This handheld has too little free memory for this step. Restart it, then start Skyrim before anything else: it goes on from here.")

# ------------------------------------------------------------------------------------------------------------- the commands
def battery():
    base = "/sys/class/power_supply"
    for n in names_in(base):
        try:
            v = {}
            for k in ("type", "capacity", "status"):
                with open(os.path.join(base, n, k)) as f:
                    v[k] = f.read().strip()
            if v["type"] == "Battery":
                return int(v["capacity"]), v["status"] in ("Charging", "Full", "Not charging")
        except (OSError, ValueError):
            pass
    return None, True


def leftovers():
    """programs of a run whose screen was ended by force"""
    for p in names_in("/proc"):
        if p.isdigit() and int(p) not in (os.getpid(), os.getppid()):
            try:
                with open("/proc/%s/cmdline" % p, "rb") as f:
                    args = f.read().decode("utf-8", "replace").split("\0")
                if args[0].startswith(BIN + os.sep) or any(a in (os.path.join(ROOT, "scripts", "convert_all.py"), os.path.abspath(__file__)) for a in args[1:3]):
                    os.kill(int(p), signal.SIGKILL)
            except (OSError, IndexError):
                pass


def look(port):
    game, data = os.path.join(port, "game"), os.path.join(port, "data")
    state = State(data)
    seconds = left(data)
    say("playable", int(seconds == 0 or "finished" in state.v))
    say("begun", int(os.path.isdir(os.path.join(data, ".stages"))))
    say("renew", int("finished" in state.v))
    say("after", state.v.get("after", "keep"))
    say("left", seconds)
    if seconds == 0 and os.path.isfile(os.path.join(data, "opensk_manifest.txt")):  # cut off at the very end
        state.set(finished=format_now())
        return say("done", 1)
    check(game, gather(port, game))
    for f in names_in(BIN):  # a copy over the network forgets which files are programs
        if not os.access(os.path.join(BIN, f), os.X_OK):
            try:
                os.chmod(os.path.join(BIN, f), 0o755)
            except OSError:
                raise Stop("The programs in opensk/install/bin may not be run from this card.")
    need = space(data)
    need += SWAP << 20 if need and memory() < LITTLE else 0
    free = shutil.disk_usage(data if os.path.isdir(data) else port).free + max(0, size_of(os.path.join(ROOT, "swap")))
    if free < need:
        raise Stop("There is too little room on the card: %.1f GB are free, %.1f GB are needed.|The installation needs more than the game has in the end." % (free / 1e9, need / 1e9))
    level, charging = battery()
    if level is not None and not charging:
        say("note", "Battery at %d %%. Better connect the charger." % level)
    say("ready", 1)


def run(port, after):
    game, data = os.path.join(port, "game"), os.path.join(port, "data")
    os.makedirs(data, exist_ok=True)
    leftovers()
    state = State(data)
    state.set(after=after)
    state.drop("finished")
    check(game, gather(port, game))
    say("playable", 0)
    work = Work(game, data)
    work.swap.end()

    def stop(*_):
        raise SystemExit(1)
    signal.signal(signal.SIGTERM, stop)
    signal.signal(signal.SIGHUP, stop)
    awake = Awake()
    try:
        work.until_done()
    finally:
        signal.signal(signal.SIGTERM, signal.SIG_IGN)
        if work.children:
            work.end()
            os.killpg(os.getpgrp(), signal.SIGTERM)  # (what those have started, too)
            time.sleep(0.5)
            leftovers()
        work.swap.end()
        awake.end()
    if after == "delete":  # but for the voices: the game plays them from there
        for n in names_in(game):
            path = os.path.join(game, n)
            if os.path.isdir(path):
                shutil.rmtree(path, ignore_errors=True)
            elif not re.match(VOICES, n, re.I):
                os.remove(path)
    state.set(finished=format_now())
    os.sync()


def main(argv):
    what = argv[0] if argv else ""
    os.environ.pop("OSKC_PLUGINS", None)
    if what == "format":
        return say(format_now())
    if what == "convert" and len(argv) >= 3:
        game, data, more = os.path.abspath(argv[1]), os.path.abspath(argv[2]), argv[3:]
        os.makedirs(data, exist_ok=True)
        check(game)
        film(os.path.join(game, "Video", "BGS_Logo.bik"), data, shutil.copyfile)
        if "--pvs" in more:
            t = BY_NAME["pvs"] = Task("pvs", 9000, 4, 500, WORLDS2, "pvs.osk", "What can be seen from where")
            TASKS.append(t)
            AFTER["pvs"] = []
            for n in t.needs:
                AFTER[n].append(t)
        Work(game, data, int(more[more.index("--threads") + 1]) if "--threads" in more else 0, pc=True).until_done()
        return say("end", "ok")
    if len(argv) < 2 or what not in ("look", "run"):
        sys.exit(__doc__)
    port = os.path.abspath(argv[1])
    if what == "look":
        return look(port)
    os.nice(5)
    try:
        os.setpgrp()
        ctypes.CDLL(None).prctl(1, signal.SIGTERM, 0, 0, 0)  # PR_SET_PDEATHSIG: not without the screen
    except (OSError, AttributeError):
        pass
    run(port, "delete" if "delete" in argv[2:] else "keep")
    say("end", "ok")

if __name__ == "__main__":
    try:
        main(sys.argv[1:])
    except Stop as e:
        say("error", e)
        sys.exit(1)
    except KeyboardInterrupt:
        sys.exit(130)
