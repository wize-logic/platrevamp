#!/usr/bin/env bash
#
# pull-engines.sh — the decompilation checkouts this product is built out of,
# brought up to date in one command.
#
#   ./pull-engines.sh              # fetch and fast-forward each, cloning any
#                                  # one that is not there yet
#   ./pull-engines.sh --status     # say where they stand and change nothing
#   ./pull-engines.sh --pin        # accepted for old habits; pokeplatinum is
#                                  # always held at mmo/ENGINE_COMMIT now
#
# THE THREE TREES, and why a machine that only builds still needs them:
#
#   pokeplatinum    the decompilation the engine (engine/ in this repo) builds
#                   against: plain pret, held at mmo/ENGINE_COMMIT, linked
#                   into engine/ so the fused build compiles its sources.
#   pokeheartgold   where Johto and Kanto come from. The server generates those
#                   maps and their walkable surface out of this decompilation at
#                   build time (codegen/build.gradle.kts).
#   pokeblack       where Gen 5 comes from. tools/portspecies.py, portsprites.py
#                   and portmoves.py read it for the 156 species, their art and
#                   the 92 moves, and codegen reads it for the server's tables,
#                   so it is as load-bearing as the other two for anything that
#                   ships a filled package.
#
# The forks have their own working branch, named in TREES below: pokeheartgold is
# on `recomp`, pokeblack is on `native-toolchain`. pokeplatinum is not a fork.
#
# All live under $DECOMP_DIR (default ~/decomp), which
# is where mmo/tools/decomp_dir.sh and codegen look for a maintained checkout.
# Put them anywhere else and every consumer needs telling; put them there and
# nothing needs configuring at all.
#
# WHERE IT PULLS FROM, and the trap this script exists to close. In each tree
# `origin` is pret -- upstream, months behind our port, and NEVER what you want
# here -- while the branch this project builds is kept on the private
# wize-logic/pokediamond repository as `other/<game>-recomp`. So a plain
# `git pull` in any of them quietly asks the wrong remote and reports success.
# This asks the right one by URL rather than by remote name, so it does not
# matter what the remote is called in a given checkout.
#
# WHAT IT WILL NOT DO. It fast-forwards and nothing else. A tree with
# uncommitted changes is left alone and named; a branch carrying commits the
# remote has never seen is left alone and named. Engine work in progress is the
# owner's, and a script that "helpfully" rebased or reset it would be the last
# thing that ever ran here.
#
# THE ONE MOVE IT MAKES BESIDES A FAST-FORWARD: an engine that --pin left
# parked (a clean, detached HEAD on a commit the remote branch already has)
# is put back on its working branch first, so a plain run after a pinned
# release build still ends at the latest. A detached HEAD that carries
# anything else is left alone and named.
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DECOMP_DIR="${DECOMP_DIR:-$HOME/decomp}"
BACKUP_URL="https://github.com/wize-logic/pokediamond"
# name : the branch on the backup remote : the working branch in the checkout
TREES=(
    "pokeheartgold:other/pokeheartgold-recomp:recomp"
    "pokeblack:other/pokeblack-recomp:native-toolchain"
)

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

say()  { printf '\033[1mpull-engines:\033[0m %s\n' "$*"; }
warn() { printf '\033[33mpull-engines:\033[0m %s\n' "$*" >&2; }
bad()  { printf '\033[31mpull-engines:\033[0m %s\n' "$*" >&2; }

command -v git > /dev/null || { bad "no git"; exit 1; }

# The pin, read the way mmo/Makefile's enginecheck reads it: first line that is
# neither blank nor a comment. Spelled once there and once here, and the two
# agree because this one is a copy of that one.
pin=$(grep -vE '^[[:space:]]*(#|$)' "$ROOT/mmo/ENGINE_COMMIT" 2>/dev/null \
          | head -1 | tr -d '[:space:]')

trouble=0
moved=0

for row in "${TREES[@]}"; do
    IFS=: read -r name branch local_branch <<< "$row"
    dir="$DECOMP_DIR/$name"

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
        # The working branch is the one TREES names for this tree, and it
        # tracks the backup branch so that a later plain `git pull` in the
        # tree asks the remote this script would have asked.
        git -C "$dir" checkout -q -B "$local_branch" "backup/$branch" \
            && git -C "$dir" branch -q -D "$branch" 2>/dev/null
        git -C "$dir" branch -q --set-upstream-to "backup/$branch" "$local_branch"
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
        # Not a configuration slip on its own: it means this tree's work exists
        # on this machine and nowhere else. pokeblack was in exactly this state
        # when it was added here, with only pokemodding/pokeblack configured and
        # its working branch on no remote at all.
        bad "$name: no remote pointing at $BACKUP_URL in $dir"
        bad "  its origin is $(git -C "$dir" remote get-url origin 2>/dev/null || echo 'not set')," \
            "which is upstream, not where this project's work is"
        bad "  this tree is NOT backed up. To start:"
        bad "    git -C $dir remote add backup $BACKUP_URL"
        bad "    git -C $dir push backup $local_branch:$branch"
        trouble=1
        continue
    fi

    # ------------------------------------------------- is the branch there yet
    # Told apart from a broken fetch, because the two want different actions:
    # a missing backup branch means nobody has pushed this tree's work yet.
    if ! git -C "$dir" ls-remote --exit-code --heads "$remote" "$branch" > /dev/null 2>&1; then
        bad "$name: $remote has no $branch, so this tree is NOT backed up"
        bad "    git -C $dir push $remote $local_branch:$branch"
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

    # ------------------------------------------------------- not on a branch
    # Which is what --pin leaves behind, and the one case the fast-forward
    # below would get quietly wrong: `git merge --ff-only` on a detached HEAD
    # succeeds and moves the detached HEAD, so the tree ends up current, the
    # working branch is still where it was, and this script prints the same
    # success line either way. So a parked engine goes BACK ON ITS BRANCH
    # first, and only when that loses nothing: the tree is clean and the
    # parked commit is already on the remote branch (a pin always is). A
    # detached HEAD carrying commits the remote has never seen is somebody's
    # work in progress and is left exactly where it is.
    if ! git -C "$dir" symbolic-ref -q HEAD > /dev/null; then
        parked=$(git -C "$dir" rev-parse --short HEAD)
        want=$(git -C "$dir" rev-parse FETCH_HEAD)
        if [[ -n "$dirty" ]]; then
            warn "$name: HEAD is detached at $parked with uncommitted changes," \
                 "left alone (commit or stash them, then git -C $dir checkout $local_branch)"
            trouble=1
            continue
        fi
        if ! git -C "$dir" merge-base --is-ancestor "$head_before" "$want"; then
            warn "$name: HEAD is detached at $parked with commit(s) $branch does not" \
                 "have, left alone (git -C $dir checkout -b <name> to keep them)"
            trouble=1
            continue
        fi
        if [[ "$STATUS" -eq 1 ]]; then
            say "$name: parked at $parked (detached); a plain run puts it back on $local_branch"
        elif git -C "$dir" show-ref -q --verify "refs/heads/$local_branch"; then
            if ! git -C "$dir" checkout -q "$local_branch"; then
                bad "$name: could not check out $local_branch"
                trouble=1
                continue
            fi
            say "$name: was parked at $parked (detached); back on $local_branch"
        else
            git -C "$dir" checkout -q -b "$local_branch" "$want" \
                && git -C "$dir" branch -q --set-upstream-to "$remote/$branch" "$local_branch" 2>/dev/null
            say "$name: was parked at $parked (detached); $local_branch made at the tip"
        fi
        head_before=$(git -C "$dir" rev-parse HEAD)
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

# ------------------------------------------------------------- pokeplatinum
#
# Not a fork any more. The port lives in this repo as engine/, and the
# decompilation it builds against is plain pret/pokeplatinum held at the commit
# mmo/ENGINE_COMMIT names -- engine/ links it in (mmo/tools/engine_overlay.py).
# So this tree is never fast-forwarded and never committed to: it is cloned
# from pret if it is missing and moved to the pin if it is somewhere else and
# clean. A dirty one is left alone and named. (--pin is accepted and changes
# nothing: this tree is always pinned.)
engine="$DECOMP_DIR/pokeplatinum"
PRET_URL="https://github.com/pret/pokeplatinum"
if [[ ! -e "$engine/.git" ]]; then
    if [[ "$STATUS" -eq 1 ]]; then
        warn "pokeplatinum: no checkout at $engine"
        trouble=1
    else
        say "pokeplatinum: cloning $PRET_URL into $engine"
        if git clone -q "$PRET_URL" "$engine"; then moved=1; else bad "pokeplatinum: clone failed"; trouble=1; fi
    fi
fi
if [[ -n "$pin" && -e "$engine/.git" ]]; then
    head=$(git -C "$engine" rev-parse HEAD)
    if [[ "$head" == "$pin" ]]; then
        say "pokeplatinum: at the pinned ${pin:0:10}"
    elif [[ "$STATUS" -eq 1 ]]; then
        warn "pokeplatinum: at ${head:0:10}, not the pinned ${pin:0:10}; a plain run moves it"
        trouble=1
    elif [[ -n "$(git -C "$engine" status --porcelain --untracked-files=no)" ]]; then
        warn "pokeplatinum: not moving to the pin: the working tree is not clean"
        trouble=1
    else
        git -C "$engine" cat-file -e "$pin" 2>/dev/null \
            || git -C "$engine" fetch -q "$PRET_URL" 2>/dev/null
        if git -C "$engine" checkout -q --detach "$pin"; then
            say "pokeplatinum: moved to the pinned ${pin:0:10}"
            moved=1
        else
            bad "pokeplatinum: could not check out $pin"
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
[[ "$moved" -eq 1 ]] && say "the trees are current"
exit 0
