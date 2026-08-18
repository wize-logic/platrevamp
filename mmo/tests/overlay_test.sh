#!/bin/sh
# overlay_test.sh — a hub is loose files over the player's image, not a rebuild.
#
# The hub the first player lands on is a content package: `mmo/mods/hub`
# and `mmo/mods/bodies`, tracked as source (terrain, model, events,
# scripts, text, records) with no `.c` in either. The claim this check
# defends is that such a package reaches the running game WITHOUT
# rebuilding anything: not the 128 MiB image, not the port binary. The
# player builds one image, once; everything we add rides in front of it.
#
# What it measures, in order:
#
#   1. static: each package has a `mod.toml`, no `.c` anywhere under it,
#      and its map record pins its own header id. The compile-time door
#      (`mods/platrevamp`, C and patches) is a different directory.
#   2. the cook, run from a COPY of the tracked sources so the working
#      tree is untouched, reports "no rebuild" for both packages, freezes
#      the record's id, and appends NARC members past the cartridge's
#      last. The engine's built image and its `build/rom/.ninja_log` do
#      not move across it — `ninja -C build/rom` is not on this path.
#   3. the fused build serves it: the packages load in order, the game's
#      own `MapHeader_Get*` answer for the new header, and the appended
#      land-data member reads back through the game's own NARC path.
#   4. the bytes are the package's, not the cartridge's: with the
#      packages off, the same member is not claimed; with them on, a
#      vanilla member is not claimed either — the overlay serves what it
#      declares and the image serves the rest.
#   5. the two doors stay apart: `platrevamp` in PC_MODS is a boot error
#      that names `MODS=`, and a package whose `requires` is unmet
#      refuses by name rather than loading half a hub.
#
# The probes (PC_MODFS_PROBE_MAP, PC_MODFS_PROBE_COUNT) are the engine's
# own: they read through the game's getters and NARC readers, so a miss
# is a miss rather than a table lookup that agrees with itself.
#
# The matrix is the discriminating half of the map probe. Asked for a
# header one past the end of its own table, the engine does not refuse:
# it reads past the array and answers area=6 matrix=0. So the area alone
# would pass over a hub that never loaded.
#
# SKIPs the cook half without an engine checkout or python3, and the
# boot half without a fused build or a ROM.
#
# Usage: overlay_test.sh <mmo-root> <build-dir> <engine-dir>
set -eu

ROOT=${1:?usage: overlay_test.sh <mmo-root> <build-dir> <engine-dir>}
BUILD=${2:?usage: overlay_test.sh <mmo-root> <build-dir> <engine-dir>}
ENGINE=${3:?usage: overlay_test.sh <mmo-root> <build-dir> <engine-dir>}

FUSED="$BUILD/fused/pokeplatinum"
ROM="${PC_ROM:-$ENGINE/build/rom/pokeplatinum.us.nds}"
MODS="$ROOT/mods"

fail=0
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

ok()  { echo "  ok   $1"; }
bad() { echo "  FAIL $1"; fail=1; }

# A file's identity as this check cares about it: size and mtime. Cheap
# enough to take around every step, and it moves when a build writes.
stamp() { # PATH
    if [ -e "$1" ]; then
        ls -l --time-style=+%s "$1" | awk '{print $5, $6}'
    else
        echo absent
    fi
}

echo "the hub this repo owns is content, not code:"

for pkg in bodies hub; do
    dir="$MODS/$pkg"
    if [ ! -f "$dir/mod.toml" ]; then
        bad "$pkg has a mod.toml"
        continue
    fi
    if find "$dir" -name '*.c' -o -name '*.h' | grep -q .; then
        bad "$pkg carries no C"
    else
        ok "$pkg is a mod.toml and content, with no C in it"
    fi
done

MAPID=$(sed -n 's/.*"id"[[:space:]]*:[[:space:]]*\([0-9]*\).*/\1/p' \
        "$MODS/hub/records/maps/hub.json" 2>/dev/null | head -1)
if [ -n "${MAPID:-}" ]; then
    ok "the hub's map record pins header $MAPID"
else
    bad "the hub's map record pins its own header id"
fi

if [ -d "$MODS/platrevamp/patches" ] && [ ! -f "$MODS/platrevamp/mod.toml" ]; then
    ok "the compile-time door is a different directory with no mod.toml"
else
    bad "the compile-time door is a different directory with no mod.toml"
fi

echo "a hub cooks from its tracked sources, and the cook rebuilds nothing:"

cooked=
if [ ! -f "$ENGINE/pc/modcook.py" ]; then
    echo "  SKIP (no cook under $ENGINE)"
elif ! command -v python3 > /dev/null 2>&1; then
    echo "  SKIP (no python3)"
elif [ -z "${MAPID:-}" ]; then
    echo "  SKIP (no map record to cook)"
else
    cp -r "$MODS/bodies" "$MODS/hub" "$tmp/"
    rm -rf "$tmp/bodies/.cooked" "$tmp/hub/.cooked"

    rom_before=$(stamp "$ROM")
    ninja_before=$(stamp "$ENGINE/build/rom/.ninja_log")
    pcbin_before=$(stamp "$ENGINE/build/pc/pokeplatinum")

    if env -u PC_MODS -u PC_MODS_DIR -u PC_MODFS \
            make -f "$ENGINE/pc/Makefile" cook \
            PC_MODS_DIR="$tmp" PC_MODS=bodies,hub \
            > "$tmp/cook.log" 2>&1; then
        crc=0
    else
        crc=$?
    fi

    rom_after=$(stamp "$ROM")
    ninja_after=$(stamp "$ENGINE/build/rom/.ninja_log")
    pcbin_after=$(stamp "$ENGINE/build/pc/pokeplatinum")

    if [ "$crc" -ne 0 ]; then
        bad "the cook runs over a copy of the tracked sources (exit $crc)"
        tail -3 "$tmp/cook.log"
    elif [ "$(grep -c 'no rebuild' "$tmp/cook.log")" -eq 2 ]; then
        ok "both packages cook, and both say no rebuild"
        cooked=1
    else
        bad "both packages cook, and both say no rebuild"
        tail -3 "$tmp/cook.log"
    fi

    if [ "$rom_before" = "$rom_after" ] && [ "$ninja_before" = "$ninja_after" ] \
            && [ "$pcbin_before" = "$pcbin_after" ]; then
        ok "the built image, its ninja log and the port binary did not move"
    else
        bad "the built image, its ninja log and the port binary did not move"
        echo "       image  $rom_before -> $rom_after"
        echo "       ninja  $ninja_before -> $ninja_after"
        echo "       binary $pcbin_before -> $pcbin_after"
        echo "       (a concurrent engine build is the other explanation:"
        echo "        \`make -C mmo enginecheck\` says whether that tree moved)"
    fi
fi

LAND=fielddata/land_data/land_data.narc
MATRIX=fielddata/mapmatrix/map_matrix.narc
land_idx=
matrix_idx=
if [ -n "$cooked" ]; then
    ids="$tmp/hub/.cooked/ids.toml"
    if grep -q "\"hub:map/hub\" = $MAPID" "$ids" 2>/dev/null; then
        ok "the cook froze hub:map/hub at the record's $MAPID"
    else
        bad "the cook froze hub:map/hub at the record's $MAPID"
        cat "$ids" 2>/dev/null || true
    fi

    land_idx=$(ls "$tmp/hub/.cooked/narc/$LAND" 2>/dev/null | head -1)
    matrix_idx=$(ls "$tmp/hub/.cooked/narc/$MATRIX" 2>/dev/null | head -1)
    if [ -n "$land_idx" ] && [ -n "$matrix_idx" ]; then
        ok "the cook wrote land_data/$land_idx and map_matrix/$matrix_idx"
    else
        bad "the cook wrote a land-data member and a matrix member"
        find "$tmp/hub/.cooked/narc" -type f 2>/dev/null | head -8
    fi
fi

echo "the fused build serves the hub over the player's image:"

# One boot. The probe variables stop the run at the read they name, so
# each of these is a fraction of a second rather than a paced boot.
boot() { # LOG VAR=VALUE ...
    _log=$1; shift
    env -u PC_MODS -u PC_MODS_DIR -u PC_MODFS \
        PC_ROM="$ROM" PC_SAVE=none PC_FRAMES=60 PC_PACE=0 \
        "$@" "$FUSED" > "$_log" 2>&1 && echo 0 || echo $?
}

if [ ! -x "$FUSED" ]; then
    echo "  SKIP (no fused build: run \`make -C mmo fused\`)"
elif [ ! -f "$ROM" ]; then
    echo "  SKIP (no ROM at $ROM)"
elif [ -z "$cooked" ]; then
    echo "  SKIP (nothing cooked to serve)"
else
    rom_before=$(stamp "$ROM")

    rc=$(boot "$tmp/map.log" PC_MODS_DIR="$tmp" PC_MODS=bodies,hub \
              PC_MODFS_PROBE_MAP="$MAPID")
    if [ "$rc" -ne 0 ]; then
        bad "a boot with the two packages returns (exit $rc)"
        tail -3 "$tmp/map.log"
    elif grep -q 'modfs: .*order=\[bodies, hub\]' "$tmp/map.log"; then
        ok "both packages load, in the order they were listed"
    else
        bad "both packages load, in the order they were listed"
        grep -a modfs "$tmp/map.log" || true
    fi

    if grep -q "modfs: probe-map $MAPID area=[0-9]* matrix=$matrix_idx" \
            "$tmp/map.log"; then
        ok "the game's own getters answer for header $MAPID (matrix $matrix_idx)"
    else
        bad "the game's own getters answer for header $MAPID (matrix $matrix_idx)"
        grep -a probe-map "$tmp/map.log" || true
    fi

    rc=$(boot "$tmp/count.log" PC_MODS_DIR="$tmp" PC_MODS=bodies,hub \
              PC_MODFS_PROBE_COUNT="$LAND/$land_idx")
    grew=$(sed -n "s|.*probe-count $LAND \([0-9]*\) $land_idx \([0-9]*\) .*|\1 \2|p" \
           "$tmp/count.log")
    set -- ${grew:-}
    count=${1:-}
    size=${2:-}
    if [ "$rc" -ne 0 ] || [ -z "$count" ]; then
        bad "the appended land-data member reads back through the game's NARC path"
        tail -3 "$tmp/count.log"
    elif [ "$count" -eq $((land_idx + 1)) ] && [ "$size" -gt 0 ]; then
        ok "land_data grew to $count members and member $land_idx is $size bytes"
    else
        bad "land_data grows by exactly the member the cook appended"
        echo "       count $count, member $land_idx, size $size"
    fi

    rc=$(boot "$tmp/vanilla.log" PC_MODFS_PROBE_COUNT="$LAND/$land_idx")
    if [ "$rc" -ne 0 ] \
            && grep -q "member not claimed: $LAND/$land_idx" "$tmp/vanilla.log"; then
        ok "without the packages the cartridge does not have that member"
    else
        bad "without the packages the cartridge does not have that member"
        tail -2 "$tmp/vanilla.log"
    fi

    rc=$(boot "$tmp/first.log" PC_MODS_DIR="$tmp" PC_MODS=bodies,hub \
              PC_MODFS_PROBE_COUNT="$LAND/0")
    if [ "$rc" -ne 0 ] \
            && grep -q "member not claimed: $LAND/0" "$tmp/first.log"; then
        ok "with them on, a vanilla member is still the image's"
    else
        bad "with them on, a vanilla member is still the image's"
        tail -2 "$tmp/first.log"
    fi

    rc=$(boot "$tmp/plugin.log" PC_MODS_DIR="$MODS" PC_MODS=platrevamp)
    if [ "$rc" -ne 0 ] && grep -q "compile-time plugin; use MODS=" "$tmp/plugin.log"; then
        ok "'platrevamp' in PC_MODS is a boot error that names the other door"
    else
        bad "'platrevamp' in PC_MODS is a boot error that names the other door"
        tail -2 "$tmp/plugin.log"
    fi

    rc=$(boot "$tmp/requires.log" PC_MODS_DIR="$tmp" PC_MODS=hub \
              PC_MODFS_PROBE_MAP="$MAPID")
    if [ "$rc" -ne 0 ] && grep -q "requires 'bodies'" "$tmp/requires.log"; then
        ok "the hub without what it requires refuses by name"
    else
        bad "the hub without what it requires refuses by name"
        tail -2 "$tmp/requires.log"
    fi

    if [ "$rom_before" = "$(stamp "$ROM")" ]; then
        ok "the player's image did not move across any of it"
    else
        bad "the player's image did not move across any of it"
    fi
fi

if [ "$fail" -ne 0 ]; then
    echo "overlay: FAILED"
    exit 1
fi
echo "overlay: all checks passed"
