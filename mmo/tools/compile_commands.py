#!/usr/bin/env python3
"""compile_commands.py -- write mmo/compile_commands.json for clangd.

    compile_commands.py <mmo-root>

Without it an editor's clangd guesses the flags, cannot find the engine's
headers, and reports every mod source as broken. The entries are read out of
the build's own dry runs rather than reconstructed, so they cannot drift from
what actually compiles:

  * `make -n -B test lib`  -- the client, its tests, the viewer and launcher
                              (-B so an up-to-date tree still prints them);
  * `make -n fused`        -- the engine and the mods, through the port's
                              makefile (it prints every compile line as is).

A command that compiles several sources at once (the viewer, the launcher) is
split into one entry per source. Where both runs compile the same file the
client's line wins. ccache is dropped from the front of a line.
"""
import json
import os
import shlex
import subprocess
import sys
from pathlib import Path

COMPILERS = {"cc", "gcc", "clang", "c99"}


def is_compiler(tok: str) -> bool:
    b = os.path.basename(tok)
    return b in COMPILERS or b.endswith("-gcc") or b.endswith("-clang")


def dry_run(root: str, args: list) -> str:
    r = subprocess.run(["make", "-C", root, "-n"] + args, capture_output=True, text=True,
                       stdin=subprocess.DEVNULL)
    return r.stdout


def entries(text: str, root: str) -> dict:
    out = {}
    for line in text.splitlines():
        cwd = root
        for seg in line.replace("&&", ";").split(";"):
            seg = seg.strip()
            if seg.startswith("cd "):
                try:
                    cwd = os.path.normpath(os.path.join(cwd, shlex.split(seg)[1]))
                except (ValueError, IndexError):
                    pass
                continue
            if ".c" not in seg:
                continue
            try:
                toks = shlex.split(seg)
            except ValueError:
                continue
            at = next((i for i, t in enumerate(toks) if is_compiler(t)), None)
            if at is None:
                continue
            args = toks[at:]
            srcs = [t for t in args[1:] if t.endswith(".c")]
            for s in srcs:
                path = os.path.normpath(os.path.join(cwd, s))
                if not os.path.isfile(path):
                    continue
                mine = [a for a in args if not (a.endswith(".c") and a != s)]
                out[path] = {"directory": cwd, "file": path, "arguments": mine}
    return out


def main():
    if len(sys.argv) != 2:
        sys.exit("usage: compile_commands.py <mmo-root>")
    root = os.path.realpath(sys.argv[1])
    db = entries(dry_run(root, ["fused"]), root)
    fused = len(db)
    client = entries(dry_run(root, ["-B", "test", "lib"]), root)
    db.update(client)
    dest = Path(root) / "compile_commands.json"
    tmp = dest.with_suffix(".tmp")
    tmp.write_text(json.dumps(sorted(db.values(), key=lambda e: e["file"]), indent=1))
    tmp.replace(dest)
    mods = sum(1 for f in db if f.startswith(os.path.join(root, "mods") + "/"))
    print("compdb: %d sources (%d client, %d engine and mods, %d of them mods) -> %s"
          % (len(db), len(client), fused, mods, dest))
    if not client or not mods:
        sys.exit("compdb: a dry run printed no compile lines; is the engine checkout reachable?")


if __name__ == "__main__":
    main()
