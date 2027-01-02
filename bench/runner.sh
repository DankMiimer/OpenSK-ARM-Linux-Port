#!/bin/bash
# The handheld's half of the test bench (bench.py is the PC's): works through what is in jobs/, one after the other, in a folder of its
# own under /tmp with its own settings and saves. The installed game's are never touched. With "keep" it waits for more, with a screen
# that says so, until B is pressed there, a game is ended by hand, or jobs/stop appears.
#
# It lies in a folder opensk-test next to the installed opensk (or elsewhere, out of sight of a menu that lists every .sh there is; then a file beside says
# where that is):
#   programs/NAME   data/ (a whole set, or a link to one)   Skyrim.sh   settings.sh   jobs/   results/   cache/
# A job is a folder: job.txt ("program NAME", "data NAME", "saves 4 21", "seconds 300", "set KES_X=VALUE", nothing else is taken),
# files/ (they go into the data folder: route.txt, script.txt, graphics.txt ...), and ready, which comes last.
B=$(cd "$(dirname "$(realpath "$0")")" && pwd); I=$(dirname "$B")/opensk; [ -d "$I" ] || I=$(cat "$B/beside" 2>/dev/null); T=/tmp/osk-bench; keep=$1
mkdir -p "$B/jobs" "$B/results" "$B/cache"; rm -f "$B/jobs/stop"
echo $$ > "$B/runner.pid"
clocks() { # chip: the graphics chip at its highest, with -m play; full: for measuring (a chip with little to do runs slower and takes as long): the processor's highest, the chip's second highest, which it
           # keeps when it gets warm; back: as they were. Gone with the next start of the system anyway
  local f
  if [ "$1" = chip ]; then
    clocks back
    for f in /sys/class/devfreq/*gpu* /sys/class/devfreq/*mali*; do
      [ -f "$f/min_freq" ] || continue
      set -- $(tr ' ' '\n' < "$f/available_frequencies" | grep . | sort -n); [ $# -gt 1 ] || continue
      echo "$f/min_freq $1" >> $T.clocks; shift $(($# - 1)); echo "$1" > "$f/min_freq"
    done 2>/dev/null
  elif [ "$1" = full ]; then
    [ -f $T.clocks ] && return
    : > $T.clocks
    for f in /sys/devices/system/cpu/cpufreq/policy*/scaling_governor; do echo "$f $(cat "$f")" >> $T.clocks; echo performance > "$f"; done 2>/dev/null
    for f in /sys/class/devfreq/*gpu* /sys/class/devfreq/*mali*; do
      [ -f "$f/min_freq" ] || continue
      set -- $(tr ' ' '\n' < "$f/available_frequencies" | grep . | sort -n) # back to the lowest there is: what min_freq says is the clock of the moment on some
      [ $# -gt 1 ] || continue
      local low=$1; shift $(($# - 2))
      echo "$f/min_freq $low" >> $T.clocks; echo "$f/max_freq $2" >> $T.clocks
      echo "$1" > "$f/min_freq"; echo "$1" > "$f/max_freq"; echo "$1" > "$f/min_freq"
    done 2>/dev/null
  elif [ -f $T.clocks ]; then
    while read -r f v; do echo "$v" > "$f"; done < $T.clocks 2>/dev/null; rm -f $T.clocks
  fi
}
trap 'clocks back; rm -rf $T; rm -f "$B/runner.pid"' EXIT
trap 'exit 1' TERM INT HUP
say() { echo "$(date +%T) $*" >> "$B/runner.log"; }
say "begins: $(uname -r), $(tr -d '\0' < /proc/device-tree/model 2>/dev/null)"

watch() { # what the handheld does meanwhile: seconds, MHz of each kind of core, the chip's MHz, degrees, MB free
  while :; do
    echo "$(cut -d' ' -f1 /proc/uptime) $(cat /sys/devices/system/cpu/cpufreq/policy*/scaling_cur_freq 2>/dev/null | awk '{printf "%s%d", s, $1/1000; s="+"}') $(cat /sys/class/devfreq/*gpu*/cur_freq /sys/class/devfreq/*mali*/cur_freq 2>/dev/null | head -n 1 | awk '{print int($1/1000000)}') $(cat /sys/class/thermal/thermal_zone0/temp) $(awk '/^MemAvailable/ {print int($2/1024)}' /proc/meminfo)"
    sleep 2
  done
}
# The game's processes, and a signal to them: not every system has pgrep and pkill (on BananaOS a walk did not begin with them)
games() { local p; for p in /proc/[0-9]*; do [ "$(cat "$p/comm" 2>/dev/null)" = opensk ] && echo "${p#/proc/}"; done; }
tell() { local p; for p in $(games); do kill "-$1" "$p" 2>/dev/null; done; }
walk() { # DATA, RESULTS: does what files/walk.txt says, as a player would: "wait S", "press HEX [S]", "stick LX LY RX RY S", "shot NAME" (the game's own picture), "grab NAME" (what is on the screens); then the game ends
  local k a b c e s n
  while [ -z "$(games)" ]; do sleep 0.2; done
  while read -r k a b c e s; do
    [ -n "$(games)" ] || return
    case $k in
      wait) sleep "$a" ;;
      press) echo "$a 0 0 0 0" > "$1/keys.new"; mv "$1/keys.new" "$1/keys.txt"; sleep "${b:-0.12}"; echo "0 0 0 0 0" > "$1/keys.new"; mv "$1/keys.new" "$1/keys.txt"; sleep 0.3 ;;
      stick) echo "0 $a $b $c $e" > "$1/keys.new"; mv "$1/keys.new" "$1/keys.txt"; sleep "$s"; echo "0 0 0 0 0" > "$1/keys.new"; mv "$1/keys.new" "$1/keys.txt" ;;
      shot) rm -f "$1/now.ppm"; tell USR1; n=0; while [ $n -lt 40 ] && [ ! -s "$1/now.ppm" ]; do sleep 0.1; n=$((n + 1)); done; sleep 0.2; mv "$1/now.ppm" "$2/shot_$a.ppm" ;;
      grab) python3 "$B/grab.py" "$2/grab_$a" >> "$2/grabs.txt" 2>&1 ;;
    esac
  done < <(tr -d '\r' < "$1/walk.txt")
  echo ok > "$1/run_done.txt"; tell TERM
}
job() { # NAME; 1: the player has ended it
  local J=$B/jobs/$1 W=$T/work R=$B/results/$1 program=opensk data=data saves= seconds=600 k v
  rm -rf "$W" "$R"; mkdir -p "$W/ports/opensk" "$W/data/saves" "$W/data/saves_test" "$R"
  local sets=() speed=back
  while IFS=' ' read -r k v; do
    case $k in
      program) program=${v//[^A-Za-z0-9._-]/} ;; data) data=${v//[^A-Za-z0-9._-]/} ;; saves) saves=${v//[^0-9 ]/} ;; seconds) seconds=${v//[^0-9]/} ;; clocks) [ "$v" = full ] && speed=full ;;
      set) [[ $v =~ ^(KES|OSK)_[A-Z0-9_]+=[A-Za-z0-9@.,:/_\ -]*$ ]] && sets+=("${v//@DATA@/$W/data}") ;;
    esac
  done < <(tr -d '\r' < "$J/job.txt")
  local D=$B/$data; [ -d "$D" ] || { [ $data = data ] && D=$I/data; } # without a set of its own: the installed one, read only
  if [ ! -f "$B/programs/$program" ] || [ ! -d "$D" ]; then say "$1: no program $program or no data $data"; echo "missing" > "$R/done"; return 0; fi
  chmod +x "$B/programs/$program" 2>/dev/null; if [ -x "$B/programs/$program" ]; then ln -s "$B/programs/$program" "$W/ports/opensk/opensk"; else cp "$B/programs/$program" "$W/ports/opensk/opensk"; chmod +x "$W/ports/opensk/opensk"; fi; cp "$B/Skyrim.sh" "$W/ports/"; cp "$B/settings.sh" "$W/ports/opensk/" 2>/dev/null
  ln -s "$B/cache" "$W/ports/opensk/cache"
  local f b
  for f in "$D"/*; do
    b=${f##*/}; [ -e "$J/files/$b" ] && continue # (a copy onto a link would write into the set)
    case $b in saves | saves_test | intro.bik | demo.bin* | route.txt | script.txt | mute.txt | graphics.txt | intro.txt | bot.txt | autoexit.txt | log.txt | heartbeat.txt | run_done.txt | shot_* | bench_* | frames.*) ;;
      quality.* | buttons.txt | settings* | shots.txt) cp "$f" "$W/data/" ;;
      *) ln -s "$f" "$W/data/$b" ;;
    esac
  done
  [ -f "$I/data/quality.txt" ] && cp "$I/data/quality.txt" "$W/data/"; [ -f "$I/data/buttons.txt" ] && cp "$I/data/buttons.txt" "$W/data/"
  cp "$I/data/saves/settings.oss" "$W/data/saves/" 2>/dev/null
  for f in $saves; do cp "$I/data/saves/slot$f.oss" "$W/data/saves/" 2>/dev/null; done
  : > "$W/data/mute.txt"; : > "$W/data/shots.txt"; echo 1 > "$W/data/autoexit.txt"
  cp "$J/files/"* "$W/data/" 2>/dev/null
  if [ -f "$W/data/walk.txt" ]; then rm -f "$W/data/autoexit.txt" "$W/data/shots.txt"; sets+=("KES_KEYS=$W/data/keys.txt" "KES_SHOT=$W/data/now.ppm"); fi
  if [ $speed = full ]; then clocks back; local n=0; while [ $n -lt 45 ] && [ "$(cat /sys/class/thermal/thermal_zone0/temp 2>/dev/null || echo 0)" -gt 68000 ]; do sleep 2; n=$((n + 1)); done; fi # (a hot one slows its chip down, and the next would pay for it)
  [[ $speed = back && " ${sets[*]} " = *" KES_CHIP=1 "* ]] && speed=chip
  clocks $speed
  watch > "$R/watch.txt" 2>/dev/null & local w=$! t0=$SECONDS out=0
  (for s in "${sets[@]}"; do export "$s"; done; KES_DATA=$W/data exec bash "$W/ports/Skyrim.sh") > "$R/launch.txt" 2>&1 & local g=$!
  [ -f "$W/data/walk.txt" ] && { walk "$W/data" "$R" & }
  while kill -0 $g 2>/dev/null; do
    sleep 1
    [ $((SECONDS - t0)) -lt "$seconds" ] && [ ! -e "$B/jobs/stop" ] && continue
    out=1; tell TERM; sleep 5; tell KILL; break
  done
  wait $g; kill $w 2>/dev/null; wait $w 2>/dev/null
  local code; code=$(sed -n 's/^opensk ended with //p' "$W/ports/opensk/log.txt" | tail -n 1)
  cp "$W/ports/opensk/log.txt" "$R/"; for f in "$W/data"/bench_* "$W/data"/shot_* "$W/data"/prof.txt "$W/data"/trace.txt "$W/data"/run_done.txt "$W/data"/seq_* "$W/data"/frames.*; do [ -f "$f" ] && mv "$f" "$R/"; done
  local how=ended; [[ -f $R/run_done.txt || " ${sets[*]} " = *" KES_MICRO=1 "* ]] && how=finished; [ $out = 1 ] && how=late; case $code in 13[0-9]) [ $out = 0 ] && how=crashed ;; esac
  say "$1: $how after $((SECONDS - t0)) s, code $code"; echo "$how $((SECONDS - t0)) $code" > "$R/done"
  rm -rf "$W"
  [ $how != ended ]
}
next() { for j in "$B/jobs"/*/ready; do [ -f "$j" ] && { j=${j%/ready}; echo "${j##*/}"; return; }; done; }
pause() { # until there is a job; not 0: the player leaves
  [ -f "$B/programs/wait" ] && command -v python3 > /dev/null || { while [ -z "$(next)" ] && [ ! -e "$B/jobs/stop" ]; do sleep 2; done; return 0; }
  mkdir -p $T/wait/ports/opensk/install $T/wait/data; cp "$B/programs/wait" $T/wait/ports/opensk/opensk; chmod +x $T/wait/ports/opensk/opensk; cp "$B/wait.py" $T/wait/ports/opensk/install/install.py
  cp "$B/Skyrim.sh" $T/wait/ports/; ln -sfn "$B/cache" $T/wait/ports/opensk/cache; echo 1 > $T/wait/ports/opensk/install/format; cp "$B/settings.sh" $T/wait/ports/opensk/ 2>/dev/null
  OSK_BENCH_JOBS="$B/jobs" KES_DATA=$T/wait/data bash $T/wait/ports/Skyrim.sh > /dev/null 2>&1
  [ -e $T/wait/data/go ] || [ -e "$B/jobs/stop" ]; local r=$?; rm -f $T/wait/data/go; return $r
}
while [ ! -e "$B/jobs/stop" ]; do
  j=$(next)
  if [ -n "$j" ]; then
    job "$j"; r=$?
    rm -rf "${B:?}/jobs/$j"
    [ $r = 0 ] || { say "ended by hand"; break; }
  elif [ "$keep" = keep ]; then clocks back; pause || { say "left"; break; }
  else break; fi
done
[ -e "$B/jobs/stop" ] && rm -rf "${B:?}/jobs"/* # what is left of it would be played with the next round
say "ends"