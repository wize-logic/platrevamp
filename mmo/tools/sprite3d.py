#!/usr/bin/env python3
"""sprite3d.py: an overworld sprite sheet carved into a solid that draws as
the sprite did.

EXPERIMENTAL. The client draws these shells only when a development build
runs with PLATREVAMP_SPRITE3D=1 (mods/platrevamp/src/platrevamp_sprite3d.c); by
default every body is the game's own card.

WHAT IT MAKES. Every walking person in the field is a billboard: a 32x32 frame
picked by facing and step out of a sheet of sixteen (rows 0-3 north/back, 4-7
south/front, 8-11 west, 12-15 east; stand, step, stand, step). This tool turns
each step of a sheet into a low closed shell whose picture, seen through the
field camera at any of the four facings, is the frame the game would have
drawn there, pixel for pixel, and which also has a volume for depth, the sun
and its shadow.

HOW, in four rules.

  1. THE CAMERAS. Each frame is taken to be a picture of one body by an
     orthographic camera at the ART PITCH (`--pitch`, by default the field
     camera's own 59.05 degrees, sCameraTypes[CAMERA_TYPE_DEFAULT] in
     overlay005/field_camera.c) at yaw 0 (front frames), 90 (west frames: the
     body faces screen left, so the camera sits on its left), 180 (back) and
     270 (east). A runtime drawing under a camera of another pitch leans the
     body toward it by the difference, which makes that camera the art
     camera again; the room camera's 50.09 degrees is the case that needs it.

  2. THE BLOCKS. A block survives where all four cameras see sprite behind it
     (a visual hull, each silhouette grown by `--slack` because the sheets were
     drawn, not photographed, and do not quite agree). Then every painted
     pixel of every frame must have a block on its ray; one that has none is
     given the block on that ray nearest the body's axis (`cover`).

  3. THE SHELL is a stack of rings, one convex K-gon per chosen height, each
     the support of every block between its neighbours, so the shell holds
     every block whole. Rings are dropped greedily, the one whose loss adds
     least volume first, down to `--rings`. A shell is about seventy quads,
     where the blocks' own faces were over fourteen hundred.

  4. FRAME MODE, the paint the field uses: the frame being drawn, projected
     from its own camera onto the shell. Nothing is invented that the sheet
     did not draw, and the model needs no texture of its own: its UVs are its
     corners' projections into the frame the game already holds in VRAM.

THE CHECK follows from 2, 3 and 4. Seen from the frame's camera, every
visible point of the shell is painted with the very pixel the eye looks
through, and a clear texel is discarded as the billboard's was, so the
picture is the frame wherever the shell covers the silhouette; rule 2 makes
sure it does and rule 3 never shrinks it. Where the shell is fatter than the
body (under an arm, between the legs) the frame's clear pixels cut it away.
`check` renders every frame's own view and counts pixels that differ. Over
the 177 walk sheets of the Platinum cartridge that count is zero.

FREE MODE is for a view no frame was drawn for: a turn between facings, a
camera that is not the field's. Each point takes the most squarely facing
camera whose frame has an interior pixel there (the outline would smear),
and `--free` says what a point no facing camera drew becomes: `solid` gives
it the nearest interior colour, `cut` discards it. Four 32-pixel drawings say
nothing about a body at 45 degrees, so this is papercraft at best; it exists
for the preview and is not part of the stored model.

The stored model is the rings alone (`.s3d`, below): the runtime rebuilds the
triangles and their UVs from them with the same projection, so a whole walk
sheet is 340 bytes. This is the oracle for a C composer the launcher would
run at Play (a sheet is Nintendo's, so no model made from one can ship).

    sprite3d.py rom PLATINUM.nds --out DIR [--member N ...]
    sprite3d.py carve SHEET.png --out DIR
    sprite3d.py batch SHEETDIR --out DIR [--limit N]

`rom` reads data/mmodel/mmodel.narc out of the cartridge and carves every
member that is a walk sheet (sixteen 32x32 4bpp textures named <base>.1 to
<base>.16) or the player's walk-and-run sheet (thirty-two, eight steps),
writing <member>.s3d. `carve` and `batch` read PNG strips (the
decomp's res/graphics/field_sprites). Each sheet also gets a preview: the
frames beside the shell drawn from their cameras, eight turns at the art
pitch, eight from 40 degrees lower, and a turning GIF. `--obj` writes one
OBJ per facing with UVs into the sheet, for an outside viewer.

.s3d, little-endian:
    char magic[4] "S3D1"; u8 k; u8 steps; u8 frame; u8 rings_max;
    s16 art pitch (1/256 degree); s16 ground row (1/256 pixel);
    per step: u8 rings; per ring: u8 y (block layer); u8 support[k]
    (quarter blocks from the body's axis, direction i at 360*i/k degrees
    from +x toward +z). Block space has x across the frame, y up from the
    ground under the body's middle, z toward the front camera; the frame
    camera at yaw a and pitch e puts a point p at column frame/2 + p.u, row
    ground_row - p.v, with u = (cos a, 0, -sin a) and
    v = (-sin a sin e, cos e, -cos a sin e).
"""

from __future__ import annotations

import argparse
import json
import math
import struct
import sys
from pathlib import Path

import numpy as np
from PIL import Image

FIELD_PITCH = 59.051513671875

# Four facings of a walk sheet: name, frame base index, camera yaw in degrees.
VIEWS = (("back", 0, 180.0), ("front", 4, 0.0), ("left", 8, 90.0), ("right", 12, 270.0))
OFFSETS = np.array([[1, 0, 0], [-1, 0, 0], [0, 1, 0], [0, -1, 0], [0, 0, 1], [0, 0, -1]])


def die(msg: str) -> None:
    print("sprite3d: " + msg, file=sys.stderr)
    raise SystemExit(2)


# ---------------------------------------------------------------- cameras

class Cam:
    """An orthographic camera at `yaw`, pitched down `pitch` degrees.

    `d` points from the body to the camera, `u` is screen right and `v`
    screen up; a point p (body space: the ground under the body's middle is
    the origin) lands at column cx + p.u, row r0 - p.v.
    """

    def __init__(self, yaw: float, pitch: float, cx: float, r0: float):
        a, e = math.radians(yaw), math.radians(pitch)
        self.d = np.array([math.sin(a) * math.cos(e), math.sin(e), math.cos(a) * math.cos(e)])
        self.u = np.array([math.cos(a), 0.0, -math.sin(a)])
        self.v = np.array([-math.sin(a) * math.sin(e), math.cos(e), -math.cos(a) * math.sin(e)])
        self.cx, self.r0 = cx, r0

    def project(self, p: np.ndarray) -> tuple[np.ndarray, np.ndarray]:
        return self.cx + p @ self.u, self.r0 - p @ self.v

    def ray(self, col: float, row: float, reach: float, step: float) -> np.ndarray:
        """Points along the ray through (col, row), from in front of the body."""
        o = (col - self.cx) * self.u + (self.r0 - row) * self.v + self.d * reach
        t = np.arange(0.0, reach * 2, step)
        return o[None, :] - self.d[None, :] * t[:, None]


# ---------------------------------------------------------------- sheets

def load_sheet(path: Path) -> np.ndarray:
    """RGBA frames, shape (n, size, size, 4); index 0 of a paletted sheet is clear."""
    im = Image.open(path)
    if im.mode == "P":
        idx = np.array(im)
        rgba = np.array(im.convert("RGBA"))
        rgba[..., 3] = np.where(idx == 0, 0, 255)
    else:
        rgba = np.array(im.convert("RGBA"))
        rgba[..., 3] = np.where(rgba[..., 3] < 128, 0, 255)
    h, w = rgba.shape[:2]
    if h % w:
        die("%s: %dx%d is not a strip of square frames" % (path, w, h))
    return rgba.reshape(h // w, w, w, 4)


def sheet_from_nsbtx(blob: bytes) -> np.ndarray | None:
    """A walk sheet's sixteen frames out of its texture set, or None if the
    member is not one. Frames are ordered by the number after the dot (the
    dictionary sorts them as text), colour 0 is clear, BGR555 to RGB888."""
    import nsbtx
    t = nsbtx.find_tex0(blob) if blob[:4] == b"BTX0" else None
    if t is None:
        return None
    tex_dict = t + struct.unpack_from("<H", blob, t + 0x0E)[0]
    tex_data = t + struct.unpack_from("<I", blob, t + 0x14)[0]
    pal_dict = t + struct.unpack_from("<I", blob, t + 0x34)[0]
    pal_data = t + struct.unpack_from("<I", blob, t + 0x38)[0]
    n, at, names, unit = nsbtx._dict(blob, tex_dict)
    if n not in (16, 32):
        return None
    frames = {}
    for i, name in enumerate(names):
        param = struct.unpack_from("<I", blob, at + i * unit)[0]
        w, h, fmt = 8 << ((param >> 20) & 7), 8 << ((param >> 23) & 7), (param >> 26) & 7
        base, dot, num = name.rpartition(".")
        if (w, h, fmt) != (32, 32, 3) or not dot or not num.isdigit():
            return None
        off = tex_data + ((param & 0xFFFF) << 3)
        raw = np.frombuffer(blob, np.uint8, 512, off)
        idx = np.stack([raw & 15, raw >> 4], -1).reshape(32, 32)
        frames[int(num) - 1] = idx
    if sorted(frames) != list(range(n)):
        return None
    pn, pat, _pnames, _pu = nsbtx._dict(blob, pal_dict)
    if pn < 1:
        return None
    poff = pal_data + (struct.unpack_from("<H", blob, pat)[0] << 3)
    bgr = np.frombuffer(blob, "<u2", 16, poff).astype(np.uint32)
    rgb = np.stack([(bgr & 31), (bgr >> 5) & 31, (bgr >> 10) & 31], -1)
    rgb = (rgb << 3) | (rgb >> 2)
    lut = np.concatenate([rgb, np.full((16, 1), 255)], -1).astype(np.uint8)
    lut[0, 3] = 0
    return np.stack([lut[frames[i]] for i in range(n)])


FNV32_BASIS = 0x811C9DC5
FNV32_PRIME = 0x01000193


def fnv32(data: bytes, h: int = FNV32_BASIS) -> int:
    for b in data:
        h = ((h ^ b) * FNV32_PRIME) & 0xFFFFFFFF
    return h


def sheet_key(blob: bytes) -> int:
    """What a runtime knows a sheet by: FNV-1a over its TEX0's texture data
    and then its palette data, the two spans the TEX0 header points at. It is
    the pixels, so a shell is never drawn over a sheet it was not carved
    from, whatever member number a package gave the sheet."""
    import nsbtx
    t = nsbtx.find_tex0(blob)
    tex_size = struct.unpack_from("<H", blob, t + 0x0C)[0] << 3
    tex_data = t + struct.unpack_from("<I", blob, t + 0x14)[0]
    pal_size = struct.unpack_from("<H", blob, t + 0x30)[0] << 3
    pal_data = t + struct.unpack_from("<I", blob, t + 0x38)[0]
    return fnv32(blob[pal_data:pal_data + pal_size], fnv32(blob[tex_data:tex_data + tex_size]))


def write_package(pkg: Path, shells: dict[int, bytes]) -> None:
    """The `sprite3d` package: mod.toml, the digest, and
    .cooked/generated/sprite3d.bin =
        char magic[4] "S3DP"; u32 count;
        count x { u32 key; u32 offset; u32 size } in key order;
        the .s3d blobs."""
    gen = pkg / ".cooked" / "generated"
    gen.mkdir(parents=True, exist_ok=True)
    keys = sorted(shells)
    out = bytearray(b"S3DP" + struct.pack("<I", len(keys)))
    at = 8 + 12 * len(keys)
    for k in keys:
        out += struct.pack("<III", k, at, len(shells[k]))
        at += len(shells[k])
    for k in keys:
        out += shells[k]
    (gen / "sprite3d.bin").write_bytes(bytes(out))
    (pkg / ".cooked" / "digest").write_text("v1 cbf29ce484222325\n")
    toml = pkg / "mod.toml"
    if not toml.is_file():
        toml.write_text('id = "sprite3d"\nname = "Overworld Shells"\nversion = "1.0.0"\n'
                        'authors = ["platrevamp"]\nrequires = []\nload_after = []\n')


def ground_row(sheet: np.ndarray, pitch: float, foot: float) -> float:
    """The row the ground under the body's middle lands on: the lowest painted
    row is the toe, `foot` blocks in front of the middle."""
    rows = np.nonzero(sheet[..., 3].any(axis=(0, 2)))[0]
    if not len(rows):
        die("sheet is empty")
    return rows[-1] + 1.0 - foot * math.sin(math.radians(pitch))


def opaque_at(alpha: np.ndarray, col: np.ndarray, row: np.ndarray) -> np.ndarray:
    n = alpha.shape[0]
    c, r = np.floor(col).astype(int), np.floor(row).astype(int)
    inside = (c >= 0) & (c < n) & (r >= 0) & (r < n)
    out = np.zeros(col.shape, bool)
    out[inside] = alpha[r[inside], c[inside]]
    return out


def dilate(mask: np.ndarray, by: int) -> np.ndarray:
    out = mask.copy()
    for _ in range(by):
        m = out.copy()
        m[1:] |= out[:-1]
        m[:-1] |= out[1:]
        m[:, 1:] |= out[:, :-1]
        m[:, :-1] |= out[:, 1:]
        out = m
    return out


# ---------------------------------------------------------------- blocks

class Body:
    """Block space for one step: x across, y up, z toward the front camera.

    Block (i, j, k) has its centre at (i - S/2 + .5, j + .5, k - S/2 + .5).
    """

    def __init__(self, frames: list[np.ndarray], pitch: float, r0: float):
        self.frames = frames
        self.size = frames[0].shape[0]
        self.half = self.size / 2.0
        self.height = int(math.ceil(self.size / math.cos(math.radians(pitch)))) + 2
        self.pitch, self.r0 = pitch, r0
        self.cams = [self.cam(yaw) for _n, _b, yaw in VIEWS]
        s, h = self.size, self.height
        i, j, k = np.meshgrid(np.arange(s), np.arange(h), np.arange(s), indexing="ij")
        self.centres = np.stack([i - self.half + 0.5, j + 0.5, k - self.half + 0.5], -1).astype(float)
        self.reach = s + h * 2.0

    def cam(self, yaw: float, pitch: float | None = None) -> Cam:
        return Cam(yaw, self.pitch if pitch is None else pitch, self.half, self.r0)

    def cells(self, pts: np.ndarray) -> tuple[np.ndarray, np.ndarray]:
        """Block indices of body-space points, and which are inside the grid."""
        c = np.floor(pts + np.array([self.half, 0, self.half])).astype(int)
        ok = np.all((c >= 0) & (c < np.array([self.size, self.height, self.size])), axis=-1)
        return c, ok


def carve(body: Body, slack: int) -> np.ndarray:
    keep = np.ones(body.centres.shape[:3], bool)
    for frame, cam in zip(body.frames, body.cams):
        grown = dilate(frame[..., 3] > 0, slack)
        col, row = cam.project(body.centres)
        keep &= opaque_at(grown, col, row)
    return keep


def largest_part(solid: np.ndarray) -> np.ndarray:
    """The biggest face-connected piece; specks one camera let through go."""
    label = np.zeros(solid.shape, np.int32)
    best, best_n, n = 0, 0, 0
    dims = solid.shape
    for seed in zip(*np.nonzero(solid)):
        if label[seed]:
            continue
        n += 1
        stack, count = [seed], 0
        label[seed] = n
        while stack:
            i, j, k = stack.pop()
            count += 1
            for di, dj, dk in OFFSETS:
                a, b, c = i + di, j + dj, k + dk
                if 0 <= a < dims[0] and 0 <= b < dims[1] and 0 <= c < dims[2] \
                        and solid[a, b, c] and not label[a, b, c]:
                    label[a, b, c] = n
                    stack.append((a, b, c))
        if count > best_n:
            best, best_n = n, count
    return label == best if best else solid


def cover(body: Body, solid: np.ndarray, slack: int) -> tuple[np.ndarray, int]:
    """Rule 2: give every painted pixel of every frame a block on its ray.

    The block chosen is on the ray, inside every OTHER camera's silhouette
    grown by slack+1 where one is, and nearest the body's axis. Returns the
    solid and how many blocks were added.
    """
    solid = solid.copy()
    added = 0
    size = body.size
    others = [dilate(f[..., 3] > 0, slack + 1) for f in body.frames]
    for v, (frame, cam) in enumerate(zip(body.frames, body.cams)):
        rows, cols = np.nonzero(frame[..., 3] > 0)
        for r, c in zip(rows, cols):
            pts = cam.ray(c + 0.5, r + 0.5, body.reach, 0.25)
            cell, ok = body.cells(pts)
            cell, pts = cell[ok], pts[ok]
            if not len(cell):
                continue
            if solid[cell[:, 0], cell[:, 1], cell[:, 2]].any():
                continue
            fits = np.ones(len(cell), bool)
            for w, cam2 in enumerate(body.cams):
                if w != v:
                    fits &= opaque_at(others[w], *cam2.project(pts))
            pick = np.nonzero(fits)[0] if fits.any() else np.arange(len(cell))
            axis = pts[pick, 0] ** 2 + pts[pick, 2] ** 2
            i, j, k = cell[pick[np.argmin(axis)]]
            solid[i, j, k] = True
            added += 1
        del rows, cols
    _ = size
    return solid, added


# ---------------------------------------------------------------- shell

def directions(k: int) -> np.ndarray:
    a = 2 * math.pi * np.arange(k) / k
    return np.stack([np.cos(a), np.sin(a)], -1)  # (x, z)


def layer_support(body: Body, solid: np.ndarray, k: int) -> np.ndarray:
    """Per block layer, the support of its blocks' squares in K directions."""
    dirs = directions(k)
    corner = 0.5 * (np.abs(dirs[:, 0]) + np.abs(dirs[:, 1]))
    sup = np.full((body.height, k), -np.inf)
    for j in range(body.height):
        i, kk = np.nonzero(solid[:, j, :])
        if not len(i):
            continue
        xz = np.stack([i - body.half + 0.5, kk - body.half + 0.5], -1)
        sup[j] = (xz @ dirs.T).max(axis=0) + corner
    return sup


def convex(h: np.ndarray, k: int) -> np.ndarray:
    """Lower each support until its line touches the polygon, so the K-gon
    built from consecutive lines is convex and holds what the lines hold."""
    h = h.copy()
    c = 2 * math.cos(2 * math.pi / k)
    for _ in range(k * 2):
        nb = (np.roll(h, 1) + np.roll(h, -1)) / c
        if np.all(h <= nb + 1e-9):
            break
        h = np.minimum(h, nb)
    return h


def ring_points(h: np.ndarray, k: int) -> np.ndarray:
    """The K-gon's corners: line i and line i+1 meet at corner i."""
    dirs = directions(k)
    out = np.zeros((k, 2))
    for i in range(k):
        a, b = dirs[i], dirs[(i + 1) % k]
        m = np.array([a, b])
        out[i] = np.linalg.solve(m, np.array([h[i], h[(i + 1) % k]]))
    return out


def ring_area(h: np.ndarray, k: int) -> float:
    p = ring_points(convex(h, k), k)
    x, z = p[:, 0], p[:, 1]
    return 0.5 * abs(np.dot(x, np.roll(z, -1)) - np.dot(z, np.roll(x, -1)))


def plan_rings(sup: np.ndarray, k: int, budget: int) -> list[tuple[int, np.ndarray]]:
    """Choose ring heights. A ring holds every layer of the two segments it
    bounds, so the frustum between two rings holds the blocks between them;
    drop the interior ring whose loss adds least volume, until `budget`."""
    filled = np.nonzero(np.isfinite(sup[:, 0]))[0]
    lo, hi = int(filled.min()), int(filled.max()) + 1
    sup = np.where(np.isfinite(sup), sup, -1e9)
    ys = list(range(lo, hi + 1))

    def ring(ys, n):
        a = ys[n - 1] if n else ys[0]
        b = ys[n + 1] if n + 1 < len(ys) else ys[-1]
        return convex(np.maximum(np.max(sup[a:b], axis=0), 0.0), k)

    def volume(ys, first, last):
        """Volume of the segments between ring indices first..last."""
        first, last = max(first, 0), min(last, len(ys) - 1)
        areas = [ring_area(ring(ys, n), k) for n in range(first, last + 1)]
        return sum((ys[first + n + 1] - ys[first + n]) * (areas[n] + areas[n + 1]) / 2
                   for n in range(len(areas) - 1))

    while len(ys) > budget:
        best, best_cost = None, None
        for n in range(1, len(ys) - 1):
            trial = ys[:n] + ys[n + 1:]
            cost = volume(trial, n - 2, n + 1) - volume(ys, n - 2, n + 2)
            if best_cost is None or cost < best_cost:
                best, best_cost = n, cost
        if best is None:
            break
        ys = ys[:best] + ys[best + 1:]
    # Supports go to quarter blocks, rounded outward so the shell only grows.
    return [(y, np.ceil(ring(ys, n) * 4) / 4) for n, y in enumerate(ys)]


def shell(rings: list[tuple[int, np.ndarray]], k: int) -> tuple[np.ndarray, np.ndarray]:
    """Triangles (n, 3, 3), wound counter-clockwise from outside, and the face
    each belongs to (a side quad's two triangles share one; a cap triangle is
    a face of its own). A face is painted by one camera."""
    pts = [np.column_stack([p[:, 0], np.full(k, float(y)), p[:, 1]])
           for y, h in rings for p in [ring_points(convex(h, k), k)]]
    tris, face, inside = [], [], []
    for a, b in zip(pts, pts[1:]):
        mid = np.concatenate([a, b]).mean(axis=0)
        for i in range(k):
            j = (i + 1) % k
            tris += [[a[i], b[j], a[j]], [a[i], b[i], b[j]]]
            face += [len(face) // 2] * 2
            inside += [mid, mid]
    top, bot = pts[-1], pts[0]
    ct, cb = top.mean(axis=0), bot.mean(axis=0)
    for i in range(k):
        j = (i + 1) % k
        tris += [[ct, top[j], top[i]], [cb, bot[i], bot[j]]]
        face += [max(face) + 1, max(face) + 2]
        inside += [pts[-2].mean(axis=0) if len(pts) > 1 else ct - [0, 1, 0],
                   pts[1].mean(axis=0) if len(pts) > 1 else cb + [0, 1, 0]]
    tris, face, inside = np.array(tris), np.array(face), np.array(inside)
    # Wind outward: each frustum is convex, so the middle of its two rings is
    # inside it (the whole shell's middle is not inside a thin far slab).
    n = np.cross(tris[:, 1] - tris[:, 0], tris[:, 2] - tris[:, 0])
    out = np.einsum("ij,ij->i", n, tris.mean(axis=1) - inside) < 0
    tris[out] = tris[out][:, ::-1]
    keep = np.linalg.norm(n, axis=1) > 1e-9
    return tris[keep], face[keep]


def normals(tris: np.ndarray) -> np.ndarray:
    n = np.cross(tris[:, 1] - tris[:, 0], tris[:, 2] - tris[:, 0])
    return n / np.linalg.norm(n, axis=1, keepdims=True)


FREE = -1


def interior(frame: np.ndarray) -> np.ndarray:
    """Painted pixels with no clear pixel beside them: the sheet's outline is
    the painted ring around the clear, and a turn should not wear it."""
    a = frame[..., 3] > 0
    clear = np.pad(~a, 1, constant_values=True)
    edge = clear[:-2, 1:-1] | clear[2:, 1:-1] | clear[1:-1, :-2] | clear[1:-1, 2:]
    return a & ~edge


def spread(frame: np.ndarray, seed: np.ndarray) -> np.ndarray:
    """Every pixel of the frame given the colour of its nearest `seed` pixel."""
    out = frame.copy()
    have = seed.copy()
    out[~have] = 0
    for _ in range(out.shape[0] * 2):
        if have.all():
            break
        grow = have.copy()
        for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            src = np.roll(np.roll(out, dy, 0), dx, 1)
            ok = np.roll(np.roll(have, dy, 0), dx, 1) & ~grow
            out[ok] = src[ok]
            grow |= ok
        have = grow
    out[..., 3] = 255
    return out


class Paint:
    """What free mode needs of a step's frames: the frames, their interior
    masks and (for `solid`) the interior colours spread to every pixel."""

    def __init__(self, frames, solid: bool):
        self.frames = frames
        self.inner = [interior(f) for f in frames]
        self.solid = solid
        self.spread = [spread(f, m if m.any() else f[..., 3] > 0)
                       for f, m in zip(frames, self.inner)] if solid else None


def paint_free(p: np.ndarray, nrm: np.ndarray, paint: Paint, cams) -> np.ndarray:
    """The free paint of points on a face with normal `nrm`: the most squarely
    facing camera whose frame has an interior pixel where the point lands,
    else one with an outline pixel there. A point no facing camera drew is
    outside the body as they all saw it: `cut` discards it, `solid` gives it
    the most square camera's nearest interior colour, so the shell stays
    whole and the body reads as one piece."""
    frames, inner = paint.frames, paint.inner
    dots = np.array([nrm @ cam.d for cam in cams])
    order = [c for c in np.argsort(-dots) if dots[c] > 1e-6] or [int(np.argmax(dots))]
    out = np.zeros((len(p), 4), np.uint8)
    todo = np.ones(len(p), bool)
    sz = frames[0].shape[0]
    passes = (True,) if paint.solid else (True, False)
    for want_inner in passes:
        for c in order:
            if not todo.any():
                return out
            idx = np.nonzero(todo)[0]
            col, row = cams[c].project(p[idx])
            ok = (col >= 0) & (col < sz) & (row >= 0) & (row < sz)
            ci = np.clip(np.floor(col).astype(int), 0, sz - 1)
            ri = np.clip(np.floor(row).astype(int), 0, sz - 1)
            hit = ok & (inner[c][ri, ci] if want_inner else frames[c][ri, ci, 3] > 0)
            out[idx[hit]] = frames[c][ri[hit], ci[hit]]
            todo[idx[hit]] = False
    if paint.solid and todo.any():
        idx = np.nonzero(todo)[0]
        col, row = cams[order[0]].project(p[idx])
        out[idx] = paint.spread[order[0]][np.clip(np.floor(row).astype(int), 0, sz - 1),
                                          np.clip(np.floor(col).astype(int), 0, sz - 1)]
    return out


# ---------------------------------------------------------------- raster

def raster(tris: np.ndarray, own: int, frames, fills, cams, view: Cam, w: int, h: int,
           scale: int, top: float = 0.0, sun: np.ndarray | None = None) -> np.ndarray:
    """Draw the shell through `view`: back faces culled, depth tested. With
    `own` a frame index this is frame mode (the frame projected from its
    camera, a clear texel discarded with no depth write as the DS's alpha
    test does); with FREE every point takes its free paint."""
    W, H = w * scale, h * scale
    rgba = np.zeros((H, W, 4), np.uint8)
    depth = np.full((H, W), -np.inf)
    n = normals(tris)
    for t, tri in enumerate(tris):
        if n[t] @ view.d <= 1e-9:
            continue
        col, row = view.project(tri)
        x, y = col * scale, (row - top) * scale
        x0, x1 = max(int(np.floor(x.min())), 0), min(int(np.ceil(x.max())), W)
        y0, y1 = max(int(np.floor(y.min())), 0), min(int(np.ceil(y.max())), H)
        if x0 >= x1 or y0 >= y1:
            continue
        px, py = np.meshgrid(np.arange(x0, x1) + 0.5, np.arange(y0, y1) + 0.5)
        (ax, bx, cx), (ay, by, cy) = x, y
        den = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy)
        if abs(den) < 1e-12:
            continue
        l0 = ((by - cy) * (px - cx) + (cx - bx) * (py - cy)) / den
        l1 = ((cy - ay) * (px - cx) + (ax - cx) * (py - cy)) / den
        l2 = 1 - l0 - l1
        inside = (l0 >= -1e-9) & (l1 >= -1e-9) & (l2 >= -1e-9)
        if not inside.any():
            continue
        p = (l0[..., None] * tri[0] + l1[..., None] * tri[1] + l2[..., None] * tri[2])[inside]
        z = p @ view.d
        yy, xx = np.nonzero(inside)
        yy, xx = yy + y0, xx + x0
        nearer = z > depth[yy, xx]
        if own == FREE:
            texel = paint_free(p, n[t], fills, cams)
        else:
            fc, fr = cams[own].project(p)
            f = frames[own]
            sz = f.shape[0]
            ok = (fc >= 0) & (fc < sz) & (fr >= 0) & (fr < sz)
            texel = f[np.clip(np.floor(fr).astype(int), 0, sz - 1),
                      np.clip(np.floor(fc).astype(int), 0, sz - 1)]
            texel[~ok] = 0
        draw = nearer & (texel[:, 3] > 0)
        colour = texel[draw].astype(float)
        if sun is not None:
            colour[:, :3] *= 0.62 + 0.38 * max(float(n[t] @ sun), 0.0)
        rgba[yy[draw], xx[draw]] = np.clip(colour, 0, 255).astype(np.uint8)
        depth[yy[draw], xx[draw]] = z[draw]
    return rgba


def check(tris: np.ndarray, frames, cams) -> list[int]:
    """Pixels each frame's own camera draws differently from the frame."""
    bad = []
    size = frames[0].shape[0]
    for v, cam in enumerate(cams):
        got = raster(tris, v, frames, None, cams, cam, size, size, 1)
        want = frames[v]
        diff = (got[..., 3] > 0) != (want[..., 3] > 0)
        diff |= (want[..., 3] > 0) & np.any(got[..., :3] != want[..., :3], axis=-1)
        bad.append(int(diff.sum()))
    return bad


# ---------------------------------------------------------------- one sheet

class Step:
    """Step s of a sheet: the four facings' frames at that step. A walk
    sheet has four steps; the player's walk-and-run sheet has eight, the
    second sixteen frames laid out as the first (ov5_021EDF24's 4 + facing)."""

    def __init__(self, sheet, step, args):
        self.ids = [16 * (step // 4) + base + step % 4 for _n, base, _y in VIEWS]
        frames = [sheet[i] for i in self.ids]
        r0 = ground_row(sheet, args.pitch, args.foot)
        self.body = body = Body(frames, args.pitch, r0)
        hull = largest_part(carve(body, args.slack))
        self.blocks, self.added = cover(body, hull, args.slack)
        sup = layer_support(body, self.blocks, args.k)
        self.rings = plan_rings(sup, args.k, args.rings)
        self.tris, self.face = shell(self.rings, args.k)
        self.fills = Paint(frames, args.free == "solid")
        self.wrong = check(self.tris, frames, body.cams)


SUN = np.array([-0.45, 0.8, 0.4]) / np.linalg.norm([-0.45, 0.8, 0.4])


def turn(st: Step, yaw: float, pitch: float, scale: int, h: int, top: float) -> Image.Image:
    """The shell turned to `yaw`, painted as the nearest facing's frame would."""
    b = st.body
    # Draw with the body turned rather than the camera, as the game will:
    # the camera stays south and the body's facing picks the frame.
    gap = [abs(((yaw - y + 180) % 360) - 180) for _n, _b, y in VIEWS]
    own = int(np.argmin(gap)) if min(gap) < 1e-6 and abs(pitch - b.pitch) < 1e-6 else FREE
    view = b.cam(yaw, pitch)
    rgba = raster(st.tris, own, b.frames, st.fills, b.cams, view,
                  b.size, h, scale, top, SUN)
    return Image.fromarray(rgba, "RGBA")


def preview(out: Path, name: str, st: Step, scale: int = 6) -> None:
    """Row 1: the frames, then the shell from their cameras (should match).
    Row 2: eight turns under the field camera, lit. Row 3: from low down."""
    b = st.body
    s = b.size
    cell, pad = s * scale, 6
    tall = s + s // 2
    canvas = Image.new("RGBA", (8 * (cell + pad), 2 * (cell + pad) + tall * scale + pad),
                       (96, 168, 96, 255))
    for v in range(4):
        f = Image.fromarray(b.frames[v], "RGBA").resize((cell, cell), Image.NEAREST)
        canvas.alpha_composite(f, (v * (cell + pad), 0))
        got = raster(st.tris, v, b.frames, st.fills, b.cams, b.cams[v], s, s, scale)
        canvas.alpha_composite(Image.fromarray(got, "RGBA"), ((4 + v) * (cell + pad), 0))
    for i, yaw in enumerate(range(0, 360, 45)):
        canvas.alpha_composite(turn(st, yaw, b.pitch, scale, s, 0), (i * (cell + pad), cell + pad))
        canvas.alpha_composite(turn(st, yaw, max(b.pitch - 40.0, 0.0), scale, tall, -s // 2),
                               (i * (cell + pad), 2 * (cell + pad)))
    canvas.convert("RGB").save(out / ("%s.png" % name))
    gif = []
    for yaw in range(0, 360, 10):
        im = turn(st, yaw, b.pitch, scale, s, 0)
        gif.append(Image.alpha_composite(Image.new("RGBA", im.size, (96, 168, 96, 255)), im).convert("P"))
    gif[0].save(out / ("%s-turn.gif" % name), save_all=True, append_images=gif[1:], duration=70, loop=0)


def pack(steps: list[Step], args, size: int, r0: float) -> bytes:
    rmax = max(len(st.rings) for st in steps)
    out = bytearray(b"S3D1")
    out += struct.pack("<BBBBhh", args.k, len(steps), size, rmax,
                       int(round(args.pitch * 256)), int(round(r0 * 256)))
    for st in steps:
        out += struct.pack("<B", len(st.rings))
        for y, h in st.rings:
            q = np.clip(np.round(h * 4), 0, 255).astype(np.uint8)
            out += struct.pack("<B", y) + q.tobytes()
    return bytes(out)


def write_obj(path: Path, st: Step, own: int, sheet_png: str, nframes: int) -> None:
    """One frame's shell for an outside viewer, UVs into the sheet image."""
    b = st.body
    lines = ["mtllib %s" % path.with_suffix(".mtl").name, "usemtl sheet"]
    vt = []
    for t, tri in enumerate(st.tris):
        col, row = b.cams[own].project(tri)
        f = st.ids[own]
        for p, c, r in zip(tri, col, row):
            lines.append("v %.4f %.4f %.4f" % tuple(p / b.size))
            vt.append("vt %.6f %.6f" % (c / b.size, 1 - (f * b.size + r) / (nframes * b.size)))
    lines += vt
    for t in range(len(st.tris)):
        a = 3 * t + 1
        lines.append("f %d/%d %d/%d %d/%d" % (a, a, a + 1, a + 1, a + 2, a + 2))
    path.write_text("\n".join(lines) + "\n")
    path.with_suffix(".mtl").write_text("newmtl sheet\nKd 1 1 1\nmap_Kd %s\nmap_d %s\n"
                                        % (sheet_png, sheet_png))


def do_sheet(path: Path, out: Path, args, sheet: np.ndarray | None = None,
             name: str | None = None) -> dict:
    sheet = load_sheet(path) if sheet is None else sheet
    name = path.stem if name is None else name
    if sheet.shape[0] not in (16, 32):
        die("%s: %d frames; only walk (16) and walk-and-run (32) sheets are carved" % (path, sheet.shape[0]))
    steps = [Step(sheet, s, args) for s in range(sheet.shape[0] // 4)]
    r0 = steps[0].body.r0
    blob = pack(steps, args, sheet.shape[1], r0)
    (out / (name + ".s3d")).write_bytes(blob)
    args.shells_out = blob
    if not args.no_preview:
        preview(out, name, steps[0])
    if args.obj:
        png = name + "-sheet.png"
        Image.fromarray(sheet.reshape(-1, sheet.shape[2], 4), "RGBA").save(out / png)
        for v, (vn, _b, _y) in enumerate(VIEWS):
            write_obj(out / ("%s-s0-%s.obj" % (name, vn)), steps[0], v, png, sheet.shape[0])
    rec = {"sheet": name, "bytes": len(blob), "steps": [
        {"blocks": int(st.blocks.sum()), "covered": st.added, "rings": len(st.rings),
         "triangles": len(st.tris), "wrong": st.wrong} for st in steps]}
    print("%-24s %4d bytes  tris %s  wrong %s" % (
        name, len(blob), [len(st.tris) for st in steps], [sum(st.wrong) for st in steps]), flush=True)
    return rec


def carve_member(args, item):
    name, sheet, key = item
    rec = do_sheet(args.src, args.out, args, sheet, name)
    rec["key"] = "%08x" % key
    return rec, args.shells_out


def main(argv: list[str]) -> int:
    ap = argparse.ArgumentParser(prog="sprite3d.py")
    sub = ap.add_subparsers(dest="cmd", required=True)
    for cmd in ("carve", "batch", "rom"):
        p = sub.add_parser(cmd)
        p.add_argument("src", type=Path)
        p.add_argument("--out", type=Path, required=True)
        p.add_argument("--pitch", type=float, default=FIELD_PITCH)
        p.add_argument("--foot", type=float, default=3.0)
        p.add_argument("--slack", type=int, default=1)
        p.add_argument("--k", type=int, default=8)
        p.add_argument("--rings", type=int, default=9)
        p.add_argument("--free", choices=("solid", "cut"), default="solid")
        p.add_argument("--obj", action="store_true")
        p.add_argument("--no-preview", action="store_true")
        p.add_argument("--limit", type=int, default=0)
        p.add_argument("--member", type=int, action="append", default=[])
        p.add_argument("--jobs", type=int, default=1)
        p.add_argument("--package", type=Path,
                       help="rom: also write the sprite3d package here")
        p.add_argument("--with", dest="others", type=Path, action="append", default=[],
                       help="rom: also carve the mmodel members this package appends")
    args = ap.parse_args(argv)
    args.out.mkdir(parents=True, exist_ok=True)
    if args.cmd == "rom":
        sys.path.insert(0, str(Path(__file__).resolve().parent))
        import portlooks
        rom = portlooks.NitroRom(args.src)
        members = [("%04d" % m, blob) for m, blob in enumerate(rom.members("data/mmodel/mmodel.narc"))
                   if not args.member or m in args.member]
        for pkg in args.others:
            d = pkg / ".cooked" / "narc" / "data" / "mmodel" / "mmodel.narc"
            for f in sorted(d.glob("*"), key=lambda f: int(f.name) if f.name.isdigit() else -1):
                if f.name.isdigit():
                    members.append(("%s-%s" % (pkg.name, f.name), f.read_bytes()))
        todo, seen = [], set()
        for name, blob in members:
            sheet = sheet_from_nsbtx(blob)
            if sheet is None or sheet_key(blob) in seen:
                continue
            seen.add(sheet_key(blob))
            todo.append((name, sheet, sheet_key(blob)))
        if args.limit:
            todo = todo[:args.limit]
        if args.jobs > 1:
            import multiprocessing
            with multiprocessing.Pool(args.jobs) as pool:
                done = pool.starmap(carve_member, [(args, t) for t in todo])
        else:
            done = [carve_member(args, t) for t in todo]
        recs = [rec for rec, _blob in done]
        shells = {int(rec["key"], 16): blob for rec, blob in done}
        if args.package:
            write_package(args.package, shells)
            print("sprite3d: %d shells into %s" % (len(shells), args.package))
    elif args.cmd == "carve":
        recs = [do_sheet(args.src, args.out, args)]
    else:
        paths = sorted(p for p in args.src.rglob("*.png") if Image.open(p).size in ((32, 512), (32, 1024)))
        if args.limit:
            paths = paths[:args.limit]
        recs = [do_sheet(p, args.out, args) for p in paths]
    (args.out / "report.json").write_text(json.dumps(recs, indent=1))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
