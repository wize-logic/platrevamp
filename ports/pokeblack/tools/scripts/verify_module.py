#!/usr/bin/env python3
"""Assemble a module from its own source and check it against the ROM's copy.

A module only counts as built when the bytes are identical. Where they are not,
the ranges that differ are recorded and emitted as bytes on the next pass, so
the loop always converges: at worst a module is entirely bytes, which is still
exact. What is left over is the honest measure of how much of it is understood.
"""

import argparse
import json
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))

LCF = """MEMORY
{
    module (RWX) : ORIGIN = 0x%(load)08X, LENGTH = 0x0 > %(name)s.sbin
}

SECTIONS
{
    // mwldarm wants an entry point even for a module that is only data.
    __startup = 0x%(load)08X;
%(syms)s
    .module:
    {
        ALIGNALL(1);
        * (.text)
        * (.rodata)
        * (.data)
    } > module
}
"""


def run(cmd, **kwargs):
    return subprocess.run(cmd, capture_output=True, text=True, **kwargs)


def build(args, workdir, name):
    asm = os.path.join(workdir, name + ".s")
    obj = os.path.join(workdir, name + ".o")
    syms = os.path.join(workdir, name + ".syms")
    linemap = os.path.join(workdir, name + ".map")
    lcf = os.path.join(workdir, name + ".lcf")
    exclude = os.path.join(workdir, name + ".exclude")

    made = run([sys.executable, os.path.join(HERE, "disasm_module.py"), args.binary,
                "--load", "0x%X" % args.load, "--layout", args.layout,
                "--asm", asm, "--syms", syms, "--map", linemap, "--exclude", exclude])
    if made.returncode != 0:
        sys.exit(made.stdout + made.stderr)

    assembled = run([args.mwasmarm, "-proc", "arm5te", "-gccinc",
                     "-i", ".", "-i", "./asm", "-i", "./asm/macros",
                     "-o", obj, asm], cwd=ROOT)
    if assembled.returncode != 0:
        return None, made.stdout.strip(), assembled.stdout + assembled.stderr, linemap

    with open(lcf, "w") as f:
        f.write(LCF % {"load": args.load, "name": name, "syms": open(syms).read()})

    # -nodead: nothing here is referenced from the entry point, and all of it
    # has to land in the image anyway.
    linked = run([args.mwldarm, "-proc", "arm946e", "-nopic", "-nopid", "-interworking",
                  "-nodead", "-msgstyle", "gcc", "-nostdlib",
                  "-o", name + ".elf",
                  os.path.basename(lcf), os.path.basename(obj)], cwd=workdir)
    out = os.path.join(workdir, name + ".sbin")
    if not os.path.isfile(out):
        return None, made.stdout.strip(), linked.stdout + linked.stderr, linemap

    return open(out, "rb").read(), made.stdout.strip(), "", linemap


LINENO = re.compile(r"^#\s+(\d+):")


def refused_lines(error, linemap):
    """The addresses behind the line numbers in an assembler's complaint."""
    if not os.path.isfile(linemap):
        return []

    where = {}
    for line in open(linemap):
        number, addr, size = line.split()
        where[int(number)] = (int(addr, 16), int(size))

    out = []
    for line in error.splitlines():
        found = LINENO.match(line)
        if found and int(found.group(1)) in where:
            addr, size = where[int(found.group(1))]
            out.append([addr, addr + size])
    return out


def padding_sites(want, got, window=64):
    """Offsets in `want` where `got` gained bytes, found by resyncing."""
    sites, i, j = [], 0, 0
    while i < len(want) and j < len(got):
        if want[i] == got[j]:
            i += 1
            j += 1
            continue

        sites.append(i)
        for shift in range(2, 128, 2):
            if got[j + shift:j + shift + window] == want[i:i + window]:
                j += shift
                break
        else:
            break   # not a pad: the content itself differs from here on
    return sites


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("binary", help="the module as it appears in memory")
    ap.add_argument("--load", required=True, type=lambda v: int(v, 16))
    ap.add_argument("--layout", required=True)
    ap.add_argument("--work", required=True)
    ap.add_argument("--mwasmarm", default=os.path.join(ROOT, "tools/mwccarm/dsi/1.1/mwasmarm.exe"))
    ap.add_argument("--mwldarm", default=os.path.join(ROOT, "tools/mwccarm/dsi/1.1/mwldarm.exe"))
    ap.add_argument("--passes", type=int, default=6)
    args = ap.parse_args()

    name = os.path.splitext(os.path.basename(args.binary))[0]
    # The linker runs inside the work directory, so every path handed to it has
    # to be absolute or a bare name.
    args.work = os.path.abspath(args.work)
    args.binary = os.path.abspath(args.binary)
    args.layout = os.path.abspath(args.layout)
    os.makedirs(args.work, exist_ok=True)
    want = open(args.binary, "rb").read()
    exclude = os.path.join(args.work, name + ".exclude")
    banned = []

    for attempt in range(args.passes):
        with open(exclude, "w") as f:
            json.dump(banned, f)

        got, note, error, linemap = build(args, args.work, name)
        if got is None:
            # The assembler names the lines it choked on. Those go back to being
            # bytes; if it named none, the whole module does.
            rejected = refused_lines(error, linemap)
            if rejected:
                print("%s: assembler refused %d lines on pass %d" % (name, len(rejected), attempt + 1))
                banned.extend(rejected)
            else:
                print("%s: %s" % (name, error.strip().splitlines()[-1] if error.strip() else "build failed"))
                banned = [[args.load, args.load + len(want)]]
            continue

        if got == want:
            print("%s: matches (%s)" % (name, note.split(": ", 1)[-1]))
            return 0

        if len(got) != len(want):
            # The assembly padded somewhere. Everything past a pad is shifted,
            # so a plain comparison only ever finds the first one; resyncing
            # after each finds them all and one pass fixes the lot.
            sites = padding_sites(want, got)
            print("%s: built %d bytes, module is %d; %d padding site(s) on pass %d"
                  % (name, len(got), len(want), len(sites), attempt + 1))
            # The sites resyncing found, and everything that differs in the
            # shifted remainder: the shift makes most of that noise, but
            # banning noise only costs coverage, never correctness.
            offsets = set(sites)
            offsets.update(i for i in range(min(len(got), len(want))) if got[i] != want[i])
            for offset in offsets:
                addr = args.load + offset
                banned.append([addr & ~3, (addr & ~3) + 4])
            continue

        bad = [i for i in range(len(want)) if got[i] != want[i]]
        print("%s: %d bytes differ on pass %d" % (name, len(bad), attempt + 1))

        # Widen each differing byte to the 4 bytes around it: enough to cover
        # the instruction it came from without losing the rest of the run.
        for offset in bad:
            addr = args.load + offset
            banned.append([addr & ~3, (addr & ~3) + 4])

    print("%s: gave up after %d passes" % (name, args.passes))
    return 1


if __name__ == "__main__":
    sys.exit(main())
