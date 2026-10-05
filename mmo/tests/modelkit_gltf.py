#!/usr/bin/env python3
"""modelkit_gltf.py -- the half of modelkit_test.sh that is not modelkit.

    modelkit_gltf.py make OUT.glb
        writes a glTF that modelkit did not write: a two-bone skinned cylinder
        with blended weights, a gradient texture and a bend animation, laid out
        the way a DCC exporter lays one out (armature node, mesh node beside it).

    modelkit_gltf.py pose FILE.glb|.gltf ANIM TIME
        poses a glTF with plain numpy -- node TRS, linear/step sampling, linear
        blend skinning -- and prints world-space triangle corners, one "x y z"
        per line. It shares no code with modelkit, which is the point: it is
        the reference the exporter is held to.

    modelkit_gltf.py cmp A.txt B.txt TOL
        compares two corner lists (modelkit dumpverts or `pose` output) as
        point sets; exits 1 when they differ by more than TOL of the extent.
"""
import io
import json
import math
import os
import struct
import sys
import zlib

import numpy as np

CT = {5126: ('f', 4), 5125: ('I', 4), 5123: ('H', 2), 5121: ('B', 1), 5122: ('h', 2), 5120: ('b', 1)}
NC = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4, 'MAT4': 16}


def png_rgba(w, h, px):
    raw = b''.join(b'\0' + bytes(px[y * w * 4:(y + 1) * w * 4]) for y in range(h))

    def chunk(t, d):
        return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0)) +
            chunk(b'IDAT', zlib.compress(raw)) + chunk(b'IEND', b''))


def make(out):
    segs, rings, rad, height = 12, 9, 0.5, 4.0
    P, N, UV, J, W = [], [], [], [], []
    for r in range(rings):
        y = height * r / (rings - 1)
        w2 = min(max((y - 1.5) / 1.0, 0), 1)
        for s in range(segs + 1):
            a = 2 * math.pi * s / segs
            P.append((rad * math.cos(a), y, rad * math.sin(a)))
            N.append((math.cos(a), 0, math.sin(a)))
            UV.append((s / segs, 1 - r / (rings - 1)))
            J.append((0, 1, 0, 0) if w2 > 0 else (0, 0, 0, 0))
            W.append((1 - w2, w2, 0, 0))
    idx = []
    for r in range(rings - 1):
        for s in range(segs):
            a = r * (segs + 1) + s
            b = a + segs + 1
            idx += [a, b, a + 1, a + 1, b, b + 1]
    P = np.array(P, 'f4'); N = np.array(N, 'f4'); UV = np.array(UV, 'f4')
    J = np.array(J, 'u2'); W = np.array(W, 'f4'); I = np.array(idx, 'u2')

    def tr(y):
        m = np.eye(4, dtype='f4')
        m[1, 3] = y
        return m
    ibm = np.stack([np.linalg.inv(tr(0)).T, np.linalg.inv(tr(2)).T]).astype('f4')
    T = np.linspace(0, 1, 31).astype('f4')
    rot = np.array([[0, 0, math.sin(math.radians(30 * t)), math.cos(math.radians(30 * t))] for t in T], 'f4')
    trn = np.array([[0.5 * t, 0, 0] for t in T], 'f4')
    px = []
    for yy in range(64):
        for xx in range(64):
            px += [xx * 4, yy * 4, 128 + (xx ^ yy) % 128, 255]
    png = png_rgba(64, 64, px)
    blobs, views, accs = [], [], []

    def add(arr, typ, comp, target=None, mm=False):
        b = arr.tobytes()
        off = sum(len(x) for x in blobs)
        blobs.append(b + b'\0' * ((-len(b)) % 4))
        v = {"buffer": 0, "byteOffset": off, "byteLength": len(b)}
        if target:
            v["target"] = target
        views.append(v)
        a = {"bufferView": len(views) - 1, "componentType": comp, "count": len(arr), "type": typ}
        if mm:
            lo, hi = arr.min(0), arr.max(0)
            a["min"] = np.atleast_1d(lo).tolist()
            a["max"] = np.atleast_1d(hi).tolist()
        accs.append(a)
        return len(accs) - 1
    ap = add(P, "VEC3", 5126, 34962, True)
    an = add(N, "VEC3", 5126, 34962)
    au = add(UV, "VEC2", 5126, 34962)
    aj = add(J, "VEC4", 5123, 34962)
    aw = add(W, "VEC4", 5126, 34962)
    ai = add(I, "SCALAR", 5123, 34963)
    aibm = add(ibm, "MAT4", 5126)
    at = add(T, "SCALAR", 5126, mm=True)
    ar = add(rot, "VEC4", 5126)
    atr = add(trn, "VEC3", 5126)
    off = sum(len(x) for x in blobs)
    blobs.append(png + b'\0' * ((-len(png)) % 4))
    views.append({"buffer": 0, "byteOffset": off, "byteLength": len(png)})
    binb = b''.join(blobs)
    g = {"asset": {"version": "2.0", "generator": "modelkit_gltf.py"}, "scene": 0,
         "scenes": [{"nodes": [0, 3]}],
         "nodes": [{"name": "Armature", "children": [1]},
                   {"name": "Bone", "children": [2]},
                   {"name": "Bone.001", "translation": [0, 2, 0]},
                   {"name": "Cylinder", "mesh": 0, "skin": 0}],
         "skins": [{"joints": [1, 2], "inverseBindMatrices": aibm}],
         "meshes": [{"name": "Cylinder", "primitives": [{
             "attributes": {"POSITION": ap, "NORMAL": an, "TEXCOORD_0": au, "JOINTS_0": aj, "WEIGHTS_0": aw},
             "indices": ai, "material": 0}]}],
         "materials": [{"name": "Material", "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}}}],
         "textures": [{"source": 0, "sampler": 0}], "samplers": [{"wrapS": 10497, "wrapT": 10497}],
         "images": [{"name": "gradient", "mimeType": "image/png", "bufferView": len(views) - 1}],
         "animations": [{"name": "Bend", "channels": [
             {"sampler": 0, "target": {"node": 2, "path": "rotation"}},
             {"sampler": 1, "target": {"node": 1, "path": "translation"}}],
             "samplers": [{"input": at, "output": ar}, {"input": at, "output": atr}]}],
         "buffers": [{"byteLength": len(binb)}], "bufferViews": views, "accessors": accs}
    js = json.dumps(g).encode()
    js += b' ' * ((-len(js)) % 4)
    with open(out, 'wb') as f:
        f.write(b'glTF' + struct.pack('<II', 2, 12 + 8 + len(js) + 8 + len(binb)) +
                struct.pack('<I', len(js)) + b'JSON' + js + struct.pack('<I', len(binb)) + b'BIN\0' + binb)


def make_chain(out, nb):
    """A snake of nb bones, each ring blended across two bones, every bone
    bending in the clip: more envelope joints than the DS matrix stack."""
    segs, rad, seg_len = 8, 0.3, 0.5
    rings = nb * 2 + 1
    P, N, J, W = [], [], [], []
    for r in range(rings):
        y = seg_len * r / 2
        bone = min(r // 2, nb - 1)
        frac = (r % 2) * 0.5
        nxt = min(bone + 1, nb - 1)
        for s in range(segs):
            a = 2 * math.pi * s / segs
            P.append((rad * math.cos(a), y, rad * math.sin(a)))
            N.append((math.cos(a), 0, math.sin(a)))
            if nxt == bone or frac == 0:
                J.append((bone, 0, 0, 0)); W.append((1, 0, 0, 0))
            else:
                J.append((bone, nxt, 0, 0)); W.append((1 - frac, frac, 0, 0))
    idx = []
    for r in range(rings - 1):
        for s in range(segs):
            a, b = r * segs + s, r * segs + (s + 1) % segs
            idx += [a, a + segs, b, b, a + segs, b + segs]
    P = np.array(P, 'f4'); N = np.array(N, 'f4'); J = np.array(J, 'u2'); W = np.array(W, 'f4')
    I = np.array(idx, 'u2')
    ibm = []
    for i in range(nb):
        m = np.eye(4, dtype='f4'); m[1, 3] = -seg_len * i
        ibm.append(m.T)
    ibm = np.stack(ibm).astype('f4')
    T = np.linspace(0, 1, 16).astype('f4')
    blobs, views, accs = [], [], []

    def add(arr, typ, comp, target=None, mm=False):
        b = arr.tobytes()
        off = sum(len(x) for x in blobs)
        blobs.append(b + b'\0' * ((-len(b)) % 4))
        v = {"buffer": 0, "byteOffset": off, "byteLength": len(b)}
        if target:
            v["target"] = target
        views.append(v)
        a = {"bufferView": len(views) - 1, "componentType": comp, "count": len(arr), "type": typ}
        if mm:
            a["min"] = np.atleast_1d(arr.min(0)).tolist()
            a["max"] = np.atleast_1d(arr.max(0)).tolist()
        accs.append(a)
        return len(accs) - 1
    ap = add(P, "VEC3", 5126, 34962, True); an = add(N, "VEC3", 5126, 34962)
    aj = add(J, "VEC4", 5123, 34962); aw = add(W, "VEC4", 5126, 34962); ai = add(I, "SCALAR", 5123, 34963)
    aibm = add(ibm, "MAT4", 5126); at = add(T, "SCALAR", 5126, mm=True)
    nodes = [{"name": "Armature", "children": [1]}]
    chans, samps = [], []
    for i in range(nb):
        n = {"name": "b%02d" % i}
        if i:
            n["translation"] = [0, seg_len, 0]
        if i + 1 < nb:
            n["children"] = [i + 2]
        nodes.append(n)
        ang = [math.radians(8 * math.sin(2 * math.pi * t + i * 0.4)) for t in T]
        rot = np.array([[0, 0, math.sin(x / 2), math.cos(x / 2)] for x in ang], 'f4')
        samps.append({"input": at, "output": add(rot, "VEC4", 5126)})
        chans.append({"sampler": i, "target": {"node": i + 1, "path": "rotation"}})
    nodes.append({"name": "Snake", "mesh": 0, "skin": 0})
    binb = b''.join(blobs)
    g = {"asset": {"version": "2.0", "generator": "modelkit_gltf.py"}, "scene": 0,
         "scenes": [{"nodes": [0, len(nodes) - 1]}], "nodes": nodes,
         "skins": [{"joints": list(range(1, nb + 1)), "inverseBindMatrices": aibm}],
         "meshes": [{"primitives": [{"attributes": {"POSITION": ap, "NORMAL": an, "JOINTS_0": aj,
                                                   "WEIGHTS_0": aw}, "indices": ai}]}],
         "animations": [{"name": "Wave", "channels": chans, "samplers": samps}],
         "buffers": [{"byteLength": len(binb)}], "bufferViews": views, "accessors": accs}
    js = json.dumps(g).encode()
    js += b' ' * ((-len(js)) % 4)
    with open(out, 'wb') as f:
        f.write(b'glTF' + struct.pack('<II', 2, 12 + 8 + len(js) + 8 + len(binb)) +
                struct.pack('<I', len(js)) + b'JSON' + js + struct.pack('<I', len(binb)) + b'BIN\0' + binb)


def make_quad(out, png_path):
    """One textured quad carrying an existing PNG, for texture-format checks."""
    png = open(png_path, 'rb').read()
    P = np.array([[-1, -1, 0], [1, -1, 0], [1, 1, 0], [-1, 1, 0]], 'f4')
    UV = np.array([[0, 1], [1, 1], [1, 0], [0, 0]], 'f4')
    I = np.array([0, 1, 2, 0, 2, 3], 'u2')
    blobs, views, accs = [], [], []
    for arr, typ, comp, tgt in ((P, "VEC3", 5126, 34962), (UV, "VEC2", 5126, 34962), (I, "SCALAR", 5123, 34963)):
        b = arr.tobytes()
        off = sum(len(x) for x in blobs)
        blobs.append(b + b'\0' * ((-len(b)) % 4))
        views.append({"buffer": 0, "byteOffset": off, "byteLength": len(b), "target": tgt})
        a = {"bufferView": len(views) - 1, "componentType": comp, "count": len(arr), "type": typ}
        if typ == "VEC3":
            a["min"], a["max"] = [-1, -1, 0], [1, 1, 0]
        accs.append(a)
    off = sum(len(x) for x in blobs)
    blobs.append(png + b'\0' * ((-len(png)) % 4))
    views.append({"buffer": 0, "byteOffset": off, "byteLength": len(png)})
    binb = b''.join(blobs)
    g = {"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0]}],
         "nodes": [{"name": "quad", "mesh": 0}],
         "meshes": [{"primitives": [{"attributes": {"POSITION": 0, "TEXCOORD_0": 1}, "indices": 2, "material": 0}]}],
         "materials": [{"name": "m", "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}},
                        "extensions": {"KHR_materials_unlit": {}}}],
         "extensionsUsed": ["KHR_materials_unlit"],
         "textures": [{"source": 0}], "images": [{"name": "img", "mimeType": "image/png", "bufferView": 3}],
         "buffers": [{"byteLength": len(binb)}], "bufferViews": views, "accessors": accs}
    js = json.dumps(g).encode()
    js += b' ' * ((-len(js)) % 4)
    with open(out, 'wb') as f:
        f.write(b'glTF' + struct.pack('<II', 2, 12 + 8 + len(js) + 8 + len(binb)) +
                struct.pack('<I', len(js)) + b'JSON' + js + struct.pack('<I', len(binb)) + b'BIN\0' + binb)


def dec4x4(path):
    """Decode every 4x4-compressed texture of a G3D file from its bytes, by
    the hardware description (GBATEK "DS 3D Texture Formats"), independent of
    modelkit. Returns {name: (w, h, rgba bytes)} using each texture's
    same-named palette ("<name>_pl"), else the first."""
    d = open(path, 'rb').read()
    p = d.find(b'TEX0')
    blk = d[p:]
    u16 = lambda o: struct.unpack('<H', blk[o:o + 2])[0]
    u32 = lambda o: struct.unpack('<I', blk[o:o + 4])[0]
    def dict_(o):
        n = blk[o + 1]
        ent = o + u16(o + 6)
        unit, ofsn = u16(ent), u16(ent + 2)
        return [(blk[ent + ofsn + 16 * i:ent + ofsn + 16 * i + 16].rstrip(b'\0').decode(),
                 ent + 4 + unit * i) for i in range(n)]
    cmp_ofs, idx_ofs, pal_ofs = u32(36), u32(40), u32(56)
    pals = {n: u16(o) * 8 for n, o in dict_(u16(52))}
    out = {}
    for name, o in dict_(0x3c):
        prm = u32(o)
        if (prm >> 26) & 7 != 5:
            continue
        w, h = 8 << ((prm >> 20) & 7), 8 << ((prm >> 23) & 7)
        addr = (prm & 0xFFFF) * 8
        pb = pal_ofs + pals.get(name + '_pl', next(iter(pals.values())))
        col = lambda i: u16(pb + 2 * i)
        def rgb(c):
            return [((c >> s) & 31) << 3 | ((c >> s) & 31) >> 2 for s in (0, 5, 10)]
        px = bytearray(w * h * 4)
        for by in range(h // 4):
            for bx in range(w // 4):
                bi = by * (w // 4) + bx
                tex = u32(cmp_ofs + addr + 4 * bi)
                pi = u16(idx_ofs + addr // 2 + 2 * bi)
                base, mode = (pi & 0x3FFF) * 2, pi >> 14
                c0, c1 = col(base), col(base + 1)
                def mix(a, b, wa, wb, div):
                    return sum((((a >> s) & 31) * wa + ((b >> s) & 31) * wb) // div << s for s in (0, 5, 10))
                if mode == 0:
                    pal = [rgb(c0) + [255], rgb(c1) + [255], rgb(col(base + 2)) + [255], [0, 0, 0, 0]]
                elif mode == 1:
                    pal = [rgb(c0) + [255], rgb(c1) + [255], rgb(mix(c0, c1, 1, 1, 2)) + [255], [0, 0, 0, 0]]
                elif mode == 2:
                    pal = [rgb(col(base + k)) + [255] for k in range(4)]
                else:
                    pal = [rgb(c0) + [255], rgb(c1) + [255], rgb(mix(c0, c1, 5, 3, 8)) + [255],
                           rgb(mix(c0, c1, 3, 5, 8)) + [255]]
                for yy in range(4):
                    for xx in range(4):
                        v = (tex >> (2 * (yy * 4 + xx))) & 3
                        q = ((by * 4 + yy) * w + bx * 4 + xx) * 4
                        px[q:q + 4] = bytes(pal[v])
        out[name] = (w, h, bytes(px))
    return out


def load(path):
    d = open(path, 'rb').read()
    if d[:4] == b'glTF':
        jl = struct.unpack('<I', d[12:16])[0]
        j = json.loads(d[20:20 + jl])
        o = 20 + jl
        bl = struct.unpack('<I', d[o:o + 4])[0]
        return j, d[o + 8:o + 8 + bl]
    j = json.loads(d)
    return j, open(os.path.join(os.path.dirname(path), j['buffers'][0]['uri']), 'rb').read()


def acc(j, b, i):
    a = j['accessors'][i]
    v = j['bufferViews'][a['bufferView']]
    t, _ = CT[a['componentType']]
    n = NC[a['type']]
    o = v.get('byteOffset', 0) + a.get('byteOffset', 0)
    arr = np.frombuffer(b, dtype='<' + t, count=a['count'] * n, offset=o).astype(np.float64)
    return arr.reshape(a['count'], n) if n > 1 else arr


def qm(q):
    x, y, z, w = q
    return np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                     [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                     [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])


def trs(n):
    if 'matrix' in n:
        return np.array(n['matrix']).reshape(4, 4).T
    m = np.eye(4)
    m[:3, :3] = qm(n.get('rotation', [0, 0, 0, 1])) @ np.diag(n.get('scale', [1, 1, 1]))
    m[:3, 3] = n.get('translation', [0, 0, 0])
    return m


def pose(path, anim, t):
    j, b = load(path)
    nodes = [dict(n) for n in j['nodes']]
    if anim >= 0:
        A = j['animations'][anim]
        for ch in A['channels']:
            tg = ch['target']
            if 'node' not in tg:
                continue
            sm = A['samplers'][ch['sampler']]
            ti = acc(j, b, sm['input'])
            vo = acc(j, b, sm['output'])
            k = max(0, min(np.searchsorted(ti, t, side='right') - 1, len(ti) - 1))
            if k < len(ti) - 1 and sm.get('interpolation', 'LINEAR') == 'LINEAR':
                f = (t - ti[k]) / (ti[k + 1] - ti[k])
                v = vo[k] * (1 - f) + vo[k + 1] * f
                if tg['path'] == 'rotation':
                    v = v / np.linalg.norm(v)
            else:
                v = vo[k]
            nodes[tg['node']][tg['path']] = list(v)
    par = {}
    for i, n in enumerate(nodes):
        for c in n.get('children', []):
            par[c] = i
    W = {}

    def world(i):
        if i not in W:
            W[i] = (world(par[i]) if i in par else np.eye(4)) @ trs(nodes[i])
        return W[i]
    out = []
    for i, n in enumerate(nodes):
        if 'mesh' not in n:
            continue
        skin = j['skins'][n['skin']] if 'skin' in n else None
        if skin:
            ibm = acc(j, b, skin['inverseBindMatrices']).reshape(-1, 4, 4).transpose(0, 2, 1)
            JM = np.array([world(jn) @ ibm[k] for k, jn in enumerate(skin['joints'])])
        for p in j['meshes'][n['mesh']]['primitives']:
            P = acc(j, b, p['attributes']['POSITION'])
            idx = acc(j, b, p['indices']).astype(int) if 'indices' in p else np.arange(len(P))
            Ph = np.c_[P, np.ones(len(P))]
            if skin:
                Jt = acc(j, b, p['attributes']['JOINTS_0']).astype(int)
                Wt = acc(j, b, p['attributes']['WEIGHTS_0'])
                M = np.einsum('vk,vkab->vab', Wt, JM[Jt])
                X = np.einsum('vab,vb->va', M, Ph)[:, :3]
            else:
                X = (world(i) @ Ph.T).T[:, :3]
            out.append(X[idx])
    np.savetxt(sys.stdout, np.concatenate(out), fmt='%.6f')


def cmp(a, b, tol):
    A = np.loadtxt(a, ndmin=2)[:, :3]
    B = np.loadtxt(b, ndmin=2)[:, :3]
    if len(A) != len(B):
        print("cmp: %d corners against %d" % (len(A), len(B)))
        return 1
    ext = max(np.ptp(A, axis=0).max(), 1e-9)

    def d(x, y):
        m = []
        for i in range(0, len(x), 2000):
            D = ((x[i:i + 2000, None, :] - y[None, :, :]) ** 2).sum(-1)
            m.append(np.sqrt(D.min(1)))
        return np.concatenate(m).max()
    dev = max(d(A, B), d(B, A)) / ext
    print("cmp: %d corners, deviation %.5f%% of extent" % (len(A), 100 * dev))
    return 0 if dev <= tol else 1


if __name__ == '__main__':
    if sys.argv[1] == 'make':
        make(sys.argv[2])
    elif sys.argv[1] == 'quad':
        make_quad(sys.argv[2], sys.argv[3])
    elif sys.argv[1] == 'dec4x4':
        # dec4x4 FILE.nsbmd DIR: write each 4x4 texture as DIR/<name>.png
        import zlib as _z
        for name, (w, h, px) in dec4x4(sys.argv[2]).items():
            raw = b''.join(b'\0' + px[y * w * 4:(y + 1) * w * 4] for y in range(h))
            def chunk(t, d):
                return struct.pack('>I', len(d)) + t + d + struct.pack('>I', _z.crc32(t + d))
            open(os.path.join(sys.argv[3], name + '.png'), 'wb').write(
                b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0)) +
                chunk(b'IDAT', _z.compress(raw)) + chunk(b'IEND', b''))
    elif sys.argv[1] == 'chain':
        make_chain(sys.argv[2], int(sys.argv[3]) if len(sys.argv) > 3 else 48)
    elif sys.argv[1] == 'pose':
        pose(sys.argv[2], int(sys.argv[3]), float(sys.argv[4]))
    elif sys.argv[1] == 'cmp':
        sys.exit(cmp(sys.argv[2], sys.argv[3], float(sys.argv[4])))
