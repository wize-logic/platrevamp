#!/usr/bin/env python3
"""
3ds/tests/layer_edges.py -- which polygon edges leave a pixel uncovered.

    3ds/tests/layer_edges.py <dir-with-p3d-verts.txt-and-p3d-layer.ppm> [x y ...]

Reads the vertex dump and the layer picture the console (or the emulator)
wrote on the same beat, rasterizes the dumped triangles on the host with
plain pixel-centre sampling in the target's window coordinates, and then:

  * reports how well that model agrees with the picture's lit mask, which
    says whether the window mapping here is the hardware's;
  * for every black pixel inside the DS picture (or the pixels named on the
    command line), lists the triangles whose edges pass within a pixel of it,
    with the signed distance from the pixel centre to each edge -- so a
    one-pixel gap between two polygons, or an edge that stops short of the
    centre, is read off directly.

Window coordinates follow pica3d_project(): column = (x/w + 1) * 128,
row = (1 - y/w) * 128, the picture in rows 0..191. A pixel's centre is at
(+0.5, +0.5). Depth and alpha are ignored: a pixel the model covers and the
picture shows black is either a depth loss or a transparent texel, and both
are worth seeing.
"""
import sys, os, math

W = 256
H = 192
TARGET = 256


def load_verts(path):
    verts, batches, head = [], [], {}
    for line in open(path):
        p = line.split()
        if not p:
            continue
        if p[0] == 'frame':
            head = dict(zip(p[0::2], p[1::2]))
        elif p[0] == 'batch':
            d = dict(zip(p[2::2], p[3::2]))
            batches.append((int(d['first']), int(d['count']), d))
        elif p[0].isdigit() and len(p) >= 5:
            verts.append(tuple(float(v) for v in p[1:5]))
    return head, verts, batches


def load_ppm(path):
    d = open(path, 'rb').read()
    q = d.split(b'\n', 3)
    w, h = map(int, q[1].split())
    return w, h, q[3][:w * h * 3]


def window(v):
    x, y, z, w = v
    if w == 0.0:
        return None
    return ((x / w + 1.0) * 0.5 * TARGET, (1.0 - y / w) * 0.5 * TARGET)


def triangles(verts, batches):
    out = []
    for first, count, d in batches:
        for t in range(first, first + count - 2, 3):
            a, b, c = (window(verts[t + i]) for i in range(3))
            if a is None or b is None or c is None:
                continue
            out.append((t, a, b, c, d))
    return out


def edge_fn(p, q, r):
    """Twice the signed area of (p, q, r): the side of line pq that r is on."""
    return (q[0] - p[0]) * (r[1] - p[1]) - (q[1] - p[1]) * (r[0] - p[0])


def covers(tri, cx, cy):
    _, a, b, c, _ = tri
    s = (cx, cy)
    e0, e1, e2 = edge_fn(a, b, s), edge_fn(b, c, s), edge_fn(c, a, s)
    return (e0 >= 0 and e1 >= 0 and e2 >= 0) or (e0 <= 0 and e1 <= 0 and e2 <= 0)


def dist_to_edge(p, q, s):
    """Signed distance from s to the line pq, in pixels; sign is the side."""
    dx, dy = q[0] - p[0], q[1] - p[1]
    n = math.hypot(dx, dy)
    if n < 1e-12:
        return None
    return edge_fn(p, q, s) / n


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    d = sys.argv[1]
    head, verts, batches = load_verts(os.path.join(d, 'p3d-verts.txt'))
    pw, ph, pix = load_ppm(os.path.join(d, 'p3d-layer.ppm'))
    tris = triangles(verts, batches)
    print('frame %s: %d vertices, %d batches, %d triangles, half %s expand %s'
          % (head.get('frame'), len(verts), len(batches), len(tris),
             head.get('half', '?'), head.get('expand', '?')))

    # The model's coverage count per pixel.
    cov = [[0] * W for _ in range(H)]
    for tri in tris:
        _, a, b, c, _ = tri
        x0 = max(0, int(math.floor(min(a[0], b[0], c[0]))))
        x1 = min(W - 1, int(math.ceil(max(a[0], b[0], c[0]))))
        y0 = max(0, int(math.floor(min(a[1], b[1], c[1]))))
        y1 = min(H - 1, int(math.ceil(max(a[1], b[1], c[1]))))
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                if covers(tri, x + 0.5, y + 0.5):
                    cov[y][x] += 1

    lit = lambda x, y: pix[(y * pw + x) * 3:(y * pw + x) * 3 + 3] != b'\0\0\0'
    agree = litnotcov = covnotlit = 0
    black = []
    for y in range(H):
        for x in range(W):
            l, c = lit(x, y), cov[y][x] > 0
            if l == c:
                agree += 1
            elif l:
                litnotcov += 1
            else:
                covnotlit += 1
            if not l:
                black.append((x, y))
    print('model vs picture: agree %d of %d (%.2f%%); lit-but-uncovered %d; '
          'covered-but-black %d; black pixels %d'
          % (agree, W * H, 100.0 * agree / (W * H), litnotcov, covnotlit, len(black)))

    if len(sys.argv) > 2:
        pts = [(int(sys.argv[i]), int(sys.argv[i + 1]))
               for i in range(2, len(sys.argv) - 1, 2)]
    else:
        pts = black[:40]
    for (x, y) in pts:
        cx, cy = x + 0.5, y + 0.5
        print('\npixel (%3d,%3d)  lit %d  model-covered %d' % (x, y, lit(x, y), cov[y][x]))
        near = []
        for tri in tris:
            t, a, b, c, dd = tri
            for (p, q, name) in ((a, b, 'ab'), (b, c, 'bc'), (c, a, 'ca')):
                # only edges whose span reaches this row/column
                if max(p[1], q[1]) < cy - 1 or min(p[1], q[1]) > cy + 1:
                    continue
                if max(p[0], q[0]) < cx - 1 or min(p[0], q[0]) > cx + 1:
                    continue
                ds = dist_to_edge(p, q, (cx, cy))
                if ds is not None and abs(ds) <= 1.0:
                    near.append((abs(ds), ds, t, name, p, q, covers(tri, cx, cy)))
        near.sort()
        for _, ds, t, name, p, q, inside in near[:8]:
            print('   tri@%-5d edge %s  (%7.3f,%7.3f)->(%7.3f,%7.3f)  dist %+.3f px  covers %d'
                  % (t, name, p[0], p[1], q[0], q[1], ds, inside))
    return 0


if __name__ == '__main__':
    sys.exit(main())
