#!/bin/sh
# Replay this repo's engine patches over the engine's own history and report
# what each one does at every revision: apply cleanly, apply at an offset,
# apply only with fuzz (context partly matched -- the silent-wrong-place case),
# or fail outright.
#
# Nothing is written into the engine checkout: a revision is read with
# `git show` and a dirty target is copied out of the working tree, and `patch`
# runs against that copy in a temporary directory.
#
#   patch_survival.sh [--engine DIR] [--limit N] [--head] [--gate]
#
#     --limit N   sample at most N of the revisions that touched each patched
#                 file (newest first; default 40)
#     --head      only the engine's current HEAD
#     --gate      --head, and exit non-zero on the two cases that are silent.
#                 The engine's own compile rule applies our diffs with `patch
#                 --forward` at the default fuzz, so a hunk whose context has
#                 rotted still lands, somewhere, and the build says nothing;
#                 and `patch` finds a hunk by its context rather than by the
#                 line in its `@@` header, so a hunk whose context occurs more
#                 than once in the file can land on the wrong one of them and
#                 the build says nothing about that either.  Both fail here.
#                 An OFFSET does not: its context matched exactly, at another
#                 line, which is what an engine that gained a line above our
#                 hunk looks like.  It is counted and printed, because a hunk
#                 that has drifted far is worth reading, but it is the ordinary
#                 case and failing on it would be daily wallpaper.  A hunk that
#                 stops applying altogether is already loud: the object is
#                 dropped and the link fails on its symbols.
#
# Output is one line per (patch, revision) plus a per-patch tally.  Without
# --gate the exit status is 0 whatever the tally says: it measures, it does not
# gate.
set -eu

# The engine's git history is the decompilation's. In this repo engine/ is the
# port with the decompilation linked in (tools/engine_overlay.py), so its git
# answers are platrevamp's; ask the checkout engine/src really lives in instead.
egit() {
    _eg=$engine
    if [ -L "$engine/src" ]; then _eg=$(cd "$engine/src" && pwd -P)/..; fi
    git -C "$_eg" "$@"
}

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
. "$root/tools/engine_pipeline.sh"
engine=${ENGINE:-$(cd "$(dirname "$0")/../.." && pwd)/engine}
patches=$root/mods/platrevamp/patches
limit=40
head_only=0
gate=0

while [ $# -gt 0 ]; do
    case $1 in
    --engine) engine=$2; shift 2 ;;
    --limit) limit=$2; shift 2 ;;
    --head) head_only=1; shift ;;
    --gate) gate=1; head_only=1; shift ;;
    *) echo "patch_survival: unknown argument $1" >&2; exit 2 ;;
    esac
done

if ! egit rev-parse HEAD >/dev/null 2>&1; then
    echo "patch_survival: SKIP (no engine git checkout at $engine)"
    exit 0
fi

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT INT TERM

# The revision the compile actually consumes for one file.  The build patches
# the engine CHECKOUT and not a commit, so where the engine's own work has left
# a target dirty, the committed blob is a file this build never sees and every
# verdict about it is about the wrong bytes.  `:worktree` is the pseudo-revision
# that says so, and it is what the gate reads.
head_rev() {
    if [ -n "$(egit status --porcelain -- "$1" 2>/dev/null)" ]; then
        echo ":worktree"
    else
        egit rev-parse HEAD
    fi
}

# The name to print for a revision, pseudo or real.
rev_label() {
    if [ "$1" = ":worktree" ]; then
        echo "worktree"
    else
        egit rev-parse --short "$1"
    fi
}

# One patch file at one revision.  Prints the verdict word.
#
# The two steps the compile takes before ours -- strip_asm.py and the engine's
# own pc/patches diff -- are engine_pipeline_prepare; replaying without them
# reported 0 clean at the pinned commit, where the build demonstrably works.
verdict() {
    _patch=$1 _file=$2 _rev=$3
    rm -rf "$tmp/w"
    mkdir -p "$tmp/w/$(dirname "$_file")"
    if [ "$_rev" = ":worktree" ]; then
        if ! cp "$engine/$_file" "$tmp/w/$_file" 2>/dev/null; then
            echo "absent"
            return
        fi
    elif ! egit show "$_rev:$_file" >"$tmp/w/$_file" 2>/dev/null; then
        echo "absent"
        return
    fi
    if ! engine_pipeline_prepare "$engine" "$_file" "$tmp/w"; then
        echo "base-gone"
        return
    fi
    # -F0: context must match exactly.  Offsets are still allowed and are
    # reported by patch itself, so they are picked out of the log, which means
    # NOT --silent: it keeps the log empty, and an empty log reads as "clean"
    # however far the hunk moved.  --batch so a question can never be answered
    # out of the patch file on stdin.
    if (cd "$tmp/w" && patch -p1 --dry-run --batch -F0 <"$_patch" >"$tmp/log" 2>&1); then
        if grep -q "with fuzz" "$tmp/log"; then
            echo "fuzz"
        elif grep -q "offset" "$tmp/log"; then
            echo "offset"
        else
            echo "clean"
        fi
        return
    fi
    # Exact context failed.  Does the engine's default fuzz let it land anyway?
    # That is the dangerous answer: it applies, somewhere, and says nothing.
    if (cd "$tmp/w" && patch -p1 --dry-run --batch --silent <"$_patch" >/dev/null 2>&1); then
        echo "fuzz-only"
    else
        echo "fail"
    fi
}

echo "engine: $engine at $(egit rev-parse --short HEAD)"
overall_fuzz=0
overall_bad=0
overall_offset=0
overall_ambiguous=0

for p in $(find "$patches" -name '*.patch' | sort); do
    rel=${p#"$patches"/}
    file=${rel%.patch}
    # A file of the port itself (engine/pc/...) is tracked in this repo beside
    # the patch that targets it, so its only revision that matters is the one
    # on disk; the decompilation's history never had it.
    port_own=0
    eroot=$(cd "$engine" && pwd -P)
    if [ -f "$engine/$file" ]; then
        case $(realpath "$engine/$file") in "$eroot"/*) port_own=1 ;; esac
    fi
    # A patch whose base is NOT IN THE ENGINE'S HISTORY AT ALL. That is a
    # meson wrap under subprojects/ -- the engine's own Makefile says those
    # "are meson wraps that a re-download would reset", so they are never
    # committed and `git show <rev>:<file>` misses at every revision. Reporting
    # that as "absent" and failing the gate says the patch rotted, which is a
    # different and false thing: there is no history to rot against. The
    # compile still applies it, and a hunk that stops landing there still fails
    # loudly into the skip count. Counted separately and not gated.
    if [ "$port_own" = 0 ] && [ -z "$(egit log --all --format=%H -n 1 -- "$file" 2>/dev/null)" ]; then
        if [ -f "$engine/$file" ]; then
            printf '%s: unversioned (a meson wrap) -- the compile applies it, this cannot check it\n' "$file"
        else
            printf '  %-40s %s\n' "$file" "NOT IN THE ENGINE TREE"
            overall_bad=$((overall_bad + 1))
        fi
        continue
    fi
    if [ "$port_own" = 1 ]; then
        revs=":worktree"
    elif [ "$head_only" = 1 ]; then
        revs=$(head_rev "$file")
    else
        revs=$(egit log --format=%H -n "$limit" -- "$file")
        # Both, in history mode: the working tree is what the compile reads, and
        # HEAD is where the sweep over the file's own history starts.  The awk
        # below drops the duplicate when the target is not dirty.
        revs="$(head_rev "$file")
$(egit rev-parse HEAD)
$revs"
    fi
    if [ "$port_own" = 0 ] && [ "$(head_rev "$file")" = ":worktree" ]; then
        printf '%s: read from the WORKING TREE, uncommitted in the engine, and the working tree is what the compile patches\n' "$file"
    fi
    n=0 clean=0 offset=0 fuzz=0 fail=0 absent=0 basegone=0
    for r in $(echo "$revs" | awk '!seen[$0]++'); do
        v=$(verdict "$p" "$file" "$r")
        n=$((n + 1))
        case $v in
        clean) clean=$((clean + 1)) ;;
        offset) offset=$((offset + 1)) ;;
        fuzz | fuzz-only) fuzz=$((fuzz + 1)); overall_fuzz=$((overall_fuzz + 1)) ;;
        fail) fail=$((fail + 1)) ;;
        absent) absent=$((absent + 1)) ;;
        base-gone) basegone=$((basegone + 1)) ;;
        esac
        if [ "$v" = offset ] && [ "$head_only" = 1 ]; then
            overall_offset=$((overall_offset + 1))
        elif [ "$v" != clean ] && [ "$head_only" = 1 ]; then
            overall_bad=$((overall_bad + 1))
        fi
        if [ "$v" != clean ]; then
            printf '  %-40s %s  %s\n' "$file" "$(rev_label "$r")" "$v"
        fi
        # The question `patch` never answers: how many places in this file could
        # that hunk have landed on?  One is the only safe answer, and the source
        # to ask it about is the one verdict() just prepared.
        if [ "$head_only" = 1 ] && [ "$v" != absent ] && [ "$v" != base-gone ]; then
            if ! python3 "$root/tools/patch_sites.py" "$p" "$tmp/w/$file"; then
                overall_ambiguous=$((overall_ambiguous + 1))
                printf '  %-40s %s  %s\n' "$file" "$(rev_label "$r")" "ambiguous context"
            fi
        fi
    done
    printf '%s: %d revisions -- %d clean, %d offset, %d fuzz, %d fail, %d absent, %d base-gone\n' \
        "$file" "$n" "$clean" "$offset" "$fuzz" "$fail" "$absent" "$basegone"
done

if [ "$overall_fuzz" -gt 0 ]; then
    echo "note: a hunk that lands only with fuzz has matched partial context -- read it before trusting it"
fi
if [ "$overall_offset" -gt 0 ]; then
    echo "note: $overall_offset patch(es) landed at an offset: exact context, another line."
    echo "  That is an engine that has gained or lost lines above the hunk, and it is fine."
fi

if [ "$gate" = 1 ]; then
    if [ "$overall_ambiguous" -gt 0 ]; then
        echo "patchcheck: FAIL. $overall_ambiguous patch(es) have a hunk whose context names"
        echo "  more than one site in the file. \`patch\` finds a hunk by its context, so a"
        echo "  shift can land that hunk on the wrong site and nothing anywhere says so."
        echo "  Carry the context out to something that occurs once. The function"
        echo "  signature is usually the nearest. Keep the two sides of it the same"
        echo "  length, or the hunk needs fuzz 1 and fails here for the other reason."
        exit 1
    fi
    if [ "$overall_bad" -gt 0 ]; then
        echo "patchcheck: FAIL -- $overall_bad patch(es) no longer land on exact context."
        echo "  Re-cut the diff against what the compile consumes (strip_asm.py, then"
        echo "  the engine's own pc/patches diff, then ours) before trusting the build."
        exit 1
    fi
    echo "patchcheck: ok (every hunk on exact context, and every hunk's context names one site)"
fi
