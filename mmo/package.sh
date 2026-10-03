#!/usr/bin/env bash
#
# mmo/package.sh — the game as one directory a person can run.
#
# A desktop release is ONE program: the fused game with the front door and the
# window linked into it, running all three in one process (include/inproc.h).
# The player starts that program and nothing else -- there is no script beside
# it, no shortcut and no bin/ to go looking in:
#
#   platrevamp/                   plain, no version: the folder outlives every
#                              auto-update, so the name must not claim one --
#                              the archive's name and revision.txt carry it
#     PlatRevamp.exe              the program (Linux: platrevamp) -- double-click it
#     res/launcher/            the two pictures the front door draws
#     rom/                     where the three cartridge images go -- EMPTY here
#     mods/                    where content packages go -- EMPTY here
#     revision.txt             the install revision, which the front door reads
#
# Every folder the program needs is found beside it, from its own path: rom/
# (the front door's default cartridge folder), mods/, save/, logs/ and
# revision.txt. The program is the build tree's fused binary under its release
# name, and the name is what makes it the front door: started as `pokeplatinum`
# it is the bare game the build tree's checks run.
#
# SDL2, raylib and freetype are linked in (static), so nothing travels beside
# the program on either host. On Linux it is a 32-bit program, as the game
# always was, and loads the 32-bit X11, GL and sound libraries the machine has
# (mmo/docs/PACKAGE.md says what a player needs installed).
#
# ONE SCRIPT, TWO HOSTS, the same arrangement Makefile.win has with Makefile:
# the layout, the allowlist, the hashes and the refusals are the package, and
# they do not get a second copy that drifts. `--host` changes the two things
# that genuinely differ -- what the program is called, and whether the archive
# is a tarball or a zip -- and nothing else.
#
# NOTHING THIRD-PARTY AS GAME DATA GOES IN. The cartridge image, every NARC
# member a porter filled from one, and any species face taken from a commercial
# ROM are the player's; this packages programs and launcher art we hold the
# rights to. mmo/docs/PACKAGE.md is the allowlist. The folder is a local build
# (`make package`); this script does not publish it.
#
# NOTHING IN THE FOLDER THAT THE PROGRAM DOES NOT READ. No README, no
# manifest, no credits file, no licence text, and not the headless client
# either: a release is the program and the handful of files it opens. Every other file was one a player had
# to be told to ignore. What a player must supply, what the object code is
# licensed under and what is deliberately absent are mmo/docs/PACKAGE.md's, and in
# full in the two git trees the programs are built from -- which is a local
# build's position anyway, since the folder is not the copy anyone is conveyed.
#
# THE HASHES DO NOT TRAVEL INSIDE THE FOLDER. They are written beside the
# archive as `platrevamp-<version>-<platform>.sha256`, so what a tree is checked
# against is not a file that tree carries and could be rewritten with.
#
#   mmo/package.sh                        # build/dist/platrevamp/ + versioned .tar.gz
#   mmo/package.sh --host windows         # build/win/dist/platrevamp/ + versioned .zip
#   mmo/package.sh --out DIR              # somewhere else
#   mmo/package.sh --version V            # name it yourself (default: git describe)
#   mmo/package.sh --build DIR            # take the binaries from another build tree
#   mmo/package.sh --archive zip          # override the host's own archive format
#   mmo/package.sh --no-archive           # leave the directory, skip the archive
#   mmo/package.sh --strip                # drop the debug info from the copies
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD=""
OUT=""
VERSION="${VERSION:-}"
HOST="${HOST:-linux}"
# Empty means "whatever this host packages in", which is what `make package`
# writes. dist.sh asks for zip on both, because handing someone two releases
# means handing them two files that open the same way.
FORMAT="${FORMAT:-}"
STRIP_DEBUG=0

usage() { awk 'NR==1{next} /^#/{sub(/^# ?/,""); print; next} {exit}' "$0"; }

while [[ $# -gt 0 ]]; do
    case "$1" in
        --host)       HOST="$2"; shift 2;;
        --build)      BUILD="$2"; shift 2;;
        --out)        OUT="$2"; shift 2;;
        --version)    VERSION="$2"; shift 2;;
        --archive)    FORMAT="$2"; shift 2;;
        --no-archive) FORMAT="none"; shift;;
        --strip)      STRIP_DEBUG=1; shift;;
        -h|--help)    usage; exit 0;;
        *) printf 'package: unknown option %s (try --help)\n' "$1" >&2; exit 2;;
    esac
done

# The host is named, never sniffed. A package is the one artifact whose shape
# nobody checks before handing it over, so which one is being built is a thing
# the caller said out loud. Three values follow from it: what a program is
# called, what the archive is called, and the `make` that would have built the
# thing that is missing.
case "$HOST" in
    linux)   EXE="";     PLATFORM="linux-x86_64"; MK="make -C mmo";                 NATIVE=tar.gz;
             STRIP=strip;;
    windows) EXE=".exe"; PLATFORM="windows-x86";  MK="make -C mmo -f Makefile.win"; NATIVE=zip;
             STRIP=i686-w64-mingw32-strip;;
    *) printf 'package: --host must be linux or windows, not %s\n' "$HOST" >&2; exit 2;;
esac
FORMAT="${FORMAT:-$NATIVE}"
case "$FORMAT" in
    tar.gz|zip|none) ;;
    *) printf 'package: --archive must be zip, tar.gz or none, not %s\n' "$FORMAT" >&2; exit 2;;
esac

# Each host's build tree, because Makefile.win's BUILD is build/win and a
# person typing this by hand should not have to remember that.
if [[ -z "$BUILD" ]]; then
    if [[ "$HOST" == windows ]]; then BUILD="$ROOT/build/win"; else BUILD="$ROOT/build"; fi
fi
OUT="${OUT:-$BUILD/dist}"

# `-dirty` asks about the tree that made these bytes, and no decomp submodule
# contributes one of them. `git describe --dirty` disagrees: it calls the tree
# dirty for a gitlink the engine work moved ahead of, so a clean checkout names
# every archive `-dirty`. Ask git status what changed instead, submodules aside.
if [[ -z "$VERSION" ]]; then
    VERSION="$(git -C "$ROOT" describe --tags --always 2>/dev/null)"
    VERSION="${VERSION:-dev}"
    if [[ -n "$(git -C "$ROOT" status --porcelain --ignore-submodules=all 2>/dev/null)" ]]; then
        VERSION="$VERSION-dirty"
    fi
fi

# What goes in, and the target that builds it. One program: the fused game,
# which carries the front door and the window (mmo/Makefile, ONEBIN), copied
# to the top of the folder under the name a player double-clicks.
#   <source under $BUILD>  <path in the package>  <what builds it>
if [[ "$HOST" == windows ]]; then PROGRAM="PlatRevamp.exe"; else PROGRAM="platrevamp"; fi
INPUTS=(
    "fused/pokeplatinum$EXE|$PROGRAM|$MK fused"
)

# THIS SCRIPT COLLECTS; IT DOES NOT BUILD. That is the contract, and on
# 2026-09-01 it shipped a Windows package whose game had been compiled four
# days earlier: the run before it had only ever been `package.sh --host
# windows`, so `make -f Makefile.win` never ran, and the binary went out with
# the mod patches as they stood on the 28th. The map limit was still the
# engine's own 16, a ported region is 538, and the game died on the frame it
# read the package -- "the game exited before it drew anything", with the
# reason sitting in logs/platrevamp-client.log the whole time.
#
# So a binary older than the sources it is made of is refused here by name.
# The sources checked are THIS repository's client tree, which is what a
# person editing here changes; the engine checkout is deliberately not
# checked, because it moves under this tree on its own and a package refused
# for somebody else's edit would teach people to pass a flag past it.
# The window's and the front door's lists come out of the Makefile itself
# (`make -s print-VIEWSRC`), because a copy of them kept here is a copy that
# goes stale silently and in the direction that hurts -- naming a file the
# binary is not made of, which is the refusal nothing can act on. Generated
# files under build/ are dropped: they are make's business and are not what a
# person edits. An empty answer (no make, or a variable that has been renamed)
# falls back to the program's own directory rather than to all of src/.
mksources() {  # mksources <make variable>...
    local mf=() v
    [[ "$HOST" == windows ]] && mf=(-f Makefile.win)
    for v in "$@"; do
        make -C "$ROOT" "${mf[@]}" -s "print-$v" 2>/dev/null
    done | tr ' ' '\n' | while read -r f; do
        [[ -n "$f" && -f "$f" && "$f" != "$ROOT"/build* ]] && printf '%s\n' "$f"
    done
}

missing=0
for spec in "${INPUTS[@]}"; do
    IFS='|' read -r src _dst how <<<"$spec"
    if [[ ! -f "$BUILD/$src" ]]; then
        printf 'package: no %s -- run `%s`\n' "$BUILD/$src" "$how" >&2
        missing=1
        continue
    fi
    # WHICH SOURCES THE PROGRAM IS MADE OF. EVERYTHING NAMED HERE HAS TO BE
    # SOMETHING MAKE WOULD REBUILD IT FOR, or the two disagree and the release
    # does not go out at all -- a refusal that says `run make`, answered by
    # make saying it is up to date, stopped the r1261 publish on 2026-09-10.
    # The game links the whole of libplatrevamp.a and loads every mod, so mods/,
    # src/ and include/ are all its; the front door and the window inside it
    # are compiled from the files the Makefile names for them, asked name by
    # name (mksources above) rather than as their directories.
    case "$src" in
    fused/*)          sources=("$ROOT/mods" "$ROOT/src" "$ROOT/include")
                      mapfile -t -O "${#sources[@]}" sources < \
                          <(mksources LAUNCHSRC LAUNCHHDR VIEWSRC VIEWHDR);;
    *)                sources=("$ROOT/src" "$ROOT/include");;
    esac
    stale=$(find "${sources[@]}" \
        -type f -newer "$BUILD/$src" -print -quit 2>/dev/null || true)
    if [[ -n "$stale" ]]; then
        printf 'package: %s is older than %s -- run `%s`\n' \
            "$BUILD/$src" "$stale" "$how" >&2
        missing=1
    fi
done
[[ "$missing" -eq 0 ]] || exit 1

# `rom/` and `mods/` are made here and stay empty: they are the two directories
# the player fills, and each program already looks in its own one. A note in
# either saying so was one more file to read past on the way to the game, and
# mmo/docs/PACKAGE.md is where what may go in them is decided.
#
# `logs/` is the third and is the one the PROGRAMS fill: the session trace, the
# window's ledger and a crash report all land there, so that being asked for a
# log is one folder to zip. It is a signpost and nothing more -- the folder is
# made at run time by whichever program starts first (mmo_plat_log_dir), which
# it has to be, because a feed lists files and cannot carry an empty directory,
# so an install that auto-updates into this build would otherwise never get
# one.
# The folder is plain `platrevamp`: the version lives in the archive's NAME, in
# revision.txt and in the launcher's own line, never in the directory — an
# install that auto-updates keeps its folder for years, and a folder that
# says r701 around an r950 install is a lie nothing can correct.
STAGE="$OUT/platrevamp"
rm -rf "$STAGE"
mkdir -p "$STAGE/rom" "$STAGE/mods" "$STAGE/logs" \
         "$STAGE/res/launcher" || exit 1
cp "$ROOT/res/launcher/bg.png" "$STAGE/res/launcher/bg.png" || exit 1
cp "$ROOT/res/launcher/wordmark.png" "$STAGE/res/launcher/wordmark.png" || exit 1

# --strip-debug AND NOT -s. The DWARF is five sixths of the download and no
# player reads it, but the program reads its OWN .symtab at runtime:
# pc_sym.c resolves the overlay statics that a reload has to reset by name,
# and pc/src/pc_sym.c says outright that the cost of the design is a binary
# that is not stripped. --strip-debug drops the debugging sections and keeps
# the symbol table, so the backtrace on a crash still has names in it too.
# The copies are stripped, never the build tree, and this runs before the
# hashes are taken, so what they cover is what the player unpacks.
for spec in "${INPUTS[@]}"; do
    IFS='|' read -r src dst _how <<<"$spec"
    cp "$BUILD/$src" "$STAGE/$dst" || exit 1
    # Writable as well as runnable: a copy of a library the package manager
    # installed read-only arrives read-only, and strip cannot open it.
    chmod u+w,+x "$STAGE/$dst"
    if [[ "$STRIP_DEBUG" -eq 1 ]]; then
        if ! command -v "$STRIP" >/dev/null 2>&1; then
            printf 'package: no %s -- cannot strip %s\n' "$STRIP" "$dst" >&2
            exit 1
        fi
        "$STRIP" --strip-debug "$STAGE/$dst" || exit 1
    fi
done

# The launcher's feed reads this as the install revision. Absent or unparseable
# means "unknown", which the feed treats as needing a full update. The number
# is the commit count on this tree, not git-describe: the reader is strtol.
revcount="$(git -C "$ROOT" rev-list --count HEAD 2>/dev/null || true)"
if [[ ! "$revcount" =~ ^[1-9][0-9]*$ ]]; then
    printf 'package: cannot count commits for revision.txt\n' >&2
    exit 1
fi
printf '%s\n' "$revcount" > "$STAGE/revision.txt" || exit 1

engine_commit="$(grep -vE '^[[:space:]]*(#|$)' "$ROOT/ENGINE_COMMIT" 2>/dev/null | head -1 | tr -d '[:space:]')"

# The check that the package is what this script says it is. An exact list, not
# a rule of thumb: a stray file is how game data gets into a release nobody
# meant to put it in.
EXPECTED=(
    "$PROGRAM"
    "res/launcher/bg.png"
    "res/launcher/wordmark.png"
    "revision.txt"
)

actual="$(cd "$STAGE" && find . -type f -printf '%P\n' | sort)"
wanted="$(printf '%s\n' "${EXPECTED[@]}" | sort)"
if [[ "$actual" != "$wanted" ]]; then
    printf 'package: *** the staged tree is not what this script packages ***\n' >&2
    diff <(printf '%s\n' "$wanted") <(printf '%s\n' "$actual") |
        sed 's/^</  missing: /; s/^>/  unexpected: /' >&2
    exit 1
fi

# The two the player fills are directories and not files, so the list above
# cannot speak for them: empty is the claim, and an empty directory is the one
# state `find -type f` reports the same way as a missing one.
for d in rom mods; do
    if [[ ! -d "$STAGE/$d" ]]; then
        printf 'package: no %s/ in the package -- the player has nowhere to put theirs\n' "$d" >&2
        exit 1
    fi
    if [[ -n "$(ls -A "$STAGE/$d")" ]]; then
        printf 'package: %s/ is not empty: %s\n' "$d" "$(ls -A "$STAGE/$d" | tr '\n' ' ')" >&2
        exit 1
    fi
done

# The hashes, beside the archive rather than in the folder. A manifest a tree
# carries is rewritten by whatever rewrote the tree; this one is what the folder
# is checked AGAINST, so it is written where it does not travel with it.
SUMS="$OUT/platrevamp-$VERSION-$PLATFORM.sha256"
{
    printf 'platrevamp %s\n' "$VERSION"
    printf 'engine %s\n' "${engine_commit:-unknown}"
    printf 'host %s\n' "$PLATFORM"
    printf '\n'
    ( cd "$STAGE" && find . -type f -printf '%P\n' | sort |
      while read -r f; do printf '%s  %s\n' "$(sha256sum "$f" | cut -d' ' -f1)" "$f"; done )
} > "$SUMS" || exit 1

printf 'package: %s\n' "$STAGE"
printf 'package: %s files, %s\n' "$(printf '%s\n' "${EXPECTED[@]}" | wc -l)" \
       "$(du -sh "$STAGE" | cut -f1)"
printf 'package: %s\n' "$SUMS"

# The archive is the directory and nothing else, by default in the form the
# host's own file manager opens with no second program installed: tar.gz on
# Linux, and a zip on Windows, where Explorer unpacks one by double-clicking it
# and unpacks nothing else. --archive overrides that, because a zip is also the
# one format BOTH desktops open, which is what dist.sh hands over.
case "$FORMAT" in
    zip)
        AR="$OUT/platrevamp-$VERSION-$PLATFORM.zip"
        rm -f "$AR"
        # -X so no uid, gid or Unix extra field travels: what Explorer gets
        # is names, times and bytes. The execute bit is NOT one of those --
        # it lives in the external attributes, which -X keeps, so a Linux zip
        # still unpacks a runnable front door. -9 because the 90 MB game
        # compresses to under half, and this is written once and copied many
        # times.
        ( cd "$OUT" && zip -qrX9 "$AR" "platrevamp" ) || exit 1
        ;;
    tar.gz)
        AR="$OUT/platrevamp-$VERSION-$PLATFORM.tar.gz"
        rm -f "$AR"
        tar -czf "$AR" -C "$OUT" "platrevamp" || exit 1
        ;;
    none) AR="";;
esac
[[ -z "$AR" ]] || printf 'package: %s (%s)\n' "$AR" "$(du -h "$AR" | cut -f1)"
