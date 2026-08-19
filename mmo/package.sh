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
#     platrevamp                  run this
#     bin/platrevamp-launch       the front door -- finds the two below beside it
#     bin/platrevamp-view         the window
#     bin/pokeplatinum         the game (32-bit; see README)
#     bin/platrevamp-client       the netcode on its own, for a session with no
#                              window at all
#     rom/                     where the cartridge image goes -- EMPTY here
#     README.md                what you must supply, and why it is not here
#     LICENSE, LICENSE.GPL-3.0, MANIFEST, revision.txt
#
# `bin/pokeplatinum` resolves its assets at `<its own dir>/../rom/` when $PC_ROM
# is unset, which in this layout is the `rom/` directory beside it -- so the
# game, the launcher and the README all name one place rather than three.
#
# NOTHING THIRD-PARTY AS GAME DATA GOES IN. The cartridge image, every NARC
# member a porter filled from one, and any species face taken from a commercial
# ROM are the player's; this packages programs, the licence texts those
# programs require, and launcher art we hold the rights to. mmo/PACKAGE.md is
# the allowlist. The folder is a local build (`make package`); this script
# does not publish it.
#
#   mmo/package.sh                        # build/dist/platrevamp-<version>/ + .tar.gz
#   mmo/package.sh --out DIR              # somewhere else
#   mmo/package.sh --version V            # name it yourself (default: git describe)
#   mmo/package.sh --build DIR            # take the binaries from another build tree
#   mmo/package.sh --no-tarball           # leave the directory, skip the archive
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD="$ROOT/build"
OUT=""
VERSION="${VERSION:-}"
TARBALL=1

usage() { awk 'NR==1{next} /^#/{sub(/^# ?/,""); print; next} {exit}' "$0"; }

while [[ $# -gt 0 ]]; do
    case "$1" in
        --build)      BUILD="$2"; shift 2;;
        --out)        OUT="$2"; shift 2;;
        --version)    VERSION="$2"; shift 2;;
        --no-tarball) TARBALL=0; shift;;
        -h|--help)    usage; exit 0;;
        *) printf 'package: unknown option %s (try --help)\n' "$1" >&2; exit 2;;
    esac
done
OUT="${OUT:-$BUILD/dist}"

if [[ -z "$VERSION" ]]; then
    VERSION="$(git -C "$ROOT" describe --tags --always --dirty 2>/dev/null)"
    VERSION="${VERSION:-dev}"
fi

# What goes in, and the target that builds each. Named one by one: a package
# missing the game is worth refusing by name, not shipping without it.
#   <source under $BUILD>  <path in the package>  <what builds it>
INPUTS=(
    "fused/pokeplatinum|bin/pokeplatinum|make -C mmo fused"
    "platrevamp-view|bin/platrevamp-view|make -C mmo viewer"
    "platrevamp-launch|bin/platrevamp-launch|make -C mmo launcher"
    "platrevamp-client|bin/platrevamp-client|make -C mmo"
)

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
mkdir -p "$STAGE/bin" "$STAGE/rom" "$STAGE/res/launcher" || exit 1
cp "$ROOT/res/launcher/bg.png" "$STAGE/res/launcher/bg.png" || exit 1
cp "$ROOT/res/launcher/wordmark.png" "$STAGE/res/launcher/wordmark.png" || exit 1
cp "$ROOT/res/launcher/CREDITS" "$STAGE/res/launcher/CREDITS" || exit 1

for spec in "${INPUTS[@]}"; do
    IFS='|' read -r src dst _how <<<"$spec"
    cp "$BUILD/$src" "$STAGE/$dst" || exit 1
    chmod +x "$STAGE/$dst"
done

cp "$ROOT/../LICENSE" "$STAGE/LICENSE" || exit 1
cp "$ROOT/res/LICENSE.GPL-3.0" "$STAGE/LICENSE.GPL-3.0" || exit 1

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

cat > "$STAGE/platrevamp" <<'EOF'
#!/bin/sh
# The front door. Everything it starts is beside it in bin/; the cartridge
# image is in rom/ and is not supplied. --help lists the rest.
dir=$(cd "$(dirname "$0")" && pwd)
exec "$dir/bin/platrevamp-launch" "$@"
EOF
chmod +x "$STAGE/platrevamp"

engine_commit="$(grep -vE '^[[:space:]]*(#|$)' "$ROOT/ENGINE_COMMIT" 2>/dev/null | head -1 | tr -d '[:space:]')"

cat > "$STAGE/README.md" <<EOF
# PlatRevamp — $VERSION

A client for a MonMMO server. Three programs: a front door, the game, and the
window the game draws into.

## Run it

    ./platrevamp

That is the launcher: server, account, ROM, save, how the picture is drawn, and
Play. Settings are remembered in \`\$XDG_CONFIG_HOME/platrevamp/launcher.cfg\`.
\`./platrevamp --play\` starts the game on the settings already saved, without the
menu; \`./platrevamp --help\` lists the rest.

## What you must supply

**The cartridge image, \`rom/pokeplatinum.us.nds\`.** The game reads
every asset it draws out of a built Pokémon Platinum (US) ROM, about 128 MB. It
is not in this release and will not be: it is game data. Build it from the
pokeplatinum decompilation project and put it in \`rom/\`, which is where both
the launcher and the game look when nothing names one. Elsewhere is fine too —
name it in the launcher, or set \`\$PC_ROM\`.

**A server to talk to.** Without one the game boots to its own title screen and
nothing is multiplayer. Name the **login** server in the launcher — host and
port 2106, not 127.0.0.1 unless you are on the machine that is running it. The
login server then tells the game where to connect; the person running the
server sets that address (\`GAME_SERVER_PUBLIC_IPV4\`) and makes the account
(\`create-user\`).

## What your machine must have

* **32-bit C libraries.** \`bin/pokeplatinum\` is a 32-bit x86 program, because
  the console's struct layouts are what it reproduces. On Debian or Ubuntu:
  \`sudo apt install libc6:i386\` (after \`dpkg --add-architecture i386\`).
  Without it you get \`No such file or directory\` from a file that is plainly
  there — that is the 32-bit loader missing, not the game.
* **SDL2.** The launcher and the window are 64-bit SDL2 programs
  (\`libSDL2-2.0.so.0\`): \`sudo apt install libsdl2-2.0-0\`.
* **A display.** The window needs one. The game itself does not — it can render
  to PNGs with \`PC_FRAMES\` and \`PC_DUMP_FRAMES\`, and \`bin/platrevamp-client\`
  drives a session with no window at all.

A session does not write a save file: party, bag and position come from
the server. A boot with no server still creates one next to the ROM
(\`\$PC_SAVE\` names another).

## What this is built from

The game is the pokeplatinum decompilation's PC port (GPLv3, \`LICENSE.GPL-3.0\`),
pinned at \`${engine_commit:-unknown}\`, compiled together with this project's
own programs (AGPLv3, \`LICENSE\`). GPLv3 §13 permits that combination.
\`revision.txt\` is this tree's commit count. \`MANIFEST\` hashes every file.

The cartridge image is Nintendo's and is not here. Neither is any sprite
imported from a second cartridge, including a Gen 5 face: those stay on the
machine that filled them. Launcher art in \`res/launcher/\` is listed in
\`CREDITS\`.

This folder is a local build. It is not a public download, and this file does
not authorise redistributing \`bin/pokeplatinum\`. Source for the programs is
the two git trees, not an attachment here.
EOF

# The manifest, and the check that the package is what this script says it is.
# An exact list, not a rule of thumb: a stray file is how game data gets into a
# release nobody meant to put it in.
EXPECTED=(
    "LICENSE"
    "LICENSE.GPL-3.0"
    "MANIFEST"
    "README.md"
    "bin/platrevamp-client"
    "bin/platrevamp-launch"
    "bin/platrevamp-view"
    "bin/pokeplatinum"
    "platrevamp"
    "res/launcher/CREDITS"
    "res/launcher/bg.png"
    "res/launcher/wordmark.png"
    "revision.txt"
    "rom/PUT-THE-ROM-HERE.txt"
)

{
    printf 'platrevamp %s\n' "$VERSION"
    printf 'engine %s\n' "${engine_commit:-unknown}"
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

if [[ "$TARBALL" -eq 1 ]]; then
    TAR="$OUT/platrevamp-$VERSION-linux-x86_64.tar.gz"
    rm -f "$TAR"
    tar -czf "$TAR" -C "$OUT" "platrevamp-$VERSION" || exit 1
    printf 'package: %s (%s)\n' "$TAR" "$(du -h "$TAR" | cut -f1)"
fi
