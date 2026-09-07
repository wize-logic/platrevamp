#!/usr/bin/env bash
#
# pull-engines.sh — both decompilation checkouts this product is built out of,
# brought up to date in one command.
#
#   ./pull-engines.sh              # fetch and fast-forward both, cloning either
#                                  # one that is not there yet
#   ./pull-engines.sh --status     # say where they stand and change nothing
#   ./pull-engines.sh --pin        # ...and leave the engine on mmo/ENGINE_COMMIT,
#                                  # which is what a release build wants
#
# THE TWO TREES, and why a machine that only builds still needs them:
#
#   pokeplatinum    the engine the client fuses with. mmo/Makefile's ENGINE
#                   points here and the fused build compiles its sources, so
#                   without it there is no client to publish.
#   pokeheartgold   where Johto and Kanto come from. The server generates those
#                   maps and their walkable surface out of this decompilation at
#                   build time (codegen/build.gradle.kts).
#
# Both live under $DECOMP_DIR (default ~/decomp), which
# is where mmo/tools/decomp_dir.sh and codegen look for a maintained checkout.
# Put them anywhere else and every consumer needs telling; put them there and
# nothing needs configuring at all.
#
# WHERE IT PULLS FROM, and the trap this script exists to close. In each tree
# `origin` is pret -- upstream, months behind our port, and NEVER what you want
# here -- while the branch this project builds is kept on the private
# wize-logic/pokediamond repository as `other/<game>-recomp`. So a plain
# `git pull` in either tree quietly asks the wrong remote and reports success.
# This asks the right one by URL rather than by remote name, so it does not
# matter what the remote is called in a given checkout.
#
# WHAT IT WILL NOT DO. It fast-forwards and nothing else. A tree with
# uncommitted changes is left alone and named; a branch carrying commits the
# remote has never seen is left alone and named. Engine work in progress is the
# owner's, and a script that "helpfully" rebased or reset it would be the last
# thing that ever ran here.
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DECOMP_DIR="${DECOMP_DIR:-$HOME/decomp}"
BACKUP_URL="https://github.com/wize-logic/pokediamond"
TREES=(pokeplatinum pokeheartgold)

STATUS=0
PIN=0

usage() { awk 'NR==1{next} /^#/{sub(/^# ?/,""); print; next} {exit}' "$0"; }

while [[ $# -gt 0 ]]; do
    case "$1" in
        --status)  STATUS=1; shift;;
        --pin)     PIN=1; shift;;
        -h|--help) usage; exit 0;;
        *) printf 'pull-engines: unknown option %s (try --help)\n' "$1" >&2; exit 2;;
    esac
done

say()  { printf '\033[1mpull-engines:\033[0m %s\n' "$1"; }
warn() { printf '\033[33mpull-engines:\033[0m %s\n' "$1" >&2; }
bad()  { printf '\033[31mpull-engines:\033[0m %s\n' "$1" >&2; }

command -v git > /dev/null || { bad "no git"; exit 1; }

# The pin, read the way mmo/Makefile's enginecheck reads it: first line that is
# neither blank nor a comment. Spelled once there and once here, and the two
# agree because this one is a copy of that one.
pin=$(grep -vE '^[[:space:]]*(#|$)' "$ROOT/mmo/ENGINE_COMMIT" 2>/dev/null \
          | head -1 | tr -d '[:space:]')

trouble=0
moved=0

for name in "${TREES[@]}"; do
    dir="$DECOMP_DIR/$name"
    branch="other/$name-recomp"

    # ------------------------------------------------------------- not there yet
    if [[ ! -e "$dir/.git" ]]; then
        if [[ "$STATUS" -eq 1 ]]; then
            warn "$name: no checkout at $dir"
            trouble=1
            continue
        fi
        say "$name: cloning $branch into $dir"
        mkdir -p "$DECOMP_DIR" || { bad "cannot create $DECOMP_DIR"; exit 1; }
        # --origin backup, because origin in these trees means pret and a fresh
        # clone that calls this remote `origin` is one plain `git pull` away
        # from the confusion this script is here to prevent.
        if ! git clone --origin backup --branch "$branch" "$BACKUP_URL" "$dir"; then
            bad "$name: clone failed (is this machine authorised for $BACKUP_URL?)"
            trouble=1
            continue
        fi
        # The working branch is `recomp` in every checkout of these trees, and
        # it tracks the backup branch so that a later plain `git pull` in the
        # tree asks the remote this script would have asked.
        git -C "$dir" checkout -q -B recomp "backup/$branch" \
            && git -C "$dir" branch -q -D "$branch" 2>/dev/null
        git -C "$dir" branch -q --set-upstream-to "backup/$branch" recomp
        say "$name: at $(git -C "$dir" rev-parse --short HEAD)"
        moved=1
        continue
    fi

    # --------------------------------------------------------- which remote is ours
    # By URL, not by name: this tree calls it `backup`, a fresh clone from the
    # block above calls it `backup` too, and somebody's older checkout may call
    # it anything at all. What it must not be is pret.
    remote=$(git -C "$dir" remote -v \
                 | awk '$2 ~ /wize-logic\/pokediamond/ && $3 == "(fetch)" { print $1; exit }')
    if [[ -z "$remote" ]]; then
        bad "$name: no remote pointing at $BACKUP_URL in $dir"
        bad "  (origin there is pret, which is not where this project's work is)"
        trouble=1
        continue
    fi

    head_before=$(git -C "$dir" rev-parse HEAD)
    dirty=$(git -C "$dir" status --porcelain --untracked-files=no)

    if ! git -C "$dir" fetch -q "$remote" "$branch"; then
        bad "$name: fetch from $remote failed"
        trouble=1
        continue
    fi
    want=$(git -C "$dir" rev-parse FETCH_HEAD)

    if [[ "$head_before" == "$want" ]]; then
        say "$name: already at $(git -C "$dir" rev-parse --short HEAD)"
    elif git -C "$dir" merge-base --is-ancestor "$want" "$head_before"; then
        # Local work the remote has never seen. Publishing it is three pushes
        # and a gitlink bump, which is a person's job, not this script's.
        warn "$name: $(git -C "$dir" rev-list --count "$want..$head_before") local" \
             "commit(s) the remote does not have -- left alone"
        trouble=1
    elif [[ -n "$dirty" ]]; then
        warn "$name: $(git -C "$dir" rev-list --count "$head_before..$want") commit(s)" \
             "to pull, but the working tree has uncommitted changes:"
        printf '%s\n' "$dirty" | sed 's/^/       /' >&2
        warn "  commit or stash them and run this again"
        trouble=1
    elif [[ "$STATUS" -eq 1 ]]; then
        say "$name: $(git -C "$dir" rev-list --count "$head_before..$want") commit(s) behind"
    elif git -C "$dir" merge --ff-only -q "$want"; then
        say "$name: $(git -C "$dir" rev-parse --short "$head_before") ->" \
            "$(git -C "$dir" rev-parse --short HEAD)" \
            "($(git -C "$dir" rev-list --count "$head_before..HEAD") commit(s))"
        moved=1
    else
        bad "$name: cannot fast-forward to $branch"
        trouble=1
    fi
done

# ------------------------------------------------------------------- the pin
#
# The engine is the one of the two with a pin over it: mmo/ENGINE_COMMIT names
# the commit the fused build is known to work against, and a release wants to
# be built there rather than at whatever the tip happens to be that day.
engine="$DECOMP_DIR/pokeplatinum"
if [[ -n "$pin" && -e "$engine/.git" ]]; then
    head=$(git -C "$engine" rev-parse HEAD)
    if [[ "$PIN" -eq 1 && "$STATUS" -eq 0 && "$head" != "$pin" ]]; then
        if [[ -n "$(git -C "$engine" status --porcelain --untracked-files=no)" ]]; then
            warn "not moving the engine to the pin: the working tree is not clean"
            trouble=1
        elif git -C "$engine" checkout -q "$pin"; then
            say "engine parked on the pinned ${pin:0:10} (detached)"
            say "  back to the tip with: git -C $engine checkout recomp"
        else
            bad "could not check the engine out at $pin"
            trouble=1
        fi
    fi
fi

# What the drift MEANS is enginecheck's answer, not this script's: it holds the
# engine's HEAD against the pin and then asks engine_surface.sh whether anything
# that moved is a path this build actually reads. Two commits of somebody's
# planning notes and two commits of rasterizer are the same number and not the
# same news, so print the one that knows the difference.
if [[ -f "$ROOT/mmo/Makefile" ]]; then
    echo
    make -C "$ROOT/mmo" enginecheck 2>/dev/null | sed 's/^/  /'
fi

if [[ "$trouble" -ne 0 ]]; then
    echo
    warn "one or more trees need a person; nothing was forced"
    exit 1
fi
[[ "$moved" -eq 1 ]] && say "both trees are current"
exit 0
