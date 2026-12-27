#!/bin/bash

XDG_DATA_HOME=${XDG_DATA_HOME:-$HOME/.local/share}

if [ -d "/opt/system/Tools/PortMaster/" ]; then
  controlfolder="/opt/system/Tools/PortMaster"
elif [ -d "/opt/tools/PortMaster/" ]; then
  controlfolder="/opt/tools/PortMaster"
elif [ -d "$XDG_DATA_HOME/PortMaster/" ]; then
  controlfolder="$XDG_DATA_HOME/PortMaster"
else
  controlfolder="/roms/ports/PortMaster"
fi

if [ -f "$controlfolder/control.txt" ]; then
  source $controlfolder/control.txt
  [ -f "${controlfolder}/mod_${CFW_NAME}.txt" ] && source "${controlfolder}/mod_${CFW_NAME}.txt"
  get_controls
fi
# Anbernic's own system runs a script in Ports with no PortMaster behind it, or
# with one too old to have these.
type pm_platform_helper > /dev/null 2>&1 || pm_platform_helper() { :; }
type pm_finish > /dev/null 2>&1 || pm_finish() { :; }

# Beside this script, whatever the system calls Ports.
GAMEDIR="$(cd "$(dirname "$0")" && pwd)/platrevamp"
[ -d "$GAMEDIR" ] || GAMEDIR="/$directory/ports/platrevamp"
cd "$GAMEDIR" || exit 1
> "$GAMEDIR/log.txt" && exec > >(tee "$GAMEDIR/log.txt") 2>&1

# setting NAME FILE: a value, without the line end Windows' editors add
setting() { sed -n "s/^$1=//p" "$2" | tail -n 1 | tr -d '\r'; }
TOP=$(setting top device.txt)
BOTTOM=$(setting bottom device.txt)
W=$(setting panel_w device.txt)
H=$(setting panel_h device.txt)

echo "Platinum Revamped r$(cat revision.txt) on ${CFW_NAME:-an unknown firmware}, $(uname -srm)"
$ESUDO chmod +x platrevamp platrevamp-view pokeplatinum pc-probe

# What a firmware nobody here has run it on is made of, for the log.
echo "system: $(sed -n 's/^PRETTY_NAME=//p' /etc/os-release 2> /dev/null), $(tr -d '\0' < /proc/device-tree/model 2> /dev/null)"
grep -E "MemTotal|MemAvailable" /proc/meminfo
echo "panels: $(cd /sys/class/drm 2> /dev/null && for c in card*-*; do echo "$c $(cat "$c/status") $(head -n 1 "$c/modes")"; done | tr '\n' ';')"
echo "session: WAYLAND_DISPLAY=$WAYLAND_DISPLAY SDL_VIDEODRIVER=$SDL_VIDEODRIVER XDG_RUNTIME_DIR=$XDG_RUNTIME_DIR swap=$(cat /sys/class/anbernic_misc/lcdswap 2> /dev/null)"
echo "SDL: $(readlink -f /usr/lib/libSDL2-2.0.so.0), shared memory: $(df -k /dev/shm 2> /dev/null | tail -n 1)"
grep -hE "^(I|N|H):" /proc/bus/input/devices
echo "SDL settings: $(env | grep "^SDL" | cut -c1-120 | tr '\n' ';')"
ps 2> /dev/null | grep -E "weston|sway|gptokeyb" | grep -v grep

# The game is a 32-bit program that carries its own libraries; the window and
# the menu are 64-bit ones on the firmware's SDL. Does the kernel run the first?
if ! ./pc-probe; then
  echo "STOPPED: this firmware's kernel cannot run the game's 32-bit code."
  pm_finish
  exit 1
fi

# THE TOUCH PANEL. Anbernic's menu turns it off for a port: with 1 here the
# kernel feels every touch and tells nobody. Back as it was at the end.
TPCTRL=/sys/class/anbernic_misc/tpctrl
TP=$(cat "$TPCTRL" 2> /dev/null)
touch_set() { [ -n "$TP" ] && echo "$1" | $ESUDO tee "$TPCTRL" > /dev/null; }
touch_set 0
echo "touch: tpctrl was ${TP:-not there}, now $(cat "$TPCTRL" 2> /dev/null)"

# A whole controller database here is too long for any program to start.
[ ${#sdl_controllerconfig} -lt 100000 ] && export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"

here() { grep -q "\"$1\"" /proc/bus/input/devices 2> /dev/null; }
here "$(setting pad device.txt)" && export PLATREVAMP_PAD_MAP="$(setting pad_map device.txt)"
here "$(setting touch device.txt)" && export PLATREVAMP_TOUCH="$(setting touch device.txt)"

export XDG_CONFIG_HOME="$GAMEDIR/config"
export PLATREVAMP_UI_FONT="$GAMEDIR/res/fonts/NotoSans-Medium.ttf"
# The GPUs here speak OpenGL ES alone, and an SDL that knows desktop OpenGL too
# tries that first and can crash on not finding it.
export SDL_RENDER_DRIVER=opengles2
# Small cores and 1 GB: what the Android app gives a device this size, but for
# the cores. The game says in its log how fast it ran.
export MALLOC_ARENA_MAX=2 PC_THREADS="$(setting threads device.txt)" PLATREVAMP_VISIBLE_PLAYERS=12
export PC_TRACE_PACE=1
# A 3D scene drawn once is not drawn again for the next refresh.
export PC_REUSE_3D=1
# A DS picture: 256x192, the DS's camera, and a whole number of times larger.
export PLATREVAMP_DS_PICTURE=1

CFG="$XDG_CONFIG_HOME/platrevamp/launcher.cfg"
mkdir -p "${CFG%/*}"
[ -f "$CFG" ] || cp launcher.cfg "$CFG"
# Whole paths, from when the card was perhaps mounted somewhere else.
for key in rom rom-hg rom-bw mods-dir; do
  path=$(sed -n "s/^$key //p" "$CFG")
  [ -z "$path" ] || [ -e "$path" ] || sed -i "/^$key /d" "$CFG"
done
# The rows this script decides; every other one is the player's.
row() { sed -i "/^$1 /d" "$CFG"; echo "$1 $2" >> "$CFG"; }

# THE CARTRIDGES, where the system keeps its games: Roms/NDS on either card of
# Anbernic's own, roms/nds on the others, then anywhere else in Roms, and last
# the port's own rom folder. Told apart by the code in the header, so they keep
# any names they have and Black 2 is not taken for Black. What was found is
# kept in the settings, and looked for again only once it is gone.
carts() {
  local roms="$GAMEDIR/../.." dir
  for dir in "$roms/Roms/NDS" /mnt/sdcard/Roms/NDS "$roms/nds" \
             "$roms/Roms" /mnt/sdcard/Roms "$GAMEDIR/rom"; do
    [ -d "$dir" ] && find -L "$(cd "$dir" && pwd)" -maxdepth 4 -iname "*.nds"
  done
}
cart() { sed -n "s/^$1 //p" "$CFG"; }
for key in rom rom-hg rom-bw; do
  [[ "$(cart $key)" == "$GAMEDIR"/* ]] && sed -i "/^$key /d" "$CFG"
done
if [ -z "$(cart rom)" ] || [ -z "$(cart rom-hg)" ] || [ -z "$(cart rom-bw)" ]; then
  echo "looking for the cartridges"
  while IFS= read -r f; do
    case "$(dd if="$f" bs=1 skip=12 count=4 2> /dev/null | tr -d '\0')" in
      CPUE)        key=rom;;     # Platinum, and the engine is this build's own
      IPK?|IPG?)   key=rom-hg;;  # Heart Gold or SoulSilver
      IRB?|IRA?)   key=rom-bw;;  # Black or White
      *)           continue;;
    esac
    [ -z "$(cart $key)" ] && row $key "$f"
    [ -n "$(cart rom)" ] && [ -n "$(cart rom-hg)" ] && [ -n "$(cart rom-bw)" ] && break
  done < <(carts 2> /dev/null)
fi
echo "Platinum: $(cart rom)"
echo "Heart Gold: $(cart rom-hg)"
echo "Black: $(cart rom-bw)"

# BOTH SCREENS, where sway runs them. One window lies over the pair, the
# panels side by side, so the wide layout lands a DS screen on each. ROCKNIX
# keeps the bottom panel off outside dual-screen programs and scales its touch
# for its own arrangement, so power, place and touch are all said here, and the
# reload at the end puts back everything the firmware had.
outputs=$(command -v swaymsg > /dev/null && swaymsg -p -t get_outputs 2> /dev/null)
if [[ "$outputs" == *"Output $TOP "* && "$outputs" == *"Output $BOTTOM "* ]]; then
  echo "screens: both ($TOP, $BOTTOM)"
  swaymsg -q "output $TOP position 0 0"
  swaymsg -q "output $BOTTOM enable"
  swaymsg -q "output $BOTTOM power on"
  swaymsg -q "output $BOTTOM position $W 0"
  swaymsg -q "input type:touch map_to_output $BOTTOM"
  swaymsg -q "input type:touch calibration_matrix 1 0 0 0 1 0"
  # A rule for each action: swaymsg ends a rule at the first comma. The names
  # hold no "platrevamp", which the firmware's own helper would match and make
  # fullscreen on one panel.
  rule() { swaymsg -q "for_window [app_id=\"^$1\$\"] $2"; }
  rule pr-door "move container to output $BOTTOM"
  rule pr-door "fullscreen enable"
  rule pr-game "floating enable"
  rule pr-game "border none"
  rule pr-game "resize set $((W * 2)) $H"
  rule pr-game "move absolute position 0 0"
  rule pr-game "focus"
  export SDL_VIDEO_WAYLAND_WMCLASS=pr-door SDL_APP_ID=pr-door
  export PLATREVAMP_TWO_PANELS=pr-game
  row layout wide
  row fullscreen 0
elif [ "$(cat /sys/class/drm/card*-DSI-*/status 2> /dev/null | grep -c "^connected")" = 2 ]; then
  echo "screens: both, a window on each ($(setting displays device.txt))"
  export PLATREVAMP_DISPLAYS="$(setting displays device.txt)"
  row layout stacked
  row fullscreen 1
else
  echo "screens: one (no sway here, or no $TOP and $BOTTOM in it)"
  row layout fill
  row fullscreen 1
fi

USERNAME=$(setting user settings.txt)
PASS=$(setting password settings.txt)
[ -n "$USERNAME" ] && row user "$USERNAME"
[ -n "$PASS" ] && export PLATREVAMP_RESTART_PASS="$PASS"
case "$(setting start settings.txt)" in
  online)  if [ -n "$USERNAME" ] && [ -n "$PASS" ]; then set -- --play; else set --; fi;;
  offline) set -- --play-offline;;
  *)       set --;;
esac

# The window, because the session ends itself when that goes.
[ -n "$GPTOKEYB" ] && $GPTOKEYB "platrevamp-view" &
pm_platform_helper "$GAMEDIR/platrevamp-view"

# The cores at full speed for as long as the game runs: a frame is most of what
# they have, and one that waits for them to speed up is late.
GOVS=(/sys/devices/system/cpu/cpufreq/policy*)
SPEED=$(cat "$GOVS/scaling_governor" 2> /dev/null)
speed() { for g in "${GOVS[@]}"; do echo "$1" | $ESUDO tee "$g/scaling_governor"; done > /dev/null 2>&1; }
[ -n "$SPEED" ] && speed performance
echo "cores: $SPEED, now $(cat "$GOVS/scaling_governor" "$GOVS/scaling_cur_freq" "$GOVS/cpuinfo_max_freq" 2> /dev/null | tr '\n' ' ')"

# THE CARD IS LEFT ALONE WHILE THE GAME RUNS. It is slow to write to and cannot
# be read meanwhile, and the game stops for whichever it wants: writing it out
# every five seconds was a stall as often (2026-12-25). So the logs are kept in
# memory and copied now and then, the cartridge is read into memory once, and
# only a new save is written out at once, because a handheld is switched off
# without asking.
export PLATREVAMP_LOGS=/tmp/platrevamp-logs
mkdir -p "$PLATREVAMP_LOGS" logs
rm -f "$PLATREVAMP_LOGS"/*
SAVED=$PLATREVAMP_LOGS/.saved
: > "$SAVED"
keep_logs() { cp "$PLATREVAMP_LOGS"/* logs/ 2> /dev/null; }
(
  sleep 5
  touch_set 0   # should the menu have been slower than this script
  cat "$(cart rom)" > /dev/null
  n=0
  while sleep 2 && [ -d /proc/$$ ]; do
    for f in save/*.sav save/slot*/*.sav; do
      [ "$f" -nt "$SAVED" ] && : > "$SAVED" && sync && break
    done
    [ $((n++ % 30)) = 10 ] && keep_logs
  done
) &
KEEPER=$!
./platrevamp "$@"
echo "ended: $?"
echo "touch: tpctrl at the end $(cat "$TPCTRL" 2> /dev/null)"
touch_set "$TP"
kill $KEEPER
[ -n "$SPEED" ] && speed "$SPEED"
keep_logs
sync

[ -n "$PLATREVAMP_TWO_PANELS" ] && swaymsg -q reload
pm_finish
