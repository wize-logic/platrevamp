#!/usr/bin/env python3
"""
Reconcile `static` in a decompiled C file with the header that contradicts it.

Two files in this tree declare a function `static` in the `.c` while their own
header declares it without a storage class:

    include/bag.h:35        void SortPocket(ItemSlot *, u32);
    arm9/src/bag.c:18       static void SortPocket(ItemSlot *, u32);

C makes that a constraint violation (C11 6.2.2p7 -- internal linkage may follow
external only the other way round), and GCC rejects it outright with no flag to
demote it. mwcc accepts it, so the decomp never noticed. The effect on the port
is out of all proportion to the cause: the whole translation unit is lost, and
`bg_window.c` alone holds most of the window and tilemap code.

Both functions are used only inside their own `.c`, so the header declarations
are vestigial -- but this deliberately does not touch the decomp sources.
Removing a declaration changes what linkage mwcc gives the symbol, and the
ROM-match that guards this repo cannot be run here (no mwccarm, no wine). A
change that *looks* safe and cannot be checked is not one to make on the way
past.

So the fix is host-side and matches what the header already says: drop `static`
from the declarations GCC objected to. The names come from GCC's own
diagnostics rather than a list kept here, so a file that develops the same
problem later is handled without anyone remembering to add it -- and a file
that fails for any *other* reason still fails, loudly, as a skipped object.

Usage:
    unstatic.py --cc "gcc -m32 ..." INPUT.c OUTPUT.c

Exits non-zero, having written nothing, when the input does not have this
problem or when removing `static` does not fix it. The caller keeps its
original source in that case.
"""

import argparse
import os
import re
import subprocess
import sys
import tempfile

# GCC quotes identifiers with U+2018/U+2019 in a UTF-8 locale and with plain
# apostrophes under LC_ALL=C. The probe forces the latter, but accept both --
# a wrong locale should not turn this into a silent no-op.
DIAG = re.compile(
    r"error: static declaration of [‘'\"]([A-Za-z_]\w*)[’'\"] "
    r"follows non-static declaration")


def conflicting_names(cc, path):
    """The identifiers GCC reports as static-after-non-static in `path`."""
    env = dict(os.environ, LC_ALL="C")
    r = subprocess.run(cc + ["-fsyntax-only", path],
                       capture_output=True, text=True, env=env)
    return sorted(set(DIAG.findall(r.stderr)))


def declares(line, name):
    """
    True when `line` is a file-scope `static` declaration of `name` itself.

    The name has to be the declarator -- the identifier immediately before the
    first `(` -- so a one-line function that merely *calls* `name` is left
    alone.
    """
    if not line.startswith("static"):
        return False
    head, sep, _ = line.partition("(")
    if not sep:
        return False
    ident = re.search(r"([A-Za-z_]\w*)\s*$", head)
    return bool(ident) and ident.group(1) == name


def unstatic(lines, names):
    """Drop the leading `static` from every declaration of every name."""
    out, hits = [], 0
    for line in lines:
        if any(declares(line, n) for n in names):
            out.append(re.sub(r"^static\s+", "", line, count=1))
            hits += 1
        else:
            out.append(line)
    return out, hits


def main():
    ap = argparse.ArgumentParser(
        description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--cc", required=True,
                    help="the compiler command line, as one string")
    ap.add_argument("input")
    ap.add_argument("output")
    args = ap.parse_args()

    cc = args.cc.split()
    names = conflicting_names(cc, args.input)
    if not names:
        print("%s: no static/non-static conflict" % args.input, file=sys.stderr)
        return 1

    with open(args.input, "r", errors="replace") as fh:
        lines = fh.readlines()
    fixed, hits = unstatic(lines, names)
    if not hits:
        print("%s: GCC objects to %s, but no file-scope `static` declaration "
              "of it was found to change" % (args.input, ", ".join(names)),
              file=sys.stderr)
        return 1

    # Only hand back a source that actually compiles. Removing `static` is a
    # linkage change, and if the file is broken in some further way the caller
    # should see the original error rather than one from a rewritten file.
    with tempfile.NamedTemporaryFile("w", suffix=".c", delete=False,
                                     dir=os.path.dirname(args.output) or ".") as fh:
        fh.writelines(fixed)
        probe = fh.name
    try:
        env = dict(os.environ, LC_ALL="C")
        r = subprocess.run(cc + ["-fsyntax-only", probe],
                           capture_output=True, text=True, env=env)
        if r.returncode != 0:
            print("%s: still does not compile after unstatic'ing %s"
                  % (args.input, ", ".join(names)), file=sys.stderr)
            return 1
    finally:
        os.unlink(probe)

    with open(args.output, "w") as fh:
        fh.writelines(fixed)
    print("%s: dropped `static` from %s to match the header"
          % (args.input, ", ".join(names)), file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
