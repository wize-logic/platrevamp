#!/usr/bin/env bash
#
# handheld_deps.sh -- the two libraries the handheld's window and menu link.
#
# raylib and freetype for 64-bit ARM Linux, as static archives at the versions
# linux32_deps.sh pins. raylib is built on SDL2 and OpenGL ES 2, because a
# handheld has neither X11 nor desktop GL; the SDL2 itself is the firmware's,
# at run time.
#
#   tools/handheld_deps.sh <destdir>
#
# Runs in mmo/anbernic/Dockerfile's image. Idempotent.
set -euo pipefail

DEST=${1:?usage: handheld_deps.sh <destdir>}
HERE=$(cd "$(dirname "$0")" && pwd)
CACHE=$DEST/cache
TRIPLE=aarch64-linux-gnu

# One set of versions for every build that makes its own.
eval "$(grep -E '^(RAYLIB|FREETYPE)_VER=[0-9.]+$' "$HERE/linux32_deps.sh")"
mkdir -p "$CACHE"

say() { printf 'handheld-deps: %s\n' "$*"; }
run() {  # run <log> <command...>
    local log=$1; shift
    "$@" >>"$log" 2>&1 || { tail -30 "$log"; exit 1; }
}
# Built in the container's own /tmp, which goes when it does.
unpack() {  # unpack <url> <file> <dir>
    if [ ! -f "$CACHE/$2" ]; then
        say "fetching $2"
        curl -fsSL --retry 3 -o "$CACHE/$2.part" "$1"
        mv "$CACHE/$2.part" "$CACHE/$2"
    fi
    tar -xzf "$CACHE/$2" -C "$3" --strip-components=1
}

raylib() {
    local out=$DEST/raylib b
    [ -f "$out/lib/libraylib.a" ] && return 0
    b=$(mktemp -d)
    unpack "https://github.com/raysan5/raylib/archive/refs/tags/$RAYLIB_VER.tar.gz" \
           "raylib-$RAYLIB_VER.tar.gz" "$b"
    say "raylib: building $RAYLIB_VER"
    cd "$b/src"
    run build.log make -j"$(nproc)" PLATFORM=PLATFORM_DESKTOP_SDL \
        GRAPHICS=GRAPHICS_API_OPENGL_ES2 RAYLIB_LIBTYPE=STATIC \
        CC=$TRIPLE-gcc AR=$TRIPLE-ar SDL_INCLUDE_PATH=/usr/include/SDL2 \
        CUSTOM_CFLAGS="-O2 -DSUPPORT_CLIPBOARD_IMAGE=0 -DUSING_SDL2_PROJECT"
    mkdir -p "$out/lib" "$out/include"
    cp raylib.h raymath.h rlgl.h "$out/include/"
    cp libraylib.a "$out/lib/"
}

freetype() {
    local out=$DEST/freetype b
    [ -f "$out/lib/libfreetype.a" ] && return 0
    b=$(mktemp -d)
    unpack "https://download.savannah.gnu.org/releases/freetype/freetype-$FREETYPE_VER.tar.gz" \
           "freetype-$FREETYPE_VER.tar.gz" "$b"
    say "freetype: building $FREETYPE_VER"
    cd "$b"
    run configure.log ./configure --host=$TRIPLE CC=$TRIPLE-gcc CC_BUILD=gcc \
        --prefix="$out" --enable-static --disable-shared \
        --with-zlib=no --with-bzip2=no --with-png=no \
        --with-harfbuzz=no --with-brotli=no
    run build.log make -j"$(nproc)"
    run build.log make install
}

raylib
freetype
say "ok -- $DEST"
