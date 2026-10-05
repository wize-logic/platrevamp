#!/usr/bin/env python3
"""portxymodel.py -- a Pokemon X/Y model, as the pokex tooling exports it, made
into a Gen 4/5 one: NSBMD (with its TEX0) plus one animation file per clip and
kind, written by modelkit.

    pokex$ tools/pkmodel.py export pikachu -o pikachu.glb
    portxymodel.py pikachu.glb -o out/          # out/pikachu.nsbmd, out/anims/pikachu/*
    portxymodel.py pikachu.glb -o out/ --clips 'ba10_*,face*' --tris 600
    portxymodel.py pikachu.glb -o PKG/ --species 25   # + PKG/battle3d/25.*

IN A BATTLE. With --species, the model and its battle motions are also written
under the output directory as battle3d/<species>.nsbmd, <species>.nsbca (the
idle) and <species>.<role>.nsbca for each role X has a clip for (BATTLE_ROLES:
the landing, a physical and a special attack, a hit, the faint), so keep those
clips (the default --clips keeps everything). The model's box becomes its idle
pose's, and <species>.fit holds that pose's picture on screen from either side
(turned and tilted as the client draws it), which the client fits to the size
of the species' own battle sprite. Make that directory a package (a mod.toml
and a .cooked/digest of `v1 cbf29ce484222325`, as an empty package's) and name
it in PC_MODS: the client draws that species as the model in place of its
battle sprite (mmo/mods/platrevamp/src/platrevamp_battle3d.c), front or back.

The 3DS model is a different machine's: thousands of triangles, several
256-pixel textures with normal maps, combiner shading and UV-scrolled faces.
The DS draws 2048 polygons a frame for the whole scene and holds 512 KiB of
texture, so the model is brought to what a retail DS game spends on one 3D
Pokemon. Measured on Platinum's title-screen Giratina
(res/graphics/title_screen/giratina.nsbmd, `modelkit info -v`): 876 polygons,
a 128x256 and a 32x32 texture, both 16-colour palettes. The defaults are its
budgets, --tris 900 and --texels 32768, but 256-colour palettes (--texfmt
pal256): X's art has more shades than 16, and with 16 a Pikachu's red cheeks
merge into its yellow and a Bidoof's grey muzzle into its purple mouth.

WHAT HAPPENS TO WHAT

  geometry    sub-meshes are merged per material and mesh group (the 3DS splits
              them at 20 bones; modelkit re-batches at the DS's 31 matrix
              slots), then simplified by quadric half-edge collapse: a vertex
              only ever moves onto a neighbour, so every surviving vertex keeps
              its own UV, colour and skin weights exactly. UV/normal seams
              collapse only along themselves; open borders stay. The budget is
              shared by triangle count, and a part under 48 triangles (eyes,
              mouth) is kept whole. TANGENT goes: the DS has no normal maps.
  textures    only each material's base colour (texture unit 0) is kept --
              normal, ID, "Inc" and dummy maps have no DS stage. The largest
              side is halved until the whole set fits --texels, and each image
              is tagged with --texfmt for modelkit's encoder.
  scale       pkmodel's units are centimetres; one metre becomes one tile (16
              units), so a Pikachu stands knee-high to the player. --height
              sets the model's rest height in game units instead.
  mesh groups the 3DS hides and shows whole mesh groups (a tail variant, a
              mega stone); each becomes a G3D node the shapes hang off, with
              the group's default visibility. A group no kept clip ever shows
              is left out.
  clips       joint tracks are copied (translations scaled); a clip's per-frame
              UV translation of texture unit 0 (blinking eyes, mouths, scrolled
              bodies) becomes a KHR_texture_transform offset track, and its
              mesh-group visibility a KHR_node_visibility track, which modelkit
              writes as NSBTA and NSBVA. A clip with no joint motion (the face
              clips) writes no NSBCA. Material-constant tracks have no DS
              equivalent and are dropped.

Every step reports what it kept, and the result is read back with `modelkit
info` and held to the budgets.

This is the prototype. What ships is its C port, mmo/xymodel/xy_convert.c, run
by the launcher on the player's own cartridge (docs/XYMODELS.md), which has
since learned what a sweep of every species needed: a 64-node joint cap,
shareable blend weights and joint-ordered triangles for the 64-shape limit,
simplification through open borders and double-sided surfaces, flames and the
dummy-texture glow overlays. Use this one to look at a single model.
"""
from __future__ import annotations

import argparse
import fnmatch
import heapq
import io
import json
import os
import struct
import subprocess
import sys
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
MODELKIT = ROOT / "build" / "modelkit"

TILE = 16.0            # game units per tile
CM_TO_UNITS = TILE / 100.0
KEEP_WHOLE = 48        # parts this small are not simplified
DS_POLYS = 2048        # the DS's polygon RAM, per frame, whole scene
NNS_MAX = 64           # NNS_G3D_SIZE_JNT/MAT/SHP_MAX
# battle roles (mmo/mods/platrevamp/src/platrevamp_battle3d.c) and the X battle clip
# each takes: the first kept clip whose name starts so
BATTLE_ROLES = (("", "ba10_wait"), ("land", "ba01_land"), ("physical", "ba20_buturi"),
                ("special", "ba21_tokusyu"), ("hit", "ba30_damage"), ("faint", "ba41_down"))

CT = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16,
      5125: np.uint32, 5126: np.float32}
NCOMP = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}
NORM = {5121: 255.0, 5123: 65535.0, 5120: 127.0, 5122: 32767.0}


def die(msg: str) -> None:
    sys.exit("portxymodel: " + msg)


# ----------------------------------------------------------------- glTF io
class Gltf:
    def __init__(self, path: Path):
        b = path.read_bytes()
        if b[:4] != b"glTF":
            die("%s: not a .glb (export with -o NAME.glb)" % path)
        n = struct.unpack_from("<I", b, 12)[0]
        self.j = json.loads(b[20:20 + n])
        o = 20 + n
        o += (-o) % 4
        bl = struct.unpack_from("<I", b, o)[0]
        self.bin = b[o + 8:o + 8 + bl]

    def view(self, vi: int) -> bytes:
        v = self.j["bufferViews"][vi]
        o = v.get("byteOffset", 0)
        return self.bin[o:o + v["byteLength"]]

    def acc(self, ai: int) -> np.ndarray:
        a = self.j["accessors"][ai]
        if "sparse" in a:
            die("accessor %d: sparse accessors are not read" % ai)
        dt = np.dtype(CT[a["componentType"]])
        nc = NCOMP[a["type"]]
        v = self.j["bufferViews"][a["bufferView"]]
        o = v.get("byteOffset", 0) + a.get("byteOffset", 0)
        stride = v.get("byteStride", 0) or dt.itemsize * nc
        rows = np.ndarray((a["count"], nc), dt, self.bin, o, (stride, dt.itemsize))
        out = rows.copy()
        if a.get("normalized"):
            out = out.astype(np.float32) / NORM[a["componentType"]]
        return out


class Writer:
    def __init__(self):
        self.bin = bytearray()
        self.views: list[dict] = []
        self.accs: list[dict] = []

    def blob(self, data: bytes) -> int:
        self.bin += b"\0" * ((-len(self.bin)) % 4)
        self.views.append({"buffer": 0, "byteOffset": len(self.bin), "byteLength": len(data)})
        self.bin += data
        return len(self.views) - 1

    def acc(self, arr: np.ndarray, kind: str | None = None, minmax: bool = False) -> int:
        arr = np.ascontiguousarray(arr)
        ct = {np.dtype(np.float32): 5126, np.dtype(np.uint16): 5123,
              np.dtype(np.uint8): 5121, np.dtype(np.uint32): 5125}[arr.dtype]
        if arr.ndim == 1:
            arr = arr[:, None]
        nc = arr.shape[1]
        kind = kind or {1: "SCALAR", 2: "VEC2", 3: "VEC3", 4: "VEC4", 16: "MAT4"}[nc]
        a = {"bufferView": self.blob(arr.tobytes()), "componentType": ct,
             "count": int(arr.shape[0]), "type": kind}
        if minmax:
            a["min"] = arr.min(0).tolist()
            a["max"] = arr.max(0).tolist()
        self.accs.append(a)
        return len(self.accs) - 1

    def write(self, j: dict, path: Path) -> None:
        j["bufferViews"] = self.views
        j["accessors"] = self.accs
        self.bin += b"\0" * ((-len(self.bin)) % 4)
        j["buffers"] = [{"byteLength": len(self.bin)}]
        js = json.dumps(j, separators=(",", ":")).encode()
        js += b" " * ((-len(js)) % 4)
        out = struct.pack("<III", 0x46546C67, 2, 12 + 8 + len(js) + 8 + len(self.bin))
        out += struct.pack("<II", len(js), 0x4E4F534A) + js
        out += struct.pack("<II", len(self.bin), 0x004E4942) + bytes(self.bin)
        path.write_bytes(out)


# ------------------------------------------------------------ simplifier
ATTRS = ("POSITION", "NORMAL", "TEXCOORD_0", "JOINTS_0", "WEIGHTS_0")


def dedupe(at: dict, tri: np.ndarray):
    """Vertices identical in every attribute become one, so a wedge count is
    honest about seams."""
    rows = np.concatenate([at[k].astype(np.float64).reshape(len(at["POSITION"]), -1)
                           for k in at], 1)
    _, first, inv = np.unique(rows.round(6), axis=0, return_index=True, return_inverse=True)
    return {k: v[first] for k, v in at.items()}, inv.reshape(-1)[tri]


def simplify(at: dict, tri: np.ndarray, target: int, njoints: int):
    """Quadric half-edge collapse down to `target` triangles (or as far as the
    seams and borders allow). Returns (attributes, triangles)."""
    at, tri = dedupe(at, tri)
    P = at["POSITION"].astype(np.float64)
    # wedge -> position id
    _, pid = np.unique(P.round(5), axis=0, return_inverse=True)
    pid = pid.reshape(-1)
    npid = int(pid.max()) + 1
    pos = np.zeros((npid, 3))
    pos[pid] = P
    W = np.zeros((npid, njoints))
    share = np.bincount(pid, minlength=npid)[pid]
    for k in range(4):
        np.add.at(W, (pid, at["JOINTS_0"][:, k]), at["WEIGHTS_0"][:, k] / share)
    tris = [list(t) for t in tri]
    alive = [True] * len(tris)
    T: list[set] = [set() for _ in range(npid)]
    for ti, t in enumerate(tris):
        for w in t:
            T[pid[w]].add(ti)

    def tpids(ti):
        return [pid[w] for w in tris[ti]]

    # quadrics
    Q = np.zeros((npid, 4, 4))
    for ti, t in enumerate(tris):
        a, b, c = (pos[pid[w]] for w in t)
        n = np.cross(b - a, c - a)
        ar = np.linalg.norm(n)
        if ar < 1e-12:
            continue
        n /= ar
        p = np.append(n, -n.dot(a))
        K = np.outer(p, p) * ar
        for w in t:
            Q[pid[w]] += K
    # open borders: a vertical plane through each border edge, heavily weighted
    edges: dict = {}
    for ti, t in enumerate(tris):
        for k in range(3):
            e = tuple(sorted((pid[t[k]], pid[t[(k + 1) % 3]])))
            edges.setdefault(e, []).append(ti)
    border = np.zeros(npid, bool)
    for (a, b), ts in edges.items():
        if len(ts) == 1:
            border[a] = border[b] = True
            t = tris[ts[0]]
            n = np.cross(*(pos[pid[w]] - pos[pid[t[0]]] for w in t[1:]))
            e = pos[b] - pos[a]
            m = np.cross(e, n)
            ln = np.linalg.norm(m)
            if ln < 1e-12:
                continue
            m /= ln
            p = np.append(m, -m.dot(pos[a]))
            K = np.outer(p, p) * 1e3 * e.dot(e)
            Q[a] += K
            Q[b] += K
    scale = float(np.ptp(pos, 0).max()) or 1.0
    ver = [0] * npid
    live = len(tris)

    def nbrs(a):
        s = set()
        for ti in T[a]:
            s.update(tpids(ti))
        s.discard(a)
        return s

    def cost(a, b):
        if border[a]:
            return None
        v = np.append(pos[b], 1.0)
        q = float(v @ (Q[a] + Q[b]) @ v)
        d = W[a] - W[b]
        e = pos[a] - pos[b]
        return q + 0.5 * float(d.dot(d)) * float(e.dot(e)) + 1e-9 * float(e.dot(e)) / scale

    heap = []

    def push(a):
        for b in nbrs(a):
            c = cost(a, b)
            if c is not None:
                heapq.heappush(heap, (c, a, b, ver[a], ver[b]))

    for a in range(npid):
        push(a)

    def try_collapse(a, b):
        shared = [ti for ti in T[a] if b in tpids(ti)]
        if not shared:
            return False
        # link condition: the edge is manifold
        if len(nbrs(a) & nbrs(b)) != len(shared):
            return False
        # each wedge of a maps to b's wedge in a triangle they share
        wm = {}
        for ti in shared:
            t = tris[ti]
            wa = next(w for w in t if pid[w] == a)
            wb = next(w for w in t if pid[w] == b)
            if wm.get(wa, wb) != wb:
                return False
            wm[wa] = wb
        for ti in T[a]:
            for w in tris[ti]:
                if pid[w] == a and w not in wm:
                    return False
        # no fold-over or sliver
        for ti in T[a]:
            if ti in shared:
                continue
            p = [pos[x] for x in tpids(ti)]
            n0 = np.cross(p[1] - p[0], p[2] - p[0])
            q = [pos[b] if x == a else pos[x] for x in tpids(ti)]
            n1 = np.cross(q[1] - q[0], q[2] - q[0])
            l0, l1 = np.linalg.norm(n0), np.linalg.norm(n1)
            if l1 < 1e-12 or (l0 > 1e-12 and n0.dot(n1) < 0.3 * l0 * l1):
                return False
        nonlocal live
        for ti in list(T[a]):
            if ti in shared:
                alive[ti] = False
                live -= 1
                for x in set(tpids(ti)):
                    T[x].discard(ti)
            else:
                tris[ti] = [wm[w] if pid[w] == a else w for w in tris[ti]]
                T[b].add(ti)
        T[a].clear()
        Q[b] += Q[a]
        return True

    while live > target and heap:
        c, a, b, va, vb = heapq.heappop(heap)
        if va != ver[a] or vb != ver[b] or not T[a] or not T[b]:
            continue
        if not try_collapse(a, b):
            continue
        ver[a] += 1
        touched = nbrs(b) | {b}
        for x in touched:
            ver[x] += 1
        for x in touched:
            push(x)
    kept = np.array([t for t, ok in zip(tris, alive) if ok], np.int64).reshape(-1, 3)
    used, inv = np.unique(kept, return_inverse=True)
    return {k: v[used] for k, v in at.items()}, inv.reshape(-1, 3)


# --------------------------------------------------------------- textures
def fit_textures(imgs: dict, budget: int) -> dict:
    """Halve the image that has kept the most of its texels (the largest on a
    tie) until the set fits, so texel density stays even across the model."""
    size = {k: list(im.size) for k, im in imgs.items()}
    full = {k: im.size[0] * im.size[1] for k, im in imgs.items()}
    while sum(w * h for w, h in size.values()) > budget:
        k = max(size, key=lambda k: (size[k][0] * size[k][1] / full[k], size[k][0] * size[k][1]))
        w, h = size[k]
        if max(w, h) <= 8:
            break
        if w >= h:
            size[k][0] = max(8, w // 2)
        else:
            size[k][1] = max(8, h // 2)
    return {k: (im if list(im.size) == size[k] else im.resize(tuple(size[k]), Image.LANCZOS))
            for k, im in imgs.items()}


# ------------------------------------------------------------------- main
def quat_mat(q) -> np.ndarray:
    x, y, z, w = q
    return np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                     [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                     [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])


def posed_points(g: Gltf, parts: dict, k: float, clip: dict | None) -> np.ndarray:
    """The kept geometry's vertices in the pose `clip` holds at its first
    frame (the rest pose without one), in game units."""
    j = g.j
    nodes = j["nodes"]
    trs = {}
    for i, n in enumerate(nodes):
        trs[i] = [np.array(n.get("translation", [0, 0, 0]), float) * k,
                  np.array(n.get("rotation", [0, 0, 0, 1]), float),
                  np.array(n.get("scale", [1, 1, 1]), float)]
    if clip is not None:
        for ch in clip["channels"]:
            t = ch["target"]
            if "node" not in t or t.get("path") not in ("translation", "rotation", "scale"):
                continue
            v = g.acc(clip["samplers"][ch["sampler"]]["output"])[0].astype(float)
            trs[t["node"]][("translation", "rotation", "scale").index(t["path"])] = \
                v * k if t["path"] == "translation" else v
    parent = {c: i for i, n in enumerate(nodes) for c in n.get("children", [])}
    world = {}

    def w(i):
        if i not in world:
            t, r, sc = trs[i]
            m = np.eye(4)
            m[:3, :3] = quat_mat(r) * sc
            m[:3, 3] = t
            world[i] = w(parent[i]) @ m if i in parent else m
        return world[i]
    skin = j["skins"][0]
    ibm = g.acc(skin["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1).copy()
    ibm[:, :3, 3] *= k
    mats = np.stack([w(x) @ ibm[q] for q, x in enumerate(skin["joints"])])
    pts = []
    for at, _tri in parts.values():
        p = np.c_[at["POSITION"].astype(float), np.ones(len(at["POSITION"]))]
        out = np.zeros((len(p), 3))
        for c in range(4):
            m = mats[at["JOINTS_0"][:, c].astype(int)]
            out += at["WEIGHTS_0"][:, c:c + 1] * np.einsum("nij,nj->ni", m, p)[:, :3]
        pts.append(out)
    return np.concatenate(pts)


# The turn and tilt mmo/mods/platrevamp/src/platrevamp_battle3d.c draws a battler
# with (B3D_YAW_FRONT/BACK, B3D_PITCH, in the DS's 65536ths of a turn), and
# its rotation as NitroSDK builds it: MTX_RotY33 then MTX_RotX33, concatenated,
# applied to row vectors.
B3D_YAW = {"front": -0x1400, "back": 0x8000 - 0x1400}
B3D_PITCH = 0x0B00


def nitro_rot(yaw: int, pitch: int) -> np.ndarray:
    a, b = yaw * 2 * np.pi / 65536, pitch * 2 * np.pi / 65536
    ry = np.array([[np.cos(a), 0, -np.sin(a)], [0, 1, 0], [np.sin(a), 0, np.cos(a)]])
    rx = np.array([[1, 0, 0], [0, np.cos(b), np.sin(b)], [0, -np.sin(b), np.cos(b)]])
    return ry @ rx


def set_model_box(path: Path, lo, hi) -> None:
    """Write (lo, hi) as model 0's box in an NSBMD's MDL0 info block."""
    b = bytearray(path.read_bytes())
    nblk = struct.unpack_from("<H", b, 14)[0]
    for i in range(nblk):
        blk = struct.unpack_from("<I", b, 16 + 4 * i)[0]
        if b[blk:blk + 4] != b"MDL0":
            continue
        d = blk + 8
        ofs_entry = struct.unpack_from("<H", b, d + 6)[0]
        mdl = blk + struct.unpack_from("<I", b, d + ofs_entry + 4)[0]
        info = mdl + 20
        ext = max(np.abs(lo).max(), np.abs(hi - lo).max())
        bps = 1.0
        while ext / bps >= 7.99:
            bps *= 2
        while bps > 1 / 64 and ext / (bps / 2) < 7.99:
            bps /= 2
        vals = list(lo) + list(hi - lo)
        struct.pack_into("<6h", b, info + 24, *[int(round(v / bps * 4096)) for v in vals])
        struct.pack_into("<ii", b, info + 36, int(round(bps * 4096)), int(round(4096 / bps)))
        path.write_bytes(bytes(b))
        return
    die("%s: no MDL0 block" % path)


def offset_of(coord: dict, t) -> list[float]:
    """pkmodel's KHR_texture_transform offset for an H3D Maya coordinate with
    translation t (pkmodel gltf.texture_transform, rotation 0)."""
    sx, sy = coord["scale"]
    return [-sx * t[0], 1.0 - sy + sy * t[1]]


def main(argv: list[str]) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0],
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("glb", type=Path, help="a pkmodel export (.glb)")
    ap.add_argument("-o", "--out", type=Path, required=True, help="output directory")
    ap.add_argument("--name", help="model name (default: the glb's stem)")
    ap.add_argument("--tris", type=int, default=900, help="triangle budget (900)")
    ap.add_argument("--texels", type=int, default=32768, help="texture budget in texels (32768)")
    ap.add_argument("--texfmt", default="pal256", help="modelkit texture format (pal256)")
    ap.add_argument("--height", type=float, help="rest height in game units (default: 1 m = 16)")
    ap.add_argument("--clips", default="*", help="comma-separated clip name globs to keep (*)")
    ap.add_argument("--keep-gltf", action="store_true", help="also keep the DS-ready .glb")
    ap.add_argument("--species", type=int, help="also write battle3d/<species>.nsbmd/.nsbca")
    o = ap.parse_args(argv)

    g = Gltf(o.glb)
    j = g.j
    name = o.name or o.glb.stem
    nodes = j["nodes"]
    root_ex = nodes[0].get("extras", {})
    groups = root_ex.get("meshNodes", [])
    groups_vis = dict(zip(groups, root_ex.get("meshNodesVisible", [True] * len(groups))))
    globs = [s.strip() for s in o.clips.split(",") if s.strip()]
    clips = [a for a in j.get("animations", [])
             if any(fnmatch.fnmatch(a.get("name", ""), p) for p in globs)]

    # which groups anything shows
    shown = {k for k, v in groups_vis.items() if v}
    for a in clips:
        for k, v in a.get("extras", {}).get("visibility", {}).items():
            if k in groups_vis and any(v):
                shown.add(k)

    # ---- scale
    P_all = []
    meshnodes = [i for i, n in enumerate(nodes) if "mesh" in n]
    for i in meshnodes:
        for p in j["meshes"][nodes[i]["mesh"]]["primitives"]:
            P_all.append(g.acc(p["attributes"]["POSITION"]))
    P_all = np.concatenate(P_all)
    rest_h = float(P_all[:, 1].max() - min(0.0, P_all[:, 1].min()))
    k = (o.height / rest_h) if o.height else CM_TO_UNITS
    print("portxymodel: %s, %d cm tall at rest -> %.1f game units (x%.4f)"
          % (name, round(rest_h), rest_h * k, k))

    # ---- geometry: merge per (group, material, skin)
    parts: dict = {}
    dropped = 0
    for i in meshnodes:
        n = nodes[i]
        grp = n.get("extras", {}).get("meshNode", "")
        if groups and grp not in shown:
            dropped += sum(g.acc(p["indices"]).size // 3 for p in j["meshes"][n["mesh"]]["primitives"])
            continue
        for p in j["meshes"][n["mesh"]]["primitives"]:
            if p.get("mode", 4) != 4:
                die("mesh %s: only triangle lists are read" % n.get("name"))
            key = (grp, p["material"], n.get("skin", -1))
            at = {}
            for a in ATTRS:
                if a in p["attributes"]:
                    at[a] = g.acc(p["attributes"][a])
            if "JOINTS_0" not in at:
                die("mesh %s: unskinned meshes are not read" % n.get("name"))
            at["JOINTS_0"] = at["JOINTS_0"].astype(np.uint16)
            at["POSITION"] = at["POSITION"] * k
            tri = g.acc(p["indices"]).reshape(-1, 3).astype(np.int64)
            parts.setdefault(key, []).append((at, tri))
    merged = {}
    for key, lst in parts.items():
        names = lst[0][0].keys()
        if any(set(a.keys()) != set(names) for a, _ in lst):
            die("part %s: sub-meshes differ in attributes" % (key,))
        base = 0
        at = {a: [] for a in names}
        tris = []
        for a, t in lst:
            for nm in names:
                at[nm].append(a[nm])
            tris.append(t + base)
            base += len(a["POSITION"])
        merged[key] = ({nm: np.concatenate(v) for nm, v in at.items()}, np.concatenate(tris))
    total = sum(len(t) for _, t in merged.values())
    big = sum(len(t) for _, t in merged.values() if len(t) > KEEP_WHOLE)
    small = total - big
    # the ratio whose floored targets fill the budget
    sizes = [len(t) for _, t in merged.values() if len(t) > KEEP_WHOLE]
    lo, hi = 0.0, 1.0
    for _ in range(40):
        mid = (lo + hi) / 2
        if small + sum(max(KEEP_WHOLE, int(round(n * mid))) for n in sizes) > o.tris:
            hi = mid
        else:
            lo = mid
    ratio = lo
    njoints = len(j["skins"][0]["joints"]) if j.get("skins") else 1
    out_parts = {}
    # largest part last: it takes whatever the others could not give up
    order = sorted(merged, key=lambda key: len(merged[key][1]))
    for key in order:
        at, tri = merged[key]
        tgt = len(tri) if len(tri) <= KEEP_WHOLE else max(KEEP_WHOLE, int(round(len(tri) * ratio)))
        if key == order[-1] and len(tri) > KEEP_WHOLE:
            tgt = max(KEEP_WHOLE, o.tris - sum(len(t) for _, t in out_parts.values()))
        at2, tri2 = simplify(at, tri, tgt, njoints)
        out_parts[key] = (at2, tri2)
        mat = j["materials"][key[1]]["name"]
        print("portxymodel:   %-10s %-14s %5d -> %4d triangles" % (mat, key[0][10:] or "-", len(tri), len(tri2)))
    got = sum(len(t) for _, t in out_parts.values())
    print("portxymodel: %d -> %d triangles (budget %d)%s"
          % (total, got, o.tris, ", %d in hidden groups left out" % dropped if dropped else ""))

    # ---- new glTF
    w = Writer()
    nj: dict = {"asset": {"version": "2.0", "generator": "portxymodel"},
                "extensionsUsed": ["KHR_texture_transform", "KHR_animation_pointer",
                                   "KHR_node_visibility"],
                "scene": 0}
    # skeleton nodes (everything that is not a mesh node), translations scaled;
    # a joint no kept vertex is weighted to, with no weighted joint under it,
    # moves nothing that is drawn and goes: NitroSystem holds 64 joints
    parent = {c: i for i, n in enumerate(nodes) for c in n.get("children", [])}
    skin_joints = j["skins"][0]["joints"] if j.get("skins") else []
    weighted = set()
    for at, _tri in out_parts.values():
        jw = at["JOINTS_0"][at["WEIGHTS_0"] > 0]
        weighted.update(skin_joints[x] for x in np.unique(jw))
    needed = set()
    for x in weighted:
        while x is not None and x not in needed:
            needed.add(x)
            x = parent.get(x)
    keep = [i for i, n in enumerate(nodes) if "mesh" not in n
            and (i in needed or i not in skin_joints and i in parent.values() or i not in parent)]
    pruned = sum(1 for i, n in enumerate(nodes) if "mesh" not in n) - len(keep)
    if pruned:
        print("portxymodel: %d joint(s) carry no kept vertex and go" % pruned)
    remap = {old: new for new, old in enumerate(keep)}
    nn = []
    for old in keep:
        n = dict(nodes[old])
        n.pop("extras", None)
        if "translation" in n:
            n["translation"] = [x * k for x in n["translation"]]
        if "children" in n:
            n["children"] = [remap[c] for c in n["children"] if c in remap]
            if not n["children"]:
                del n["children"]
        nn.append(n)
    roots = [remap[r] for r in j["scenes"][j.get("scene", 0)]["nodes"] if r in remap]
    # mesh-group nodes under the model root
    gnode = {}
    for grp in groups:
        if grp not in shown:
            continue
        short = grp.split("_", 2)[2] if grp.count("_") >= 2 else grp
        n = {"name": short[:16]}
        if not groups_vis.get(grp, True):
            n["extensions"] = {"KHR_node_visibility": {"visible": False}}
        gnode[grp] = len(nn)
        nn.append(n)
        nn[roots[0]].setdefault("children", []).append(gnode[grp])
    # skin
    skins = []
    joint_remap = {}
    for s in j.get("skins", []):
        ibm = g.acc(s["inverseBindMatrices"]).reshape(-1, 4, 4).copy()
        ibm[:, 3, :3] *= k   # column-major: translation is the 4th column
        kept = [q for q, x in enumerate(s["joints"]) if x in remap]
        joint_remap = {q: n for n, q in enumerate(kept)}
        ibm = ibm[kept]
        skins.append({"joints": [remap[s["joints"][q]] for q in kept],
                      "inverseBindMatrices": w.acc(ibm.reshape(-1, 16).astype(np.float32), "MAT4")})
        if "skeleton" in s and s["skeleton"] in remap:
            skins[-1]["skeleton"] = remap[s["skeleton"]]
    # textures: base colour only
    used_tex = sorted({j["materials"][key[1]].get("pbrMetallicRoughness", {})
                       .get("baseColorTexture", {}).get("index", -1) for key in out_parts} - {-1})
    imgs = {}
    for t in used_tex:
        src = j["textures"][t]["source"]
        if src not in imgs:
            imgs[src] = Image.open(io.BytesIO(g.view(j["images"][src]["bufferView"]))).convert("RGBA")
    before = sum(im.size[0] * im.size[1] for im in imgs.values())
    fitted = fit_textures(imgs, o.texels)
    img_new, tex_new = {}, {}
    nj["images"], nj["textures"], nj["samplers"] = [], [], []
    for src, im in fitted.items():
        b = io.BytesIO()
        im.save(b, "PNG")
        nj["images"].append({"name": j["images"][src].get("name", "img%d" % src)[:16],
                             "mimeType": "image/png", "bufferView": w.blob(b.getvalue()),
                             "extras": {"nitro": {"format": o.texfmt}}})
        img_new[src] = len(nj["images"]) - 1
        print("portxymodel:   texture %-18s %dx%d -> %dx%d %s"
              % (j["images"][src].get("name"), *imgs[src].size, *im.size, o.texfmt))
    print("portxymodel: textures %d -> %d texels (budget %d)"
          % (before, sum(im.size[0] * im.size[1] for im in fitted.values()), o.texels))
    for t in used_tex:
        tx = j["textures"][t]
        if "sampler" in tx:
            nj["samplers"].append(j["samplers"][tx["sampler"]])
        nj["textures"].append({"source": img_new[tx["source"]], "name": tx.get("name", "")[:16],
                               **({"sampler": len(nj["samplers"]) - 1} if "sampler" in tx else {})})
        tex_new[t] = len(nj["textures"]) - 1
    # materials
    mat_new = {}
    nj["materials"] = []
    for key in out_parts:
        mi = key[1]
        if mi in mat_new:
            continue
        m = j["materials"][mi]
        nm = {"name": m["name"][:16]}
        for f in ("alphaMode", "alphaCutoff", "doubleSided"):
            if f in m:
                nm[f] = m[f]
        pbr = dict(m.get("pbrMetallicRoughness", {}))
        bct = pbr.get("baseColorTexture")
        if bct:
            bct = dict(bct)
            bct["index"] = tex_new[bct["index"]]
            pbr["baseColorTexture"] = bct
        nm["pbrMetallicRoughness"] = pbr
        nj["materials"].append(nm)
        mat_new[mi] = len(nj["materials"]) - 1
    # meshes
    nj["meshes"] = []
    for (grp, mi, sk), (at, tri) in out_parts.items():
        prim = {"attributes": {}, "material": mat_new[mi],
                "indices": w.acc(tri.reshape(-1).astype(np.uint32))}
        for a, v in at.items():
            if a == "JOINTS_0":
                wsum = at["WEIGHTS_0"]
                v = np.vectorize(lambda q: joint_remap.get(int(q), 0))(v)
                v = np.where(wsum > 0, v, 0).astype(np.uint16)
            else:
                v = v.astype(np.float32)
            prim["attributes"][a] = w.acc(v, minmax=(a == "POSITION"))
        nj["meshes"].append({"name": "%s_%s" % (j["materials"][mi]["name"], grp[10:])[:16],
                             "primitives": [prim]})
        mn = {"name": nj["meshes"][-1]["name"], "mesh": len(nj["meshes"]) - 1}
        if sk >= 0:
            mn["skin"] = sk
        if grp in gnode:
            mn["extras"] = {"nitro": {"nodeName": nn[gnode[grp]]["name"]}}
        nn.append(mn)
        roots.append(len(nn) - 1)
    nj["nodes"] = nn
    nj["scenes"] = [{"nodes": roots}]
    if skins:
        nj["skins"] = skins
    # animations
    coords = {m["name"]: m.get("extras", {}).get("coords", []) for m in j["materials"]}
    mat_by_name = {j["materials"][mi]["name"]: mat_new[mi] for mi in mat_new}
    nj["animations"] = []
    for a in clips:
        ex = a.get("extras", {})
        na = {"name": a["name"][:16], "channels": [], "samplers": []}
        frames = int(ex.get("frames", 0))
        times = np.arange(frames + 1, dtype=np.float32) / 30.0
        tacc = None
        moving = False
        for ch in a["channels"]:
            tgt = ch["target"]
            if tgt.get("node") not in remap:
                continue
            s = a["samplers"][ch["sampler"]]
            tin, val = g.acc(s["input"]), g.acc(s["output"])
            if tgt["path"] == "translation":
                val = val * k
            if np.ptp(val, 0).max() > 1e-5:
                moving = True
            na["samplers"].append({"input": w.acc(tin.reshape(-1).astype(np.float32), minmax=True),
                                   "output": w.acc(val.astype(np.float32)),
                                   "interpolation": s.get("interpolation", "LINEAR")})
            na["channels"].append({"sampler": len(na["samplers"]) - 1,
                                   "target": {"node": remap[tgt["node"]], "path": tgt["path"]}})
        if ex.get("kind") == "face" or not moving:
            na["channels"], na["samplers"] = [], []

        def pointer(ptr: str, vals: np.ndarray):
            nonlocal tacc
            if tacc is None:
                tacc = w.acc(times[:len(vals)], minmax=True)
            na["samplers"].append({"input": tacc, "output": w.acc(vals.astype(np.float32)),
                                   "interpolation": "LINEAR"})
            na["channels"].append({"sampler": len(na["samplers"]) - 1,
                                   "target": {"path": "pointer", "extensions": {
                                       "KHR_animation_pointer": {"pointer": ptr}}}})
        nuv = 0
        for mname, units in ex.get("uv", {}).items():
            if mname not in mat_by_name or "0" not in units or not coords.get(mname):
                continue
            c = coords[mname][0]
            if c.get("rotation"):
                print("portxymodel:   %s: %s unit 0 is rotated; its UV track is left out"
                      % (a["name"], mname))
                continue
            tr = np.asarray(units["0"], np.float64)[:frames + 1]
            if np.ptp(tr, 0).max() < 1e-6 and np.allclose(tr[0], c["translation"]):
                continue
            pointer("/materials/%d/pbrMetallicRoughness/baseColorTexture/extensions/"
                    "KHR_texture_transform/offset" % mat_by_name[mname],
                    np.array([offset_of(c, t) for t in tr]))
            nuv += 1
        nvis = 0
        for grp, v in ex.get("visibility", {}).items():
            if grp not in gnode:
                continue
            v = np.asarray(v, np.float32)[:frames + 1]
            if np.all(v == (1.0 if groups_vis.get(grp, True) else 0.0)):
                continue
            pointer("/nodes/%d/extensions/KHR_node_visibility/visible" % gnode[grp], v)
            nvis += 1
        if not na["channels"]:
            continue
        nj["animations"].append(na)
        print("portxymodel:   clip %-18s %3d frames%s%s%s" % (
            a["name"], frames, ", joints" if moving and ex.get("kind") != "face" else "",
            ", %d UV track(s)" % nuv if nuv else "", ", %d visibility" % nvis if nvis else ""))
    if not nj["animations"]:
        del nj["animations"]

    o.out.mkdir(parents=True, exist_ok=True)
    ds = o.out / (name + ".ds.glb")
    w.write(nj, ds)
    if not MODELKIT.exists():
        die("%s is not built: make -C mmo modelkit" % MODELKIT)
    anims = o.out / "anims" / name     # its own: a stale clip of another model must not pass for this one's
    if anims.exists():
        for f in anims.iterdir():
            f.unlink()
    anims.mkdir(parents=True, exist_ok=True)
    mdl = o.out / (name + ".nsbmd")
    r = subprocess.run([str(MODELKIT), "import", str(ds), "-o", str(mdl), "-A", str(anims)],
                       capture_output=True, text=True)
    if r.returncode:
        die("modelkit import failed:\n" + r.stdout[-2000:] + r.stderr[-2000:])
    if not o.keep_gltf:
        ds.unlink()
    # read back and hold to the budgets
    info = subprocess.run([str(MODELKIT), "info", str(mdl)], capture_output=True, text=True).stdout
    line = next((s for s in info.splitlines() if "polys" in s), "")
    polys = int(line.split(" polys")[0].rsplit(" ", 1)[1]) if line else -1
    print("portxymodel: %s:%s" % (mdl, line.split(":", 1)[1] if line else " (no model?)"))
    files = sorted(p.name for p in anims.iterdir())
    print("portxymodel: %d animation file(s) in %s" % (len(files), anims))
    if o.species is not None:
        # the box a battle fits the model by is its idle stance's: X's rest
        # poses can be far from how a species stands (a coiled Onix lies flat)
        idle = next((a for a in j.get("animations", []) if a.get("name", "").startswith(BATTLE_ROLES[0][1])), None)
        pts = posed_points(g, out_parts, k, idle)
        lo, hi = pts.min(0), pts.max(0)
        set_model_box(mdl, lo, hi)
        print("portxymodel: %s pose box %s .. %s" % (idle["name"] if idle else "rest",
              np.round(lo, 1).tolist(), np.round(hi, 1).tolist()))
        bdir = o.out / "battle3d"
        bdir.mkdir(exist_ok=True)
        # and its picture on screen from either side, as the battle turns it:
        # what the battle fits to the sprite's art and stands on its feet
        fit = []
        for side in ("front", "back"):
            q = pts @ nitro_rot(B3D_YAW[side], B3D_PITCH)
            fit.append("%s %.4f %.4f %.4f %.4f\n" % (side, q[:, 0].min(), q[:, 0].max(), q[:, 1].min(), q[:, 1].max()))
        (bdir / ("%d.fit" % o.species)).write_text("".join(fit))
        bdir.mkdir(exist_ok=True)
        (bdir / ("%d.nsbmd" % o.species)).write_bytes(mdl.read_bytes())
        have = sorted(p.name for p in anims.glob("*.nsbca"))
        got = []
        for role, prefix in BATTLE_ROLES:
            # every clip of the role is a variant, in name order: the first
            # <dex>.<role>.nsbca (the idle's <dex>.nsbca), then .2, .3 ...
            for v, clip in enumerate(n for n in have if n.startswith(prefix)):
                if v == 0:
                    dest = "%d.%snsbca" % (o.species, role + "." if role else "")
                else:
                    dest = "%d.%s.%d.nsbca" % (o.species, role or "idle", v + 1)
                (bdir / dest).write_bytes((anims / clip).read_bytes())
                got.append("%s=%s" % (dest.split(".", 1)[1][:-6] or "idle", clip[:-6]))
        print("portxymodel: battle model for species %d in %s (%s)" % (o.species, bdir, ", ".join(got) or "no motions"))
    if polys < 0 or polys > DS_POLYS:
        die("%d polygons: more than the DS draws in a frame (%d)" % (polys, DS_POLYS))
    # NitroSystem's render state is sized for 64 of each (nnsys/g3d/config.h);
    # past that a draw writes off the end of its arrays
    for what in ("nodes", "materials", "shapes"):
        n = int(line.split(" " + what)[0].rsplit(" ", 1)[1])
        if n > NNS_MAX:
            die("%d %s: NitroSystem draws at most %d" % (n, what, NNS_MAX))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
