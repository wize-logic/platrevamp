#!/usr/bin/env bash
#
# build.sh -- the client for one Anbernic Linux handheld, packed for its card.
#
#   mmo/anbernic/build.sh                      # the RG DS Plus
#   mmo/anbernic/build.sh --device rg-ds-plus  # by name: anbernic/<name>.conf
#   mmo/anbernic/build.sh --debug              # the working build, not a release
#
# Needs Docker and the engine's ROM build (engine/build/rom), like every other
# build of the game. Writes build/dist/<device>-r<revision>/platrevamp.zip, a
# PortMaster port (anbernic/port).
#
# The server is compiled in, as in every build: SERVER_HOST and SERVER_ROOT_KEY
# in the environment name it (mmo/dist.sh explains both). There is no update
# channel for this platform yet, so the program never looks for one.
set -euo pipefail

HERE=$(cd "$(dirname "$0")" && pwd)
MMO=$(dirname "$HERE")
ROOT=$(dirname "$MMO")
IMAGE=platrevamp-armhf
DEVICE=rg-ds-plus
RELEASE=1

while [ $# -gt 0 ]; do
    case "$1" in
        --device) DEVICE=$2; shift 2;;
        --debug)  RELEASE=0; shift;;
        -h|--help) sed -n '3,/^set /{/^set /d;s/^# \{0,1\}//;p}' "$0"; exit 0;;
        *) echo "build: unknown option $1 (try --help)" >&2; exit 2;;
    esac
done
CONF=$HERE/$DEVICE.conf
[ -f "$CONF" ] || { echo "build: no $CONF" >&2; exit 2; }

PINS=()
for v in SERVER_HOST SERVER_LOGIN_PORT SERVER_ROOT_KEY; do
    [ -n "${!v:-}" ] && PINS+=("$v=${!v}")
done
[ -n "${SERVER_HOST:-}" ] || echo "build: *** no SERVER_HOST, so this build" \
    "dials 127.0.0.1 and can only be played offline ***" >&2

docker build -q -t $IMAGE "$HERE" >/dev/null
docker run --rm --init --user "$(id -u):$(id -g)" -e HOME=/tmp \
    -v "$ROOT:$ROOT" -w "$MMO" $IMAGE sh -ec '
        d=$1 r=$2 e=$3; shift 3
        make -f "$e/pc/Makefile.arm" probe
        make -f Makefile.anbernic -j"$(nproc)" DEVICE="$d" RELEASE="$r" "$@" fused native
        make -f Makefile.anbernic DEVICE="$d" RELEASE="$r" "$@" handheldabi
    ' sh "$DEVICE" "$RELEASE" "$ROOT/engine" ${PINS[@]+"${PINS[@]}"}

BUILD=$MMO/build/anbernic$([ "$RELEASE" = 1 ] && echo -release || true)
REV=$("$MMO/tools/revision.sh")
STAGE=$BUILD/dist/$DEVICE
DIR=$STAGE/platrevamp
rm -rf "${STAGE:?}"
mkdir -p "$DIR/mods" "$DIR/res/launcher" "$DIR/res/fonts" "$DIR/licenses"
cp "$HERE/port/Platinum Revamped.sh" "$STAGE/"
cp "$HERE/port/"{port.json,gameinfo.xml,README.md,screenshot.jpg,settings.txt,launcher.cfg} "$DIR/"
cp "$CONF" "$DIR/device.txt"
cp "$MMO/res/launcher/bg.png" "$MMO/res/launcher/wordmark.png" "$DIR/res/launcher/"
cp "$MMO/res/fonts/NotoSans-Medium.ttf" "$DIR/res/fonts/"
echo "$REV" > "$DIR/revision.txt"
cp "$BUILD/fused/pokeplatinum" "$DIR/pokeplatinum"
cp "$BUILD/native/platrevamp-launch" "$DIR/platrevamp"
cp "$BUILD/native/platrevamp-view" "$DIR/platrevamp-view"
cp "$ROOT/engine/build/pc-arm/pc-probe" "$DIR/pc-probe"

# One licence a component, from what it was built from.
from() { tar -xzOf "$(ls "$MMO/build/anbernic-deps/arm64/cache/$1"-*.tar.gz | tail -1)" --wildcards "$2"; }
L=$DIR/licenses
cp "$ROOT/LICENSE" "$L/LICENSE.platrevamp.txt"
cp "$ROOT/engine/pc/LICENSE" "$L/LICENSE.pokeplatinum-pc.txt"
cp "$MMO/res/fonts/OFL.txt" "$L/LICENSE.notosans.txt"
cp "$MMO/third_party/mbedtls/LICENSE" "$L/LICENSE.mbedtls.txt"
cp "$MMO/third_party/raygui.LICENSE" "$L/LICENSE.raygui.txt"
cp "$MMO/third_party/stb_vorbis.LICENSE" "$L/LICENSE.stb_vorbis.txt"
from raylib 'raylib-*/LICENSE' > "$L/LICENSE.raylib.txt"
from freetype '*/docs/FTL.TXT' > "$L/LICENSE.freetype.txt"

# PortMaster takes a port's name from its zip, so the name is fixed and the
# device and the revision are in the folder's.
ZIP=$MMO/build/dist/$DEVICE-r$REV/platrevamp.zip
mkdir -p "$(dirname "$ZIP")"
rm -f "$ZIP"
# --strip-debug and not -s, for package.sh's reason: the game reads its own
# symbol table while it runs.
docker run --rm --user "$(id -u):$(id -g)" -v "$ROOT:$ROOT" -w "$STAGE" $IMAGE \
    sh -ec 'arm-linux-gnueabihf-strip --strip-debug platrevamp/pokeplatinum platrevamp/pc-probe
            aarch64-linux-gnu-strip platrevamp/platrevamp platrevamp/platrevamp-view
            zip -qr "$1" .' sh "$ZIP"
echo "build: $ZIP ($(du -h "$ZIP" | cut -f1))"
