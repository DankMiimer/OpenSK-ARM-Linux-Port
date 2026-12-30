#!/bin/bash
# Ports-menu entry: OpenSK-Vita's Skyrim on ARM64 handhelds, with PortMaster (muOS, ROCKNIX, AmberELEC, ArkOS and its relatives,
# spruceOS, CrossMix ...) or without it (KNULLI, BananaOS).
# Everything is in the folder opensk/, next to this file or where the system keeps the data of ports (ports/opensk on muOS).

me=$(realpath "$0")
XDG_DATA_HOME=${XDG_DATA_HOME:-$HOME/.local/share}

# PortMaster knows each system's screen and buttons. KNULLI hands both to its ports by itself.
controlfolder=
if [ ! -d /userdata/system ]; then
  for d in /opt/system/Tools/PortMaster /opt/tools/PortMaster "$XDG_DATA_HOME/PortMaster" /roms/ports/PortMaster \
    /roms/tools/PortMaster /roms2/tools/PortMaster /roms2/ports/PortMaster /storage/roms/ports/PortMaster /mnt/mmc/MUOS/PortMaster \
    /mnt/SDCARD/Persistent/portmaster/PortMaster /mnt/SDCARD/Apps/PortMaster/PortMaster /mnt/sdcard/Roms/.portmaster/PortMaster; do
    [ -f "$d/control.txt" ] && controlfolder=$d && break
  done
fi
if [ -n "$controlfolder" ]; then
  source "$controlfolder/control.txt"
  [ -f "${controlfolder}/mod_${CFW_NAME}.txt" ] && source "${controlfolder}/mod_${CFW_NAME}.txt"
  get_controls
  # a whole database of controllers does not fit into one variable (128 KB): no program would start any more
  if [ -n "$sdl_controllerconfig" ] && [ ${#sdl_controllerconfig} -lt 100000 ]; then
    export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"
  elif [ ${#SDL_GAMECONTROLLERCONFIG} -ge 100000 ]; then
    unset SDL_GAMECONTROLLERCONFIG
  fi
  # some handhelds' buttons are described with sticks that are not there
  case $ANALOG_STICKS in 0 | 1) export KES_STICKS=$ANALOG_STICKS ;; esac
fi
if [ -z "$SDL_GAMECONTROLLERCONFIG$SDL_GAMECONTROLLERCONFIG_FILE" ] && [ -d /usr/libexec/banana ]; then # BananaOS without PortMaster
  export SDL_GAMECONTROLLERCONFIG="190000004b4800000111000000010000,retrogame_joypad,a:b1,b:b0,back:b8,dpdown:b14,dpleft:b15,dpright:b16,dpup:b13,leftshoulder:b4,leftstick:b11,lefttrigger:b6,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b12,righttrigger:b7,rightx:a2,righty:a3,start:b9,x:b2,y:b3,platform:Linux,"
fi
if [ -z "$SDL_GAMECONTROLLERCONFIG$SDL_GAMECONTROLLERCONFIG_FILE" ]; then # nobody said what the buttons are: SDL looks it up
  for f in "$HOME/.config/SDL-GameControllerDB/gamecontrollerdb.txt" /tmp/gamecontrollerdb.txt "$controlfolder/gamecontrollerdb.txt" /usr/lib/gamecontrollerdb.txt; do
    [ -f "$f" ] && export SDL_GAMECONTROLLERCONFIG_FILE="$f" && break
  done
fi

say() { # to the player, where the system can
  echo "$1"
  if type pm_show_error >/dev/null 2>&1; then pm_show_error "$1"; fi
}
finish() {
  if type pm_finish >/dev/null 2>&1; then pm_finish; elif [ -n "$GPTOKEYB" ]; then ${ESUDO} kill -9 $(pidof gptokeyb) 2>/dev/null; fi
  exit "$1"
}

GAMEDIR=
for d in "$(dirname "$me")/opensk" "/$directory/ports/opensk"; do
  [ -f "$d/opensk" ] && GAMEDIR=$d && break
done
[ -n "$GAMEDIR" ] && cd "$GAMEDIR" || { say "The folder opensk is missing."; finish 1; }

[ -f log.txt ] && mv -f log.txt log.old.txt
exec > log.txt 2>&1
echo "system: ${CFW_NAME:-$( (. /etc/os-release && echo "$NAME") 2>/dev/null)}, device: ${DEVICE_NAME:-$(cat /proc/device-tree/model 2>/dev/null | tr -d '\0')}, screen: ${DISPLAY_WIDTH:-?}x${DISPLAY_HEIGHT:-?}, PortMaster: ${controlfolder:-not used}, memory free: $(awk '/^MemAvailable/ { print int($2 / 1024) }' /proc/meminfo) MB"

data=${KES_DATA:-$GAMEDIR/data}
mkdir -p "$data" cache
[ -e "$data/shots.txt" ] || : > "$data/shots.txt" # else the engine writes three test pictures a run

# The first start chooses the size of the picture: the whole screen, but no more than the graphics chip can draw at a good speed.
# With nothing but small cores (Cortex-A35, A53, A55) that is about 720x480, else as much as the engine can: about 960x544.
# data/quality.txt is yours to change after that.
if [ ! -e "$data/quality.txt" ]; then
  w=$DISPLAY_WIDTH h=$DISPLAY_HEIGHT
  if [ -z "$w" ]; then
    size=$(cat /sys/class/graphics/fb0/modes /sys/class/drm/card*-*/modes 2>/dev/null | sed -n 's/^[^0-9]*\([0-9]*\)x\([0-9]*\).*/\1 \2/p' | head -n 1)
    w=${size% *} h=${size#* }
  fi
  big=$(grep -i '^CPU part' /proc/cpuinfo 2>/dev/null | grep -civ '0xd0[345]')
  awk -v w="${w:-640}" -v h="${h:-480}" -v big="${big:-0}" 'function eighth(x) { return int(x / 8 + 0.5) * 8 }
  BEGIN {
    w += 0; h += 0
    if (h > w) { x = w; w = h; h = x }                             # a panel that stands upright
    if (w < 320 || h < 240) { w = 640; h = 480 }
    if (w * 100 >= h * 172) {                                      # 16 : 9 and wider: the engine has that
      print (big && w >= 960 ? "m3 res=960x544" : w < 720 ? "m3 res=640x368" : "m3 res=720x408"); exit
    }
    most = big ? 522240 : 350000
    for (x = w > 960 ? 960 : eighth(w); x > 320; x -= 8) {
      y = eighth(x * h / w)
      if (x * y <= most && int((x + 63) / 64) * 64 * int((y + 31) / 32) * 32 <= 522240) break
    }
    printf "m3 res=%dx%d\n", x, y
  }' > "$data/quality.txt"
fi

export KES_SCREEN=1 KES_DATA="$data" KES_CACHE="$GAMEDIR/cache" OSK_DATA="ux0:data/opensk/"
[ -d /userdata/system ] && export KES_SWAP=1 # KNULLI names the buttons by their place, the others by their letters
# KNULLI binds a virtual stick on stickless handhelds (RG35XX SP/Plus, RG28XX, RG34XX), so detect 0 sticks from board capability
if [ -z "$KES_STICKS" ] && [ -f /boot/boot/knulli.board.capability ] && ! grep -qw analogstick /boot/boot/knulli.board.capability; then
  export KES_STICKS=0
fi
[ -f settings.sh ] || cp settings.default settings.sh 2>/dev/null
[ -f settings.sh ] && . ./settings.sh

[ -x opensk ] || ${ESUDO} chmod +x opensk
if type pm_platform_helper >/dev/null 2>&1; then pm_platform_helper "$GAMEDIR/opensk"; fi
# The way out is the system's: PortMaster's Select + Start here. KNULLI (Menu + Start twice) and BananaOS (Back twice) listen by themselves.
[ -n "$GPTOKEYB" ] && $GPTOKEYB "opensk" &
trouble() { say "$(grep '^kes: ' log.txt | tail -n 1 | cut -c 6-)"; }

# No data for the game yet, or not all of it: the installation makes it from the player's own Skyrim files, which are somewhere in this
# folder. It is a screen of the same program's (gles/kes_install.c), with install/install.py behind it. Data made on a PC is left alone.
have() { ls "$data"/*.osk >/dev/null 2>&1; }
if [ -f install/install.py ] && { [ -f "$data/install.txt" ] || ! have; } && ! grep -qx "finished $(cat install/format)" "$data/install.txt" 2>/dev/null; then
  KES_INSTALL=$(command -v python3 || echo /usr/bin/python3) ./opensk
  code=$?
  echo "the installation ended with $code"
  [ $code = 3 ] && trouble
  [ $code = 0 ] || finish 0
fi
if ! have; then
  say "Skyrim's data is missing in $data. README.md says how it is made from your own copy of the game."
  finish 1
fi

./opensk
code=$?
echo "opensk ended with $code"
[ $code = 3 ] && trouble
finish 0
