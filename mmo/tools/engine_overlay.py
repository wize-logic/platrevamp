#!/usr/bin/env python3
"""engine_overlay.py -- fill engine/ with the pokeplatinum decompilation.

    engine_overlay.py <decomp-checkout> <engine-dir> [--check]

The same overlay fills ports/pokeheartgold and ports/pokeblack from their own
decompilations (ports/README.md); engine/ is the case the prose below describes.

engine/ tracks only the port: pc/, 3ds/ and the tools it adds or edits. The
port's makefiles and scripts find the decompilation as their own parent folder
($(ROOT)/src, $(ROOT)/include ...), so this puts every entry of an unmodified
pret checkout that the port does not provide itself into engine/:

  * a folder the port does not have is LINKED (src/, include/, res/ ...);
  * where both have a folder (engine/ itself, tools/, tools/jsoncnv/) it
    descends, and the decompilation's FILES there are COPIED, not linked --
    Python resolves a linked script to its real folder before importing its
    neighbours, so a linked tools/jsoncnv/jsoncnv.py would import pret's
    convert.py instead of the port's;
  * a file or folder the port provides always wins.

A destination may list folders in .overlay-descend (one relative path a line)
that must be real folders of copies, all the way down, rather than links: a
sub-make that runs `make -C lib/dsprot` resolves its `include ../../common.mk`
from the folder's physical path, so a linked folder would read the
decompilation's makefiles instead of the port's (ports/README.md).

Copies are listed in engine/.overlay-copies so they can be refreshed when the
decompilation changes them and removed when it drops them; nothing the port
tracks is ever touched. build/ is never linked: engine/build is the engine's
own build tree (its ROM build is configured from engine/, see mmo/Makefile's
`enginerom`).

Idempotent and cheap, so mmo/Makefile runs it on every make. --check changes
nothing and exits 1 if anything would change.
"""
import filecmp
import os
import shutil
import sys

# Never brought in from the decompilation's top level: its git and CI, the
# documents written for its own contributors, the old fork's leftovers, the
# two folders the port owns outright, and the build tree.
SKIP_TOP = {".git", ".github", ".gitignore", ".gitmodules", "README.md",
            "CONTRIBUTING.md", "INSTALL.md", "docs", "3900-3901", "pc", "3ds", "build",
            ".cache"}
LEDGER = ".overlay-copies"
DESCEND = ".overlay-descend"


def overlay(src, dst, top, copies, kept, changes, check, descend=frozenset(), rel="", deep=False):
    try:
        names = sorted(os.listdir(src))
    except OSError:
        return
    for name in names:
        if (top and name in SKIP_TOP) or name == "__pycache__":
            continue
        s, d = os.path.join(src, name), os.path.join(dst, name)
        r = rel + name
        if os.path.isdir(s) and not os.path.islink(s):
            if deep or r in descend:
                if os.path.islink(d) or not os.path.isdir(d):
                    changes.append("descend " + d)
                    if not check:
                        if os.path.islink(d):
                            os.unlink(d)
                        os.makedirs(d, exist_ok=True)
                if os.path.isdir(d) and not os.path.islink(d):
                    overlay(s, d, False, copies, kept, changes, check, descend, r + "/", True)
                continue
            if os.path.islink(d):
                if os.readlink(d) != s:
                    changes.append("relink " + d)
                    if not check:
                        os.unlink(d)
                        os.symlink(s, d)
            elif os.path.isdir(d):
                overlay(s, d, False, copies, kept, changes, check, descend, r + "/")
            elif not os.path.exists(d):
                changes.append("link " + d)
                if not check:
                    os.symlink(s, d)
            continue
        # A file (or a link) in a folder both sides have: copy it, unless it is
        # the port's own.
        ours_link = os.path.islink(d) and os.readlink(d).startswith(src + "/")
        if os.path.lexists(d) and d not in copies and not ours_link:
            continue
        kept.add(d)
        if os.path.lexists(d) and not os.path.islink(d) and filecmp.cmp(s, d, shallow=False):
            continue
        changes.append("copy " + d)
        if not check:
            if os.path.lexists(d):
                os.unlink(d)
            shutil.copy2(s, d, follow_symlinks=True)


def main():
    args = [a for a in sys.argv[1:] if a != "--check"]
    check = "--check" in sys.argv[1:]
    if len(args) != 2:
        sys.exit("usage: engine_overlay.py <decomp-checkout> <engine-dir> [--check]")
    src, dst = (os.path.realpath(a) for a in args)
    if not os.path.isdir(os.path.join(src, "src")) or not os.path.isdir(dst):
        sys.exit("engine_overlay: %s is not a decompilation or %s is not a folder" % (src, dst))
    ledger = os.path.join(dst, LEDGER)
    try:
        copies = {os.path.join(dst, l) for l in open(ledger).read().split("\n") if l}
    except OSError:
        copies = set()
    try:
        descend = frozenset(l.strip().strip("/") for l in open(os.path.join(dst, DESCEND))
                            if l.strip() and not l.startswith("#"))
    except OSError:
        descend = frozenset()
    kept, changes = set(), []
    overlay(src, dst, True, copies, kept, changes, check, descend)
    # Copies whose original has gone from the decompilation.
    for d in sorted(copies - kept):
        if os.path.lexists(d):
            changes.append("drop " + d)
            if not check:
                os.unlink(d)
    # Links whose target has gone.
    for root, dirs, files in os.walk(dst):
        dirs[:] = [x for x in dirs if not os.path.islink(os.path.join(root, x))
                   and x not in ("build", ".git")]
        for n in os.listdir(root):
            p = os.path.join(root, n)
            if os.path.islink(p) and os.readlink(p).startswith(src + "/") and not os.path.exists(p):
                changes.append("drop " + p)
                if not check:
                    os.unlink(p)
    if check:
        for c in changes:
            print(c)
        sys.exit(1 if changes else 0)
    rel = sorted(os.path.relpath(p, dst) for p in kept)
    old = sorted(os.path.relpath(p, dst) for p in copies)
    if rel != old:
        with open(ledger, "w") as f:
            f.write("\n".join(rel) + "\n")
    if changes:
        print("engine_overlay: %d change(s) from %s" % (len(changes), src))


if __name__ == "__main__":
    main()
