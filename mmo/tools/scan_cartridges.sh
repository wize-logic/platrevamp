#!/bin/sh
# scan_cartridges.sh — the folder a player drops cartridges into, read.
#
#   scan_cartridges.sh [folder] [--quiet]
#
# Until now a source cartridge reached this client as `IMPORT_ROM=` on a make
# line, which is a developer typing an absolute path. Retail's whole ROM story
# for a player is a folder: files go in, the client works out what each one is,
# and it says what it found -- including the files that were not cartridges,
# because "I put it in the folder and nothing happened" is the bug report this
# prevents.
#
# The folder is the repo's own `roms/`, which already exists for codegen's GBA
# images and is already gitignored by a rule that keeps everything in it. One
# folder, two readers, no second place for a player to look.
#
# WHAT IDENTIFIES A FILE. The porter's `--identify`, and nothing here. A second
# reader of an NDS header is exactly what SETTLED §73 refuses, and it is also
# how two answers about one cartridge start: the porter says IPKE and the
# scanner says something else. So every file is handed to the porter, and its
# answer is looked up in mmo/data/CARTRIDGES.
#
# TWO DECISIONS, RECORDED RATHER THAN LEFT TO DRIFT:
#
#   * A COMPRESSED ARCHIVE IS NOT OPENED. Retail bundles libarchive so a player
#     can drop a .zip in, and pays for it with a dependency and a decompression
#     bomb. A sentence telling somebody to unzip their file costs nothing and
#     is refused by name here, which is the whole feature at none of the price.
#   * A CARTRIDGE IS READ WHERE IT LIES. Retail copies on Android and
#     references on desktop; this is desktop. Copying a 128MB image the player
#     already owns into a second place makes two things to keep and two things
#     to delete, and the porter never writes to the image -- import_test.sh
#     checks that the player's file does not move across a whole fill.
#
# The manifest is written beside the images as `cartridges.found`, so the next
# run and the launcher read one answer rather than each scanning.
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
repo=$(CDPATH= cd -- "$root/.." && pwd)

folder=${1:-$repo/roms}
case "${1:-}" in --quiet) folder=$repo/roms ;; esac
quiet=0
for a in "$@"; do [ "$a" = --quiet ] && quiet=1; done

ENGINE=${ENGINE_DIR:-$(cd "$(dirname "$0")/../.." && pwd)/engine}
PORTER=$ENGINE/pc/modport.py
PYTHON=${PYTHON:-python3}
REGISTRY=${PLATREVAMP_CARTRIDGES:-$root/data/CARTRIDGES}
MANIFEST=$folder/cartridges.found

if [ ! -d "$folder" ]; then
    echo "scan: no folder at $folder -- make it and put a cartridge in it" >&2
    exit 1
fi
if [ ! -f "$PORTER" ]; then
    echo "scan: no porter at $PORTER (set ENGINE_DIR)" >&2
    exit 1
fi
if [ ! -f "$REGISTRY" ]; then
    echo "scan: no cartridge registry at $REGISTRY" >&2
    exit 1
fi

# code slot name status kinds for one code, or nothing. Same rows the driver
# dispatches on; matching the whole code first and the game's three after, so
# an unread build is still attributed to its slot.
cart_row() {
    awk -v want="$1" '
        /^[[:space:]]*(#|$)/ { next }
        $1 == "slot" { line = $0
                       sub(/^slot[[:space:]]+[^ \t]+[[:space:]]+"/, "", line)
                       sub(/"[[:space:]]*$/, "", line)
                       name[$2] = line; next }
        $1 == "lang" { next }
        {
            if ($1 == want)      { exact = $1 "|" $2 "|" $3 "|" $4 }
            else if (substr($1, 1, 3) == substr(want, 1, 3) && slot == "")
                                 { slot = $1 "|" $2 "|" $3 "|" $4 }
        }
        END {
            row = (exact != "") ? exact : slot
            if (row == "") exit 1
            split(row, f, "|")
            print f[1] "|" f[2] "|" name[f[2]] "|" f[3] "|" f[4]
        }
    ' "$REGISTRY"
}

tmp=$(mktemp) || exit 1
trap 'rm -f "$tmp"' EXIT INT HUP TERM

found=0
skipped=0
for path in "$folder"/*; do
    [ -f "$path" ] || continue
    name=$(basename "$path")
    case "$name" in
    cartridges.found|.gitignore) continue ;;
    *.zip|*.7z|*.rar|*.tar|*.gz|*.xz|*.bz2)
        # Refused by name rather than unopened: a player who dropped an archive
        # in has done something reasonable and needs one sentence back.
        printf 'archive %s -- unzip it first; this client does not open archives\n' \
            "$name" >> "$tmp"
        skipped=$((skipped + 1))
        continue ;;
    esac

    if ! ident=$("$PYTHON" "$PORTER" --rom "$path" --identify 2>&1); then
        # The porter's own refusal, first line, so the record says why this
        # file was not a cartridge rather than leaving it out.
        why=$(printf '%s' "$ident" | head -1 | sed 's/^port: //')
        printf 'not-a-cartridge %s -- %s\n' "$name" "$why" >> "$tmp"
        skipped=$((skipped + 1))
        continue
    fi

    code=${ident#port: }
    code=${code%% *}
    row=$(cart_row "$code") || row=
    if [ -z "$row" ]; then
        printf 'unknown %s %s -- not a cartridge this client knows\n' \
            "$code" "$name" >> "$tmp"
        skipped=$((skipped + 1))
        continue
    fi
    row_code=$(echo "$row" | cut -d'|' -f1)
    slot_name=$(echo "$row" | cut -d'|' -f3)
    status=$(echo "$row" | cut -d'|' -f4)
    kinds=$(echo "$row" | cut -d'|' -f5)
    [ "$row_code" = "$code" ] || status=unread
    printf '%s %s %s "%s" %s\n' "$status" "$code" "$name" "$slot_name" "$kinds" \
        >> "$tmp"
    found=$((found + 1))
done

{
    echo "# cartridges.found -- written by mmo/tools/scan_cartridges.sh."
    echo "# Every file in this folder and what it turned out to be. Images are"
    echo "# read where they lie; nothing here is a copy, and nothing was opened"
    echo "# that was not handed to the porter."
    echo "#"
    echo "# <status> <code> <file> \"<cartridge>\" <kinds it serves>"
    echo "# read = may fill a package. Everything else says why not."
    [ -s "$tmp" ] && sort "$tmp"
} > "$MANIFEST"

if [ "$quiet" = 0 ]; then
    sed -n '/^[^#]/p' "$MANIFEST" | sed 's/^/  /'
    echo "scan: $found cartridge(s), $skipped other file(s) in $folder"
    echo "scan: written to $MANIFEST"
fi
