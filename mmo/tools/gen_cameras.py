#!/usr/bin/env python3
"""mmo/data/CAMERAS -- HeartGold's seventeen field camera templates, out of its decomp.

The table lives in overlay 1 (`sFieldCameraPresets` in src/field/field_camera.c,
thirty-six bytes a row) and
FieldCamera_Create there indexes it by a header's cameraType: distance from
the target, the three angles, orthographic or perspective, the vertical fov,
the near and far planes, and a look-at offset applied to the camera and its
target alike (Camera_OffsetLookAtPosAndTarget). The first twenty-four bytes
are this engine's own CameraSettings, field for field, which is how entry 4
(the room camera) comes out equal to this game's INTERIOR_ORTHOGRAPHIC and
entry 16 to its DEFAULT; the twelve after are the offset this engine has no
field for. The patch mods/platrevamp/patches/src/overlay005/field_camera.c.patch
appends these rows after this game's seventeen, and `--c` prints that block
so the two cannot drift: tests/mapformat_test.sh regenerates this file and
compares the patch against `--c`.

    gen_cameras.py <heartgold checkout> <out file>
    gen_cameras.py <heartgold checkout> --c
"""
import re
import struct
import sys
from pathlib import Path

ROWS = 17
ROW = 36
TABLE = "sFieldCameraPresets"
SOURCE = "src/field/field_camera.c"
PERSPECTIVE = {"CAMERA_PERSPECTIVE_TYPE_PERSPECTIVE": 0,
               "CAMERA_PERSPECTIVE_TYPE_ORTHOGRAPHIC": 1}


def die(msg):
    print("gen_cameras: " + msg, file=sys.stderr)
    raise SystemExit(2)


def c_value(expr: str) -> int:
    """One initializer: a number, an FX32_CONST, a perspective type, or a
    negation of one -- the only shapes the table is written in."""
    expr = expr.strip()
    if expr.startswith("-"):
        return -c_value(expr[1:])
    m = re.fullmatch(r"FX32_CONST\(\s*([0-9.]+)\s*\)", expr)
    if m:
        # FX_F32_TO_FX32: round half away from zero (the argument is never
        # negative here; a negation is outside the macro).
        return int(float(m.group(1)) * 4096.0 + 0.5)
    if expr in PERSPECTIVE:
        return PERSPECTIVE[expr]
    return int(expr, 0)


def read_rows(hg: Path) -> list[bytes]:
    """The table as the cartridge holds it: each FieldCameraPreset's
    designated initializer packed back into its thirty-six bytes (distance,
    the CameraAngle's x, y, z and unused halfwords, the perspective type and
    angle, the two clip planes, the look-at offset)."""
    text = (hg / SOURCE).read_text()
    m = re.search(TABLE + r"\[\w*\]\s*=\s*\{(.*?)\n\};", text, re.S)
    if m is None:
        die("%s: %s not found in %s" % (hg, TABLE, SOURCE))
    rows = []
    for body in re.findall(r"\{\s*(\.distance.*?)\n\s*\},?\s*(?=\{|$)", m.group(1), re.S):
        f = dict(re.findall(r"\.(\w+)\s*=\s*(\{[^}]*\}|[^,\n]+)", body))
        need = ("distance", "angle", "perspectiveType", "perspectiveAngle",
                "clipNear", "clipFar", "lookAtOffset")
        if any(k not in f for k in need):
            die("row %d of %s lacks one of %s" % (len(rows), TABLE, ", ".join(need)))
        ang = dict(re.findall(r"\.(\w)\s*=\s*([^,}]+)", f["angle"]))
        off = [c_value(x) for x in f["lookAtOffset"].strip("{} ").split(",")]
        if len(off) != 3 or set(ang) - set("xyz"):
            die("row %d of %s has an angle or offset of another shape" % (len(rows), TABLE))
        b = struct.pack("<iHHHHHHii", c_value(f["distance"]),
                        c_value(ang.get("x", "0")), c_value(ang.get("y", "0")),
                        c_value(ang.get("z", "0")), 0,
                        c_value(f["perspectiveType"]), c_value(f["perspectiveAngle"]),
                        c_value(f["clipNear"]), c_value(f["clipFar"]))
        b += struct.pack("<iii", *off)
        assert len(b) == ROW
        rows.append(b)
    if len(rows) != ROWS:
        die("%s holds %d rows in %s, not %d" % (TABLE, len(rows), SOURCE, ROWS))
    return rows


def decode(b: bytes) -> dict:
    dist, = struct.unpack_from("<i", b, 0)
    ax, ay, az = struct.unpack_from("<HHH", b, 4)
    proj = b[12]
    fov, = struct.unpack_from("<H", b, 14)
    near, far = struct.unpack_from("<ii", b, 16)
    ox, oy, oz = struct.unpack_from("<iii", b, 24)
    return dict(dist=dist, ax=ax, ay=ay, az=az, proj=proj, fov=fov, near=near,
                far=far, ox=ox, oy=oy, oz=oz)


def c_block(rows: list[bytes]) -> str:
    out = []
    for i, b in enumerate(rows):
        d = decode(b)
        out.append("    [PLATREVAMP_PORTED_CAMERA_FIRST + %d] = { %d, { 0x%04X, 0x%04X, 0x%04X }, %s, 0x%04X, %d, %d },"
                   % (i, d["dist"], d["ax"], d["ay"], d["az"],
                      "CAMERA_PROJECTION_ORTHOGRAPHIC" if d["proj"] else "CAMERA_PROJECTION_PERSPECTIVE",
                      d["fov"], d["near"], d["far"]))
    out.append("};")
    out.append("")
    out.append("/* The look-at offset each of those carries, applied to the camera and its")
    out.append(" * target alike; this engine's own templates have none. */")
    out.append("static const VecFx32 sPortedCameraOffsets[PLATREVAMP_PORTED_CAMERA_COUNT] = {")
    for i, b in enumerate(rows):
        d = decode(b)
        out.append("    { %d, %d, %d }," % (d["ox"], d["oy"], d["oz"]))
    return "\n".join(out)


def main(argv):
    if len(argv) != 3:
        die(__doc__)
    hg = Path(argv[1])
    rows = read_rows(hg)
    if argv[2] == "--c":
        print(c_block(rows))
        return 0
    lines = ["# CAMERAS -- GENERATED by tools/gen_cameras.py; DO NOT EDIT.",
             "#",
             "# HeartGold's seventeen field camera templates (overlay 1, %s)," % TABLE,
             "# one per cameraType a header may name; mmo/data/MAPS's CAM column is the",
             "# index. Fixed-point as the cartridge holds it: distance and planes",
             "# and the offset in 1/4096 units, angles and the fov as 1/65536 turn.",
             "#",
             "# Rows: hg <type> <distance> <angle x y z> <projection> <fov> <near> <far>",
             "#          <offset x y z>",
             ""]
    for i, b in enumerate(rows):
        d = decode(b)
        lines.append("hg %2d %8d %6d %6d %6d %s %6d %8d %8d %8d %8d %8d"
                     % (i, d["dist"], d["ax"], d["ay"], d["az"],
                        "ortho" if d["proj"] else "persp", d["fov"], d["near"],
                        d["far"], d["ox"], d["oy"], d["oz"]))
    lines.append("")
    Path(argv[2]).write_text("\n".join(lines))
    print("gen_cameras: %d templates -> %s" % (len(rows), argv[2]))
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
