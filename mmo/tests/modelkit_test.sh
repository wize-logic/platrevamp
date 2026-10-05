#!/bin/sh
# modelkit_test.sh -- the G3D model tool, held to what it claims.
#
# modelkit reads every Nitro G3D file Gen 4 and 5 ship (models, texture sets,
# and the five animation kinds), draws them, exports glTF and imports glTF back
# to NSBMD/NSBTX and animation files. The claims checked here, in order:
#
#   1. it reads the decomp's own assets: a model's header numbers come back as
#      the file states them, and a render draws the polygons the shape lists
#      hold (quads split in two);
#   2. ROUND TRIP is the central claim and the strongest check: `roundtrip`
#      exports to glTF, imports that back, and compares what the original and
#      the rebuilt files DRAW -- geometry, UVs, colours, the texture each
#      triangle binds, and every decoded texel -- at four frames of every
#      animation. Fixtures cover a static prop, a skinned 27-joint model with
#      joint + texture-SRT animation, joint + material-colour, texture
#      pattern, and billboards;
#   3. the export is right by a referee that is not modelkit: a numpy glTF
#      poser (modelkit_gltf.py) skins the exported Giratina at three frames and
#      must land on the vertices modelkit's own renderer draws;
#   4. the import is right for a glTF modelkit did not write: a generated
#      two-bone skinned, textured, animated cylinder is imported and its
#      NSBMD+NSBCA must pose where the numpy poser says the glTF does;
#   4b. past the DS's own limits: a 48-bone envelope chain imports (batched
#      joint re-evaluation), and 4x4 compression decodes bit for bit like a
#      decoder written from the hardware description, beating a palette;
#   4c. with Blender installed, billboards face a camera exactly as the DS
#      does, and a Blender edit round trip keeps joint and colour clips;
#   5. a non-G3D input is refused with a message, not a crash;
#   6. with cartridges present (roms/), archives and map containers list,
#      HeartGold and Black map blocks round-trip, and so do the two hardest
#      cases a sweep of every model and clip in the three games turned up
#      (Maya segment scale under uneven animated scale; children inheriting
#      a billboard); without the cartridges that part SKIPs -- this repo
#      ships no cartridge bytes.
#
# SKIPs without a built modelkit (`make -C mmo modelkit`) or the Platinum
# decomp; parts 3-4 SKIP without python3 + numpy.
#
# Usage: modelkit_test.sh <mmo-root> <build-dir>
set -eu

ROOT=${1:?usage: modelkit_test.sh <mmo-root> <build-dir>}
BUILD=${2:?usage: modelkit_test.sh <mmo-root> <build-dir>}
MK="$BUILD/modelkit"
REPO=$(CDPATH= cd -- "$ROOT/.." && pwd)
RES="${DECOMP_DIR:-$REPO/decomp}/pokeplatinum/res"

if [ ! -x "$MK" ]; then
    echo "modelkit: SKIP (no $MK: run \`make -C mmo modelkit\`)"
    exit 0
fi
if [ ! -d "$RES" ]; then
    echo "modelkit: SKIP (no Platinum decomp at $RES)"
    exit 0
fi

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT INT TERM
fail=0
note() { echo "modelkit: $*"; }
bad() { echo "modelkit: FAIL $*"; fail=1; }

TITLE="$RES/graphics/title_screen"
CRYSTAL="$RES/prebuilt/data/crystal.nsbmd"
PROPS="$RES/field/props"

# 1. reading and drawing
out=$("$MK" info "$CRYSTAL")
echo "$out" | grep -q "1 nodes, 1 materials, 1 shapes, 100 verts, 45 polys" ||
    bad "crystal header: $out"
out=$("$MK" render "$CRYSTAL" -s 160x120 -o "$TMP/crystal.png")
echo "$out" | grep -q ": 54 polygons" || bad "crystal render: $out"
[ -s "$TMP/crystal.png" ] || bad "crystal render wrote no PNG"
out=$("$MK" info "$TITLE/giratina.nsbmd" "$TITLE/giratina.nsbca")
echo "$out" | grep -q "27 nodes, 3 materials, 4 shapes" || bad "giratina header: $out"
echo "$out" | grep -q "joint, 121 frames" || bad "giratina joint clip: $out"

# 2. round trips
rt() {
    label=$1
    shift
    if "$MK" roundtrip "$@" > "$TMP/rt.log" 2>&1; then
        note "roundtrip $label: $(tail -1 "$TMP/rt.log" | sed 's/.*: //')"
    else
        bad "roundtrip $label"
        sed 's/^/    /' "$TMP/rt.log"
    fi
}
rt "static prop" "$CRYSTAL"
rt "skinned + joint + texture SRT" "$TITLE/giratina.nsbmd" -a "$TITLE/giratina.nsbca" -a "$TITLE/giratina.nsbta"
rt "joint + material colour" "$TITLE/giratina_face.nsbmd" -a "$TITLE/giratina_face.nsbca" -a "$TITLE/giratina_face.nsbma"
rt "texture pattern" "$PROPS/models/prop_model_082.nsbmd" -a "$PROPS/animations/prop_animation_050.nsbtp"
rt "billboards" "$RES/graphics/field_sprites/models/grunts_group_of_3.nsbmd"

# 3-4. the numpy referee
if command -v python3 >/dev/null 2>&1 && python3 -c "import numpy" 2>/dev/null; then
    PY="$ROOT/tests/modelkit_gltf.py"
    "$MK" export "$TITLE/giratina.nsbmd" -a "$TITLE/giratina.nsbca" -o "$TMP/gira.glb" >/dev/null
    for f in 0 45 90; do
        "$MK" dumpverts "$TITLE/giratina.nsbmd" -a "$TITLE/giratina.nsbca" -f $f > "$TMP/a.txt"
        python3 "$PY" pose "$TMP/gira.glb" 0 "$(python3 -c "print($f/30)")" > "$TMP/b.txt"
        python3 "$PY" cmp "$TMP/a.txt" "$TMP/b.txt" 0.0005 > "$TMP/cmp.txt" ||
            bad "export pose, frame $f: $(cat "$TMP/cmp.txt")"
    done
    note "export posed by numpy at frames 0/45/90: $(sed 's/cmp: //' "$TMP/cmp.txt")"
    python3 "$PY" make "$TMP/generic.glb"
    mkdir -p "$TMP/gen"
    "$MK" import "$TMP/generic.glb" -o "$TMP/gen/cyl.nsbmd" -A "$TMP/gen" > "$TMP/imp.log" ||
        bad "generic import: $(cat "$TMP/imp.log")"
    for f in 0 15 30; do
        "$MK" dumpverts "$TMP/gen/cyl.nsbmd" -a "$TMP/gen/Bend.nsbca" -f $f > "$TMP/a.txt"
        python3 "$PY" pose "$TMP/generic.glb" 0 "$(python3 -c "print($f/30)")" > "$TMP/b.txt"
        python3 "$PY" cmp "$TMP/a.txt" "$TMP/b.txt" 0.0005 > "$TMP/cmp.txt" ||
            bad "generic import pose, frame $f: $(cat "$TMP/cmp.txt")"
    done
    note "generic glTF import posed at frames 0/15/30: $(sed 's/cmp: //' "$TMP/cmp.txt")"
else
    note "SKIP numpy referee (no python3 + numpy)"
fi

# 4b. past the DS limits: a 48-bone envelope chain (more joints than the
# matrix stack) imports through batched joint re-evaluation, and a 4x4-
# compressed texture decodes bit for bit as a decoder written from the
# hardware description says, beating a 256-colour palette on photo-like art
if command -v python3 >/dev/null 2>&1 && python3 -c "import numpy" 2>/dev/null; then
    PY="$ROOT/tests/modelkit_gltf.py"
    python3 "$PY" chain "$TMP/chain.glb" 48
    mkdir -p "$TMP/ch"
    if "$MK" import "$TMP/chain.glb" -o "$TMP/ch/s.nsbmd" -A "$TMP/ch" > "$TMP/imp.log" 2>&1; then
        for f in 0 10; do
            "$MK" dumpverts "$TMP/ch/s.nsbmd" -a "$TMP/ch/Wave.nsbca" -f $f > "$TMP/a.txt"
            python3 "$PY" pose "$TMP/chain.glb" 0 "$(python3 -c "print($f/30)")" > "$TMP/b.txt"
            python3 "$PY" cmp "$TMP/a.txt" "$TMP/b.txt" 0.001 > "$TMP/cmp.txt" ||
                bad "48-bone chain, frame $f: $(cat "$TMP/cmp.txt")"
        done
        note "48-bone chain past the matrix stack: $(sed 's/cmp: //' "$TMP/cmp.txt")"
    else
        bad "48-bone chain import: $(cat "$TMP/imp.log")"
    fi
    python3 - "$TMP/photo.png" <<'PYEOF'
import sys, zlib, struct, math, random
random.seed(1)
w = h = 128
rows = []
for y in range(h):
    r = bytearray(b'\0')
    for x in range(w):
        u, v = x / w, y / h
        c = [0.5 + 0.5 * math.sin(6 * u + 3 * math.cos(4 * v)), 0.5 + 0.5 * math.sin(5 * v + 2 * math.sin(7 * u)),
             0.5 + 0.5 * math.cos(4 * (u + v))]
        r += bytes(max(0, min(255, int(k * 230 + random.gauss(0, 6)))) for k in c) + b'\xff'
    rows.append(bytes(r))
def chunk(t, d):
    return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
open(sys.argv[1], 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0)) +
                              chunk(b'IDAT', zlib.compress(b''.join(rows))) + chunk(b'IEND', b''))
PYEOF
    python3 "$PY" quad "$TMP/photo.glb" "$TMP/photo.png"
    mkdir -p "$TMP/t4" "$TMP/s4" "$TMP/p8"
    "$MK" import "$TMP/photo.glb" -o "$TMP/c4.nsbmd" --texfmt comp4x4 > /dev/null
    "$MK" import "$TMP/photo.glb" -o "$TMP/p8.nsbmd" --texfmt pal256 > /dev/null
    "$MK" textures -o "$TMP/t4" "$TMP/c4.nsbmd" > /dev/null
    "$MK" textures -o "$TMP/p8" "$TMP/p8.nsbmd" > /dev/null
    python3 "$PY" dec4x4 "$TMP/c4.nsbmd" "$TMP/s4"
    q=$(python3 - "$TMP" <<'PYEOF'
import sys, zlib, struct
t = sys.argv[1]
def png(p):
    d = open(p, 'rb').read(); i = 8; z = b''; w = h = 0
    while i < len(d):
        n = struct.unpack('>I', d[i:i + 4])[0]; k = d[i + 4:i + 8]; c = d[i + 8:i + 8 + n]
        if k == b'IHDR': w, h = struct.unpack('>II', c[:8])
        if k == b'IDAT': z += c
        i += 12 + n
    raw = zlib.decompress(z); s = w * 4 + 1; out = bytearray(); prev = bytearray(w * 4)
    for y in range(h):
        f = raw[y * s]; row = bytearray(raw[y * s + 1:(y + 1) * s])
        for x in range(w * 4):
            a = row[x - 4] if x >= 4 else 0; b = prev[x]; c = prev[x - 4] if x >= 4 else 0
            if f == 1: row[x] = (row[x] + a) & 255
            elif f == 2: row[x] = (row[x] + b) & 255
            elif f == 3: row[x] = (row[x] + (a + b) // 2) & 255
            elif f == 4:
                pp = a + b - c; pa, pb, pc = abs(pp - a), abs(pp - b), abs(pp - c)
                row[x] = (row[x] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        out += row; prev = row
    return bytes(out)
import math
src, mk, spec, p8 = png(t + '/photo.png'), png(t + '/t4/img.png'), png(t + '/s4/img.png'), png(t + '/p8/img.png')
def psnr(a, b):
    e = [(a[i] - b[i]) ** 2 for i in range(len(a)) if i % 4 != 3]
    return 10 * math.log10(255 ** 2 / (sum(e) / len(e)))
print('%d %.2f %.2f' % (mk == spec, psnr(src, mk), psnr(src, p8)))
PYEOF
)
    set -- $q
    [ "$1" = 1 ] || bad "4x4: modelkit's decode differs from the spec decoder"
    python3 -c "import sys; sys.exit(0 if $2 > 30 and $2 > $3 else 1)" ||
        bad "4x4 quality: ${2} dB against the palette's ${3} dB"
    note "4x4 texture: decode bit-exact with the spec decoder, ${2} dB (256-colour palette: ${3} dB)"
fi

# 4c. Blender, when installed: the billboard add-on faces a camera exactly
# as the DS does, and an edit round trip (import, export with the add-on)
# brings joint and material-colour clips back unchanged
if command -v blender >/dev/null 2>&1 && python3 -c "import numpy" 2>/dev/null; then
    PY="$ROOT/tests/modelkit_gltf.py"
    GR="$RES/graphics/field_sprites/models/grunts_group_of_3.nsbmd"
    "$MK" export "$GR" -o "$TMP/gr.glb" > /dev/null
    "$MK" dumpverts "$GR" --cam 40,35,25,0,0,0 > "$TMP/a.txt"
    timeout 900 blender -b --python "$ROOT/tests/modelkit_blender.py" -- "$TMP/gr.glb" "$TMP/bl.txt" 40 35 25 0 0 0 \
        > /dev/null 2>&1
    python3 -c "
import numpy as np, sys
A = np.loadtxt('$TMP/a.txt')[:, :3]; B = np.loadtxt('$TMP/bl.txt', ndmin=2)
d = max(np.sqrt(((B - a) ** 2).sum(1)).min() for a in A) / np.ptp(A, axis=0).max()
print('%.5f%%' % (100 * d)); sys.exit(0 if d < 1e-4 else 1)" > "$TMP/cmp.txt" ||
        bad "Blender billboards against the DS: $(cat "$TMP/cmp.txt")"
    note "Blender billboards face the camera as the DS does: $(cat "$TMP/cmp.txt") apart"
    "$MK" export "$TITLE/giratina_face.nsbmd" -a "$TITLE/giratina_face.nsbca" -a "$TITLE/giratina_face.nsbma" \
        -o "$TMP/face.glb" > /dev/null
    timeout 900 blender -b --python "$ROOT/modelkit/blender/nitro_billboards.py" -- roundtrip "$TMP/face.glb" \
        "$TMP/face_bl.glb" > /dev/null 2>&1
    mkdir -p "$TMP/fa"
    if "$MK" import "$TMP/face_bl.glb" -o "$TMP/face_bl.nsbmd" -A "$TMP/fa" > "$TMP/imp.log" 2>&1; then
        for f in 0 100 173; do
            "$MK" dumpverts "$TITLE/giratina_face.nsbmd" -a "$TITLE/giratina_face.nsbca" \
                -a "$TITLE/giratina_face.nsbma" -f $f > "$TMP/a.txt"
            "$MK" dumpverts "$TMP/face_bl.nsbmd" -a "$TMP/fa/op_kao.nsbca" -a "$TMP/fa/op_kao.nsbma" -f $f \
                > "$TMP/b.txt"
            python3 "$PY" cmp "$TMP/a.txt" "$TMP/b.txt" 0.0005 > "$TMP/cmp.txt" ||
                bad "Blender round trip, frame $f: $(cat "$TMP/cmp.txt")"
        done
        note "Blender edit round trip, joint + colour clips: $(sed 's/cmp: //' "$TMP/cmp.txt")"
    else
        bad "Blender round trip import: $(cat "$TMP/imp.log")"
    fi
else
    note "SKIP Blender part (no blender on PATH)"
fi

# 5. refusal
printf 'not a model at all, just some bytes padding it out' > "$TMP/junk.bin"
if "$MK" info "$TMP/junk.bin" > "$TMP/junk.log" 2>&1; then
    bad "a non-G3D file was accepted"
else
    grep -q "not a G3D file" "$TMP/junk.log" || bad "junk refusal said: $(cat "$TMP/junk.log")"
fi

# 6. cartridges
HG="$REPO/roms/pokeheartgold.nds"
BW="$REPO/roms/pokeblack.nds"
if [ -f "$HG" ] && [ -f "$BW" ]; then
    "$MK" ls -g "$HG" > "$TMP/hg.txt"
    grep -q "a/0/6/5 .*676 members, 676 G3D" "$TMP/hg.txt" || bad "HeartGold map archive not found as G3D"
    "$MK" ls "$BW:a/0/0/8" | grep -q "BMD0 (in container)" || bad "Black map container not unwrapped"
    rt "HeartGold map block" "$HG:a/0/6/5:0" -t "$HG:a/0/4/4"
    rt "Black map block" "$BW:a/0/0/8:0" -t "$BW:a/0/1/4"
    # Maya segment scale under a clip that scales joints unevenly: exported
    # through compensation nodes, the case one glTF TRS cannot hold
    rt "Black segment-scale clip" "$BW:a/1/6/0:210" -a "$BW:a/1/6/0:204"
    # billboarded parent whose children inherit its camera-facing matrix,
    # under a visibility clip
    rt "HeartGold billboard + visibility" "$HG:data/demo_climax.narc:7" -a "$HG:data/demo_climax.narc:11"
else
    note "SKIP cartridge part (no roms/pokeheartgold.nds + roms/pokeblack.nds)"
fi

if [ $fail -ne 0 ]; then
    echo "modelkit: FAIL"
    exit 1
fi
echo "modelkit: ok"
