#!/bin/sh
# Sourced, not run: the one place that knows what the engine's compile rule
# hands our patches.
#
# A mod patch under mods/platrevamp/patches/<path>.patch is not applied to the
# engine source as it sits in the checkout. The compile feeds that source
# through tools/armrec/strip_asm.py first, then through the engine's OWN
# pc/patches/<path>.patch where one exists, and only then through ours. Anything
# that wants to know what our patch sees -- replaying it over history, hashing
# what it applies to -- has to reproduce those two steps or every answer is
# wrong. Measured the hard way in 6.7.1: skipping them reported zero clean
# applications at a commit where the build demonstrably worked.
#
# Kept in one file because two copies of this pipeline drifting apart would be
# invisible: both callers would still print confident, differently wrong
# numbers.

# engine_pipeline_prepare ENGINE RELPATH WORKDIR
#
# WORKDIR/RELPATH must already hold the engine source for the revision of
# interest (a `git show` or a copy). Rewrites it in place into what our patch is
# handed. Exit 0 on success, 1 if the engine's own base patch no longer applies
# to it -- which is a real answer, not an error: it means the file moved out
# from under the engine's own diff, and ours cannot be judged against it.
engine_pipeline_prepare() {
    _ep_engine=$1
    _ep_file=$2
    _ep_work=$3

    if [ -f "$_ep_engine/tools/armrec/strip_asm.py" ]; then
        if python3 "$_ep_engine/tools/armrec/strip_asm.py" \
            "$_ep_work/$_ep_file" "$_ep_work/$_ep_file.ep-stripped" 2>/dev/null; then
            mv "$_ep_work/$_ep_file.ep-stripped" "$_ep_work/$_ep_file"
        fi
        rm -f "$_ep_work/$_ep_file.ep-stripped"
    fi

    _ep_base=$_ep_engine/pc/patches/$_ep_file.patch
    if [ -f "$_ep_base" ]; then
        (cd "$_ep_work" && patch -p1 --silent --forward <"$_ep_base" >/dev/null 2>&1) || return 1
    fi
    return 0
}
