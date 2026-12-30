#!/usr/bin/env bash
# The port as it is handed out: OUT.zip with Skyrim.sh and the folder opensk. The player copies their own Skyrim files into the folder, and
# the first start makes the game's data from them. PortMaster takes the same file (folder autoinstall/). There is nothing of the game in it.
#   bash tools/package.sh ENGINE PROGRAM CONVERTERS OUT.zip [PICTURES]
# ENGINE: the checkout of OpenSK-Vita, PROGRAM: from build_gles.sh (with the folder licenses beside it), CONVERTERS: the folder of tools/build_converters.sh for ARM64.
# PICTURES: a folder of your own with cover.png or .jpg and screenshot.png or .jpg. An older version's settings, saves and data stay.
set -euo pipefail
[ $# -ge 4 ] || { sed -n '2,6s/^# //p' "$0"; exit 2; }
here=$(cd "$(dirname "$0")/.." && pwd)
python3 - "$here" "$@" <<'PY'
import pathlib, struct, sys, xml.etree.ElementTree as ET, zipfile
here, engine, program, conv, out = map(pathlib.Path, sys.argv[1:6])
pictures = pathlib.Path(sys.argv[6]) if len(sys.argv) > 6 else None

def arm64(path):
    elf = path.read_bytes()
    if elf[:5] != b"\x7fELF\x02" or struct.unpack_from("<H", elf, 18)[0] != 183:
        sys.exit("%s is not a program for ARM64" % path)
    return elf

files = {  # name in the package: (content, may be run)
    "Skyrim.sh": ((here / "port/Skyrim.sh").read_bytes(), True),
    "opensk/opensk": (arm64(program), True),
    "opensk/COPY YOUR SKYRIM FILES INTO THIS FOLDER.txt": ((here / "port/copy.txt").read_bytes().replace(b"\n", b"\r\n"), False),
    "opensk/settings.default": ((here / "port/settings.sh").read_bytes(), False),
    "opensk/port.json": ((here / "port/port.json").read_bytes(), False),
    "opensk/README.md": ((here / "README.md").read_bytes(), False),
}
inst = conv / "install"
for p in sorted(inst.rglob("*")):
    if p.is_file():
        run = p.parent == inst / "bin" and p.name != "BUILD_ID"
        files["opensk/install/" + p.relative_to(inst).as_posix()] = (arm64(p) if run else p.read_bytes(), run)
for tool in "osk-mesh", "osk-hangs", "osk-atsolid":
    if "opensk/install/bin/" + tool not in files:
        sys.exit("%s has no %s" % (inst, tool))
licenses = {"OpenSK-ARM-Linux-Port": here / "LICENSE", "OpenSK-Vita": engine / "LICENSE", "README": here / "port/licenses.txt"}
licenses.update((p.name.split(".", 1)[1], p) for d in (conv / "licenses", program.parent / "licenses") for p in d.iterdir())
for name, p in licenses.items():
    files["opensk/licenses/" + ("README.txt" if name == "README" else "LICENSE.%s.txt" % name)] = (p.read_bytes(), False)
info = ET.parse(here / "port/gameinfo.xml")
for name in ("cover", "screenshot"):
    found = [p for p in (pictures / (name + e) for e in (".png", ".jpg")) if p.is_file()] if pictures else []
    if found:
        files["opensk/" + found[0].name] = (found[0].read_bytes(), False)
        if name == "cover":
            game = info.getroot().find("game")
            ET.SubElement(game, "image").text = "./opensk/" + found[0].name
files["opensk/gameinfo.xml"] = (b'<?xml version="1.0" encoding="utf-8"?>\n' + ET.tostring(info.getroot(), encoding="utf-8") + b"\n", False)

with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for name, (content, run) in files.items():
        if name.endswith((".sh", ".py", ".json", ".xml", ".default")) and b"\r" in content:
            sys.exit("%s has Windows line ends" % name)
        i = zipfile.ZipInfo(name, (2026, 1, 1, 0, 0, 0))
        i.external_attr = (0o100755 if run else 0o100644) << 16
        i.compress_type = zipfile.ZIP_DEFLATED
        z.writestr(i, content)
print("%s: %d files, %.1f MB" % (out, len(files), out.stat().st_size / 1e6))
PY
