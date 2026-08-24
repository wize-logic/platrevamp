#!/usr/bin/env bash
#
# mmo/package.sh — the three programs as one directory a person can run.
#
# Playing this game means running two programs that meet in a shared page, and
# choosing what they do means a third in front of them. In a built tree those
# live at three different paths and `play.sh` knows all of them; on someone
# else's machine there is no tree and no Makefile, so this lays them out in the
# one arrangement where each program's OWN default lookup finds the next:
#
#   platrevamp-<version>/
#     platrevamp                  run this          (Windows: PlatRevamp.cmd)
#     bin/platrevamp-launch       the front door -- finds the two below beside it
#     bin/platrevamp-view         the window
#     bin/pokeplatinum         the game (32-bit; see README)
#     bin/platrevamp-client       the netcode on its own, for a session with no
#                              window at all
#     bin/SDL2.dll             Windows only -- the one library a -static exe
#                              cannot absorb, and it goes beside the window
#     rom/                     where the cartridge image goes -- EMPTY here
#     mods/                    where content packages go -- EMPTY here
#     README.md                what you must supply, and why it is not here
#     LICENSE, LICENSE.GPL-3.0, MANIFEST, revision.txt
#
# `bin/pokeplatinum` resolves its assets at `<its own dir>/../rom/` when $PC_ROM
# is unset, which in this layout is the `rom/` directory beside it -- so the
# game, the launcher and the README all name one place rather than three.
#
# ONE SCRIPT, TWO HOSTS, the same arrangement Makefile.win has with Makefile:
# the layout, the allowlist, the manifest and the refusals are the package, and
# they do not get a second copy that drifts. `--host` changes the four things
# that genuinely differ -- the `.exe` suffix, the DLL beside the window, the
# front door a person double-clicks, and whether the archive is a tarball or a
# zip -- and nothing else.
#
# NOTHING THIRD-PARTY AS GAME DATA GOES IN. The cartridge image, every NARC
# member a porter filled from one, and any species face taken from a commercial
# ROM are the player's; this packages programs, the licence texts those
# programs require, and launcher art we hold the rights to. mmo/PACKAGE.md is
# the allowlist. The folder is a local build (`make package`); this script
# does not publish it.
#
#   mmo/package.sh                        # build/dist/platrevamp-<version>/ + .tar.gz
#   mmo/package.sh --host windows         # build/win/dist/platrevamp-<version>/ + .zip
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

if [[ -z "$VERSION" ]]; then
    VERSION="$(git -C "$ROOT" describe --tags --always --dirty 2>/dev/null)"
    VERSION="${VERSION:-dev}"
fi

# What goes in, and the target that builds each. Named one by one: a package
# missing the game is worth refusing by name, not shipping without it.
#   <source under $BUILD>  <path in the package>  <what builds it>
INPUTS=(
    "fused/pokeplatinum$EXE|bin/pokeplatinum$EXE|$MK fused"
    "platrevamp-view$EXE|bin/platrevamp-view$EXE|$MK viewer"
    "platrevamp-launch$EXE|bin/platrevamp-launch$EXE|$MK launcher"
    "platrevamp-client$EXE|bin/platrevamp-client$EXE|$MK"
)
# SDL2.dll is a library, not game data, and PACKAGE.md lists it: it is the one
# thing `-static` cannot absorb and the one thing a Windows machine does not
# already have. It goes in bin/ because that is where the window is.
if [[ "$HOST" == windows ]]; then
    INPUTS+=("SDL2.dll|bin/SDL2.dll|$MK viewer")
fi

missing=0
for spec in "${INPUTS[@]}"; do
    IFS='|' read -r src _dst how <<<"$spec"
    if [[ ! -f "$BUILD/$src" ]]; then
        printf 'package: no %s -- run `%s`\n' "$BUILD/$src" "$how" >&2
        missing=1
    fi
done
[[ "$missing" -eq 0 ]] || exit 1

STAGE="$OUT/platrevamp-$VERSION"
rm -rf "$STAGE"
mkdir -p "$STAGE/bin" "$STAGE/rom" "$STAGE/mods" "$STAGE/res/launcher" || exit 1
cp "$ROOT/res/launcher/bg.png" "$STAGE/res/launcher/bg.png" || exit 1
cp "$ROOT/res/launcher/wordmark.png" "$STAGE/res/launcher/wordmark.png" || exit 1
cp "$ROOT/res/launcher/CREDITS" "$STAGE/res/launcher/CREDITS" || exit 1

# --strip-debug AND NOT -s. The DWARF is five sixths of the download and no
# player reads it, but bin/pokeplatinum reads its OWN .symtab at runtime:
# pc_sym.c resolves the overlay statics that a reload has to reset by name,
# and pc/src/pc_sym.c says outright that the cost of the design is a binary
# that is not stripped. --strip-debug drops the debugging sections and keeps
# the symbol table, so the backtrace on a crash still has names in it too.
# The copies are stripped, never the build tree, and this runs before the
# MANIFEST is written so the hashes are of what the player unpacks.
for spec in "${INPUTS[@]}"; do
    IFS='|' read -r src dst _how <<<"$spec"
    cp "$BUILD/$src" "$STAGE/$dst" || exit 1
    chmod +x "$STAGE/$dst"
    if [[ "$STRIP_DEBUG" -eq 1 && "$dst" != */SDL2.dll ]]; then
        if ! command -v "$STRIP" >/dev/null 2>&1; then
            printf 'package: no %s -- cannot strip %s\n' "$STRIP" "$dst" >&2
            exit 1
        fi
        "$STRIP" --strip-debug "$STAGE/$dst" || exit 1
    fi
done

cp "$ROOT/../LICENSE" "$STAGE/LICENSE" || exit 1
cp "$ROOT/res/LICENSE.GPL-3.0" "$STAGE/LICENSE.GPL-3.0" || exit 1

# Text this script writes gets the host's line ending; text it copies is copied
# byte for byte. A player opens README.md and the note in rom/ by double-
# clicking them in Explorer, and a .cmd is parsed a line at a time by a program
# that has wanted CRLF since DOS. The licences, CREDITS and MANIFEST are
# verbatim or machine-read and stay as they are.
crlf() {
    [[ "$HOST" == windows ]] || return 0
    sed -i 's/$/\r/' "$1"
}

# The front door reads this as the install revision. Absent or unparseable
# means "unknown", which the feed treats as needing a full update. The number
# is the commit count on this tree, not git-describe: the reader is strtol.
revcount="$(git -C "$ROOT" rev-list --count HEAD 2>/dev/null || true)"
if [[ ! "$revcount" =~ ^[1-9][0-9]*$ ]]; then
    printf 'package: cannot count commits for revision.txt\n' >&2
    exit 1
fi
printf '%s\n' "$revcount" > "$STAGE/revision.txt" || exit 1

# The one file in rom/, so an unpacked release has the answer where the question
# gets asked rather than only in a README nobody opened.
cat > "$STAGE/rom/PUT-THE-ROM-HERE.txt" <<EOF
This directory is where the game's cartridge image goes:

    pokeplatinum.us.nds

It is not part of this release and never will be: it is game data, and the
programs beside it are only programs. Build it yourself from the pokeplatinum
decompilation project, then drop it in here -- the launcher and the game both
look in this exact directory when nothing else names one.

If you keep it somewhere else, name it in the launcher's ROM field, or set
\$PC_ROM.
EOF
crlf "$STAGE/rom/PUT-THE-ROM-HERE.txt"

# The other directory a player puts something in. The front door points
# PC_MODS_DIR here with an absolute path, because the engine resolves a relative
# one from the game's working directory and a package listed under a relative
# path silently loads nothing -- which is how two Windows hand-offs went out
# looking like a broken feature. The folder ships empty: what may go in it is
# mmo/PACKAGE.md's question, and a package filled from the player's own
# cartridge is theirs and stays on their machine.
cat > "$STAGE/mods/PUT-PACKAGES-HERE.txt" <<EOF
This directory is where runtime content packages go: one folder each, with a
mod.toml inside it.

Nothing is loaded until it is LISTED. Put a file called loadorder.txt beside
this one, naming the folders you want, one per line:

    goldenrod

Blank lines and # comments are ignored, and the order is the order they
override each other in. With no loadorder.txt the game loads none of them,
which is what an untouched release does.

The front door already points the game at this directory; you do not have to
set anything.
EOF
crlf "$STAGE/mods/PUT-PACKAGES-HERE.txt"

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
start "PlatRevamp" "%~dp0bin\platrevamp-launch.exe" %*
EOF
else
    FRONTDOOR="platrevamp"
    cat > "$STAGE/$FRONTDOOR" <<'EOF'
#!/bin/sh
# The front door. Everything it starts is beside it in bin/; the cartridge
# image is in rom/ and is not supplied. --help lists the rest.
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

# The separator, so that even the paragraphs both hosts share spell a path the
# way the reader's own file manager spells it.
D='/'
[[ "$HOST" == windows ]] && D='\'

# And the three paragraphs that are the host's and not the client's: how it is
# started, where its settings land, and what the machine must already have.
if [[ "$HOST" == windows ]]; then
RUNSECT='Double-click **`PlatRevamp.cmd`**.

That is the launcher: server, account, ROM, save, how the picture is drawn, and
Play. Settings are remembered in `%APPDATA%\platrevamp\launcher.cfg`.
`PlatRevamp.cmd --play` starts the game on the settings already saved, without the
menu; `PlatRevamp.cmd --help` lists the rest. The session log is
`%TEMP%\platrevamp-client.log`.'
MACHINE='* **Windows XP SP3 or later.** Every program here is 32-bit x86, because the
  console'"'"'s struct layouts are what the game reproduces; 64-bit Windows runs
  them unchanged. They link the C runtime every Windows since 98 has shipped
  (`msvcrt.dll`) and import nothing newer than XP — the build refuses to link
  otherwise. One caveat that old: the launcher'"'"'s menu asks the graphics
  driver for OpenGL 3.3, so on a very old GPU set the settings up once on
  another machine and start with `PlatRevamp.cmd --play`, which skips the menu.
* **Nothing to install.** The programs are statically linked, and `bin\SDL2.dll`
  — the one library that cannot be — travels beside the window. There is no
  redistributable to fetch and no installer to run: unzip it anywhere you can
  write, including a USB stick.
* **Permission to run an unsigned program.** Nothing here is code-signed, so
  the first launch shows "Windows protected your PC". **More info → Run
  anyway.** Defender also scans `bin\pokeplatinum.exe`, which is about 10 MB,
  the first time it starts — that pause is the scan, not the game hanging.
* **A display.** The window needs one. The game itself does not — it can render
  to PNGs with `PC_FRAMES` and `PC_DUMP_FRAMES`, and `bin\platrevamp-client.exe`
  drives a session with no window at all.'
EXTRA='
## Recording it

The window is an ordinary Windows window titled **PlatRevamp**, so OBS'"'"' **Window
Capture** takes it directly and Game Bar (Win+Alt+R) records it as a game. The
title gains a suffix while the window is waiting for the game or for a click,
so set OBS'"'"' window match priority to the executable (`platrevamp-view.exe`) or
the capture drops the moment that happens.

What is worth setting first is in the launcher, not in OBS. The defaults are
built for playing: the picture is fitted to whatever size the window is and
filtered smooth, which is the one thing a recording shows and a live session
does not. **Fit: integer** and **Filter: nearest** keep the pixels square,
**Scale** fixes the window at a whole multiple of the 256x192 screen instead
of the auto 16:9 size, and **Layout** decides whether the second screen sits
under the first (`stacked`), beside it (`wide`), or only when something is on
it (`smart`, `fill`).
'
else
RUNSECT='    ./platrevamp

That is the launcher: server, account, ROM, save, how the picture is drawn, and
Play. Settings are remembered in `$XDG_CONFIG_HOME/platrevamp/launcher.cfg`.
`./platrevamp --play` starts the game on the settings already saved, without the
menu; `./platrevamp --help` lists the rest.'
MACHINE='* **32-bit C libraries.** `bin/pokeplatinum` is a 32-bit x86 program, because
  the console'"'"'s struct layouts are what it reproduces. On Debian or Ubuntu:
  `sudo apt install libc6:i386` (after `dpkg --add-architecture i386`).
  Without it you get `No such file or directory` from a file that is plainly
  there — that is the 32-bit loader missing, not the game.
* **SDL2.** The launcher and the window are 64-bit SDL2 programs
  (`libSDL2-2.0.so.0`): `sudo apt install libsdl2-2.0-0`.
* **A display.** The window needs one. The game itself does not — it can render
  to PNGs with `PC_FRAMES` and `PC_DUMP_FRAMES`, and `bin/platrevamp-client`
  drives a session with no window at all.'
EXTRA=''
fi

cat > "$STAGE/README.md" <<EOF
# PlatRevamp — $VERSION

A client for a MonMMO server. Three programs: a front door, the game, and the
window the game draws into.

## Run it

$RUNSECT

## What you must supply

**The cartridge image, \`rom${D}pokeplatinum.us.nds\`.** The game reads
every asset it draws out of a built Pokémon Platinum (US) ROM, about 128 MB. It
is not in this release and will not be: it is game data. Build it from the
pokeplatinum decompilation project and put it in \`rom${D}\`, which is where both
the launcher and the game look when nothing names one. Elsewhere is fine too —
name it in the launcher, or set \`\$PC_ROM\`.

**A server to talk to.** Without one the game boots to its own title screen and
nothing is multiplayer. Name the **login** server in the launcher — host and
port 2106, not 127.0.0.1 unless you are on the machine that is running it. The
login server then tells the game where to connect; the person running the
server sets that address (\`GAME_SERVER_PUBLIC_IPV4\`) and makes the account
(\`create-user\`).

## Content packages, if you have any

\`mods${D}\` is where a package goes: one folder each, with a \`mod.toml\`
inside it. Nothing loads until \`mods${D}loadorder.txt\` names the folder, one
per line — the front door already points the game at that directory, so there
is nothing to configure. \`mods${D}PUT-PACKAGES-HERE.txt\` says it again where
you would look for it.

The folder ships empty. A package converted from a cartridge is that
cartridge's content and belongs to whoever owns it, so it stays on the machine
that made it and never travels in a release.

## What your machine must have

$MACHINE

A session does not write a save file: party, bag and position come from
the server. A boot with no server still creates one next to the ROM
(\`\$PC_SAVE\` names another).
$EXTRA
## What this is built from

The game is the pokeplatinum decompilation's PC port (GPLv3, \`LICENSE.GPL-3.0\`),
pinned at \`${engine_commit:-unknown}\`, compiled together with this project's
own programs (AGPLv3, \`LICENSE\`). GPLv3 §13 permits that combination.
\`revision.txt\` is this tree's commit count. \`MANIFEST\` hashes every file.

The cartridge image is Nintendo's and is not here. Neither is any sprite
imported from a second cartridge, including a Gen 5 face: those stay on the
machine that filled them. Launcher art in \`res${D}launcher${D}\` is listed in
\`CREDITS\`.

This folder is a local build. It is not a public download, and this file does
not authorise redistributing \`bin${D}pokeplatinum$EXE\`. Source for the programs is
the two git trees, not an attachment here.
EOF
crlf "$STAGE/README.md"

# The manifest, and the check that the package is what this script says it is.
# An exact list, not a rule of thumb: a stray file is how game data gets into a
# release nobody meant to put it in.
EXPECTED=(
    "LICENSE"
    "LICENSE.GPL-3.0"
    "MANIFEST"
    "README.md"
    "$FRONTDOOR"
    "bin/platrevamp-client$EXE"
    "bin/platrevamp-launch$EXE"
    "bin/platrevamp-view$EXE"
    "bin/pokeplatinum$EXE"
    "res/launcher/CREDITS"
    "res/launcher/bg.png"
    "res/launcher/wordmark.png"
    "revision.txt"
    "mods/PUT-PACKAGES-HERE.txt"
    "rom/PUT-THE-ROM-HERE.txt"
)
[[ "$HOST" == windows ]] && EXPECTED+=("bin/SDL2.dll")

{
    printf 'platrevamp %s\n' "$VERSION"
    printf 'engine %s\n' "${engine_commit:-unknown}"
    printf 'host %s\n' "$PLATFORM"
    printf '\n'
    ( cd "$STAGE" && find . -type f ! -name MANIFEST -printf '%P\n' | sort |
      while read -r f; do printf '%s  %s\n' "$(sha256sum "$f" | cut -d' ' -f1)" "$f"; done )
} > "$STAGE/MANIFEST"

actual="$(cd "$STAGE" && find . -type f -printf '%P\n' | sort)"
wanted="$(printf '%s\n' "${EXPECTED[@]}" | sort)"
if [[ "$actual" != "$wanted" ]]; then
    printf 'package: *** the staged tree is not what this script packages ***\n' >&2
    diff <(printf '%s\n' "$wanted") <(printf '%s\n' "$actual") |
        sed 's/^</  missing: /; s/^>/  unexpected: /' >&2
    exit 1
fi

printf 'package: %s\n' "$STAGE"
printf 'package: %s files, %s\n' "$(printf '%s\n' "${EXPECTED[@]}" | wc -l)" \
       "$(du -sh "$STAGE" | cut -f1)"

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
        ( cd "$OUT" && zip -qrX9 "$AR" "platrevamp-$VERSION" ) || exit 1
        ;;
    tar.gz)
        AR="$OUT/platrevamp-$VERSION-$PLATFORM.tar.gz"
        rm -f "$AR"
        tar -czf "$AR" -C "$OUT" "platrevamp-$VERSION" || exit 1
        ;;
    none) AR="";;
esac
[[ -z "$AR" ]] || printf 'package: %s (%s)\n' "$AR" "$(du -h "$AR" | cut -f1)"
