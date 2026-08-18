#!/bin/sh
# import_test.sh — content ported out of another cartridge is served over the
# player's own image, at the slot our own table says that species draws from.
#
# `mmo/mods/imports` is a package this repo owns whose payload it deliberately
# does not have: `port.recipe` names three Johto starters and the Sinnoh
# starters they land on, and `tools/modport.sh` fills the rest from an image the
# player already has, through the engine port's own `make port`. That split is
# the thing to defend — a recipe with no bytes is worth nothing if the bytes it
# describes never reach the running game, and it is worth less than nothing if
# they reach the wrong member.
#
# What it measures, in order:
#
#   1. static: the package is content and not code — a mod.toml, a recipe every
#      line of which parses, no `.c` or `.h` anywhere under it, and exactly two
#      files TRACKED, so a filled working tree never turns into committed
#      cartridge bytes. Never SKIPs outside a tarball.
#   2. the fill, run into a COPY so the working tree keeps no cartridge bytes:
#      the driver reports the recipe's line count, refuses a ROM whose game code
#      is not the one the recipe asks for, and writes six members per line.
#   3. those members are the ones our own species table computes. `platrevamp-client
#      sprite --species N` resolves a species to a character and a palette member
#      with no engine present; the porter resolves the destination NAME to a
#      number out of the engine tree's table. A disagreement between the two is
#      art drawn onto the wrong Pokemon, and this is where it fails.
#   4. the fused build serves it: with the package on, the game's own NARC
#      readers answer the ported bytes at that member, and the archive is still
#      2964 members — a replacement, not the append the hub makes. With it off
#      the same member is not claimed and the cartridge's own art stands.
#   5. the ported member is the same SHAPE as the one it covers: the NCGR header
#      the engine's sprite loader reads — magic, section, tile dimensions — is
#      byte-identical to the cartridge member's, and the pixels underneath it are
#      not. A sprite that loads and a sprite that is the same picture are two
#      different claims, and this is the first one.
#   6. the player's Platinum image does not move across any of it.
#   8. the driver's own door: the three refusals that used to leave bytes
#      behind — a decomp checkout handed in place of a cartridge, a recipe
#      that fails partway, and art the porter copies and then warns will not
#      draw through this engine's sprite path.
#   7. a Gen 5 cartridge is refused, and the refusal is measured rather than
#      quoted. `--pokemon` turns one down with a member count, and a member
#      count reads like a bound somebody could widen. Read through the porter's
#      own NARC reader the archive differs in three ways and the count is only
#      the first, so there is nothing here to widen.
#
# The probe is PC_MODFS_PROBE_COUNT rather than PC_MODFS_PROBE_NARC for the
# unclaimed case: probe-narc is only defined over a member the overlay claims
# (the engine's own fixture points it at a ROM that does not exist), and asked
# for one it does not claim it falls through to a cartridge read this early in
# boot and dies without a word. probe-count refuses that case by name.
#
# SKIPs the fill without a source cartridge (PLATREVAMP_IMPORT_ROM), the boot half
# without a fused build or a Platinum image, and the Gen 5 half without a Gen 5
# cartridge (PLATREVAMP_GEN5_ROM).
#
# Usage: import_test.sh <mmo-root> <build-dir> <engine-dir>
set -eu

ROOT=${1:?usage: import_test.sh <mmo-root> <build-dir> <engine-dir>}
BUILD=${2:?usage: import_test.sh <mmo-root> <build-dir> <engine-dir>}
ENGINE=${3:?usage: import_test.sh <mmo-root> <build-dir> <engine-dir>}

PKG="$ROOT/mods/imports"
RECIPE="$PKG/port.recipe"
FUSED="$BUILD/fused/pokeplatinum"
CLIENT="$BUILD/platrevamp-client"
ROM="${PC_ROM:-$ENGINE/build/rom/pokeplatinum.us.nds}"
SRC="${PLATREVAMP_IMPORT_ROM:-$ENGINE/../pokeheartgold/build/heartgold.us/pokeheartgold.us.nds}"
SRC5="${PLATREVAMP_GEN5_ROM:-$ENGINE/../pokeblack/baserom.nds}"
GEN5_NARC=a/0/0/4
NARC=poketool/pokegra/pl_pokegra.narc

fail=0
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

ok()  { echo "  ok   $1"; }
bad() { echo "  FAIL $1"; fail=1; }

stamp() { if [ -e "$1" ]; then ls -l --time-style=+%s "$1" | awk '{print $5, $6}';
          else echo absent; fi; }

echo "the imports package is a recipe, not a cartridge:"

if [ -f "$PKG/mod.toml" ] && grep -q '^id = "imports"$' "$PKG/mod.toml"; then
    ok "mod.toml declares the package"
else
    bad "mod.toml declares the package"
fi

if find "$PKG" -name '*.c' -o -name '*.h' | grep -q .; then
    bad "the package holds no C — that is the MODS= door"
else
    ok "the package holds no C"
fi

# What the package TRACKS, not what is on disk: a filled package is the normal
# state of a machine that has run `make import`, and those bytes are the
# cartridge's. git is the only thing that can answer this.
tracked=$(cd "$ROOT" && git ls-files mods/imports 2>/dev/null | wc -l | tr -d ' ')
if [ "$tracked" = 0 ]; then
    echo "  SKIP (not a checkout: cannot ask what the package tracks)"
elif [ "$tracked" = 2 ]; then
    ok "the package tracks two files, and neither is cartridge bytes"
else
    bad "the package tracks two files, and neither is cartridge bytes"
    (cd "$ROOT" && git ls-files mods/imports)
fi

# Every line is <code> <kind> <source> <destination>, and nothing else.
lines=$(awk '!/^[[:space:]]*(#|$)/' "$RECIPE" | wc -l | tr -d ' ')
bad_lines=$(awk '!/^[[:space:]]*(#|$)/ &&
                 !($1 ~ /^[A-Z0-9]{4}$/ && $2 == "pokemon" &&
                   $3 ~ /^[a-z0-9_]+$/ && $4 ~ /^[a-z0-9_]+$/ && NF == 4)' \
            "$RECIPE" | wc -l | tr -d ' ')
if [ "$lines" -gt 0 ] && [ "$bad_lines" -eq 0 ]; then
    ok "all $lines recipe line(s) parse"
else
    bad "all recipe lines parse ($lines line(s), $bad_lines unreadable)"
    awk '!/^[[:space:]]*(#|$)/' "$RECIPE" | head -5
fi

echo "a player's cartridge fills it, and the wrong one does not:"

filled=
if [ ! -f "$SRC" ]; then
    echo "  SKIP (no source cartridge at $SRC; set PLATREVAMP_IMPORT_ROM)"
elif ! command -v python3 >/dev/null 2>&1; then
    echo "  SKIP (no python3 to run the engine's porter)"
elif [ ! -f "$ENGINE/pc/modport.py" ]; then
    echo "  SKIP (no engine checkout at $ENGINE)"
else
    if "$ROOT/tools/modport.sh" "$ENGINE" "$PKG" "$SRC" "$tmp/imports" \
            > "$tmp/fill.log" 2>&1 \
            && grep -q "modport: $lines line(s) from" "$tmp/fill.log"; then
        ok "the driver ports all $lines line(s) into a copy"
        filled=1
    else
        bad "the driver ports all $lines line(s) into a copy"
        tail -3 "$tmp/fill.log"
    fi

    # The image the client itself boots is a Gen 4 image with the same sprite
    # archive, so nothing but the game code stops it answering these lines.
    if [ -f "$ROM" ]; then
        if "$ROOT/tools/modport.sh" "$ENGINE" "$PKG" "$ROM" "$tmp/wrong" \
                > "$tmp/wrong.log" 2>&1; then
            bad "a cartridge the recipe did not ask for is refused"
        elif grep -q 'asks for .* and this image is' "$tmp/wrong.log" \
                && [ ! -d "$tmp/wrong" ]; then
            ok "a cartridge the recipe did not ask for is refused, writing nothing"
        else
            bad "a cartridge the recipe did not ask for is refused, writing nothing"
            tail -2 "$tmp/wrong.log"
        fi
    fi
fi

# --- the driver's own door ------------------------------------------------
#
# Everything above is about a fill that works. These are the three ways one
# does not, and all three used to end with bytes on disk: a source tree in
# place of a cartridge (refused for the wrong reason), a recipe that fails
# partway (two lines' members left behind), and art the porter copies and then
# says will not draw (kept, silently).

echo "the driver refuses before it writes, and writes nothing when it refuses:"

# A decomp checkout is where the SERVER's tables come from. It is not a
# cartridge and it is not a client source, so it is turned down by name --
# "no ROM at decomp/pokeheartgold" reads like a path typo somebody could fix.
tree="$ROOT/../decomp/pokeheartgold"
[ -d "$tree" ] || tree="$ROOT/mods"
if [ ! -d "$ENGINE/pc" ]; then
    echo "  SKIP (no engine checkout at $ENGINE)"
elif "$ROOT/tools/modport.sh" "$ENGINE" "$PKG" "$tree" "$tmp/tree" \
        > "$tmp/tree.log" 2>&1; then
    bad "a source tree handed in place of a cartridge is refused"
elif grep -q 'is not a source for this client' "$tmp/tree.log" \
        && [ ! -d "$tmp/tree" ]; then
    ok "a decompilation checkout is refused by name, writing nothing"
else
    bad "a decompilation checkout is refused by name, writing nothing"
    tail -2 "$tmp/tree.log"
fi

if [ -z "$filled" ]; then
    echo "  SKIP (no cartridge to fail a fill against)"
else
    mkdir -p "$tmp/half"
    cp "$PKG/mod.toml" "$tmp/half/mod.toml"
    # Line one is the recipe's own first line and ports; line two names nothing.
    awk '!/^[[:space:]]*(#|$)/' "$RECIPE" | head -1 > "$tmp/half/port.recipe"
    awk '!/^[[:space:]]*(#|$)/ {print $1, $2, "nosuchmon", $4; exit}' \
        "$RECIPE" >> "$tmp/half/port.recipe"
    if "$ROOT/tools/modport.sh" "$ENGINE" "$tmp/half" "$SRC" "$tmp/halfout" \
            > "$tmp/half.log" 2>&1; then
        bad "a recipe that fails on its second line publishes nothing"
    elif grep -q 'nothing was written' "$tmp/half.log" \
            && [ ! -d "$tmp/halfout/narc" ]; then
        ok "a recipe that fails on its second line publishes nothing,"
        ok "  not the first line's six members"
    else
        bad "a recipe that fails on its second line publishes nothing"
        tail -2 "$tmp/half.log"
        find "$tmp/halfout" -type f 2>/dev/null | head -3
    fi

    # Art the porter copies and then warns about is art the engine's sprite
    # path does not decode -- Diamond's, which no image here is. The rule is
    # the driver's own, so it is driven through the driver: a porter that says
    # anything on stderr after a successful line is a refusal.
    cat > "$tmp/warnport" <<'WRAP'
#!/bin/sh
python3 "$@"; rc=$?
case "$*" in
*--pokemon*) echo "port: warning: 6448-byte NCGR does not decode through" \
                  "Platinum's sprite path" >&2 ;;
esac
exit $rc
WRAP
    chmod +x "$tmp/warnport"
    if PYTHON="$tmp/warnport" "$ROOT/tools/modport.sh" "$ENGINE" "$PKG" "$SRC" \
            "$tmp/warned" > "$tmp/warned.log" 2>&1; then
        bad "art the porter says will not draw is refused, not published"
    elif grep -q 'said it will not draw' "$tmp/warned.log" \
            && [ ! -d "$tmp/warned/narc" ]; then
        ok "art the porter says will not draw is refused, not published"
    else
        bad "art the porter says will not draw is refused, not published"
        tail -2 "$tmp/warned.log"
    fi
fi

echo "each line lands on the member our own table draws that species from:"

# One representative line drives the boot: they differ only in which numbers
# they name, and a boot is measured per-probe rather than per-package.
probe_member=
probe_species=
if [ -z "$filled" ]; then
    echo "  SKIP (nothing was filled)"
elif [ ! -x "$CLIENT" ]; then
    echo "  SKIP (no client binary to compute the table)"
else
    while read -r kind rest; do
        [ "$kind" = pokemon ] || continue
        # port.log: pokemon IPKE:name src (N) -> dst (M) <narc>/<lo>..<hi>
        dst=$(echo "$rest" | sed -n 's/.*-> \([a-z0-9_]*\) (\([0-9]*\)).*/\1 \2/p')
        set -- $dst
        name=${1:-}; num=${2:-}
        span=$(echo "$rest" | sed -n 's|.*/\([0-9]*\)\.\.\([0-9]*\)$|\1 \2|p')
        set -- $span
        lo=${1:-}; hi=${2:-}
        if [ -z "$name" ] || [ -z "$num" ] || [ -z "$lo" ]; then
            bad "the port log names a destination species and a member span"
            continue
        fi
        # The client's own arithmetic, with no engine present: species -> the
        # character and palette members it would read.
        row=$("$CLIENT" sprite --species "$num" 2>/dev/null | head -1)
        char=$(echo "$row" | sed -n 's/.*character \([0-9]*\) palette \([0-9]*\).*/\1/p')
        pal=$(echo "$row" | sed -n 's/.*character \([0-9]*\) palette \([0-9]*\).*/\2/p')
        if [ -z "$char" ] || [ -z "$pal" ]; then
            bad "the client resolves $name ($num) to a sprite member"
            continue
        fi
        if [ "$char" -ge "$lo" ] && [ "$char" -le "$hi" ] \
                && [ "$pal" -ge "$lo" ] && [ "$pal" -le "$hi" ] \
                && [ $((hi - lo)) -eq 5 ]; then
            ok "$name ($num) draws from $char/$pal, inside the ported $lo..$hi"
        else
            bad "$name ($num) draws from $char/$pal, inside the ported $lo..$hi"
        fi
        n=$lo
        missing=
        while [ "$n" -le "$hi" ]; do
            [ -f "$tmp/imports/narc/$NARC/$n" ] || missing="$missing $n"
            n=$((n + 1))
        done
        if [ -z "$missing" ]; then
            ok "all six members $lo..$hi were written"
        else
            bad "all six members $lo..$hi were written (missing:$missing)"
        fi
        probe_member=$char
        probe_species=$name
    done < "$tmp/imports/port.log"
fi

echo "the fused build serves the ported art over the player's image:"

boot() { # LOG VAR=VALUE ...
    _log=$1; shift
    env -u PC_MODS -u PC_MODS_DIR -u PC_MODFS \
        PC_ROM="$ROM" PC_SAVE=none PC_FRAMES=60 PC_PACE=0 \
        "$@" "$FUSED" > "$_log" 2>&1 && echo 0 || echo $?
}

if [ -z "$probe_member" ]; then
    echo "  SKIP (nothing was filled)"
elif [ ! -x "$FUSED" ]; then
    echo "  SKIP (no fused build: run \`make -C mmo fused\`)"
elif [ ! -f "$ROM" ]; then
    echo "  SKIP (no ROM at $ROM)"
else
    rom_before=$(stamp "$ROM")
    member="$tmp/imports/narc/$NARC/$probe_member"

    rc=$(boot "$tmp/on.log" PC_MODS_DIR="$tmp" PC_MODS=imports \
              PC_MODFS_PROBE_COUNT="$NARC/$probe_member")
    got=$(sed -n "s|.*probe-count $NARC \([0-9]*\) $probe_member \([0-9]*\) \(.*\)|\1 \2 \3|p" \
          "$tmp/on.log")
    set -- ${got:-}
    count=${1:-}; size=${2:-}; hex=${3:-}
    if [ "$rc" -ne 0 ] || [ -z "$count" ]; then
        bad "the ported member reads back through the game's NARC path"
        tail -3 "$tmp/on.log"
    elif [ "$size" = "$(wc -c < "$member" | tr -d ' ')" ] \
            && [ "$hex" = "$(xxd -p -c 100000 "$member" | tr -d '\n')" ]; then
        ok "$probe_species's member $probe_member is the package's $size bytes"
    else
        bad "$probe_species's member $probe_member is the package's bytes"
        echo "       served $size bytes"
    fi
    if [ "${count:-0}" = 2964 ]; then
        ok "the archive is still 2964 members — a replacement, not an append"
    else
        bad "the archive is still 2964 members (got ${count:-none})"
    fi

    rc=$(boot "$tmp/off.log" PC_MODFS_PROBE_COUNT="$NARC/$probe_member")
    if [ "$rc" -ne 0 ] \
            && grep -q "member not claimed: $NARC/$probe_member" "$tmp/off.log"; then
        ok "without the package the overlay claims nothing there"
    else
        bad "without the package the overlay claims nothing there"
        tail -2 "$tmp/off.log"
    fi

    # The game's other read path, the one a sprite load actually takes: the
    # probe compares an object read against an index-pair read before printing.
    rc=$(boot "$tmp/narc.log" PC_MODS_DIR="$tmp" PC_MODS=imports \
              PC_MODFS_PROBE_NARC="$NARC/$probe_member")
    hex=$(sed -n "s|.*probe-narc $NARC/$probe_member [0-9]* ||p" "$tmp/narc.log")
    if [ "$rc" -eq 0 ] \
            && [ "$hex" = "$(xxd -p -c 100000 "$member" | tr -d '\n')" ]; then
        ok "NARC_ReadWholeMember agrees with the index-pair read on those bytes"
    else
        bad "NARC_ReadWholeMember agrees with the index-pair read on those bytes"
        tail -2 "$tmp/narc.log"
    fi

    # What the cartridge has at that member, taken with the same tool.
    if python3 "$ENGINE/pc/modport.py" --rom "$ROM" --out "$tmp/vanilla" \
            --narc "$NARC" --member "$probe_member" > "$tmp/van.log" 2>&1; then
        van="$tmp/vanilla/narc/$NARC/$probe_member"
        if cmp -s "$van" "$member"; then
            bad "the ported art is not the cartridge's own"
        elif cmp -s -n 32 "$van" "$member"; then
            ok "same NCGR header as the member it covers, different pixels"
        else
            bad "same NCGR header as the member it covers, different pixels"
            xxd -l 32 "$van"; xxd -l 32 "$member"
        fi
    else
        bad "the cartridge's own member at $probe_member can be read back"
        tail -2 "$tmp/van.log"
    fi

    if [ "$rom_before" = "$(stamp "$ROM")" ]; then
        ok "the player's image did not move across any of it"
    else
        bad "the player's image did not move across any of it"
    fi
fi

# The porter's answer for a Gen 5 cartridge is a member count -- 14285 where
# Gen 4 has 2964 -- and on its own a count reads like a bound somebody could
# widen. Everything below is taken with the same reader the porter uses, and
# together it says the bound is not what is in the way: a species does not
# occupy six members there, the character sheets are not stored the way this
# engine's loader reads one, and most of the members a Gen 5 block holds are
# resources the Gen 4 sprite path has no consumer for.

echo "a Gen 5 cartridge is refused, and the count is the least of it:"

if [ ! -f "$SRC5" ]; then
    echo "  SKIP (no Gen 5 cartridge at $SRC5; set PLATREVAMP_GEN5_ROM)"
elif ! command -v python3 > /dev/null 2>&1; then
    echo "  SKIP (no python3 to run the porter)"
else
    port5() { python3 "$ENGINE/pc/modport.py" --rom "$SRC5" --out "$tmp/gen5" \
                      "$@"; }

    # It refuses out of its catalog, before reading a byte of the archive.
    if port5 --pokemon chikorita --as piplup > "$tmp/g5.log" 2>&1; then
        bad "the porter refuses --pokemon on a Gen 5 image"
    elif grep -q 'Gen-5 pokegra' "$tmp/g5.log" \
            && [ ! -d "$tmp/gen5/narc" ]; then
        ok "the porter refuses --pokemon on a Gen 5 image, writing nothing"
    else
        bad "the porter refuses --pokemon on a Gen 5 image, writing nothing"
        head -2 "$tmp/g5.log"
    fi

    # And our own driver turns the image away at the door, out of the same
    # catalog line that named the game, rather than starting a recipe and
    # letting the porter answer line by line.
    mkdir -p "$tmp/g5pkg"
    cp "$PKG/mod.toml" "$tmp/g5pkg/mod.toml"
    awk '!/^[[:space:]]*(#|$)/ {print "IRBO", $2, $3, $4; exit}' "$RECIPE" \
        > "$tmp/g5pkg/port.recipe"
    if "$ROOT/tools/modport.sh" "$ENGINE" "$tmp/g5pkg" "$SRC5" "$tmp/g5out" \
            > "$tmp/g5drv.log" 2>&1; then
        bad "the driver refuses a Gen 5 image before it ports a line"
    elif grep -q 'has no sprite archive this client can take' "$tmp/g5drv.log" \
            && [ ! -d "$tmp/g5out" ]; then
        ok "the driver refuses the image itself, naming the game and the shape"
    else
        bad "the driver refuses the image itself, naming the game and the shape"
        tail -2 "$tmp/g5drv.log"
    fi

    # The count itself, derived rather than quoted: ask past any end and the
    # reader answers with how many there are.
    port5 --narc "$GEN5_NARC" --member 99999999 > "$tmp/g5count.log" 2>&1 || true
    n5=$(sed -n "s/.*has \([0-9][0-9]*\) members;.*/\1/p" "$tmp/g5count.log")
    if [ "${n5:-0}" -gt 0 ] && [ $((n5 % 6)) -ne 0 ]; then
        ok "$GEN5_NARC holds $n5 members, which is not a whole number of the"
        ok "  six a species occupies here -- species*6+face addresses nothing"
    else
        bad "the Gen 5 archive's count is read, and is not a multiple of six"
        cat "$tmp/g5count.log"
    fi

    # Four members out of the first two blocks. Under this engine's arithmetic
    # member 0 is a character sheet, member 4 a palette, and member 6 the next
    # species' first sheet. None of the three is what is there.
    g5member() { port5 --narc "$GEN5_NARC" --member "$1" > /dev/null 2>&1 \
                 && echo "$tmp/gen5/narc/$GEN5_NARC/$1"; }
    magic() { head -c 4 "$1" | tr -dc 'A-Z'; }
    first() { od -An -N1 -tx1 "$1" | tr -d ' \n'; }

    m0=$(g5member 0); m4=$(g5member 4); m6=$(g5member 6); m20=$(g5member 20)
    if [ -f "${m0:-}" ] && [ -f "${m4:-}" ] && [ -f "${m6:-}" ] \
            && [ -f "${m20:-}" ]; then
        if [ "$(first "$m0")" = 11 ] && [ "$(magic "$m0")" != RGCN ]; then
            ok "member 0 is LZ-compressed, not the bare RGCN the loader reads"
        else
            bad "member 0 is LZ-compressed, not the bare RGCN the loader reads"
            xxd -l 8 "$m0"
        fi

        if [ "$(magic "$m4")" = RECN ] && [ "$(magic "$m6")" = RCMN ]; then
            ok "members 4 and 6 are cell and multi-cell resources, where a Gen 4"
            ok "  block has a palette and the next species' first sheet"
        else
            bad "members 4 and 6 are cell and multi-cell resources"
            xxd -l 8 "$m4"; xxd -l 8 "$m6"
        fi

        # Where the block actually restarts. 20, not 6.
        if [ "$(first "$m20")" = "$(first "$m0")" ] \
                && [ "$(first "$m6")" != "$(first "$m0")" ]; then
            ok "the kind at member 0 comes round again at 20, not at 6"
        else
            bad "the kind at member 0 comes round again at 20, not at 6"
        fi
    else
        bad "the first two blocks of $GEN5_NARC can be read"
    fi
fi

if [ "$fail" -ne 0 ]; then
    echo "import: FAILED"
    exit 1
fi
echo "import: all checks passed"
