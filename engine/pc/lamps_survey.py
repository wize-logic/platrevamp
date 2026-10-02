#!/usr/bin/env python3
"""The map's lamps, surveyed: which materials are lights, and where.

A town's street lamps are polygons of the map chunk's own model under a
material named for what it is (pc/src/pc_map_lamps.c), and nothing but the
picture says which names are lamps: Jubilife's is c1_o02, the name of the
object it was modelled from. This tool takes the inventory and then goes
and looks.

  catalog   every material name in every map chunk and prop model, with the
            chunks that carry it and the map headers and matrix cells that
            place those chunks (res/field/matrices, include/data/map_headers.h)
  stations  one lab recipe per outdoor header the catalog names, at a cell
            holding a candidate material, so the headless port can be stood
            there (pc/tests/pc_lab.py)
  atlas     drive the port to each station at 23:00 with the material atlas
            (PC_LAMPS_VIEW=2) and in vanilla at 23:00 and 12:00, and rank
            every material the picture holds by how bright the game itself
            draws it at night against day -- a lamp or a lit window is drawn
            bright by night by the game, whatever it is called
  table     the materials that came out bright, as the C rows pc_map_lamps.c
            carries and a page of where each was seen

Nothing here writes the tree: everything lands under --out.
"""
import argparse
import json
import os
import re
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
NAME_RE = re.compile(rb"[A-Za-z0-9_]{3,16}")
LIGHT_RE = re.compile(r"lamp|light|neon|kanban|sign|window|mado|denki|akari|hikari|led\b|glow|lantern|_o0\d", re.I)
CHUNK_RE = re.compile(r"MAP_(\d+)")


def model_names(path):
    """The material and shape names a DS model file carries, in file order."""
    b = open(path, "rb").read()
    k = b.find(b"MDL0")
    if k < 0:
        return []
    seg = b[k:k + 4096]
    out = []
    for m in NAME_RE.finditer(seg):
        s = m.group().decode()
        if s not in ("MDL0",) and s not in out:
            out.append(s)
    return out


def headers_table():
    """header name -> (index, matrix id, mapType, name) from include/data/map_headers.h."""
    src = open(os.path.join(ROOT, "include", "data", "map_headers.h")).read()
    out = {}
    order = []
    for m in re.finditer(r"\[(MAP_HEADER_\w+)\] = \{(.*?)\}", src, re.S):
        name, body = m.group(1), m.group(2)
        mat = re.search(r"\.mapMatrixID = map_matrix_(\d+)", body)
        typ = re.search(r"\.mapType = (\w+)", body)
        out[name] = {"index": len(order), "matrix": int(mat.group(1)) if mat else -1,
                     "type": typ.group(1) if typ else "?"}
        order.append(name)
    return out


def matrices():
    d = os.path.join(ROOT, "res", "field", "matrices")
    order = [l.strip() for l in open(os.path.join(d, "map_matrices.order")) if l.strip()]
    out = []
    for i, name in enumerate(order):
        m = json.load(open(os.path.join(d, name + ".json")))
        out.append(m)
    return out


def cmd_catalog(args):
    chunks_dir = os.path.join(ROOT, "res", "field", "maps", "data")
    props_dir = os.path.join(ROOT, "res", "field", "props", "models")
    chunk_names = {}
    for f in sorted(os.listdir(chunks_dir)):
        m = re.match(r"map_data_(\d+)\.bin$", f)
        if m:
            chunk_names[int(m.group(1))] = model_names(os.path.join(chunks_dir, f))
    prop_order = [l.strip() for l in open(os.path.join(props_dir, "map_prop_models.order")) if l.strip()]
    prop_names = {i: model_names(os.path.join(props_dir, n)) for i, n in enumerate(prop_order)}

    heads = headers_table()
    mats = matrices()
    # chunk -> [(matrix, x, y, header)]
    where = {}
    for mi, m in enumerate(mats):
        maps, hs = m["maps"], m["headers"]
        for y, row in enumerate(maps):
            for x, cell in enumerate(row):
                c = CHUNK_RE.match(cell)
                if not c:
                    continue
                cid = int(c.group(1))
                h = hs[y][x] if hs else None
                where.setdefault(cid, []).append((mi, x, y, h))
    # a header on a matrix of its own names every cell of it
    own = {}
    for hname, h in heads.items():
        if h["matrix"] >= 0:
            own.setdefault(h["matrix"], []).append(hname)

    catalog = {}
    for cid, names in chunk_names.items():
        for n in names:
            e = catalog.setdefault(n, {"chunks": [], "props": [], "light_like": bool(LIGHT_RE.search(n))})
            e["chunks"].append(cid)
    for pid, names in prop_names.items():
        for n in names:
            e = catalog.setdefault(n, {"chunks": [], "props": [], "light_like": bool(LIGHT_RE.search(n))})
            e["props"].append(pid)
    for n, e in catalog.items():
        places = []
        for cid in e["chunks"]:
            for mi, x, y, h in where.get(cid, []):
                if h is None or h == "MAP_HEADER_EVERYWHERE":
                    hs = own.get(mi, [])
                    h = hs[0] if len(hs) == 1 else (h or "?")
                places.append({"chunk": cid, "matrix": mi, "x": x, "y": y, "header": h,
                               "type": heads.get(h, {}).get("type", "?")})
        e["places"] = places
    os.makedirs(args.out, exist_ok=True)
    json.dump({"catalog": catalog, "headers": heads}, open(os.path.join(args.out, "catalog.json"), "w"), indent=1)
    cand = {n: e for n, e in catalog.items() if e["light_like"]}
    with open(os.path.join(args.out, "catalog.md"), "w") as f:
        f.write("# Light-like materials, by name\n\n%d materials in %d chunks and %d props; %d light-like by name.\n\n"
                % (len(catalog), len(chunk_names), len(prop_names), len(cand)))
        f.write("| material | chunks | props | outdoor headers |\n|---|---|---|---|\n")
        for n in sorted(cand):
            e = cand[n]
            hs = sorted({p["header"] for p in e["places"] if p["type"] in ("MAP_TYPE_TOWN_CITY", "MAP_TYPE_ROUTE", "MAP_TYPE_TOWN")})
            f.write("| %s | %s | %s | %s |\n" % (n, ",".join(map(str, e["chunks"][:12])), ",".join(map(str, e["props"][:8])), " ".join(h.replace("MAP_HEADER_", "") for h in hs[:6])))
    print("catalog: %d materials, %d light-like; %s" % (len(catalog), len(cand), os.path.join(args.out, "catalog.md")))


def cmd_stations(args):
    """One station per outdoor header and matrix cell, whatever the names say:
    the atlas measures brightness, so every cell of every town and route is
    a candidate. --limit-per-header keeps the cells nearest the header's
    middle."""
    data = json.load(open(os.path.join(args.out, "catalog.json")))
    heads = data["headers"]
    mats = matrices()
    kinds = ("MAP_TYPE_TOWN_CITY", "MAP_TYPE_TOWN") + (("MAP_TYPE_ROUTE",) if args.routes else ())
    cells = {}
    for mi, m in enumerate(mats):
        hs = m.get("headers") or []
        own = [h for h, e in heads.items() if e["matrix"] == mi]
        for y, row in enumerate(m["maps"]):
            for x, cell in enumerate(row):
                if not CHUNK_RE.match(cell):
                    continue
                h = hs[y][x] if hs else None
                if h in (None, "MAP_HEADER_EVERYWHERE"):
                    h = own[0] if len(own) == 1 else None
                if h is None or heads.get(h, {}).get("type") not in kinds:
                    continue
                cells.setdefault(h, []).append((mi, x, y, int(CHUNK_RE.match(cell).group(1))))
    sd = os.path.join(args.out, "stations")
    os.makedirs(sd, exist_ok=True)
    base = open(os.path.join(ROOT, "pc", "tests", "corpus", "jubilife.recipe")).read()
    body = "\n".join(l for l in base.splitlines() if l and not l.startswith("#") and not l.startswith("map "))
    index = []
    for h, cs in sorted(cells.items()):
        cx = sum(c[1] for c in cs) / len(cs)
        cy = sum(c[2] for c in cs) / len(cs)
        cs.sort(key=lambda c: (c[1] - cx) ** 2 + (c[2] - cy) ** 2)
        for mi, x, y, cid in cs[:args.limit_per_header]:
            tx, tz = x * 32 + 16, y * 32 + 16
            sid = "%s-m%d-%d-%d" % (h.replace("MAP_HEADER_", "").lower(), mi, x, y)
            with open(os.path.join(sd, sid + ".recipe"), "w") as f:
                f.write("# lamps survey: %s at matrix %d cell (%d,%d), chunk %d\n%s\nmap %s 0x%X 0x%X FACE_DOWN\n"
                        % (h, mi, x, y, cid, body, h, tx, tz))
            index.append({"id": sid, "header": h, "matrix": mi, "x": x, "y": y, "chunk": cid, "tx": tx, "tz": tz})
    json.dump(index, open(os.path.join(sd, "index.json"), "w"), indent=1)
    print("stations: %d recipes for %d headers under %s" % (len(index), len(cells), sd))


def run_port(env, out):
    e = {k: v for k, v in os.environ.items() if not k.startswith("PC_")}
    e.update(env)
    with open(os.path.join(out, "stderr.log"), "wb") as err:
        return subprocess.run([os.path.join(ROOT, "build", "pc", "pokeplatinum")], env=e,
                              stdout=subprocess.DEVNULL, stderr=err, timeout=900).returncode


def cmd_atlas(args):
    from PIL import Image
    sd = os.path.join(args.out, "stations")
    index = json.load(open(os.path.join(sd, "index.json")))
    if args.only:
        index = [s for s in index if any(o in s["id"] for o in args.only)]
    lab = os.path.join(ROOT, "pc", "tests", "pc_lab.py")
    script = os.path.join(ROOT, "pc", "replays", "lab-continue.txt")
    results = {}
    for s in index:
        d = os.path.join(args.out, "atlas", s["id"])
        os.makedirs(d, exist_ok=True)
        sav = os.path.join(d, "station.sav")
        if not os.path.exists(sav):
            r = subprocess.run([sys.executable, lab, "--out", sav, os.path.join(sd, s["id"] + ".recipe")],
                               capture_output=True, text=True, timeout=900)
            if r.returncode != 0:
                open(os.path.join(d, "mint.log"), "w").write(r.stdout + r.stderr)
                print("MINT FAILED", s["id"])
                continue
        runs = {"atlas": ("23:00:00", "full", {"PC_LAMPS_VIEW": "2"}),
                "night": ("23:00:00", "vanilla", {}),
                "day": ("12:00:00", "vanilla", {})}
        pics = {}
        for name, (hm, light, extra) in runs.items():
            rd = os.path.join(d, name)
            os.makedirs(rd, exist_ok=True)
            shutil.copy(sav, os.path.join(rd, "jub.sav"))
            env = {"PC_SAVE": os.path.join(rd, "jub.sav"), "PC_INPUT": script, "PC_FRAMES": str(args.frame),
                   "PC_PACE": "0", "PC_GPU3D": "gl", "PC_GPU3D_LIGHT": light, "PC_RTC": "2026-09-14 " + hm,
                   "PC_DUMP_FRAMES": rd, "PC_DUMP_FROM": str(args.frame - 1)}
            env.update(extra)
            run_port(env, rd)
            pics[name] = os.path.join(rd, "frame-%06d.png" % args.frame)
        if not all(os.path.exists(p) for p in pics.values()):
            print("NO PICTURE", s["id"])
            continue
        legend = {}
        for line in open(os.path.join(d, "atlas", "stderr.log"), "rb").read().decode("latin-1").splitlines():
            m = re.match(r"pc-lamps: atlas (\d+) (\S+)", line)
            if m:
                legend[int(m.group(1))] = m.group(2)
        atlas = Image.open(pics["atlas"]).convert("RGB").crop((0, 0, 256, 192)).load()
        night = Image.open(pics["night"]).convert("RGB").crop((0, 0, 256, 192)).load()
        day = Image.open(pics["day"]).convert("RGB").crop((0, 0, 256, 192)).load()
        stats = {}
        for y in range(192):
            for x in range(256):
                r, g, b = atlas[x, y]
                if abs(b - 128) > 12:
                    continue
                tag = round(r / 255 * 63) * 64 + round(g / 255 * 63)
                if tag == 0:
                    continue
                st = stats.setdefault(tag, [0, 0.0, 0.0, 999, -1, 999, -1])
                st[0] += 1
                st[1] += sum(night[x, y]) / 3
                st[2] += sum(day[x, y]) / 3
                st[3] = min(st[3], x); st[4] = max(st[4], x); st[5] = min(st[5], y); st[6] = max(st[6], y)
        rows = []
        for tag, st in stats.items():
            n = st[0]
            rows.append({"tag": tag, "material": legend.get(tag, "?"), "pixels": n, "night": st[1] / n,
                         "day": st[2] / n, "ratio": (st[1] / n) / max(1.0, st[2] / n), "bbox": st[3:7]})
        rows.sort(key=lambda r: -r["ratio"])
        results[s["id"]] = rows
        json.dump(rows, open(os.path.join(d, "materials.json"), "w"), indent=1)
        print("%-32s %3d materials; brightest by night/day:" % (s["id"], len(rows)))
        for r in rows[:6]:
            print("   %-16s px %5d night %5.1f day %5.1f ratio %4.2f at %s" % (r["material"], r["pixels"], r["night"], r["day"], r["ratio"], r["bbox"]))
    json.dump(results, open(os.path.join(args.out, "atlas", "results.json"), "w"), indent=1)


def cmd_table(args):
    """From the atlas results, the materials the game itself draws as bright
    by night as by day (ratio >= --ratio, at least --pixels pixels), as the
    name tokens pc_map_lamps.c wants -- the chunk's _lmNN suffix cut -- with
    where each was seen, as C rows and as a page."""
    results = json.load(open(os.path.join(args.out, "atlas", "results.json")))
    tokens = {}
    for sid, rows in results.items():
        for r in rows:
            if r["ratio"] < args.ratio or r["pixels"] < args.pixels or r["material"] == "?":
                continue
            base = re.sub(r"_lm\d+$", "", r["material"]).lower()
            e = tokens.setdefault(base, {"seen": [], "night": 0.0, "day": 0.0, "px": 0})
            e["seen"].append("%s (%.2f, %d px)" % (sid, r["ratio"], r["pixels"]))
            e["px"] += r["pixels"]
    rows = sorted(tokens.items())
    with open(os.path.join(args.out, "table.md"), "w") as f:
        f.write("# Materials the game draws as bright by night as by day\n\n")
        f.write("ratio >= %.2f, >= %d pixels, over %d stations\n\n| token | seen at |\n|---|---|\n" % (args.ratio, args.pixels, len(results)))
        for base, e in rows:
            f.write("| %s | %s |\n" % (base, "; ".join(e["seen"][:4])))
    print("/* pc/lamps_survey.py table: %d tokens from %d stations, ratio >= %.2f */" % (len(rows), len(results), args.ratio))
    for base, e in rows:
        print('    { "%s", 1 },   /* %s */' % (base, e["seen"][0].split(" (")[0]))
    print("table: %s" % os.path.join(args.out, "table.md"))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--out", default=os.path.join(ROOT, "build", "lamps"))
    sub = ap.add_subparsers(dest="cmd", required=True)
    sub.add_parser("catalog")
    st = sub.add_parser("stations")
    st.add_argument("--limit-per-header", type=int, default=2)
    st.add_argument("--routes", action="store_true")
    at = sub.add_parser("atlas")
    at.add_argument("--frame", type=int, default=3200)
    at.add_argument("--only", nargs="*")
    tb = sub.add_parser("table")
    tb.add_argument("--ratio", type=float, default=0.85)
    tb.add_argument("--pixels", type=int, default=16)
    args = ap.parse_args()
    {"catalog": cmd_catalog, "stations": cmd_stations, "atlas": cmd_atlas, "table": cmd_table}[args.cmd](args)


if __name__ == "__main__":
    main()
