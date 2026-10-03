#!/bin/sh
# onebin_test.sh — the one program a desktop release is.
#
# The fused binary carries the front door and the window (include/inproc.h,
# launcher/onebin.c). What it must keep doing, measured without a display:
#
#   * started as pokeplatinum it is the bare game, as every other check here
#     runs it -- --help is the engine's own;
#   * started under any other name it is the front door -- --help is the
#     launcher's, and the plan names the program itself as both the game and
#     the window;
#   * the DS network stack's libc names (GameSpy's socket, connect, time...)
#     are not exported, or every library loaded at run time -- X11, the sound
#     server -- would bind to the console's network stack;
#   * the program's own setenv/unsetenv/putenv ARE exported, because they are
#     what keeps a getenv on one thread from walking an environment another
#     thread just freed (a crash in the game's first frame, every session).
#
# SKIPs without a fused build. Linux only: the PE is checked by its link.
#
# Usage: onebin_test.sh <mmo-root> <build-dir>
set -eu

ROOT=${1:?usage: onebin_test.sh <mmo-root> <build-dir>}
BUILD=${2:?usage: onebin_test.sh <mmo-root> <build-dir>}
FUSED="$BUILD/fused/pokeplatinum"

fails=0
ok()  { printf '  ok   %s\n' "$1"; }
bad() { printf '  FAIL %s\n' "$1"; fails=$((fails + 1)); }

echo "the one program:"
if [ ! -x "$FUSED" ]; then
    echo "  SKIP no fused build at $FUSED (make -C mmo fused)"
    exit 0
fi
if ! nm "$FUSED" 2>/dev/null | grep -q ' T platrevamp_launcher_main$'; then
    echo "  SKIP $FUSED was linked without the front door (ONEBIN=0)"
    exit 0
fi

TMP=$(mktemp -d "${TMPDIR:-/tmp}/platrevamp-onebin-XXXXXX")
trap 'rm -rf "$TMP"' EXIT INT TERM
mkdir -p "$TMP/platrevamp/rom" "$TMP/platrevamp/mods" "$TMP/cfg/platrevamp"
cp "$FUSED" "$TMP/platrevamp/platrevamp"

out=$(PLATREVAMP_LOGS="$TMP/logs" timeout 60 "$FUSED" --help 2>&1 || true)
case "$out" in
    *"Usage: pokeplatinum"*) ok "as pokeplatinum it is the bare game" ;;
    *) bad "as pokeplatinum it did not answer as the game: $(printf '%s' "$out" | head -2)" ;;
esac

out=$(cd "$TMP" && XDG_CONFIG_HOME="$TMP/cfg" PLATREVAMP_LOGS="$TMP/logs" \
      timeout 60 "$TMP/platrevamp/platrevamp" --help 2>&1 || true)
case "$out" in
    *"usage:"*"The front door"*) ok "under its release name it is the front door" ;;
    *) bad "under its release name it did not answer as the front door: $(printf '%s' "$out" | head -2)" ;;
esac

# The plan, with cartridges named that are not there: the front door says what
# is missing and prints nothing -- which is the point, it never got to a plan.
# So the plan is read through --print-plan only when a cartridge folder exists;
# the names in it are what is checked.
roms="$ROOT/../roms"
if [ -d "$roms" ] && ls "$roms"/*.nds >/dev/null 2>&1; then
    plan=$(cd "$TMP" && XDG_CONFIG_HOME="$TMP/cfg" PLATREVAMP_LOGS="$TMP/logs" \
           PLATREVAMP_ROMS="$roms" timeout 60 "$TMP/platrevamp/platrevamp" --print-plan 2>&1 || true)
    case "$plan" in
        *"port $TMP/platrevamp/platrevamp"*"view $TMP/platrevamp/platrevamp "*)
            ok "the plan runs the game and the window as the program itself" ;;
        *"port "*) bad "the plan names another program: $(printf '%s\n' "$plan" | grep '^port\|^view')" ;;
        *) echo "  SKIP no plan without all three cartridges here" ;;
    esac
else
    echo "  SKIP the plan: no cartridges in $roms"
fi

exported=$(nm -D --defined-only "$FUSED" | awk '{print $3}')
leaked=""
for n in socket connect send recv sendto recvfrom bind listen accept time; do
    printf '%s\n' "$exported" | grep -qx "$n" && leaked="$leaked $n"
done
[ -z "$leaked" ] && ok "the DS network stack's libc names stay inside the program" \
                 || bad "exported to every library loaded at run time:$leaked"
missing=""
for n in setenv unsetenv putenv; do
    printf '%s\n' "$exported" | grep -qx "$n" || missing="$missing $n"
done
[ -z "$missing" ] && ok "its own environment writers are the ones every library binds to" \
                  || bad "not exported, so a library's write can free a reader's environment:$missing"

needed=$(readelf -d "$FUSED" | sed -n 's/.*NEEDED.*\[\(.*\)\].*/\1/p' | sort | tr '\n' ' ')
case "$needed" in
    "libc.so.6 libm.so.6 ") ok "it names only libc and libm; the window system is loaded at run time" ;;
    *) bad "it names more than libc and libm: $needed" ;;
esac

if [ "$fails" -gt 0 ]; then
    echo "onebin: $fails check(s) FAILED"
    exit 1
fi
echo "onebin: all checks passed"
