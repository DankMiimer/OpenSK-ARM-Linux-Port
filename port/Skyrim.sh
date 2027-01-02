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
# ArkOS and its relatives (dArkOS, ArkOS4Clone) without PortMaster: their own tools have a list of buttons and the same helper, which ends
# a program with Select + Start (another button than Select on some, as those tools have it)
if [ -z "$controlfolder" ] && [ ! -d /userdata/system ] && [ -x /opt/inttools/gptokeyb ]; then
  [ "$(id -u)" != 0 ] && command -v sudo >/dev/null && ESUDO=sudo
  ${ESUDO} chmod 666 /dev/uinput /dev/tty1 2>/dev/null
  if grep -qs 190000004b4800000010000001010000 /etc/emulationstation/es_input.cfg || [ -e /dev/input/by-path/platform-gameforce-gamepad-event-joystick ]; then
    export HOTKEY=l3
  elif [ "$(cat "$HOME/.config/.DEVICE" 2>/dev/null)" = MINILOONG ]; then
    export HOTKEY=guide
  fi
  GPTOKEYB="/opt/inttools/gptokeyb -1"
fi
if [ -z "$SDL_GAMECONTROLLERCONFIG$SDL_GAMECONTROLLERCONFIG_FILE" ] && [ -d /usr/libexec/banana ]; then # BananaOS without PortMaster
  export SDL_GAMECONTROLLERCONFIG="190000004b4800000111000000010000,retrogame_joypad,a:b1,b:b0,back:b8,dpdown:b14,dpleft:b15,dpright:b16,dpup:b13,leftshoulder:b4,leftstick:b11,lefttrigger:b6,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b12,righttrigger:b7,rightx:a2,righty:a3,start:b9,x:b2,y:b3,platform:Linux,"
fi
if [ -z "$SDL_GAMECONTROLLERCONFIG$SDL_GAMECONTROLLERCONFIG_FILE" ]; then # nobody said what the buttons are: SDL looks it up
  for f in "$HOME/.config/SDL-GameControllerDB/gamecontrollerdb.txt" /opt/inttools/gamecontrollerdb.txt /tmp/gamecontrollerdb.txt "$controlfolder/gamecontrollerdb.txt" /usr/lib/gamecontrollerdb.txt; do
    [ -f "$f" ] && export SDL_GAMECONTROLLERCONFIG_FILE="$f" && break
  done
  # The built-in buttons of the usual handhelds, where that list lacks them. SDL would guess them from their codes: A and B, X and Y the
  # wrong way round, and neither Start nor Select on those with a GO-Super Gamepad (R36S and its clones).
  if [ ! -d /userdata/system ]; then
    while IFS= read -r pad; do
      grep -qs "^${pad%%,*}," "$SDL_GAMECONTROLLERCONFIG_FILE" || SDL_GAMECONTROLLERCONFIG="$SDL_GAMECONTROLLERCONFIG$pad"$'\n'
    done <<'PADS'
190000004b4800000011000000010000,GO-Super Gamepad,a:b1,b:b0,x:b2,y:b3,back:b12,start:b13,guide:b16,dpup:b8,dpdown:b9,dpleft:b10,dpright:b11,leftshoulder:b4,rightshoulder:b5,lefttrigger:b6,righttrigger:b7,leftstick:b14,rightstick:b15,leftx:a0,lefty:a1,rightx:a2,righty:a3,platform:Linux,
190000004b4800000111000000010000,retrogame_joypad,a:b1,b:b0,x:b2,y:b3,back:b8,start:b9,guide:b10,dpup:b13,dpdown:b14,dpleft:b15,dpright:b16,leftshoulder:b4,rightshoulder:b5,lefttrigger:b6,righttrigger:b7,leftstick:b11,rightstick:b12,leftx:a0,lefty:a1,rightx:a2,righty:a3,platform:Linux,
190000004b4800000010000000010000,GO-Advance Gamepad,a:b1,b:b0,x:b2,y:b3,back:b10,start:b15,dpup:b6,dpdown:b7,dpleft:b8,dpright:b9,leftshoulder:b4,rightshoulder:b5,lefttrigger:b12,righttrigger:b13,leftx:a0,lefty:a1,platform:Linux,
190000004b4800000010000001010000,GO-Advance Gamepad (rev 1.1),a:b1,b:b0,x:b2,y:b3,back:b12,start:b17,dpup:b8,dpdown:b9,dpleft:b10,dpright:b11,leftshoulder:b4,rightshoulder:b5,lefttrigger:b14,righttrigger:b15,leftstick:b13,rightstick:b16,leftx:a0,lefty:a1,platform:Linux,
19000000030000000300000002030000,gameforce_gamepad,a:b1,b:b0,x:b2,y:b3,back:b8,start:b9,guide:b16,dpup:b10,dpdown:b11,dpleft:b12,dpright:b13,leftshoulder:b4,rightshoulder:b5,lefttrigger:b6,righttrigger:b7,leftstick:b14,rightstick:b15,leftx:a1,lefty:a0,rightx:a3,righty:a2,platform:Linux,
PADS
    [ -n "$SDL_GAMECONTROLLERCONFIG" ] && export SDL_GAMECONTROLLERCONFIG
  fi
fi

say() { # to the player, where the system can
  echo "$1"
  if type pm_show_error >/dev/null 2>&1; then pm_show_error "$1"; fi
}
finish() {
  if type pm_finish >/dev/null 2>&1; then pm_finish; elif [ -n "$GPTOKEYB" ]; then
    ${ESUDO} kill -9 $(pidof gptokeyb) 2>/dev/null
    [ -n "$controlfolder" ] || for s in ogage oga_events; do ${ESUDO} systemctl try-restart $s 2>/dev/null; done # volume and brightness, as ArkOS' own tools do it
  fi
  exit "$1"
}

GAMEDIR=
for d in "$(dirname "$me")/opensk" "/$directory/ports/opensk"; do
  [ -f "$d/opensk" ] && GAMEDIR=$d && break
done
[ -n "$GAMEDIR" ] && cd "$GAMEDIR" || { say "The folder opensk is missing."; finish 1; }

[ -f log.txt ] && mv -f log.txt log.old.txt
exec > log.txt 2>&1
echo "system: ${CFW_NAME:-$( (. /etc/os-release && echo "$NAME") 2>/dev/null)}, device: ${DEVICE_NAME:-$(cat /proc/device-tree/model 2>/dev/null | tr -d '\0')}, screen: ${DISPLAY_WIDTH:-?}x${DISPLAY_HEIGHT:-?}, PortMaster: ${controlfolder:-not used}, way out: ${GPTOKEYB:-the system}, memory free: $(awk '/^MemAvailable/ { print int($2 / 1024) }' /proc/meminfo) of $(awk '/^MemTotal/ { print int($2 / 1024) }' /proc/meminfo) MB"
echo "processor: $(grep '^CPU part' /proc/cpuinfo 2>/dev/null | sort | uniq -c | awk '{ printf "%s%dx %s", s, $1, $NF; s = " + " }') up to $(cat /sys/devices/system/cpu/cpu[0-9]*/cpufreq/cpuinfo_max_freq 2>/dev/null | sort -n | uniq | awk '{ printf "%s%d", s, $1 / 1000; s = " / " }') MHz, Linux $(uname -r)"

data=${KES_DATA:-$GAMEDIR/data}
mkdir -p "$data" cache
[ -e "$data/shots.txt" ] || : > "$data/shots.txt" # else the engine writes three test pictures a run

# The first start chooses the size of the picture: the whole screen, but no more than the graphics chip can draw at a good speed.
# With nothing but small cores (Cortex-A35, A53, A55) that is about 720x480, else as much as the engine can: about 960x544.
# data/quality.txt is yours to change after that. Left as it is, it is chosen anew when the card goes into another handheld (quality.auto).
model=$( (tr -d '\0' < /proc/device-tree/model) 2>/dev/null)
model=${model:-${DEVICE_NAME:-unknown}}
if [ ! -e "$data/quality.txt" ] || [ "$(sed -n 2p "$data/quality.auto" 2>/dev/null)" != "$model" ]; then
  w=$DISPLAY_WIDTH h=$DISPLAY_HEIGHT
  if [ -z "$w" ]; then
    size=$(cat /sys/class/graphics/fb0/modes /sys/class/drm/card*-*/modes 2>/dev/null | sed -n 's/^[^0-9]*\([0-9]*\)x\([0-9]*\).*/\1 \2/p' | head -n 1)
    w=${size% *} h=${size#* }
  fi
  big=$(grep -i '^CPU part' /proc/cpuinfo 2>/dev/null | grep -civ '0xd0[345]')
  pick=$(awk -v w="${w:-640}" -v h="${h:-480}" -v big="${big:-0}" 'function eighth(x) { return int(x / 8 + 0.5) * 8 }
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
  }')
  own=$(cat "$data/quality.txt" 2>/dev/null)
  if [ -z "$own" ] || [ "$own" = "$pick" ] || [ "$own" = "$(sed -n 1p "$data/quality.auto" 2>/dev/null)" ]; then
    [ "$own" = "$pick" ] || echo "$pick" > "$data/quality.txt"
    printf '%s\n%s\n' "$pick" "$model" > "$data/quality.auto"
  fi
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
# The way out is the system's: PortMaster's or ArkOS' Select + Start here. KNULLI (Menu + Start twice) and BananaOS (Back twice) listen by themselves.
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

# The film before the title, for who adds it later (the installation finds it by itself)
for f in BGS_Logo.bik Video/BGS_Logo.bik Data/BGS_Logo.bik Data/Video/BGS_Logo.bik data/BGS_Logo.bik; do
  [ -f "$f" ] && [ ! -f "$data/intro.bik" ] && mv "$f" "$data/intro.bik"
done

./opensk
code=$?
echo "opensk ended with $code"
[ $code = 3 ] && trouble
finish 0
