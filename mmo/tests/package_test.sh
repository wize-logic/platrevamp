#!/bin/sh
# package_test.sh — what a release contains, and what it refuses to contain.
#
# The release is the one artifact nobody looks inside before handing it to
# someone: a stray file in it is shipped, not noticed. So the claim under test
# is an exact list — these nine files and nothing else — checked here against a
# list written independently of the one package.sh stages from, so the two
# drifting apart is a failure rather than a rename that agrees with itself.
#
# The second claim is that the release carries no game data. That cannot be
# proved by looking at what a correct run produced; it is proved by the empty
# `rom/` and by nothing in the tree being the size or the name of a cartridge.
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
if out=$("$PKG" --build "$BUILD" --out "$OUT" --version t --no-tarball 2>&1); then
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

if ! out=$("$PKG" --build "$BUILD" --out "$OUT" --version t --no-tarball 2>&1); then
    bad "a complete build tree was not packaged: $out"
    echo "package: $fails check(s) FAILED"
    exit 1
fi
ok "a complete build tree is packaged"

STAGE="$OUT/platrevamp-t"

# The list, written here rather than read from the script that produced it.
WANTED=$(printf '%s\n' \
    LICENSE MANIFEST README.md \
    bin/platrevamp-client bin/platrevamp-launch bin/platrevamp-view bin/pokeplatinum \
    platrevamp res/launcher/CREDITS res/launcher/bg.png res/launcher/wordmark.png \
    rom/PUT-THE-ROM-HERE.txt | sort)
ACTUAL=$(cd "$STAGE" && find . -type f -printf '%P\n' | sort)
if [ "$WANTED" = "$ACTUAL" ]; then
    ok "the release holds exactly the files a release holds"
else
    bad "the release is not the expected set of files"
    printf '%s\n' "$WANTED" > "$TMP/wanted"
    printf '%s\n' "$ACTUAL" > "$TMP/actual"
    diff -u "$TMP/wanted" "$TMP/actual" | sed 's/^/    /' || true
fi

# No game data. `rom/` is where a player puts theirs and it leaves here empty,
# and nothing anywhere in the tree is a cartridge by name or by size.
case "$(ls "$STAGE/rom")" in
    "PUT-THE-ROM-HERE.txt") ok "rom/ ships empty but for the note saying what goes in it" ;;
    *) bad "rom/ holds something: $(ls "$STAGE/rom" | tr '\n' ' ')" ;;
esac
if find "$STAGE" -name '*.nds' -o -size +64M | grep -q .; then
    bad "the release carries a cartridge-sized or cartridge-named file"
else
    ok "and nothing in the release is a cartridge by name or by size"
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
for phrase in 'pokeplatinum.us.nds' 'libc6:i386' 'libSDL2' 'GAME_SERVER_PUBLIC_IPV4'; do
    grep -qF "$phrase" "$STAGE/README.md" || { bad "README never mentions $phrase"; readme_says=0; }
done
[ "$readme_says" -eq 1 ] && ok "the README names the ROM, both runtime libraries, and the advertised address"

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

if [ "$fails" -gt 0 ]; then
    echo "package: $fails check(s) FAILED"
    exit 1
fi
echo "package: all checks passed"
