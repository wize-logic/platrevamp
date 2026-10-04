#!/usr/bin/env python3
"""Split a retail ROM into the parts the packer needs.

The tree builds a fraction of the ARM9 and none of the overlays, so everything
it cannot build yet is taken from the ROM. What comes out of here is what
nitrorom eats: a header template, the banner, the two static binaries, the
overlay table, the overlays, a definitions file for each processor, and a
filesystem listing in ROM order.

Filesystem members are read from files/ where that copy matches the ROM, so the
listing points at the tree's own data. Anything that differs, or is missing, is
written next to the other extracted parts and reported.
"""

import argparse
import hashlib
import json
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import blz

HEADER_SIZE = 0x4000
BANNER_SIZES = {1: 0x0840, 2: 0x0940, 3: 0x1240, 0x103: 0x23C0}


def le32(buf, off):
    return struct.unpack_from("<I", buf, off)[0]


def read_fnt(fnt):
    """Map each file ID to its full path inside the ROM filesystem."""
    ndirs = struct.unpack_from("<H", fnt, 6)[0]
    dirs = [struct.unpack_from("<IHH", fnt, i * 8) for i in range(ndirs)]
    paths = {}

    def walk(index, prefix):
        offset, first_id, _parent = dirs[index]
        pos, file_id = offset, first_id
        while True:
            kind = fnt[pos]
            pos += 1
            if kind == 0:
                return
            length = kind & 0x7F
            name = fnt[pos:pos + length].decode("ascii")
            pos += length
            if kind & 0x80:
                sub = struct.unpack_from("<H", fnt, pos)[0] & 0xFFF
                pos += 2
                walk(sub, prefix + "/" + name)
            else:
                paths[file_id] = prefix + "/" + name
                file_id += 1

    walk(0, "")
    return paths


def write(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(data)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("baserom")
    ap.add_argument("outdir")
    ap.add_argument("--files", default="files", help="the tree's filesystem sources")
    ap.add_argument("--sha1", help="expected sha1 of the ROM")
    # nitrorom reads member paths relative to the directory it is pointed at,
    # which is not the directory this runs in.
    ap.add_argument("--out-prefix", default="", help="outdir as the packer sees it")
    ap.add_argument("--files-prefix", default="", help="--files as the packer sees it")
    args = ap.parse_args()

    rom = open(args.baserom, "rb").read()

    if args.sha1:
        got = hashlib.sha1(rom).hexdigest()
        if got != args.sha1:
            sys.exit(f"{args.baserom}: sha1 {got}, expected {args.sha1}")

    header = rom[:HEADER_SIZE]
    arm9_off, arm9_entry, arm9_ram, arm9_size = struct.unpack_from("<IIII", header, 0x20)
    arm7_off, arm7_entry, arm7_ram, arm7_size = struct.unpack_from("<IIII", header, 0x30)
    fnt_off, fnt_size, fat_off, fat_size = struct.unpack_from("<IIII", header, 0x40)
    ovt9_off, ovt9_size, _ovt7_off, _ovt7_size = struct.unpack_from("<IIII", header, 0x50)
    banner_off = le32(header, 0x68)
    arm9_cb, arm7_cb = le32(header, 0x70), le32(header, 0x74)

    banner_version = struct.unpack_from("<H", rom, banner_off)[0]
    if banner_version not in BANNER_SIZES:
        sys.exit(f"unknown banner version 0x{banner_version:04X}")
    banner_size = BANNER_SIZES[banner_version]

    fat = rom[fat_off:fat_off + fat_size]
    fnt = rom[fnt_off:fnt_off + fnt_size]
    noverlays = ovt9_size // 32
    paths = read_fnt(fnt)

    out = args.outdir
    write(os.path.join(out, "header.sbin"), header)
    write(os.path.join(out, "banner.sbin"), rom[banner_off:banner_off + banner_size])
    write(os.path.join(out, "arm9.sbin"), rom[arm9_off:arm9_off + arm9_size])
    write(os.path.join(out, "arm7.sbin"), rom[arm7_off:arm7_off + arm7_size])
    write(os.path.join(out, "arm9_table.sbin"), rom[ovt9_off:ovt9_off + ovt9_size])

    overlay_names = []
    for i in range(noverlays):
        start, end = struct.unpack_from("<II", fat, i * 8)
        name = "overlays/overlay_%04d.sbin" % i
        write(os.path.join(out, name), rom[start:end])
        overlay_names.append(os.path.join(args.out_prefix, name))

    # The ARM9 and nearly every overlay are stored compressed, so a second copy
    # of each module goes to modules/ as it looks in memory. That is what the
    # disassembler and Ghidra read; the ROM still gets the stored form.
    modules = []
    def module(name, load, stored):
        raw = blz.decode(stored) if blz.looks_compressed(stored) else stored
        write(os.path.join(out, "modules", name + ".bin"), raw)
        modules.append({"name": name, "load": load, "stored": len(stored), "size": len(raw),
                        "compressed": len(raw) != len(stored)})

    module("arm9", arm9_ram, rom[arm9_off:arm9_off + arm9_size])
    module("arm7", arm7_ram, rom[arm7_off:arm7_off + arm7_size])
    for i in range(noverlays):
        entry = struct.unpack_from("<8I", rom, ovt9_off + i * 32)
        start, end = struct.unpack_from("<II", fat, i * 8)
        module("overlay_%04d" % i, entry[1], rom[start:end])

    with open(os.path.join(out, "modules.json"), "w") as f:
        json.dump(modules, f, indent=1)

    # A DSi-enhanced card keeps its TWL binaries and the hash tables over the
    # rest of the card past the filesystem. None of it is built here, so it
    # travels as one blob at the offset the header already points at.
    twl_start = le32(header, 0x1F0) or le32(header, 0x1C0)
    twl_end = le32(header, 0x210)
    if twl_start and twl_end > twl_start:
        write(os.path.join(out, "twl.sbin"), rom[twl_start:twl_end])
        with open(os.path.join(out, "rom.vars"), "w") as f:
            f.write("TWL_OFFSET := 0x%08X\n" % twl_start)
    else:
        write(os.path.join(out, "rom.vars"), b"TWL_OFFSET :=\n")

    defs = struct.pack("<IIII", arm9_ram, arm9_entry, arm9_size, arm9_cb)
    defs += b"".join(n.encode() + b"\0" for n in overlay_names)
    write(os.path.join(out, "arm9_defs.sbin"), defs)
    write(os.path.join(out, "arm7_defs.sbin"),
          struct.pack("<IIII", arm7_ram, arm7_entry, arm7_size, arm7_cb))

    # The filesystem listing follows the ROM's own order, which is file ID order.
    rows, taken, missing, differing = [], 0, [], []
    for file_id in range(noverlays, fat_size // 8):
        start, end = struct.unpack_from("<II", fat, file_id * 8)
        data = rom[start:end]
        path = paths[file_id]
        source = os.path.join(args.files, path.lstrip("/"))
        if os.path.isfile(source) and open(source, "rb").read() == data:
            taken += 1
            listed = os.path.join(args.files_prefix, source)
        else:
            if os.path.isfile(source):
                differing.append(path)
            else:
                missing.append(path)
            write(os.path.join(out, "files", path.lstrip("/")), data)
            listed = os.path.join(args.out_prefix, "files", path.lstrip("/"))
        rows.append((listed, path))

    with open(os.path.join(out, "filesys.csv"), "w") as f:
        f.write("Source File,Target File\n")
        for source, path in rows:
            f.write("%s,%s\n" % (source, path))

    print("%d overlays, %d files (%d from %s/)" % (noverlays, len(rows), taken, args.files))
    for path in missing:
        print("  missing from %s: %s" % (args.files, path))
    for path in differing:
        print("  differs from %s: %s" % (args.files, path))


if __name__ == "__main__":
    main()
