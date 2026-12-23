#!/bin/sh
# revision.sh -- the number a release is known by.
#
# One number names the download, is written into revision.txt, is the Android
# versionCode and is what the update channel publishes, so there is one place
# that works it out. It has to grow with every release: Android refuses to
# install a lower versionCode over a higher one, and an installed app compares
# its own number with the channel's to know whether it is behind.
#
# The commit count grows with the work, but only while the history does. It was
# rewritten in December 2026, and a count that had passed 1181 began again from
# under a hundred. REVISION_BASE is what keeps the series climbing across that:
# it is above every revision published before it. If the history is ever
# rewritten again, raise it past the last published revision.
set -eu

REVISION_BASE=10000

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
count=$(git -C "$root" rev-list --count HEAD)
case "$count" in
    ''|*[!0-9]*) echo "revision: cannot count this tree's commits" >&2; exit 1 ;;
esac
echo $((REVISION_BASE + count))
