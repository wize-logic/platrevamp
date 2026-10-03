#!/usr/bin/env bash
#
# linux32_deps.sh — the three libraries the one-program Linux build links.
#
# The game is a 32-bit program (its structs are the console's), and since the
# front door and the window now run inside it rather than beside it, they are
# 32-bit too: SDL2, raylib and freetype as 32-bit static archives. No
# distribution ships those as static i386 archives on a 64-bit desktop, and
# installing the i386 -dev packages drags a 64-bit host's own packages out
# with them, so this builds all three from source the way win_deps.sh builds
# freetype for mingw.
#
# Static, and with every window system and sound server LOADED at run time
# (SDL's *-shared switches, GLFW's own dlopen): the binary then names nothing
# but the C library in its dynamic section, and a player's machine provides
# the 32-bit X11, GL and sound libraries the way it already provides the
# 32-bit C library the game has always needed.
#
# Headers: only for the system libraries the two window libraries load, and
# only ever read -- X11, its extensions, ALSA, PulseAudio, xkbcommon, GL.
# Taken from /usr/include when the host has them, otherwise from homebrew's
# prefix through a directory of links that holds those and nothing else, so
# brew's own copy of everything else never shadows the system's.
#
# Everything lands under mmo/build/linux32/deps, inside the gitignored build
# directory. Idempotent: a library that is already there is left alone.
#
#   tools/linux32_deps.sh [destdir]          default: mmo/build/linux32/deps
#   tools/linux32_deps.sh --runtime [destdir]
#       also unpack the i386 X11/GL/sound runtime libraries into
#       destdir/runtime (no root needed: apt-get download + dpkg -x), for a
#       host that has to RUN the program and has no 32-bit desktop stack.
set -euo pipefail

RUNTIME=0
if [ "${1:-}" = "--runtime" ]; then RUNTIME=1; shift; fi
DEST=${1:-$(cd "$(dirname "$0")/.." && pwd)/build/linux32/deps}
CACHE=$DEST/cache
CC32=${CC32:-gcc -m32}

SDL2_VER=2.32.10
RAYLIB_VER=6.0
FREETYPE_VER=2.13.3

mkdir -p "$DEST" "$CACHE"

say() { printf 'linux32-deps: %s\n' "$*"; }

fetch() {  # fetch <url> <file>
    [ -f "$CACHE/$2" ] && return 0
    say "fetching $2"
    curl -fsSL --retry 3 -o "$CACHE/$2.part" "$1"
    mv "$CACHE/$2.part" "$CACHE/$2"
}

# ------------------------------------------------------------- headers
#
# One include directory holding exactly the system headers the two window
# libraries are compiled against.
sysinc() {
    local inc=$DEST/sysinc pair d hdr src
    mkdir -p "$inc"
    # Each family by the header that proves it is all there: a directory alone
    # is not enough (a host can hold /usr/include/X11 with nothing in it but
    # bitmaps/, which is what a font package leaves).
    for pair in X11:Xlib.h alsa:asoundlib.h pulse:pulseaudio.h \
                xkbcommon:xkbcommon.h GL:gl.h EGL:egl.h KHR:khrplatform.h; do
        d=${pair%%:*}; hdr=${pair#*:}
        [ -e "$inc/$d/$hdr" ] && continue
        rm -f "$inc/$d"
        src=""
        if [ -f "/usr/include/$d/$hdr" ]; then
            src=/usr/include/$d
        elif command -v brew >/dev/null 2>&1 && [ -f "$(brew --prefix)/include/$d/$hdr" ]; then
            src=$(brew --prefix)/include/$d
        fi
        if [ -z "$src" ]; then
            case "$d" in
                X11) say "*** no X11 headers: install libx11-dev and the libx*-dev extensions"
                     exit 1;;
                *)   say "no $d headers; that part is compiled out";;
            esac
            continue
        fi
        ln -s "$src" "$inc/$d"
    done
}

# ------------------------------------------------------------ linkdir
#
# The unversioned names configure's link tests ask for (-lX11 and the rest),
# pointing at the 32-bit runtime libraries the host -- or runtime/ -- has. They
# are only ever linked against in a test; the archives built here load the
# real libraries by soname at run time.
linkdir() {
    local ld=$DEST/linkdir lib dir f
    mkdir -p "$ld"
    for lib in X11 Xext Xcursor Xi Xinerama Xrandr Xss Xfixes Xrender \
               xkbcommon asound GL; do
        f=""
        for dir in /usr/lib/i386-linux-gnu "$DEST/runtime/usr/lib/i386-linux-gnu"; do
            f=$(ls "$dir/lib$lib.so."[0-9]* 2>/dev/null | head -1 || true)
            [ -n "$f" ] && break
        done
        [ -n "$f" ] && ln -sf "$f" "$ld/lib$lib.so"
    done
}

# --------------------------------------------------------------- SDL2
sdl2() {
    local out=$DEST/sdl2 b=$DEST/sdl2-build
    if [ -f "$out/lib/libSDL2.a" ]; then return 0; fi
    fetch "https://github.com/libsdl-org/SDL/releases/download/release-$SDL2_VER/SDL2-$SDL2_VER.tar.gz" \
          "SDL2-$SDL2_VER.tar.gz"
    say "SDL2: building $SDL2_VER for i386 (a few minutes)"
    rm -rf "$b"; mkdir -p "$b"
    tar -xzf "$CACHE/SDL2-$SDL2_VER.tar.gz" -C "$b" --strip-components=1
    (
        cd "$b"
        # The *-shared switches name the library SDL will dlopen by its
        # soname, which configure finds by looking for the 32-bit runtime
        # library itself: LDFLAGS points it at the i386 directories (and at
        # runtime/ when --runtime unpacked them there).
        ./configure --host=i686-pc-linux-gnu CC="$CC32" \
            CFLAGS="-O2 -I$DEST/sysinc" \
            LDFLAGS="-L$DEST/linkdir -L/usr/lib/i386-linux-gnu -L$DEST/runtime/usr/lib/i386-linux-gnu" \
            --x-includes="$DEST/sysinc" --x-libraries="$DEST/linkdir" \
            --prefix="$out" --enable-static --disable-shared \
            --enable-video-x11 --enable-x11-shared \
            --disable-video-wayland --disable-video-kmsdrm \
            --disable-video-vulkan --disable-video-opengles1 \
            --enable-alsa --enable-alsa-shared \
            --enable-pulseaudio --enable-pulseaudio-shared \
            --disable-pipewire --disable-jack --disable-sndio --disable-esd \
            --disable-arts --disable-nas --disable-libsamplerate \
            --disable-dbus --disable-ime --disable-ibus --disable-fcitx \
            --disable-libudev --disable-hidapi-libusb \
            --disable-rpath >configure.log 2>&1 || { tail -30 configure.log; exit 1; }
        make -j"$(nproc)" >build.log 2>&1 || { tail -30 build.log; exit 1; }
        make install >>build.log 2>&1
    )
    rm -rf "$b"
}

# -------------------------------------------------------------- raylib
#
# The same 6.0 the 64-bit build and the Windows build link, so one raygui.h
# meets one API. GLFW inside it loads X11 and GL at run time already; the one
# feature that would link Xlib outright -- pasting an IMAGE from the clipboard
# -- is switched off, since the front door never asks for one.
raylib() {
    local out=$DEST/raylib b=$DEST/raylib-build
    if [ -f "$out/lib/libraylib.a" ]; then return 0; fi
    fetch "https://github.com/raysan5/raylib/archive/refs/tags/$RAYLIB_VER.tar.gz" \
          "raylib-$RAYLIB_VER.tar.gz"
    say "raylib: building $RAYLIB_VER for i386"
    rm -rf "$b"; mkdir -p "$b"
    tar -xzf "$CACHE/raylib-$RAYLIB_VER.tar.gz" -C "$b" --strip-components=1
    (
        cd "$b/src"
        make -j"$(nproc)" PLATFORM=PLATFORM_DESKTOP RAYLIB_LIBTYPE=STATIC \
            CC="$CC32" GLFW_LINUX_ENABLE_WAYLAND=FALSE \
            CUSTOM_CFLAGS="-I$DEST/sysinc -DSUPPORT_CLIPBOARD_IMAGE=0" >build.log 2>&1 || { tail -30 build.log; exit 1; }
        mkdir -p "$out/lib" "$out/include"
        cp libraylib.a "$out/lib/"
        cp raylib.h raymath.h rlgl.h "$out/include/"
    )
    rm -rf "$b"
}

# ------------------------------------------------------------ freetype
#
# The smallest freetype that renders a face, as win_deps.sh builds it.
freetype() {
    local out=$DEST/freetype b=$DEST/freetype-build
    if [ -f "$out/lib/libfreetype.a" ]; then return 0; fi
    fetch "https://download.savannah.gnu.org/releases/freetype/freetype-$FREETYPE_VER.tar.gz" \
          "freetype-$FREETYPE_VER.tar.gz"
    say "freetype: building $FREETYPE_VER for i386"
    rm -rf "$b"; mkdir -p "$b"
    tar -xzf "$CACHE/freetype-$FREETYPE_VER.tar.gz" -C "$b" --strip-components=1
    (
        cd "$b"
        ./configure --host=i686-pc-linux-gnu CC="$CC32" --prefix="$out" \
            --enable-static --disable-shared \
            --with-zlib=no --with-bzip2=no --with-png=no \
            --with-harfbuzz=no --with-brotli=no >configure.log 2>&1 || { tail -30 configure.log; exit 1; }
        make -j"$(nproc)" >build.log 2>&1 || { tail -30 build.log; exit 1; }
        make install >>build.log 2>&1
    )
    rm -rf "$b"
}

# ------------------------------------------------------------- runtime
#
# The i386 desktop stack, unpacked rather than installed: apt-get download
# and dpkg -x need no root. Only for running the program on THIS host;
# nothing here goes into a package.
RUNTIME_PKGS="libgl1 libglx0 libglx-mesa0 libxcb-glx0 libxxf86vm1 libxext6
libxrandr2 libxcursor1 libxi6 libxinerama1 libxkbcommon0 libxss1 libxfixes3
libxrender1 libasound2t64 libx11-xcb1 libxcb1 libxau6 libxdmcp6 libbsd0
libmd0 libglapi-mesa libdrm2 libexpat1 libxshmfence1 libxcb-dri2-0
libxcb-dri3-0 libxcb-present0 libxcb-sync1 libxcb-xfixes0 libxcb-shm0
libxcb-randr0 libgl1-mesa-dri libgbm1 libwayland-server0 mesa-libgallium
libllvm20 libedit2 libelf1t64 libsensors5 libstdc++6 libgcc-s1 libz3-4
libzstd1 zlib1g libxml2 libicu74 liblzma5 libtinfo6 libffi8 libdrm-amdgpu1
libdrm-intel1 libdrm-nouveau2 libdrm-radeon1 libpciaccess0 libglvnd0
libgldispatch0"
runtime() {
    local rt=$DEST/runtime p
    mkdir -p "$rt" "$CACHE/deb"
    for p in $RUNTIME_PKGS; do
        if ls "$CACHE/deb/${p}_"*_i386.deb >/dev/null 2>&1; then continue; fi
        ( cd "$CACHE/deb" && apt-get download "$p:i386" >/dev/null 2>&1 ) ||
            say "runtime: no $p:i386 to download (skipped)"
    done
    for p in "$CACHE"/deb/*_i386.deb; do
        [ -f "$p" ] && dpkg -x "$p" "$rt"
    done
    say "runtime: LD_LIBRARY_PATH=$rt/usr/lib/i386-linux-gnu:$rt/lib/i386-linux-gnu"
    say "runtime: LIBGL_DRIVERS_PATH=$rt/usr/lib/i386-linux-gnu/dri"
}

sysinc
[ "$RUNTIME" -eq 1 ] && runtime
linkdir
sdl2
raylib
freetype
say "ok — $DEST"
