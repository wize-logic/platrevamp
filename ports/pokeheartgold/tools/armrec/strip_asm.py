#!/usr/bin/env python3
"""
Strip CodeWarrior `asm` function definitions from a C source file.

28 files under arm9/ mix ordinary C with inline-ARM `asm`
functions. GCC cannot parse the `asm` bodies, so the whole translation unit
fails and *every* function in it goes missing -- including large, fiddly pure-C
ones like MTX_Inverse43 that have nothing wrong with them.

Stripping the `asm` definitions lets the C in those files compile normally and
narrows the hand-porting job to the assembly functions themselves, which
pc/src/ supplies. That avoids transcribing working C by hand, and keeps the
originals as the single source of truth for it.

Why the parse is safe: `asm` bodies contain braces -- register lists like
`{r4-r6, lr}` appear 29-47 times per file -- so brace matching would be wrong.
But every one of the 88 definitions starts at column 0 with `asm` or
`static asm`, and mwcc formatting always closes a function with `}` at column
0. That pair is unambiguous. Anything unexpected fails the compile loudly
rather than silently dropping code.

Usage:
    strip_asm.py INPUT.c OUTPUT.c
    strip_asm.py --list INPUT.c      # names of the asm functions removed
"""

import argparse
import re
import sys

ASM_START = re.compile(r"^(?:static\s+)?asm\s+[A-Za-z_][\w \t\*]*\(")
NAME = re.compile(r"^(?:static\s+)?asm\s+[\w \t\*]*?([A-Za-z_]\w*)\s*\(")
CLOSE = re.compile(r"^\}\s*$")

# A bare `asm` on its own line opens a statement-level block inside a C
# function, e.g. in OSi_DisplayExContext (OS_exception.c). We deliberately
# refuse these -- see the note in strip() below.
INLINE_ASM = re.compile(r"^\s*asm\s*$")


def strip(lines, path="<input>"):
    """Return (kept_lines, removed_function_names)."""
    out = []
    removed = []
    i = 0
    n = len(lines)
    while i < n:
        line = lines[i]

        # Refuse statement-level asm blocks rather than removing them.
        #
        # Dropping a whole `asm` *function* is safe: the symbol goes undefined
        # and the link fails loudly until pc/src/ supplies it. Dropping an
        # `asm` block from inside a C function is not -- the function still
        # compiles and still links, it just quietly does something different.
        # That is exactly the class of bug this port cannot afford, so these
        # files stay in the hand-porting pile.
        if INLINE_ASM.match(line):
            raise SystemExit(
                "%s:%d: statement-level 'asm { ... }' block inside a C "
                "function.\n"
                "  Stripping it would silently change that function's "
                "behaviour, so this file\n"
                "  has to be ported by hand into pc/src/ instead." % (path, i + 1))

        if not ASM_START.match(line):
            out.append(line)
            i += 1
            continue

        m = NAME.match(line)
        removed.append(m.group(1) if m else "<unnamed>")

        # Scan to the closing brace at column 0. Braces inside the body are
        # register lists, so they are deliberately not counted.
        j = i + 1
        while j < n and not CLOSE.match(lines[j]):
            j += 1
        if j >= n:
            raise SystemExit(
                "%s:%d: unterminated asm function %s "
                "(no closing '}' at column 0)" % (path, i + 1, removed[-1]))

        # Keep a marker so the gap is visible when reading the output.
        out.append("/* armrec: asm function %s stripped; "
                   "see pc/src/ for the host implementation */\n" % removed[-1])
        i = j + 1
    return out, removed


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("input")
    ap.add_argument("output", nargs="?")
    ap.add_argument("--list", action="store_true",
                    help="print the names of stripped functions and exit")
    args = ap.parse_args()

    with open(args.input, "r", errors="replace") as fh:
        lines = fh.readlines()

    kept, removed = strip(lines, args.input)

    if args.list:
        for name in removed:
            print(name)
        return 0

    if not args.output:
        ap.error("an output path is required unless --list is given")
    with open(args.output, "w") as fh:
        fh.writelines(kept)
    return 0


if __name__ == "__main__":
    sys.exit(main())
