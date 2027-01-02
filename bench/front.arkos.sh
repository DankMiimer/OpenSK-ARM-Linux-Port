#!/bin/bash
# Puts the menu aside for the bench on ArkOS and its relatives (dArkOS, ArkOS4Clone ...), only if nobody is playing, and brings it back.
# The game is started the way EmulationStation does it there: as the same user, with perfmax before and perfnorm behind it.
B=$(cd "$(dirname "$(realpath "$0")")" && pwd); runner=${1:-$B/runner.sh}
running() { local p; for p in /proc/[0-9]*; do [ "$(cat "$p/comm" 2>/dev/null)" = "$1" ] && return 0; done; return 1; }
running opensk && { echo "front: ended, a game runs"; exit 1; }
es=$(pgrep -x emulationstatio | tail -n 1)
[ -n "$es" ] && pgrep -P "$es" > /dev/null && { echo "front: ended, something runs out of the menu"; exit 1; }
was=$(systemctl is-active emulationstation)
echo "front: menu $was, free $(awk '/^MemAvailable/ {print int($2/1024)}' /proc/meminfo) MB"
sudo systemctl stop emulationstation
# In a player's hands the menu stays in memory while a game runs: as much as it then has of its own is taken in its place (MENU_MB=0: none), half of it empty, as zram finds it
if [ "${MENU_MB:-30}" -gt 0 ]; then
  python3 -c "
import os, signal
b = bytearray().join(os.urandom(2048) + bytes(2048) for _ in range(${MENU_MB:-30} * 256))
signal.pause()" & weight=$!
fi
sleep 1
export HOME=/home/ark USER=ark SDL_VIDEO_EGL_DRIVER=libEGL.so SDL_ASSERT=always_ignore TERM=linux XDG_RUNTIME_DIR=/run/user/$UID
[ -f "$B/governor" ] && GOVERNOR=$(cat "$B/governor") # (as chosen for a game in the menu: ondemand, performance, powersave)
sudo perfmax "${GOVERNOR:-ondemand}" "$B/Skyrim.sh" > /dev/null 2>&1
nice -n -19 bash "$runner" > "$B/play.log" 2>&1
sudo perfnorm > /dev/null 2>&1
[ -n "$weight" ] && kill $weight
[ "$was" = active ] && sudo systemctl start emulationstation
sleep 3
echo "front: menu $(systemctl is-active emulationstation), free $(awk '/^MemAvailable/ {print int($2/1024)}' /proc/meminfo) MB"
echo "front: ended"