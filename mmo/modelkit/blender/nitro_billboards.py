"""Nitro billboards for Blender -- the part of a modelkit export glTF cannot say.

The DS draws a billboard node (SBC BB) with its rotation replaced by the
camera's, keeping its position and axis lengths; a Y billboard (SBC BBY) keeps
its up axis upright on screen. glTF has no such thing, so `modelkit export`
writes it to node extras (`nitro.billboard`: 1 = BB, 2 = BBY), which Blender's
glTF importer keeps as custom properties. This add-on turns those into
constraints that follow the scene camera, and takes them off again before you
export (otherwise the exporter would bake the camera into the animation).

Install: Edit > Preferences > Add-ons > Install..., pick this file, enable
"Import-Export: Nitro billboards". Use: Object > Nitro billboards > Apply /
Remove with the imported armature selected (or every armature when none is).

Then Object > Nitro billboards > Export glTF for modelkit writes a .glb that
`modelkit import` reads back exactly.

Headless: blender -b --python nitro_billboards.py -- apply in.glb [out.blend]
          blender -b --python nitro_billboards.py -- roundtrip in.glb out.glb
"""

bl_info = {
    "name": "Nitro billboards",
    "description": "Camera-facing nodes from modelkit glTF exports (DS SBC BB/BBY)",
    "blender": (3, 6, 0),
    "version": (1, 0, 0),
    "category": "Import-Export",
}

import sys

import bpy
from mathutils import Matrix, Vector

HELPER = "nitro_billboard_helper"


def _nitro(props):
    try:
        n = props.get("nitro")
    except AttributeError:
        return None
    if n is None:
        return None
    return n.to_dict() if hasattr(n, "to_dict") else dict(n)


def billboard_bones(arm):
    """(bone name, mode) for every bone carrying nitro.billboard."""
    out = []
    for bone in arm.data.bones:
        for props in (bone, arm.pose.bones.get(bone.name)):
            n = _nitro(props) if props is not None else None
            if n and n.get("billboard"):
                out.append((bone.name, int(n["billboard"])))
                break
    return out


def _camera(scene):
    if scene.camera:
        return scene.camera
    for ob in scene.objects:
        if ob.type == 'CAMERA':
            return ob
    return None


def apply(arm, scene):
    """Constrain each billboard bone to the scene camera. Returns the count.

    Blender's glTF importer, with its default bone orientation, gives a bone
    the frame of its glTF node, so the DS rule carries over directly:

    BB  -- the node's world rotation is the camera's (position and axis
           lengths kept): Copy Rotation from the camera, world to world.
    BBY -- the same, then turned about the view axis until the node's own up
           axis points up on screen: a Locked Track (lock Z, track Y) aimed at
           a helper that marks where the node's up axis would point without
           the billboard. The helper hangs off the parent bone at the node's
           rest offset, so it is exact for BBY nodes that do not rotate on
           their own -- what the games use BBY for (trees, signs, sprites).

    A child the DS draws from the node's unbillboarded matrix (no
    nitro.inheritBillboard) copies its transform from a helper on the
    node's parent, exact while neither the node nor that child moves on its
    own; children that inherit the facing simply follow their bone.
    """
    cam = _camera(scene)
    if cam is None:
        raise RuntimeError("Nitro billboards: the scene has no camera to face")
    remove(arm)
    bpy.context.view_layer.update()
    # where every bone is before any constraint: Blender bones carry no rest
    # scale (the importer moves it into the pose), so pose, not rest, is the
    # node's matrix
    posed = {pb.name: arm.matrix_world @ pb.matrix for pb in arm.pose.bones}
    done = 0
    for name, mode in billboard_bones(arm):
        pb = arm.pose.bones[name]
        bone = arm.data.bones[name]
        con = pb.constraints.new('COPY_ROTATION')
        con.name = HELPER
        con.target = cam
        con.target_space = 'WORLD'
        con.owner_space = 'WORLD'
        if mode == 2:
            rest = posed[name]
            up = rest.to_3x3() @ Vector((0, 1, 0))
            up.normalize()
            reach = max(bone.length, 1.0)
            helper = _helper(scene, arm, bone.parent,
                             Matrix.Translation(rest.to_translation() + up * reach), HELPER + "." + name)
            con2 = pb.constraints.new('LOCKED_TRACK')
            con2.name = HELPER + ".up"
            con2.target = helper
            con2.lock_axis = 'LOCK_Z'
            con2.track_axis = 'TRACK_Y'
        # children the DS draws from the node's own (unbillboarded) matrix:
        # pin them to where they hang without it
        for child in bone.children:
            props = _nitro(child) or _nitro(arm.pose.bones[child.name]) or {}
            if props.get("inheritBillboard"):
                continue
            keep = _helper(scene, arm, bone.parent, posed[child.name],
                           HELPER + ".keep." + child.name)
            con3 = arm.pose.bones[child.name].constraints.new('COPY_TRANSFORMS')
            con3.name = HELPER + ".keep"
            con3.target = keep
        done += 1
    return done


def _helper(scene, arm, parent_bone, world, name):
    """An empty fixed to parent_bone (or the armature) at world, hidden."""
    h = bpy.data.objects.new(name, None)
    h[HELPER] = 1
    scene.collection.objects.link(h)
    h.parent = arm
    if parent_bone is not None:
        h.parent_type = 'BONE'
        h.parent_bone = parent_bone.name
    bpy.context.view_layer.update()
    h.matrix_world = world
    h.empty_display_size = 0.05
    h.hide_viewport = True
    return h


def remove(arm):
    """Take the constraints and helper empties off again."""
    n = 0
    for pb in arm.pose.bones:
        for con in list(pb.constraints):
            if con.name.startswith(HELPER):
                pb.constraints.remove(con)
                n += 1
    for ob in list(bpy.data.objects):
        if ob.get(HELPER):
            bpy.data.objects.remove(ob, do_unlink=True)
    return n


def import_from_modelkit(context, path, fps=30):
    """glTF in at the clips' own frame rate: Blender puts keys on scene frames,
    and DS clips are stepped per 1/30 s frame, so a 24 fps scene would move
    them by a frame."""
    context.scene.render.fps = fps
    context.scene.render.fps_base = 1.0
    bpy.ops.import_scene.gltf(filepath=path)


def export_for_modelkit(context, path):
    """glTF out the way `modelkit import` reads it back exactly: billboard
    constraints off (the exporter would bake the camera into the clip), node
    extras on (they carry the Nitro data), and the armature in its current
    pose rather than its rest position -- Blender bones hold no rest scale,
    so the importer put scaled joints' scale into the pose."""
    arms = _armatures(context)
    had = sum(remove(a) for a in arms)
    try:
        bpy.ops.export_scene.gltf(filepath=path, export_format='GLB', export_extras=True,
                                  export_rest_position_armature=False,
                                  export_optimize_animation_size=False,
                                  export_force_sampling=False)
    finally:
        if had:
            for a in arms:
                apply(a, context.scene)


def _armatures(context):
    sel = [o for o in context.selected_objects if o.type == 'ARMATURE']
    return sel or [o for o in context.scene.objects if o.type == 'ARMATURE']


class NITRO_OT_apply(bpy.types.Operator):
    bl_idname = "nitro.billboards_apply"
    bl_label = "Apply Nitro billboards"
    bl_description = "Make billboard nodes from a modelkit export face the scene camera"

    def execute(self, context):
        try:
            n = sum(apply(a, context.scene) for a in _armatures(context))
        except RuntimeError as e:
            self.report({'ERROR'}, str(e))
            return {'CANCELLED'}
        self.report({'INFO'}, "%d billboard bone(s) now face the camera" % n)
        return {'FINISHED'}


class NITRO_OT_remove(bpy.types.Operator):
    bl_idname = "nitro.billboards_remove"
    bl_label = "Remove Nitro billboards"
    bl_description = "Take the billboard constraints off (do this before exporting glTF)"

    def execute(self, context):
        n = sum(remove(a) for a in _armatures(context))
        self.report({'INFO'}, "removed %d billboard constraint(s)" % n)
        return {'FINISHED'}


class NITRO_OT_import(bpy.types.Operator):
    bl_idname = "nitro.import_from_modelkit"
    bl_label = "Import glTF from modelkit"
    bl_description = "Import a modelkit .glb at its clips' 30 fps, so stepped clips keep their frames"
    filepath: bpy.props.StringProperty(subtype='FILE_PATH')
    filter_glob: bpy.props.StringProperty(default="*.glb;*.gltf", options={'HIDDEN'})

    def invoke(self, context, event):
        context.window_manager.fileselect_add(self)
        return {'RUNNING_MODAL'}

    def execute(self, context):
        import_from_modelkit(context, self.filepath)
        return {'FINISHED'}


class NITRO_OT_export(bpy.types.Operator):
    bl_idname = "nitro.export_for_modelkit"
    bl_label = "Export glTF for modelkit"
    bl_description = "Export a .glb that modelkit imports back exactly"
    filepath: bpy.props.StringProperty(subtype='FILE_PATH')
    filter_glob: bpy.props.StringProperty(default="*.glb", options={'HIDDEN'})

    def invoke(self, context, event):
        if not self.filepath:
            self.filepath = "model.glb"
        context.window_manager.fileselect_add(self)
        return {'RUNNING_MODAL'}

    def execute(self, context):
        export_for_modelkit(context, self.filepath)
        self.report({'INFO'}, "wrote " + self.filepath)
        return {'FINISHED'}


class NITRO_MT_menu(bpy.types.Menu):
    bl_idname = "NITRO_MT_menu"
    bl_label = "Nitro billboards"

    def draw(self, context):
        self.layout.operator(NITRO_OT_import.bl_idname, text="Import glTF from modelkit...")
        self.layout.operator(NITRO_OT_apply.bl_idname, text="Apply")
        self.layout.operator(NITRO_OT_remove.bl_idname, text="Remove")
        self.layout.operator(NITRO_OT_export.bl_idname, text="Export glTF for modelkit...")


def _menu(self, context):
    self.layout.menu(NITRO_MT_menu.bl_idname)


def register():
    for c in (NITRO_OT_import, NITRO_OT_apply, NITRO_OT_remove, NITRO_OT_export, NITRO_MT_menu):
        bpy.utils.register_class(c)
    bpy.types.VIEW3D_MT_object.append(_menu)


def unregister():
    bpy.types.VIEW3D_MT_object.remove(_menu)
    for c in (NITRO_MT_menu, NITRO_OT_export, NITRO_OT_remove, NITRO_OT_apply, NITRO_OT_import):
        bpy.utils.unregister_class(c)


if __name__ == "__main__":
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    if argv and argv[0] == "roundtrip":
        bpy.ops.wm.read_factory_settings(use_empty=True)
        import_from_modelkit(bpy.context, argv[1])
        export_for_modelkit(bpy.context, argv[2])
        print("nitro billboards: wrote " + argv[2])
    elif argv and argv[0] == "apply":
        bpy.ops.wm.read_factory_settings(use_empty=True)
        bpy.ops.import_scene.gltf(filepath=argv[1])
        scene = bpy.context.scene
        if _camera(scene) is None:
            cam = bpy.data.objects.new("Camera", bpy.data.cameras.new("Camera"))
            scene.collection.objects.link(cam)
            scene.camera = cam
        n = sum(apply(a, scene) for a in scene.objects if a.type == 'ARMATURE')
        print("nitro billboards: %d bone(s) constrained" % n)
        if len(argv) > 2:
            bpy.ops.wm.save_as_mainfile(filepath=argv[2])
    else:
        register()
