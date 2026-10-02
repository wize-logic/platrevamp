#!/usr/bin/env bash
#
# mmo/package.sh — the game as one directory a person can run.
#
# Playing this game means running two programs that meet in a shared page, and
# choosing what they do means a third in front of them. In a built tree those
# live at three different paths and `play.sh` knows all of them; on someone
# else's machine there is no tree and no Makefile, so this lays them out in the
# one arrangement where each program's OWN default lookup finds the next:
#
#   platrevamp/                   plain, no version: the folder outlives every
#                              auto-update, so the name must not claim one --
#                              the archive's name and revision.txt carry it
#     platrevamp                  run this          (Windows: PlatRevamp.cmd)
#     bin/platrevamp-launch       the front door -- finds the two below beside it
#     bin/platrevamp-view         the window
#     bin/pokeplatinum         the game (32-bit; see mmo/docs/PACKAGE.md)
#     bin/SDL2.dll             Windows only -- the one library a -static exe
#                              cannot absorb, and it goes beside the window
#     res/launcher/            the two pictures the launcher draws
#     rom/                     where the three cartridge images go -- EMPTY here
#     mods/                    where content packages go -- EMPTY here
#     revision.txt             the install revision, which the launcher reads
#
# `bin/pokeplatinum` resolves its assets at `<its own dir>/../rom/` when $PC_ROM
# is unset, which in this layout is the `rom/` directory beside it -- so the
# game and the launcher name one place rather than two.
#
# ONE SCRIPT, TWO HOSTS, the same arrangement Makefile.win has with Makefile:
# the layout, the allowlist, the hashes and the refusals are the package, and
# they do not get a second copy that drifts. `--host` changes the four things
# that genuinely differ -- the `.exe` suffix, the DLL beside the window, the
# front door a person double-clicks, and whether the archive is a tarball or a
# zip -- and nothing else.
#
# NOTHING THIRD-PARTY AS GAME DATA GOES IN. The cartridge image, every NARC
# member a porter filled from one, and any species face taken from a commercial
# ROM are the player's; this packages programs and launcher art we hold the
# rights to. mmo/docs/PACKAGE.md is the allowlist. The folder is a local build
# (`make package`); this script does not publish it.
#
# NOTHING IN THE FOLDER THAT A PROGRAM IN THE FOLDER DOES NOT READ. No README,
# no manifest, no credits file, no licence text, and not the headless client
# either: a release is the game, the two programs that put it on a screen, and
# the handful of files those three open. Every other file was one a player had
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

# What goes in, and the target that builds each. Named one by one: a package
# missing the game is worth refusing by name, not shipping without it.
#   <source under $BUILD>  <path in the package>  <what builds it>
INPUTS=(
    "fused/pokeplatinum$EXE|bin/pokeplatinum$EXE|$MK fused"
    "platrevamp-view$EXE|bin/platrevamp-view$EXE|$MK viewer"
    "platrevamp-launch$EXE|bin/platrevamp-launch$EXE|$MK launcher"
)
# SDL2.dll is a library, not game data, and PACKAGE.md lists it: it is the one
# thing `-static` cannot absorb and the one thing a Windows machine does not
# already have. It goes in bin/ because that is where the window is.
if [[ "$HOST" == windows ]]; then
    INPUTS+=("SDL2.dll|bin/SDL2.dll|$MK viewer")
fi
# And raylib is the same thing on the other host: the front door links it
# shared, its soname is not one a Linux machine already has, and without it in
# the package the launcher stops at the loader with no window and one line of
# terminal. It sits beside the binaries because that is where their runpath
# looks ($ORIGIN, mmo/Makefile), so no script and no environment variable is
# involved and an update cannot undo it. Named by the soname the launcher was
# linked against rather than a fixed version.
if [[ "$HOST" == linux ]]; then
    # Whatever soname the launcher was linked against, which the Makefile
    # staged beside it. Falling back to a name rather than refusing here, so
    # an incomplete tree is reported by the loop below with everything else
    # it is missing -- a release with no game is the louder failure and has
    # to be the one a person reads first.
    raylib_so="$(cd "$BUILD" 2>/dev/null && ls libraylib.so.* 2>/dev/null | head -1)"
    raylib_so="${raylib_so:-libraylib.so.600}"
    INPUTS+=("$raylib_so|bin/$raylib_so|$MK launcher")
fi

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
    # WHICH SOURCES EACH PROGRAM IS MADE OF, because checking all three
    # against all of them refuses the window for an edit to the game's mod.
    # The game is the engine plus this tree's mods; the window and the front
    # door are this tree's own C and nothing else. A staged LIBRARY -- SDL2
    # from the toolchain, raylib from its own build -- is compiled from none
    # of it and is collected whatever its date.
    #
    # EVERYTHING NAMED HERE HAS TO BE SOMETHING MAKE WOULD REBUILD THAT BINARY
    # FOR, or the two disagree and the release does not go out at all. The
    # window compiles four files from src/ -- charcode, deflate, devenv,
    # platform, the ones VIEWSRC names -- and the front door fifteen, so
    # checking either against the whole of src/ refuses a package for a file it
    # is not made of, and the refusal cannot be acted on: it says `run make
    # viewer`, make answers that the viewer is up to date because by its own
    # dependency graph it is, and there is no third thing to try. That stopped
    # the r1261 publish on 2026-09-10, on a src/creator.c whose mtime a
    # checkout had moved and whose contents had not changed.
    #
    # So those two are asked about the files the Makefile says they are built
    # from, name by name (mksources above), and a directory is used only where
    # every file in it really is a source: the game links the whole of
    # libplatrevamp.a and loads every mod, so mods/, src/ and include/ are all
    # its. src/ therefore stays checked -- through the binary that is actually
    # made of it -- and the same edit still refuses the same package.
    case "$src" in
    *.dll|*.so|*.so.*) continue;;
    fused/*)          sources=("$ROOT/mods" "$ROOT/src" "$ROOT/include");;
    *platrevamp-view*)   mapfile -t sources < <(mksources VIEWSRC VIEWHDR)
                      [[ ${#sources[@]} -gt 0 ]] || sources=("$ROOT/viewer");;
    *platrevamp-launch*) mapfile -t sources < <(mksources LAUNCHSRC LAUNCHHDR)
                      [[ ${#sources[@]} -gt 0 ]] || sources=("$ROOT/launcher");;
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
mkdir -p "$STAGE/bin" "$STAGE/rom" "$STAGE/mods" "$STAGE/logs" \
         "$STAGE/res/launcher" || exit 1
cp "$ROOT/res/launcher/bg.png" "$STAGE/res/launcher/bg.png" || exit 1
cp "$ROOT/res/launcher/wordmark.png" "$STAGE/res/launcher/wordmark.png" || exit 1

# --strip-debug AND NOT -s. The DWARF is five sixths of the download and no
# player reads it, but bin/pokeplatinum reads its OWN .symtab at runtime:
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
    if [[ "$STRIP_DEBUG" -eq 1 && "$dst" != */SDL2.dll ]]; then
        if ! command -v "$STRIP" >/dev/null 2>&1; then
            printf 'package: no %s -- cannot strip %s\n' "$STRIP" "$dst" >&2
            exit 1
        fi
        "$STRIP" --strip-debug "$STAGE/$dst" || exit 1
    fi
done

# The one text file this script writes for a person to open is the front door,
# and a .cmd is parsed a line at a time by a program that has wanted CRLF since
# DOS. revision.txt is machine-read and stays as it is.
crlf() {
    [[ "$HOST" == windows ]] || return 0
    sed -i 's/$/\r/' "$1"
}

# The launcher's feed reads this as the install revision. Absent or unparseable
# means "unknown", which the feed treats as needing a full update. The number
# is the commit count on this tree, not git-describe: the reader is strtol.
revcount="$(git -C "$ROOT" rev-list --count HEAD 2>/dev/null || true)"
if [[ ! "$revcount" =~ ^[1-9][0-9]*$ ]]; then
    printf 'package: cannot count commits for revision.txt\n' >&2
    exit 1
fi
printf '%s\n' "$revcount" > "$STAGE/revision.txt" || exit 1

# The front door: one file, at the top, whose whole job is to start bin/ with
# no arguments a person has to know. Both spellings pass their own arguments
# through, so --play and --help work from either.
if [[ "$HOST" == windows ]]; then
    FRONTDOOR="PlatRevamp.cmd"
    cat > "$STAGE/$FRONTDOOR" <<'EOF'
@echo off
rem The front door -- double-click it. Everything it starts is beside it in
rem bin\; the cartridge image goes in rom\ and is not supplied. --help lists
rem the rest. `start` is what lets this console box close immediately instead
rem of sitting behind the game for the whole session.
rem
rem PC_MODS_DIR is set here and not in the launcher's settings because it has to
rem be ABSOLUTE -- the engine resolves a relative one from the game's working
rem directory -- and a shipped settings file cannot know where it was unpacked.
rem %~dp0 does know. A mods-dir set in the launcher still wins over this.
set "PC_MODS_DIR=%~dp0mods"
rem Say what is wrong before Windows says it worse. Double-clicking this from
rem inside the .zip runs it out of a temporary folder that holds only this
rem file, so bin\ is not there and Windows answers with a "cannot find" box
rem naming a path the player never typed. The same box appears when a virus
rem scanner has quarantined the game. Both are worth a sentence.
if not exist "%~dp0bin\platrevamp-launch.exe" (
    echo.
    echo   PlatRevamp is not unpacked.
    echo.
    echo   bin\platrevamp-launch.exe is not beside this file. If you started
    echo   this from inside the .zip, extract the whole platrevamp folder
    echo   somewhere first and run PlatRevamp.cmd from there.
    echo.
    echo   If you did extract it, check whether your virus scanner has
    echo   removed bin\platrevamp-launch.exe or bin\pokeplatinum.exe.
    echo.
    pause
    exit /b 1
)
start "PlatRevamp" "%~dp0bin\platrevamp-launch.exe" %*
EOF
else
    FRONTDOOR="platrevamp"
    cat > "$STAGE/$FRONTDOOR" <<'EOF'
#!/bin/sh
# The front door. Everything it starts is beside it in bin/; the cartridge
# images are in rom/ and are not supplied. --help lists the rest.
#
# PC_MODS_DIR is exported here rather than kept in the launcher's settings
# because it has to be absolute -- the engine resolves a relative one from the
# game's working directory -- and a shipped settings file cannot know where it
# was unpacked. A mods-dir set in the launcher still wins over this.
dir=$(cd "$(dirname "$0")" && pwd)
PC_MODS_DIR="$dir/mods"; export PC_MODS_DIR
exec "$dir/bin/platrevamp-launch" "$@"
EOF
fi
chmod +x "$STAGE/$FRONTDOOR"
crlf "$STAGE/$FRONTDOOR"

engine_commit="$(grep -vE '^[[:space:]]*(#|$)' "$ROOT/ENGINE_COMMIT" 2>/dev/null | head -1 | tr -d '[:space:]')"

# The check that the package is what this script says it is. An exact list, not
# a rule of thumb: a stray file is how game data gets into a release nobody
# meant to put it in.
EXPECTED=(
    "$FRONTDOOR"
    "bin/platrevamp-launch$EXE"
    "bin/platrevamp-view$EXE"
    "bin/pokeplatinum$EXE"
    "res/launcher/bg.png"
    "res/launcher/wordmark.png"
    "revision.txt"
)
[[ "$HOST" == windows ]] && EXPECTED+=("bin/SDL2.dll")
# Named by the soname the launcher was linked against, the same string
# INPUTS carried it in under, so the guard still checks a fixed list
# rather than waving a whole directory through.
[[ "$HOST" == linux ]] && EXPECTED+=("bin/$raylib_so")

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
