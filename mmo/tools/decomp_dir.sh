#!/bin/sh
# decomp_dir.sh — which checkout of a decompilation this repo reads.
#
#   decomp_dir.sh <name> [--why]
#
# Every decompilation this game reads lives in ONE place, and there are two ways
# to reach it:
#
#   * $DECOMP_DIR/<name>, the MAINTAINED checkout — a working tree with its own
#     remote and the day's work in it. `pokeplatinum` there is $ENGINE_DIR, the
#     port this client is built out of. This is where the trees are worked on,
#     so it is where their data is current.
#   * decomp/pokediamond/other_games/<name>, the same trees as submodules of the
#     pokediamond submodule. One `git clone --recursive` restores all of them
#     from one remote, which is what a machine that does no decomp work wants.
#
# `pokediamond` itself resolves to the submodule root, because it is a
# decompilation too — Diamond became a donor cartridge the day its sprite
# scramble was measured.
#
# So the rule is per tree rather than per repository: take the maintained
# checkout when there is one, fall back to the vendored one when there is not,
# and say which. A name that resolves to neither is an error naming both paths,
# not an empty string a generator would read as an empty region.
#
# `pokeblack` resolves to neither, on purpose. Its tree carries commits that are
# on no remote and pokediamond excludes it deliberately; what this repo needs
# from Gen 5 is two item tables, and those are committed under `codegen/items/`
# rather than a checkout somebody has to have.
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

maintained=${DECOMP_DIR:-$HOME/decomp}/$name
vendored=$repo/decomp/pokediamond/other_games/$name
if [ "$name" = pokediamond ]; then
    maintained=${DECOMP_DIR:-$HOME/decomp}/..
    vendored=$repo/decomp/pokediamond
fi

if [ -e "$maintained/.git" ]; then
    [ "$why" = 1 ] && printf '%s: maintained checkout\n' "$name"
    (CDPATH= cd -- "$maintained" && pwd)
    exit 0
fi

# An uninitialized submodule is an empty directory, which is not a tree: a
# generator handed one reads a game with no maps rather than failing.
if [ -d "$vendored" ] && [ -n "$(ls -A "$vendored" 2>/dev/null)" ]; then
    [ "$why" = 1 ] && printf '%s: vendored (no maintained checkout at %s)\n' \
        "$name" "$maintained"
    (CDPATH= cd -- "$vendored" && pwd)
    exit 0
fi

echo "decomp_dir: no checkout of $name -- not at $maintained (set DECOMP_DIR)" \
     "and not at $vendored (git submodule update --init --recursive)" >&2
exit 1
