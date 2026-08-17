#!/bin/sh
# boot_test.sh — the boot a player meets, and the name the game shows.
#
# A windowed session used to do one of two things, both wrong: walk the
# port's own opening (Nintendo / Game Freak / Pokemon, then Continue /
# New Game) or skip it with PLATREVAMP_BOOT_WORLD into a local new save.
# The local save is settings only, so Continue / New Game is not a
# choice this client offers, and the first thing a stranger reads has
# to be this game's name.
#
# What it defends, measured on the fused build:
#
#   1. PLATREVAMP_SERVER, no BOOT_WORLD: NitroMain prints "session title"
#      and does not print "booting straight into the overworld". The
#      opening is skipped.
#   2. that same boot's frame 200 is not the copyright card a vanilla
#      boot is still on at frame 200 (measured: Pokemon / Nintendo /
#      GAME FREAK / ESRB). The pixels moved.
#   3. no server: a plain boot is still the port's. No "session title".
#   4. PLATREVAMP_BOOT_WORLD still skips to the field, even with a server,
#      so the save-lab boots keep working.
#   5. PLATREVAMP_FAKE_CHARS: the title shows the character list (empty,
#      so NEW CHARACTER) and does not launch the naming screen.
#
# SKIPs when there is no fused build or no ROM.
#
# Usage: boot_test.sh <mmo-root> <build-dir> <engine-dir>
set -eu

ROOT=${1:?usage: boot_test.sh <mmo-root> <build-dir> <engine-dir>}
BUILD=${2:?usage: boot_test.sh <mmo-root> <build-dir> <engine-dir>}
ENGINE=${3:?usage: boot_test.sh <mmo-root> <build-dir> <engine-dir>}

FUSED="$BUILD/fused/pokeplatinum"
ROM="${PC_ROM:-$ENGINE/build/rom/pokeplatinum.us.nds}"

if [ ! -x "$FUSED" ]; then
    echo "boot: SKIP (no fused build: run \`make -C mmo fused\`)"
    exit 0
fi
if [ ! -f "$ROM" ]; then
    echo "boot: SKIP (no ROM under $ENGINE)"
    exit 0
fi

fail=0
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

ok()  { echo "  ok   $1"; }
bad() { echo "  FAIL $1"; fail=1; }

# One unpaced 200-frame boot. Echoes the exit status; the caller reads
# the log and, when DIR is set, frame 200's digest.
boot() { # LOG [DIR] [VAR=VALUE ...]
    _log=$1; shift
    _dir=
    case "${1:-}" in
    /*|./*) _dir=$1; shift ;;
    esac
    env "$@" \
        PC_ROM="$ROM" PC_SAVE="$tmp/run.sav" PC_FRAMES=200 PC_PACE=0 \
        ${_dir:+PC_DUMP_FRAMES="$_dir" PC_DUMP_FROM=200} \
        "$FUSED" > "$_log" 2>&1 && echo 0 || echo $?
}

digest200() {
    awk '$1=="000200"{print $NF}' "$1/frames.txt" 2>/dev/null
}

echo "the session boot is our title, not the opening and not a local new save:"

rc=$(boot "$tmp/session.log" "$tmp/session" PLATREVAMP_SERVER=127.0.0.1:1)
if [ "$rc" -ne 0 ]; then
    bad "a session boot returns (exit $rc)"
    sed -n '$p' "$tmp/session.log"
elif grep -q 'platrevamp: session title' "$tmp/session.log" \
        && ! grep -q 'booting straight into the overworld' "$tmp/session.log"; then
    ok "PLATREVAMP_SERVER skips the opening and does not mint a local new save"
else
    bad "PLATREVAMP_SERVER skips the opening and does not mint a local new save"
    grep -E 'platrevamp:|booting' "$tmp/session.log" || true
fi

rc=$(boot "$tmp/vanilla.log" "$tmp/vanilla")
if [ "$rc" -ne 0 ]; then
    bad "a plain boot returns (exit $rc)"
elif grep -q 'platrevamp: session title' "$tmp/vanilla.log"; then
    bad "a plain boot is still the port's own opening"
else
    ok "a plain boot is still the port's own opening"
fi

sess=$(digest200 "$tmp/session")
vain=$(digest200 "$tmp/vanilla")
if [ -z "$sess" ] || [ -z "$vain" ]; then
    bad "both boots drew frame 200 (session '$sess', vanilla '$vain')"
elif [ "$sess" = "$vain" ]; then
    bad "frame 200 of a session boot is not the copyright card a vanilla boot is still on"
else
    ok "frame 200 of a session boot is not the copyright card a vanilla boot is still on"
fi

rc=$(boot "$tmp/world.log" PLATREVAMP_SERVER=127.0.0.1:1 PLATREVAMP_BOOT_WORLD=1)
if [ "$rc" -ne 0 ]; then
    bad "BOOT_WORLD still returns (exit $rc)"
elif grep -q 'booting straight into the overworld' "$tmp/world.log" \
        && ! grep -q 'platrevamp: session title' "$tmp/world.log"; then
    ok "PLATREVAMP_BOOT_WORLD still skips to the field, even with a server"
else
    bad "PLATREVAMP_BOOT_WORLD still skips to the field, even with a server"
    grep -E 'platrevamp:|booting' "$tmp/world.log" || true
fi

rc=$(boot "$tmp/chars.log" PLATREVAMP_SERVER=127.0.0.1:1 PLATREVAMP_FAKE_CHARS=1)
if [ "$rc" -ne 0 ]; then
    bad "a character-select boot returns (exit $rc)"
    sed -n '$p' "$tmp/chars.log"
elif grep -q 'character select: 0 character(s)' "$tmp/chars.log" \
        && ! grep -qi 'NamingScreen\|gNamingScreenAppTemplate' "$tmp/chars.log"; then
    ok "an empty list is the first screen, and the naming screen is not launched"
else
    bad "an empty list is the first screen, and the naming screen is not launched"
    grep -E 'character select|naming|Naming' "$tmp/chars.log" || true
fi

if [ "$fail" -eq 0 ]; then
    echo "boot: all checks passed"
else
    echo "boot: FAILED"
fi
exit "$fail"
