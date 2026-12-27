#!/bin/sh
# decomp_dir.sh — which checkout of a decompilation this repo reads.
#
#   decomp_dir.sh <name> [--why]
#
# Every decompilation this game reads is a submodule of this repository at
# decomp/<name>, each one pret's own repository at the commit recorded here:
#
#   pokeplatinum    the engine's decompilation (engine/ links it in; its commit
#                   is mmo/ENGINE_COMMIT)
#   pokeheartgold   Johto and Kanto: maps, scripts, trainers, followers
#   pokeemerald     Hoenn, and the canonical moves and species tables
#   pokefirered     Kanto's GBA maps
#   pokeblack       pokemodding's Black, under ports/pokeblack only; the game
#                   reads nothing from it (Gen 5 tables are codegen/items/)
#   pokebw2         fuddlesworth's Black 2 and White 2, decompiled whole; here to
#                   read, and nothing is built from it yet
#
# `git submodule update --init` restores all of them; nothing outside this
# repository is needed.
#
# DECOMP_DIR, when it is set, names a directory of checkouts that wins over the
# submodules -- a machine that works on one of the trees elsewhere points it
# there. A name it does not hold still falls back to the submodule, and the
# answer says which one it picked.
#
# Cartridge images are not decompilations: those live in roms/.
#
# The same rule is implemented once more in codegen/build.gradle.kts, because
# Gradle cannot shell out at configuration time without losing the configuration
# cache. Both print the path they picked: an unprinted tree is how a measurement
# of one checkout was once recorded as a fact about another (mmo/data/DATA_SOURCES).
set -eu

name=${1:?usage: decomp_dir.sh <name> [--why]}
why=0
[ "${2:-}" = "--why" ] && why=1

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
repo=$(CDPATH= cd -- "$root/.." && pwd)

maintained=
[ -n "${DECOMP_DIR:-}" ] && maintained=$DECOMP_DIR/$name
vendored=$repo/decomp/$name

if [ -n "$maintained" ] && [ -e "$maintained/.git" ]; then
    [ "$why" = 1 ] && printf '%s: DECOMP_DIR checkout\n' "$name"
    (CDPATH= cd -- "$maintained" && pwd)
    exit 0
fi

# An uninitialized submodule is an empty directory, which is not a tree: a
# generator handed one reads a game with no maps rather than failing.
if [ -d "$vendored" ] && [ -n "$(ls -A "$vendored" 2>/dev/null)" ]; then
    [ "$why" = 1 ] && printf '%s: submodule\n' "$name"
    (CDPATH= cd -- "$vendored" && pwd)
    exit 0
fi

echo "decomp_dir: no checkout of $name -- not at $vendored" \
     "(git submodule update --init)${maintained:+ and not at $maintained}" >&2
exit 1
