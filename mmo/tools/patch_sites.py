#!/usr/bin/env python3
"""How many places in a source file could one of our hunks have landed on?

`patch` finds a hunk by its context, not by the line number in the `@@` header:
the number is only where it starts looking.  So a hunk whose context also occurs
somewhere else is a hunk that a shift of the file can move to that other place,
applying cleanly, with nothing printed by anything.  That is not theoretical --
the TRAVEL hook in scrcmd.c had three lines of context (`return FALSE;`, `}`, a
blank) that occurred at five sites in the same file, one of them thirty lines
away and declaring the identical local, so the wrong one would have compiled.

This is the question patch_survival.sh cannot ask, because `patch` answers "did
it apply" and never "how many places could it have applied".  Given a patch and
the source it is applied to, this counts the sites.

    patch_sites.py PATCH SOURCE

Exit 1, and one line per offender, when a hunk's context names more than one
site.  Hunks that are BYTE-IDENTICAL to each other are counted together and are
allowed to name as many sites as there are of them: whichever way `patch` deals
them out, every site ends up with the same replacement and the file is the same
either way.  That is what bg_window.c's four call-site hunks are: two pairs of
identical edits to two functions with identical bodies.

A hunk whose context matches NOWHERE is reported and not failed: it is a hunk
that lands on the result of an earlier one in the same patch, which is legal,
and whether it applies at all is already patch's own -F0 answer next door.
"""

import sys


def hunks(path):
    out, cur = [], None
    for line in open(path, encoding="utf-8", errors="replace").read().splitlines():
        if line.startswith("@@"):
            cur = {"old": [], "new": []}
            out.append(cur)
        elif cur is None or line.startswith("\\"):
            continue
        elif line[:1] == " ":
            cur["old"].append(line[1:])
            cur["new"].append(line[1:])
        elif line[:1] == "-":
            cur["old"].append(line[1:])
        elif line[:1] == "+":
            cur["new"].append(line[1:])
        elif line == "":
            # A context line whose single leading space an editor has eaten.
            cur["old"].append("")
            cur["new"].append("")
    return out


def main(argv):
    if len(argv) != 3:
        print("usage: patch_sites.py PATCH SOURCE", file=sys.stderr)
        return 2
    patch, source = argv[1], argv[2]
    lines = open(source, encoding="utf-8", errors="replace").read().splitlines()

    groups = {}
    for i, h in enumerate(hunks(patch), 1):
        groups.setdefault(("\n".join(h["old"]), "\n".join(h["new"])), []).append((i, h))

    bad = 0
    for (old_text, _), members in groups.items():
        old = members[0][1]["old"]
        n = len(old)
        if n == 0:
            continue
        sites = [k + 1 for k in range(len(lines) - n + 1) if lines[k:k + n] == old]
        which = ",".join(str(i) for i, _ in members)
        if not sites:
            print("    hunk %s: context matches nowhere, so it lands on an earlier hunk's result"
                  % which)
        elif len(sites) > len(members):
            bad += 1
            print("    hunk %s: %d lines of context, and %d sites in the file: %s"
                  % (which, n, len(sites), " ".join(str(s) for s in sites[:8])))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
