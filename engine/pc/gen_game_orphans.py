#!/usr/bin/env python3
"""Game C sources under src/ that the decompilation's own build does not compile.

The port finds its game sources with `find src -name '*.c'`, while the ROM build
compiles exactly what src/meson.build lists. The two agree until upstream retires
a file and leaves the .c behind: pret at c248fb3f still carries
src/unk_02095CD4.c, whose code moved to applications/trade_room/comm.c and whose
header was deleted, so it no longer compiles and nothing calls it. The ROM build
never sees it; the port's `find` does.

src/meson.build is the oracle, the same way gen_arm7_excludes.py reads the SDK's
meson files: a source the ROM does not build is not game code. Prints the
absolute paths to leave out, one per line; prints nothing when the meson file is
missing, so a checkout without one keeps the old behaviour.

    gen_game_orphans.py SRC_DIR
"""

import os
import re
import sys


def main() -> int:
    src = sys.argv[1]
    try:
        with open(os.path.join(src, "meson.build"), encoding="utf-8") as fh:
            listed = set(re.findall(r"'([^']+\.c)'", fh.read()))
    except OSError:
        return 0
    for root, _dirs, files in os.walk(src, followlinks=True):
        for name in files:
            if not name.endswith(".c"):
                continue
            path = os.path.join(root, name)
            if os.path.relpath(path, src) not in listed:
                print(path)
    return 0


if __name__ == "__main__":
    sys.exit(main())
