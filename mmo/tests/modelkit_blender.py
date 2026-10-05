"""modelkit_blender.py -- run inside Blender: does the billboard add-on face a
camera the way the DS does?

    blender -b --python modelkit_blender.py -- MODEL.glb OUT.txt ex ey ez tx ty tz

Imports the glb with Blender's own glTF importer (default options), applies
mmo/modelkit/blender/nitro_billboards.py, puts a camera at eye (ex,ey,ez)
looking at (tx,ty,tz) -- glTF coordinates, Y up -- and writes every deformed
vertex in glTF coordinates, one "x y z" per line, for comparison with
`modelkit dumpverts --cam ...` on the same model.
"""
import os
import sys

import bpy
from mathutils import Matrix, Vector

argv = sys.argv[sys.argv.index("--") + 1:]
glb, out = argv[0], argv[1]
eye = Vector([float(v) for v in argv[2:5]])
tgt = Vector([float(v) for v in argv[5:8]])

here = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(here, "..", "modelkit", "blender"))
import nitro_billboards  # noqa: E402

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=glb)
scene = bpy.context.scene


def to_blender(v):  # glTF (x, y, z) -> Blender (x, -z, y)
    return Vector((v.x, -v.z, v.y))


cam = bpy.data.objects.new("Camera", bpy.data.cameras.new("Camera"))
scene.collection.objects.link(cam)
scene.camera = cam
e, t = to_blender(eye), to_blender(tgt)
fwd = (t - e).normalized()
# camera looks down its -Z with +Y up; world up is Blender +Z
right = fwd.cross(Vector((0, 0, 1))).normalized()
up = right.cross(fwd)
rot = Matrix((right, up, -fwd)).transposed()
cam.matrix_world = Matrix.Translation(e) @ rot.to_4x4()

n = sum(nitro_billboards.apply(a, scene) for a in scene.objects if a.type == 'ARMATURE')
bpy.context.view_layer.update()
dg = bpy.context.evaluated_depsgraph_get()
pts = []
for ob in scene.objects:
    if ob.type != 'MESH':
        continue
    ev = ob.evaluated_get(dg)
    me = ev.to_mesh()
    for v in me.vertices:
        w = ev.matrix_world @ v.co
        pts.append((w.x, w.z, -w.y))  # back to glTF
    ev.to_mesh_clear()
with open(out, "w") as f:
    for p in pts:
        f.write("%.6f %.6f %.6f\n" % p)
print("modelkit_blender: %d billboard bone(s), %d vertices" % (n, len(pts)))
