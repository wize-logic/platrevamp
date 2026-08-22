#!/bin/sh
# package_test.sh — what a release contains, and what it refuses to contain.
#
# The release is the one artifact nobody looks inside before handing it to
# someone: a stray file in it is shipped, not noticed. So the claim under test
# is an exact list — fifteen files on Linux, sixteen on Windows, and nothing
# else — checked here against a list written independently of the one
# package.sh stages from, so the two drifting apart is a failure rather than a
# rename that agrees with itself. mmo/PACKAGE.md is the class allowlist; this
# file is the names, one list per host.
#
# The second claim is that the release carries no game data. That cannot be
# proved by looking at what a correct run produced; it is proved by the empty
# `rom/` and by nothing in the tree being the size or the name of a cartridge,
# a NARC member, or a porter output.
#
# Stub binaries, not real ones: the layout, the refusals and the manifest are
# what this checks, and requiring a fused build (and therefore the engine
# checkout) to check them would put this behind a tree most machines running
# `make test` do not have.
#
# Usage: package_test.sh <mmo-root>
set -eu

ROOT=${1:?usage: package_test.sh <mmo-root>}
PKG="$ROOT/package.sh"

fails=0
ok()  { printf '  ok   %s\n' "$1"; }
bad() { printf '  FAIL %s\n' "$1"; fails=$((fails + 1)); }

TMP=$(mktemp -d "${TMPDIR:-/tmp}/platrevamp-package-XXXXXX")
trap 'rm -rf "$TMP"' EXIT INT TERM

BUILD="$TMP/build"
OUT="$TMP/out"
mkdir -p "$BUILD/fused"

echo "package.sh builds a release from a built tree:"

# An incomplete tree is refused by name, with the target that fixes it. A
# release missing the game is the failure worth being loud about.
if out=$("$PKG" --build "$BUILD" --out "$OUT" --version t --no-archive 2>&1); then
    bad "an empty build tree was packaged anyway"
else
    case "$out" in
        *"fused/pokeplatinum"*"make -C mmo fused"*)
            ok "a missing game is refused by name, with the target that builds it" ;;
        *) bad "the refusal did not name the game and its target: $out" ;;
    esac
fi

for f in fused/pokeplatinum platrevamp-view platrevamp-launch platrevamp-client; do
    printf 'stub\n' > "$BUILD/$f"
    chmod +x "$BUILD/$f"
done

if ! out=$("$PKG" --build "$BUILD" --out "$OUT" --version t --no-archive 2>&1); then
    bad "a complete build tree was not packaged: $out"
    echo "package: $fails check(s) FAILED"
    exit 1
fi
ok "a complete build tree is packaged"

STAGE="$OUT/platrevamp-t"

# The list, written here rather than read from the script that produced it.
WANTED=$(printf '%s\n' \
    LICENSE LICENSE.GPL-3.0 MANIFEST README.md revision.txt \
    bin/platrevamp-client bin/platrevamp-launch bin/platrevamp-view bin/pokeplatinum \
    platrevamp res/launcher/CREDITS res/launcher/bg.png res/launcher/wordmark.png \
    mods/PUT-PACKAGES-HERE.txt rom/PUT-THE-ROM-HERE.txt | sort)
ACTUAL=$(cd "$STAGE" && find . -type f -printf '%P\n' | sort)
if [ "$WANTED" = "$ACTUAL" ]; then
    ok "the release holds exactly the files a release holds"
else
    bad "the release is not the expected set of files"
    printf '%s\n' "$WANTED" > "$TMP/wanted"
    printf '%s\n' "$ACTUAL" > "$TMP/actual"
    diff -u "$TMP/wanted" "$TMP/actual" | sed 's/^/    /' || true
fi

# No game data. `rom/` and `mods/` are where a player puts theirs and both leave
# here empty but for the note saying what goes in them, and nothing anywhere in
# the tree is a cartridge by name or by size.
case "$(ls "$STAGE/rom")" in
    "PUT-THE-ROM-HERE.txt") ok "rom/ ships empty but for the note saying what goes in it" ;;
    *) bad "rom/ holds something: $(ls "$STAGE/rom" | tr '\n' ' ')" ;;
esac
case "$(ls "$STAGE/mods")" in
    "PUT-PACKAGES-HERE.txt") ok "mods/ ships empty but for the note saying what goes in it" ;;
    *) bad "mods/ holds something: $(ls "$STAGE/mods" | tr '\n' ' ')" ;;
esac
if find "$STAGE" \( -name '*.nds' -o -name '*.narc' -o -name '*.cooked' \
        -o -name 'mod.toml' -o -size +64M \) | grep -q .; then
    bad "the release carries cartridge data, a NARC, a cooked overlay, or a package"
else
    ok "and nothing in the release is a cartridge, a NARC, a cooked overlay or a package"
fi

# revision.txt is the commit count, a positive integer the front door can parse.
if [ -f "$STAGE/revision.txt" ]; then
    got=$(tr -d '\n' < "$STAGE/revision.txt")
    want=$(git -C "$ROOT" rev-list --count HEAD)
    case "$got" in
        ''|*[!0-9]*) bad "revision.txt is not an integer: $got" ;;
        0) bad "revision.txt is 0, which the feed treats as unknown" ;;
        "$want") ok "revision.txt is the commit count ($got)" ;;
        *) bad "revision.txt is $got, git rev-list --count HEAD is $want" ;;
    esac
else
    bad "revision.txt is missing"
fi

# Both licence texts travel with the object code they cover.
if grep -q 'GNU AFFERO GENERAL PUBLIC LICENSE' "$STAGE/LICENSE"; then
    ok "LICENSE is the AGPLv3 this repository is under"
else
    bad "LICENSE is not the AGPLv3"
fi
if grep -q 'GNU GENERAL PUBLIC LICENSE' "$STAGE/LICENSE.GPL-3.0" &&
   grep -q 'Version 3, 29 June 2007' "$STAGE/LICENSE.GPL-3.0"; then
    ok "LICENSE.GPL-3.0 is the GPLv3 the fused game is under"
else
    bad "LICENSE.GPL-3.0 is not the GPLv3"
fi

# The manifest covers every file that is not the manifest, with a real hash.
mfails=0
for f in $ACTUAL; do
    if [ "$f" != MANIFEST ]; then
        want=$(sha256sum "$STAGE/$f" | cut -d' ' -f1)
        grep -qF "$want  $f" "$STAGE/MANIFEST" || mfails=$((mfails + 1))
    fi
done
[ "$mfails" -eq 0 ] && ok "the manifest hashes every file in the release" \
                    || bad "$mfails file(s) missing or wrong in the manifest"

# The one thing a person is told to run has to start the front door.
if [ -x "$STAGE/platrevamp" ] && grep -q 'bin/platrevamp-launch' "$STAGE/platrevamp"; then
    ok "the run script is executable and starts the launcher"
else
    bad "the run script does not start the launcher"
fi

# And the README has to say what is not in the box, since the box will not.
readme_says=1
for phrase in 'pokeplatinum.us.nds' 'libc6:i386' 'libSDL2' 'GAME_SERVER_PUBLIC_IPV4' \
              'LICENSE.GPL-3.0' 'local build' 'Gen 5'; do
    grep -qF "$phrase" "$STAGE/README.md" || { bad "README never mentions $phrase"; readme_says=0; }
done
[ "$readme_says" -eq 1 ] && ok "the README names the ROM, libraries, address, both licences, and the local-build position"

# The class allowlist lives in the tree, not in the tarball.
if [ -f "$ROOT/PACKAGE.md" ] &&
   grep -qF 'may carry' "$ROOT/PACKAGE.md" &&
   grep -qF 'Gen-5' "$ROOT/PACKAGE.md"; then
    ok "PACKAGE.md is the allowlist and names the Gen-5 refuse"
else
    bad "PACKAGE.md is missing or does not state the allowlist"
fi

# The archive is the directory, not a rearrangement of it.
"$PKG" --build "$BUILD" --out "$OUT" --version t >/dev/null 2>&1 || bad "the tarball was not written"
mkdir -p "$TMP/unpacked"
if tar xzf "$OUT/platrevamp-t-linux-x86_64.tar.gz" -C "$TMP/unpacked" 2>/dev/null; then
    UNPACKED=$(cd "$TMP/unpacked/platrevamp-t" && find . -type f -printf '%P\n' | sort)
    [ "$UNPACKED" = "$WANTED" ] && ok "the tarball unpacks to that same release" \
                               || bad "the tarball is not what was staged"
else
    bad "the tarball did not unpack"
fi

# ---------------------------------------------------------------------------
# The same script, the other host. One package.sh serves both, so what is
# checked here is only what --host is allowed to change: the .exe names, the
# DLL beside the window, the front door a person double-clicks, and a zip
# instead of a tarball. Everything above -- the licences, the manifest, the
# revision, the refusal of game data -- is the same code path and is not
# re-proved. Stubs again: no mingw toolchain is needed to check a layout.

echo
echo "package.sh --host windows builds the same release for the other host:"

WBUILD="$TMP/wbuild"
WOUT="$TMP/wout"
mkdir -p "$WBUILD/fused"
for f in fused/pokeplatinum.exe platrevamp-view.exe platrevamp-launch.exe platrevamp-client.exe; do
    printf 'stub\n' > "$WBUILD/$f"
done

# SDL2.dll is in the input list and not an afterthought: a Windows release
# without it is four programs and a window that will not open.
if out=$("$PKG" --host windows --build "$WBUILD" --out "$WOUT" --version t --no-archive 2>&1); then
    bad "a Windows tree with no SDL2.dll was packaged anyway"
else
    case "$out" in
        *"SDL2.dll"*"Makefile.win viewer"*)
            ok "a missing SDL2.dll is refused by name, with the target that copies it" ;;
        *) bad "the refusal did not name SDL2.dll and its target: $out" ;;
    esac
fi
printf 'stub\n' > "$WBUILD/SDL2.dll"

if ! out=$("$PKG" --host windows --build "$WBUILD" --out "$WOUT" --version t --no-archive 2>&1); then
    bad "a complete Windows build tree was not packaged: $out"
    echo "package: $fails check(s) FAILED"
    exit 1
fi
ok "a complete Windows build tree is packaged"

WSTAGE="$WOUT/platrevamp-t"

# The list, written here rather than read from the script that produced it --
# the same rule the Linux list above is held to.
WWANTED=$(printf '%s\n' \
    LICENSE LICENSE.GPL-3.0 MANIFEST README.md revision.txt \
    bin/SDL2.dll bin/platrevamp-client.exe bin/platrevamp-launch.exe \
    bin/platrevamp-view.exe bin/pokeplatinum.exe \
    PlatRevamp.cmd res/launcher/CREDITS res/launcher/bg.png res/launcher/wordmark.png \
    mods/PUT-PACKAGES-HERE.txt rom/PUT-THE-ROM-HERE.txt | sort)
WACTUAL=$(cd "$WSTAGE" && find . -type f -printf '%P\n' | sort)
if [ "$WWANTED" = "$WACTUAL" ]; then
    ok "the Windows release holds exactly the files a Windows release holds"
else
    bad "the Windows release is not the expected set of files"
    printf '%s\n' "$WWANTED" > "$TMP/wwanted"
    printf '%s\n' "$WACTUAL" > "$TMP/wactual"
    diff -u "$TMP/wwanted" "$TMP/wactual" | sed 's/^/    /' || true
fi

# No ELF name survives the crossing. A package that still says `platrevamp` at the
# top, or `bin/pokeplatinum` with no suffix, is a Linux tree with .exe files in
# it and would run nothing.
if [ ! -e "$WSTAGE/platrevamp" ] && [ ! -e "$WSTAGE/bin/pokeplatinum" ]; then
    ok "no unsuffixed program and no shell front door came along"
else
    bad "the Windows release carries a Linux program name"
fi

# The front door, which on this host is a batch file and is parsed a line at a
# time by a program that has wanted CRLF since DOS.
if [ -f "$WSTAGE/PlatRevamp.cmd" ] &&
   grep -q 'bin\\platrevamp-launch\.exe' "$WSTAGE/PlatRevamp.cmd"; then
    ok "the front door is a .cmd that starts the launcher out of bin"
else
    bad "PlatRevamp.cmd does not start the launcher"
fi
if [ "$(tr -dc '\r' < "$WSTAGE/PlatRevamp.cmd" | wc -c)" -eq \
     "$(wc -l < "$WSTAGE/PlatRevamp.cmd")" ]; then
    ok "and every one of its lines ends CRLF"
else
    bad "PlatRevamp.cmd is not CRLF throughout"
fi

# The README is the host's own, not the Linux one with the paths changed: what
# a Windows machine needs is a different list, and an unsigned exe warning is
# the first thing that happens to a player who unpacks this.
wreadme=1
for phrase in 'PlatRevamp.cmd' '%APPDATA%' 'bin\SDL2.dll' 'Windows protected your PC' \
              'pokeplatinum.us.nds' 'GAME_SERVER_PUBLIC_IPV4' 'LICENSE.GPL-3.0' \
              'local build' 'Gen 5'; do
    grep -qF "$phrase" "$WSTAGE/README.md" || { bad "the Windows README never mentions $phrase"; wreadme=0; }
done
[ "$wreadme" -eq 1 ] && ok "the Windows README names the .cmd, the settings path, the DLL, and SmartScreen"
grep -qF 'libc6:i386' "$WSTAGE/README.md" && bad "the Windows README asks for a Linux package" \
                                          || ok "and asks for nothing a Linux machine installs"

# The manifest says which host it is for. Two archives of the same version
# differ only inside, and this is the line that tells them apart.
grep -q '^host windows-x86$' "$WSTAGE/MANIFEST" \
    && ok "the manifest names the host it was built for" \
    || bad "the manifest does not say host windows-x86"

# And the same no-game-data claim, because this is the artifact that travels.
case "$(ls "$WSTAGE/rom")" in
    "PUT-THE-ROM-HERE.txt") ok "rom/ ships empty here too" ;;
    *) bad "rom/ holds something: $(ls "$WSTAGE/rom" | tr '\n' ' ')" ;;
esac
case "$(ls "$WSTAGE/mods")" in
    "PUT-PACKAGES-HERE.txt") ok "and so does mods/" ;;
    *) bad "mods/ holds something: $(ls "$WSTAGE/mods" | tr '\n' ' ')" ;;
esac
grep -q 'PC_MODS_DIR=%~dp0mods' "$WSTAGE/PlatRevamp.cmd" \
    && ok "the front door points the game at that mods/ with an absolute path" \
    || bad "PlatRevamp.cmd does not set PC_MODS_DIR from %~dp0 -- a relative one loads nothing"

# The zip is the directory, not a rearrangement of it -- the same claim the
# tarball is held to, on the archive Explorer opens by double-clicking.
if command -v zip >/dev/null 2>&1 && command -v unzip >/dev/null 2>&1; then
    "$PKG" --host windows --build "$WBUILD" --out "$WOUT" --version t >/dev/null 2>&1 \
        || bad "the zip was not written"
    mkdir -p "$TMP/wunpacked"
    if unzip -q "$WOUT/platrevamp-t-windows-x86.zip" -d "$TMP/wunpacked" 2>/dev/null; then
        WUNPACKED=$(cd "$TMP/wunpacked/platrevamp-t" && find . -type f -printf '%P\n' | sort)
        [ "$WUNPACKED" = "$WWANTED" ] && ok "the zip unpacks to that same release" \
                                      || bad "the zip is not what was staged"
    else
        bad "the zip did not unpack"
    fi
else
    echo "  SKIP zip/unzip not installed -- the archive itself is unchecked"
fi

if [ "$fails" -gt 0 ]; then
    echo "package: $fails check(s) FAILED"
    exit 1
fi
echo "package: all checks passed"
