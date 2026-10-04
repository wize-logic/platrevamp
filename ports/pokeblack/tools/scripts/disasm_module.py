#!/usr/bin/env python3
"""Write one module as assembly the CodeWarrior assembler accepts.

Ranges Ghidra called code are disassembled and rewritten into the pre-UAL
syntax mwasmarm speaks; everything else is emitted as bytes. Bytes assemble to
themselves, so a module is byte-exact no matter how little of it is understood,
and the share emitted as instructions is the measure of progress.

Alongside the assembly goes a list of the addresses this module calls that live
somewhere else, which the linker needs values for while the rest of the game is
still a set of extracted binaries.
"""

import argparse
import json
import os
import re
import subprocess

OBJDUMP = os.environ.get("OBJDUMP", "arm-none-eabi-objdump")

# mwasmarm predates unified syntax: the flag-setting Thumb forms carry no "s".
UNSUFFIX = {
    "adds": "add", "subs": "sub", "movs": "mov", "muls": "mul", "negs": "neg",
    "ands": "and", "orrs": "orr", "eors": "eor", "bics": "bic", "asrs": "asr",
    "lsls": "lsl", "lsrs": "lsr", "rors": "ror", "adcs": "adc", "sbcs": "sbc",
    "mvns": "mvn",
}

LINE = re.compile(r"^\s*([0-9a-f]+):\s+([0-9a-f ]+)\s+(\S+)\s*(.*)$")
BRANCH = re.compile(r"^(b|bl|bx|blx|b[a-z][a-z])$")


def read_layout(path, start, end):
    """Ghidra's verdict: [(lo, hi, "arm"|"thumb")] for the code, plus labels."""
    code, labels = [], set()
    if not path or not os.path.isfile(path):
        return code, labels

    for line in open(path):
        parts = line.split()
        if parts and parts[0] == "code":
            lo, hi, mode = int(parts[1], 16), int(parts[2], 16), parts[3]
            lo, hi = max(lo, start), min(hi, end)
            # Instructions sit on even addresses. A run that starts on an odd
            # one would leave the assembler aligning, and one pad byte moves
            # everything after it.
            lo, hi = (lo + 1) & ~1, hi & ~1
            if lo < hi:
                code.append((lo, hi, mode))
        elif parts and parts[0] == "label":
            labels.add(int(parts[1], 16))

    return sorted(code), labels


def disassemble(binpath, load, lo, hi, mode):
    # -z: without it a run of zeroes is collapsed to "..." and its bytes vanish.
    cmd = [OBJDUMP, "-b", "binary", "-m", "armv5te", "-D", "-z",
           "--adjust-vma=0x%X" % load,
           "--start-address=0x%X" % lo, "--stop-address=0x%X" % hi]
    if mode == "thumb":
        cmd.append("-Mforce-thumb")
    cmd.append(binpath)

    for line in subprocess.run(cmd, capture_output=True, text=True).stdout.splitlines():
        m = LINE.match(line)
        if m:
            width = sum(len(g) for g in m.group(2).split()) // 2
            yield int(m.group(1), 16), width, m.group(3), m.group(4)


def emit(binary, load, code, labels, out_asm, out_syms, out_map=None):
    data = open(binary, "rb").read()
    start, end = load, load + len(data)

    labels = set(labels)
    inside = lambda addr: start <= addr < end
    externs = {}   # name -> address; the linker fills the branch, so no thumb bit
    targets = set()
    body = []
    covered = 0

    def rename(addr, thumb):
        if inside(addr):
            targets.add(addr)
            return "_%08X" % addr
        name = "FUN_%08X" % (addr & ~1)
        externs[name] = addr & ~1
        return name

    def rewrite(mnemonic, operands, mode):
        if mnemonic.endswith((".n", ".w")):
            mnemonic = mnemonic[:-2]

        # Thumb-2, which this core does not have, so these bytes are data.
        if mnemonic in ("cbz", "cbnz", "it", "ite", "itt"):
            return None, None

        if mode == "thumb":
            bare = operands.split("@")[0].strip()
            # A Thumb move between low registers is really a shift by zero, and
            # only that spelling assembles back to the same halfword.
            if mnemonic == "movs" and re.fullmatch(r"r[0-7], r[0-7]", bare):
                mnemonic, operands = "lsl", bare + ", #0"
            # The two-register add exists for high registers; with two low ones
            # the assembler reads it as the three-register form and refuses.
            elif mnemonic == "add" and re.fullmatch(r"r[0-7], r[0-7]", bare):
                return None, None
            # Thumb has no no-writeback form to spell, and the encoding is the
            # same one either way.
            elif mnemonic in ("ldmia", "stmia") and re.match(r"r[0-7], \{", bare):
                operands = bare.replace(",", "!,", 1)
            mnemonic = UNSUFFIX.get(mnemonic, mnemonic)

        # mwasmarm spells the supervisor call the old way, without the hash.
        if mnemonic.startswith("svc"):
            mnemonic = "swi" + mnemonic[3:]
            operands = operands.lstrip("#")

        # objdump leaves the address a pc-relative load resolved to in a comment.
        pool = re.search(r"@ \(?(0x[0-9a-f]+)\)?$", operands)
        operands = re.sub(r"\s*@.*$", "", operands).strip()

        if BRANCH.match(mnemonic) and re.fullmatch(r"0x[0-9a-f]+", operands):
            target = int(operands, 16)
            # Only a call reaches another module. A local branch that leaves
            # this one is a bad read of data, whatever Ghidra thought.
            if not inside(target) and mnemonic not in ("bl", "blx"):
                return None, None
            # blx lands in ARM state, so its target is a whole word. One that
            # is not is a misread of data.
            if mnemonic == "blx" and target % 4:
                return None, None
            # bl from Thumb stays in Thumb; blx changes to the other state.
            thumb = (mode == "thumb") != (mnemonic == "blx")
            return mnemonic, rename(target, thumb)

        if pool and "pc" in operands:
            target = int(pool.group(1), 16)
            if inside(target):
                targets.add(target)
                return mnemonic, re.sub(r"\[pc[^\]]*\]", "_%08X" % target, operands)

        return mnemonic, operands

    spans = []

    def bytes_at(lo, hi):
        spans.append((lo, hi))
        # A label can point into the middle of a run of data, and it needs a
        # line of its own to sit on.
        stops = sorted(a for a in labels | targets if lo < a < hi)
        for piece_lo, piece_hi in zip([lo] + stops, stops + [hi]):
            for off in range(piece_lo, piece_hi, 16):
                chunk = data[off - start:min(off + 16, piece_hi) - start]
                body.append((off, "\t.byte " + ", ".join("0x%02X" % b for b in chunk)))

    cursor, state = start, "arm"
    for lo, hi, mode in code:
        # A mode directive aligns to a word -- both of them do -- and one pad
        # byte pushes everything after it out of place. So a run that would
        # change the mode has to begin on a word boundary to be worth taking.
        if mode != state and lo % 4:
            continue
        # ARM code is whole words at word addresses, so a lone "ARM
        # instruction" in the middle of Thumb code is a misread.
        if mode == "arm" and (lo % 4 or (hi - lo) % 4 or hi - lo < 8):
            continue
        if lo > cursor:
            bytes_at(cursor, lo)
        if mode != state:
            body.append((lo, "\t.thumb" if mode == "thumb" else "\t.arm"))
            state = mode
        run = lo
        for addr, width, mnemonic, operands in disassemble(binary, load, lo, hi, mode):
            run = addr + width
            # objdump knows Thumb-2, which this core does not have: a 4-byte
            # Thumb instruction that is not the bl/blx pair is really data.
            # An encoding objdump cannot name is data, as is a 4-byte Thumb
            # instruction other than the bl/blx pair: this core has no Thumb-2.
            if mnemonic.startswith("@") or (
                    mode == "thumb" and width == 4 and mnemonic not in ("bl", "blx")):
                bytes_at(addr, addr + width)
                continue
            mnemonic, operands = rewrite(mnemonic, operands, mode)
            if mnemonic is None:
                bytes_at(addr, addr + width)
                continue
            spans.append((addr, addr + width))
            body.append((addr, "\t%s %s" % (mnemonic, operands) if operands else "\t" + mnemonic))
        # objdump stops short when the last instruction would run past the end
        # of the range it was given.
        if run < hi:
            bytes_at(run, hi)
        covered += hi - lo
        cursor = hi
    if cursor < end:
        bytes_at(cursor, end)

    # Every byte of the module has to be accounted for exactly once, or the
    # image comes out the wrong length and everything after the hole shifts.
    cursor = start
    for lo, hi in sorted(spans):
        if lo != cursor:
            raise SystemExit("%s: 0x%08X..0x%08X is %s" %
                             (binary, min(lo, cursor), max(lo, cursor),
                              "covered twice" if lo < cursor else "not covered"))
        cursor = hi
    if cursor != end:
        raise SystemExit("%s: ends at 0x%08X, module ends at 0x%08X" % (binary, cursor, end))

    sizes = {}
    for lo, hi in spans:
        sizes[lo] = hi - lo

    # The assembler reports failures by line, and the only way back from a line
    # to the bytes it came from is to write down where each one landed.
    lines, number = [], 0

    def put(f, text):
        nonlocal number
        f.write(text + "\n")
        number += 1

    with open(out_asm, "w") as f:
        put(f, '\t.include "asm/macros/function.inc"')
        put(f, "")
        for name in sorted(externs):
            put(f, "\t.extern %s" % name)
        put(f, "")
        put(f, "\t.text")
        put(f, "\t.arm")
        put(f, "")
        written = set()
        for addr, text in body:
            if (addr in labels or addr in targets) and addr not in written:
                written.add(addr)
                put(f, "_%08X:" % addr)
            put(f, text)
            lines.append((number, addr))

    if out_map:
        with open(out_map, "w") as f:
            for number, addr in lines:
                f.write("%d 0x%08X %d\n" % (number, addr, sizes.get(addr, 4)))

    with open(out_syms, "w") as f:
        for name in sorted(externs):
            f.write("\t%s = 0x%08X;\n" % (name, externs[name]))

    return covered, len(data), len(externs)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("binary")
    ap.add_argument("--load", required=True)
    ap.add_argument("--layout")
    ap.add_argument("--asm", required=True)
    ap.add_argument("--syms", required=True)
    ap.add_argument("--map", help="where to write the line-to-address map")
    ap.add_argument("--exclude", help="JSON list of [lo, hi] ranges to keep as bytes")
    args = ap.parse_args()

    load = int(args.load, 16)
    size = os.path.getsize(args.binary)
    code, labels = read_layout(args.layout, load, load + size)

    if args.exclude and os.path.isfile(args.exclude):
        for lo, hi in json.load(open(args.exclude)):
            code = [piece for run in code for piece in split(run, lo, hi)]

    covered, total, externs = emit(args.binary, load, code, labels, args.asm, args.syms, args.map)
    print("%s: %d/%d bytes as code (%.0f%%), %d external addresses"
          % (os.path.basename(args.binary), covered, total, 100.0 * covered / total, externs))


def split(run, lo, hi):
    """The run with [lo, hi) taken out of it."""
    start, end, mode = run
    if hi <= start or lo >= end:
        return [run]
    out = []
    if start < lo:
        out.append((start, lo, mode))
    if hi < end:
        out.append((hi, end, mode))
    return out


if __name__ == "__main__":
    main()
