#!/bin/sh
# sync.sh -- move a port onto a newer upstream decompilation.
#
#   ports/sync.sh <name> [rev]           report what moving to rev would touch
#   ports/sync.sh <name> [rev] --apply   do it
#
# rev defaults to the upstream's default branch, fetched first. A port is this
# project's own files over decomp/<name> (ports/README.md), so a sync has three
# kinds of file to care about, and only one of them needs a person:
#
#   * upstream files we do not carry: they arrive with the submodule bump and
#     the overlay links or copies them in. Nothing to do.
#   * files only we have: untouched, unless upstream ADDS the same path, which
#     is reported as a collision and has to be decided by hand.
#   * upstream files we carry an edited copy of: if upstream changed them
#     between UPSTREAM and rev, --apply 3-way merges (base = UPSTREAM's blob,
#     ours = the port's copy, theirs = rev's blob). A clean merge is written;
#     a conflicted one is written with markers and named, and the run exits 1.
#
# --apply also checks the submodule out at rev, rewrites UPSTREAM from git,
# and reruns the overlay. It never commits; build and compare the ROM first.
set -eu

here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
repo=$(CDPATH= cd -- "$here/.." && pwd)
name=${1:?usage: ports/sync.sh <name> [rev] [--apply]}
shift
rev=
apply=0
for a in "$@"; do
    case $a in
    --apply) apply=1 ;;
    *) rev=$a ;;
    esac
done

port=$here/$name
up=$repo/decomp/$name
[ -f "$port/UPSTREAM" ] || { echo "sync: no $port/UPSTREAM" >&2; exit 2; }
base=$(cat "$port/UPSTREAM")

git -C "$up" fetch -q origin
if [ -z "$rev" ]; then
    rev=$(git -C "$up" symbolic-ref -q --short refs/remotes/origin/HEAD || echo origin/HEAD)
fi
target=$(git -C "$up" rev-parse "$rev^{commit}")
n=$(git -C "$up" rev-list --count "$base..$target")
echo "$name: $(git -C "$up" rev-parse --short "$base") -> $(git -C "$up" rev-parse --short "$target") ($rev), $n upstream commit(s)"
[ "$n" -gt 0 ] || exit 0

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT INT TERM
git -C "$up" diff --name-only "$base" "$target" > "$tmp/changed"
(cd "$repo" && git ls-files -co --exclude-standard "ports/$name") |
    sed "s|^ports/$name/||" |
    grep -v -x -e .gitignore -e UPSTREAM -e .overlay-descend > "$tmp/ours" || :

merge=0 collide=0 conflict=0
while read -r f; do
    grep -q -x -F "$f" "$tmp/changed" || continue
    if git -C "$up" cat-file -e "$base:$f" 2>/dev/null; then
        merge=$((merge + 1))
        if ! git -C "$up" cat-file -e "$target:$f" 2>/dev/null; then
            echo "  GONE      $f  (upstream deleted a file we edit; decide by hand)"
            conflict=$((conflict + 1))
            continue
        fi
        if [ "$apply" = 0 ]; then
            echo "  MERGE     $f"
            continue
        fi
        git -C "$up" show "$base:$f" > "$tmp/base"
        git -C "$up" show "$target:$f" > "$tmp/theirs"
        if git merge-file -L port -L "$(git -C "$up" rev-parse --short "$base")" \
               -L "$(git -C "$up" rev-parse --short "$target")" \
               "$port/$f" "$tmp/base" "$tmp/theirs"; then
            echo "  merged    $f"
        else
            echo "  CONFLICT  $f  (markers written; resolve by hand)"
            conflict=$((conflict + 1))
        fi
    else
        echo "  COLLIDES  $f  (upstream added a path we add; decide by hand)"
        collide=$((collide + 1))
    fi
done < "$tmp/ours"
echo "  $merge edited file(s) upstream also changed, $collide collision(s)"

if [ "$apply" = 1 ]; then
    git -C "$up" checkout -q --detach "$target"
    git -C "$up" rev-parse HEAD > "$port/UPSTREAM"
    python3 "$repo/mmo/tools/engine_overlay.py" "$up" "$port"
    echo "  decomp/$name at $(git -C "$up" rev-parse --short HEAD); build and compare before committing,"
    echo "  then keep the pin fetchable on our own remote (ports/README.md):"
    echo "    git -C decomp/$name push \"\$(git remote get-url origin)\" HEAD:refs/pins/$name/\$(git -C decomp/$name rev-parse HEAD)"
fi
[ $((conflict + collide)) -eq 0 ]
