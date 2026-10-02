#!/usr/bin/env bash
#
# 3ds/tests/variants.sh -- a bisect card: build a set of named builds, boot
# every one in the emulator, stage only the ones that booted.
#
#   3ds/tests/variants.sh 3ds/cards/shards.txt              build and boot
#   SD=/mnt/d 3ds/tests/variants.sh 3ds/cards/shards.txt    ... and stage
#
# The spec is one build per line, four fields with '|' between them:
#
#   NAME|P3D_WORDS|L3D_MODE|DESCRIPTION|MAKEVARS
#
# NAME is the VARIANT (the launcher shows "PLAT NAME" and the console writes
# its reports under sdmc:/3ds/pokeplatinum/NAME/), P3D_WORDS the knob words
# compiled in, L3D_MODE `soft` or empty, DESCRIPTION the SMDH's second line,
# and MAKEVARS -- optional, a fifth field -- extra VAR=VALUE words for make,
# quoted the way a shell would (SYS_WORDS="vwait linearfb" OPT3DS=-O1), which
# is how a levers card compiles a lever out of one build and not another.
# '#' lines are comments. CIA=NAME also builds the Home Menu title from that
# build's ELF and stages it beside the 3dsx files.
#
# The card's knob files apply to every build on it: L3D (default pica) and
# P3D (default dump) are written as 3d.txt and p3d.txt, and the emulator boots
# use the same two. STOP=N writes stop.txt.
#
# WHY EVERY BUILD BOOTS FIRST. Five builds once reached the card without it
# and all five hung the console at the second frame (3ds/HARDWARE.md). The
# emulator cannot catch everything the console will refuse, but a build that
# does not even boot here is reported rather than shipped. "Booted" means the
# console wrote a perf report with frames in it and no hang report; the
# screenshot verdict is logged and not judged, because a diagnostic build
# (one synthetic triangle) is not a normal-looking game frame.
#
# The tree is put back to the ship build at the end, so what the gate and
# the next commit see is not the last variant.

set -u

here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
cd "$root" || exit 2

spec=${1:-}
sd=${SD:-}
CIA=${CIA:-}
L3D=${L3D:-pica}
P3D=${P3D-dump}          # unset: dump; empty: no words (a perf card)
STOP=${STOP:-}
BOOT_TIMEOUT=${BOOT_TIMEOUT:-480}
OUT=build/3ds/variants
EMU=$HOME/.local/share/azahar-emu/sdmc/3ds/pokeplatinum

if [ -z "$spec" ] || [ ! -f "$spec" ]; then
    echo "usage: [SD=/mnt/d] [CIA=NAME] $0 <spec>" >&2
    exit 2
fi
if [ -z "${DEVKITARM:-}" ]; then
    # shellcheck disable=SC1090
    . "$HOME/devkitpro/3ds-env.sh"
fi
mkdir -p "$OUT"

# make reads its variables from the environment too, and SD, STOP, L3D and
# P3D are all card-target variables: with SD in the environment `make cia`
# copied the CIA to the card in the middle of the loop, before the wipe.
mk() {
    env -u SD -u STOP -u L3D -u P3D -u REPLAY -u PRESENT -u BG -u RTC \
        make -f 3ds/Makefile "$@"
}

booted=()
failed=()

ship_build() {
    rm -f build/3ds/pokeplatinum.smdh
    mk -j"$(nproc)" > "$OUT/build-ship.log" 2>&1
}

while IFS='|' read -r name words mode desc extra; do
    case "$name" in ''|'#'*) continue ;; esac
    name=$(echo "$name" | tr -d ' ')
    echo "== $name: words='$words' mode='${mode:-pica}' make='${extra:-}' -- $desc"
    # The fifth field, split the way a shell splits it, so a value may hold
    # spaces inside quotes. The spec is a file in this tree, not input.
    extra_args=()
    if [ -n "${extra:-}" ]; then
        eval "extra_args=($extra)"
    fi

    # The SMDH does not depend on APP_TITLE in make's eyes; force it.
    rm -f build/3ds/pokeplatinum.smdh
    if ! mk VARIANT="$name" APP_DESCRIPTION="$desc" \
              P3D_WORDS="$words" ${mode:+L3D_MODE=$mode} "${extra_args[@]}" \
              -j"$(nproc)" \
              > "$OUT/build-$name.log" 2>&1; then
        echo "   BUILD FAILED: $(grep -m1 -i 'error' "$OUT/build-$name.log")"
        failed+=("$name")
        continue
    fi
    3dsxtool build/3ds/pokeplatinum.elf "$OUT/pokeplatinum-$name.3dsx" \
             --smdh=build/3ds/pokeplatinum.smdh > /dev/null 2>&1
    cp build/3ds/pokeplatinum.elf "$OUT/pokeplatinum-$name.elf"
    if [ "$CIA" = "$name" ]; then
        if mk cia > "$OUT/cia-$name.log" 2>&1; then
            cp build/3ds/pokeplatinum.cia "$OUT/pokeplatinum-$name.cia"
        else
            echo "   cia: $(tail -1 "$OUT/cia-$name.log")"
        fi
    fi

    # Boot it. The emulator's card gets the same knobs the real one will.
    rm -rf "${EMU:?}/$name"
    rm -f "$EMU"/hang-report.txt "$EMU"/perf-report.txt "$EMU"/*.sav
    echo "$L3D" > "$EMU/3d.txt"
    echo "$P3D" > "$EMU/p3d.txt"
    if [ -n "$STOP" ]; then echo "$STOP" > "$EMU/stop.txt"; else rm -f "$EMU/stop.txt"; fi
    SPEED=1000 timeout "$BOOT_TIMEOUT" 3ds/tests/shot_capture.sh \
        "$OUT/pokeplatinum-$name.3dsx" "$OUT/$name.png" > "$OUT/boot-$name.log" 2>&1
    rc=$?
    rep="$EMU/$name/perf-report.txt"
    frames=$(grep -m1 '^frames' "$rep" 2>/dev/null | awk '{print $2}')
    hang=0
    [ -f "$EMU/$name/hang-report.txt" ] && hang=1
    [ -f "$EMU/hang-report.txt" ] && hang=1
    idx=$(grep -m1 '^p3d-idx' "$rep" 2>/dev/null)
    echo "   boot rc=$rc frames=${frames:-none} hang=$hang ${idx:+| $idx}"
    tail -1 "$OUT/boot-$name.log" | cut -c1-110 | sed 's/^/   /'
    if [ "$hang" = 0 ] && [ -n "$frames" ] && [ "$frames" -gt 0 ]; then
        booted+=("$name")
        # Keep what the emulator wrote, beside the build.
        rm -rf "$OUT/emu-$name"; cp -r "$EMU/$name" "$OUT/emu-$name" 2>/dev/null
    else
        failed+=("$name")
    fi
done < "$spec"

ship_build && echo "== tree back to the ship build"

echo "== booted: ${booted[*]:-none}"
echo "== failed: ${failed[*]:-none}"

if [ -z "$sd" ]; then
    echo "== not staged (SD= not set)"
    exit 0
fi
if [ ! -d "$sd/3ds" ]; then
    echo "variants: $sd has no /3ds -- is the card mounted?" >&2
    exit 1
fi
card="$sd/3ds/pokeplatinum"

# THE OWNER'S RULE: one set on the card, the set under test. Every build of
# the port's and every CIA of the port's go, whatever they were named and
# whenever they were staged -- each one listed as it goes -- and every report
# and variant directory with them; the cartridge, the saves and dspfirm.cdc
# stay. "plat" in the name, either case, is the port's: pokeplatinum-*.3dsx,
# PLAT-*, platinum.cia and whatever an older staging called them.
for f in "$sd"/3ds/*[Pp][Ll][Aa][Tt]*.3dsx "$sd"/cia/*[Pp][Ll][Aa][Tt]*.cia; do
    [ -e "$f" ] || continue
    echo "   removed $f"
    rm -f "$f"
done
rm -f "$card"/perf-report.txt "$card"/snd-report.txt "$card"/mem-report.txt \
      "$card"/hang-report.txt "$card"/present-report.txt "$card"/*.ppm \
      "$card"/p3d-verts.txt
for d in "$card"/*/; do
    if [ -d "$d" ] && ls "$d" | grep -q 'report\|\.ppm$\|p3d-verts'; then
        rm -rf "$d"
    fi
done
echo "$L3D" > "$card/3d.txt"
echo "$P3D" > "$card/p3d.txt"
if [ -n "$STOP" ]; then echo "$STOP" > "$card/stop.txt"; else rm -f "$card/stop.txt"; fi
rm -f "$card/input.txt" "$card/present.txt" "$card/bg.txt" "$card/core1.txt"

for name in "${booted[@]}"; do
    cp "$OUT/pokeplatinum-$name.3dsx" "$sd/3ds/pokeplatinum-$name.3dsx"
    echo "   staged $sd/3ds/pokeplatinum-$name.3dsx"
    if [ "$CIA" = "$name" ] && [ -f "$OUT/pokeplatinum-$name.cia" ]; then
        mkdir -p "$sd/cia"
        cp "$OUT/pokeplatinum-$name.cia" "$sd/cia/pokeplatinum.cia"
        echo "   staged $sd/cia/pokeplatinum.cia (the $name build)"
    fi
done
sync
echo "== card: 3d.txt=$L3D p3d.txt=$P3D stop=${STOP:-never}; reports come back under $card/<NAME>/"
