#!/usr/bin/env python3
"""Run every module through the byte check and report where the tree stands.

A module is either built from its own source or it is not; the share of it
emitted as instructions rather than bytes says how much of it is understood.
Both numbers come out of here.
"""

import argparse
import json
import multiprocessing
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
RESULT = re.compile(r"matches \((\d+)/(\d+) bytes as code")


def check(job):
    module, base, work = job
    layout = os.path.join(base, "layouts", module["name"] + ".layout")
    if not os.path.isfile(layout):
        return module["name"], None, 0, module["size"]

    done = subprocess.run(
        [sys.executable, os.path.join(HERE, "verify_module.py"),
         os.path.join(base, "modules", module["name"] + ".bin"),
         "--load", "0x%X" % module["load"], "--layout", layout,
         "--work", os.path.join(work, module["name"])],
        capture_output=True, text=True)

    found = RESULT.search(done.stdout)
    if found:
        return module["name"], True, int(found.group(1)), int(found.group(2))
    return module["name"], False, 0, module["size"], done.stdout.strip().splitlines()[-1:]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--base", default="build/black.us/base")
    ap.add_argument("--work", default="build/black.us/modules")
    ap.add_argument("--jobs", type=int, default=os.cpu_count())
    ap.add_argument("modules", nargs="*", help="default: all of them")
    args = ap.parse_args()

    known = json.load(open(os.path.join(args.base, "modules.json")))
    if args.modules:
        known = [m for m in known if m["name"] in args.modules]

    pool = multiprocessing.Pool(args.jobs)
    results = pool.map(check, [(m, args.base, args.work) for m in known])

    matched = [r for r in results if r[1] is True]
    failed = [r for r in results if r[1] is False]
    skipped = [r for r in results if r[1] is None]

    for name, ok, *_rest in sorted(failed):
        print("FAILED %s" % name)

    code = sum(r[2] for r in matched)
    total = sum(r[3] for r in results)
    print("%d/%d modules built from source, %d skipped (no layout)"
          % (len(matched), len(known), len(skipped)))
    print("0x%X of 0x%X bytes are instructions (%.1f%%)" % (code, total, 100.0 * code / total))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
