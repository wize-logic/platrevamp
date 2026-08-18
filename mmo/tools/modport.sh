#!/bin/sh
# Fill a content package from a cartridge the player already owns.
#
#   modport.sh <engine-dir> <package-dir> <rom> [out-dir]
#
# The package tracks a recipe and a mod.toml. It does not track the bytes those
# lines name, and it never will: those are the cartridge's, and this repository
# ships a client, not somebody else's art. So the payload is made on the machine
# that has the image, from the image, by the engine port's own `make port` --
# the same door the running client already goes through for its own ROM.
#
# WHAT MAY CROSS, PER SOURCE. Sprites, and only from an image whose sprite
# archive this engine's own loader reads back. That is the whole list, and it is
# a decision rather than a to-do:
#
#   Platinum   native. Nothing to port; the client already draws it.
#   HeartGold  sprites. Six members a species, the same NCGR the loader reads,
#              proved by reading the ported member back through the game.
#   Diamond    nothing. The porter extracts and then says the sheet does not
#              decode through this sprite path, so the fill is refused below.
#   Black      nothing. A species is not six members there and the sheets are
#              compressed; mmo/tests/import_test.sh measures the shape.
#   maps/text  refused by name, in the recipe loop. mmo/MAPFORMATS.md.
#
# A DECOMP CHECKOUT IS NOT A SOURCE. Some of those games have one in this repo
# and it feeds the server's tables; it is not a cartridge and it does not feed
# the client. Handed a directory this refuses by name rather than by failing a
# file test, because "no ROM at decomp/pokeheartgold" reads like a path typo.
#
# WHY THE GAME CODE IS CHECKED FIRST. `--pokemon` reads whichever sprite archive
# the image's game code names, and every Gen 4 image has one. Handed the wrong
# cartridge it would therefore succeed, silently, with the wrong art -- Diamond's
# Chikorita answering a line that asked for HeartGold's. One `--identify` up
# front turns that into a refusal that names both codes, and the same line says
# whether the image has a sprite archive this engine reads at all.
#
# WHY THE FILL IS STAGED. The porter writes a line at a time and each line is
# final, so a recipe that fails on its third line used to leave two lines' worth
# of members and a port.log behind -- a package that loads, half filled, looking
# like it worked. Every line goes into a temporary directory and the payload is
# published only once all of them are through, so a refusal writes nothing.
#
# OUT defaults to the package itself, which is the useful thing: a filled
# package is a loadable one. Point it elsewhere (the suite does) to fill a copy
# and leave the working tree alone.
set -eu

if [ $# -lt 3 ]; then
    echo "usage: modport.sh <engine-dir> <package-dir> <rom> [out-dir]" >&2
    exit 2
fi

ENGINE=$1
PKG=$2
ROM=$3
OUT=${4:-$2}

RECIPE="$PKG/port.recipe"

[ -d "$ENGINE/pc" ]  || { echo "modport: no engine port at $ENGINE/pc" >&2; exit 1; }
[ -f "$RECIPE" ]     || { echo "modport: no recipe at $RECIPE" >&2; exit 1; }
[ -f "$PKG/mod.toml" ] || { echo "modport: no mod.toml at $PKG/mod.toml" >&2; exit 1; }
if [ -d "$ROM" ]; then
    echo "modport: $ROM is a directory -- a decompilation checkout is not a" \
         "source for this client. Content crosses from a cartridge image the" \
         "player owns, not from a source tree; hand this an .nds file" >&2
    exit 1
fi
[ -f "$ROM" ]        || { echo "modport: no ROM at $ROM" >&2; exit 1; }

PYTHON=${PYTHON:-python3}

# What the image says it is. The porter prints one line; the code is its first
# word, and anything else here is an image this tool cannot reason about.
ident=$("$PYTHON" "$ENGINE/pc/modport.py" --rom "$ROM" --identify) || exit 1
code=${ident#port: }
code=${code%% *}
case "$code" in
[A-Z0-9][A-Z0-9][A-Z0-9][A-Z0-9]) ;;
*) echo "modport: could not read a game code out of $ROM ($ident)" >&2; exit 1 ;;
esac

# Read the whole recipe before writing anything, so a file with a bad line in
# the middle leaves no half-filled package behind.
lines=0
while read -r want kind src dst rest; do
    case "$want" in ''|\#*) continue ;; esac
    if [ -n "${rest:-}" ] || [ -z "${dst:-}" ]; then
        echo "modport: $RECIPE: cannot read '$want $kind $src $dst ${rest:-}'" >&2
        exit 1
    fi
    if [ "$want" != "$code" ]; then
        echo "modport: $RECIPE asks for $want and this image is $code ($ROM)" >&2
        exit 1
    fi
    case "$kind" in
    pokemon) ;;
    map|text)
        # Not unimplemented -- refused. A foreign region's per-tile meanings and
        # its script opcodes are numbered by the game they came from, and no
        # source this repository can read names a single one of either, in
        # any generation. MAPFORMATS.md is the measurement. A line that asked
        # for one would produce a map that draws and lies about where the
        # walls are, so it stops here rather than at the porter.
        echo "modport: $RECIPE: '$kind' is refused rather than unported --" \
             "a foreign region's tile meanings and script opcodes have no" \
             "oracle in any source here; see mmo/MAPFORMATS.md" >&2
        exit 1 ;;
    *) echo "modport: $RECIPE: '$kind' is not a kind this tool ports" >&2; exit 1 ;;
    esac
    lines=$((lines + 1))
done < "$RECIPE"

if [ "$lines" -eq 0 ]; then
    echo "modport: $RECIPE names nothing to port" >&2
    exit 1
fi

# Whether this image has sprites this engine reads, out of the same line that
# named the game. The porter's own catalog answers it, so there is no second
# table of game codes here to drift out of step with that one.
case "$ident" in
*" pokemon=refused ("*)
    why=${ident#* pokemon=refused (}
    echo "modport: $code has no sprite archive this client can take a species" \
         "out of -- the porter reads it as: ${why%)}. That is the archive's" \
         "shape and not a limit to widen; mmo/tests/import_test.sh measures it" >&2
    exit 1 ;;
*" pokemon="*) ;;
*)
    echo "modport: $code is not an image the porter has a sprite catalog for" \
         "($ident)" >&2
    exit 1 ;;
esac

# Every line into a staging directory, so nothing is published until all of
# them are through. The porter needs the mod.toml beside them or it writes a
# generated one of its own.
STAGE=$(mktemp -d) || exit 1
trap 'rm -rf "$STAGE"' EXIT INT HUP TERM
cp "$PKG/mod.toml" "$STAGE/mod.toml"
cp "$RECIPE" "$STAGE/port.recipe"

while read -r want kind src dst rest; do
    case "$want" in ''|\#*) continue ;; esac
    "$PYTHON" "$ENGINE/pc/modport.py" --rom "$ROM" --out "$STAGE" \
        --pokemon "$src" --as "$dst" 2> "$STAGE/port.err" || {
            cat "$STAGE/port.err" >&2
            echo "modport: $src was refused, so nothing was written" >&2
            exit 1
        }
    # The porter says nothing on stderr when the art it just copied decodes
    # through this engine's sprite path, and warns when it does not (Diamond).
    # A package the loader will not draw is worse than no package: it loads,
    # and the species is a blank. So a warning is a refusal here.
    if [ -s "$STAGE/port.err" ]; then
        cat "$STAGE/port.err" >&2
        echo "modport: the porter ported '$src' and then said it will not" \
             "draw, so nothing was written" >&2
        exit 1
    fi
done < "$RECIPE"
rm -f "$STAGE/port.err"

mkdir -p "$OUT"
if [ "$OUT" != "$PKG" ]; then
    cp "$STAGE/mod.toml" "$OUT/mod.toml"
    cp "$STAGE/port.recipe" "$OUT/port.recipe"
fi
if [ -d "$STAGE/narc" ]; then cp -R "$STAGE/narc" "$OUT/"; fi
if [ -f "$STAGE/port.log" ]; then cat "$STAGE/port.log" >> "$OUT/port.log"; fi

echo "modport: $lines line(s) from $code into $OUT"
