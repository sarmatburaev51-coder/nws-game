"""Pose the supplied KFS 'povelitel' model as a relaxed standing person.

The FBX is a single static mesh in an A-pose. It has no armature, so the arms
are relaxed mathematically around the shoulder pivots with a smooth falloff.
The result is exported as an ordinary static mesh for the story scene.

Run with Blender 5.3:
  blender -b --factory-startup --python Tools/SourceUI/Story/pose_victim.py
"""
import math
import os

import bpy
import bmesh
from mathutils import Quaternion, Vector


ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
SOURCE = os.path.join(os.path.expanduser("~"), "Downloads", "Telegram Desktop", "sarmat povelitel kfs.fbx")
WORK = os.path.join(ROOT, "Saved", "story_work")
os.makedirs(WORK, exist_ok=True)
FBX = os.path.join(WORK, "SM_StoryVictim.fbx")

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=SOURCE, use_anim=False)
obj = next(o for o in bpy.context.scene.objects if o.type == "MESH")
mesh = obj.data

# Bake the small import offset so all coordinates below are in world metres.
mesh.transform(obj.matrix_world)
obj.matrix_world.identity()

def clamp01(x):
    return max(0.0, min(1.0, x))


def smoothstep(a, b, x):
    t = clamp01((x - a) / (b - a))
    return t * t * (3.0 - 2.0 * t)


# The source figure is 3.289 m tall in Blender units. The relaxed pose is
# authored at that scale, then the whole figure is scaled to 1.80 m.
# Shoulder pivot: ~0.235 m from the spine at z ~2.72 m in source units.
SHOULDER_X = 0.235
SHOULDER_Z = 2.72
ARM_DROP_DEG = 30.0
ARM_DX = 0.597
ARM_DZ = -0.802

for v in mesh.vertices:
    p = v.co.copy()
    side = 1.0 if p.x >= 0.0 else -1.0
    pivot = Vector((side * SHOULDER_X, 0.0, SHOULDER_Z))
    direction = Vector((side * ARM_DX, 0.0, ARM_DZ))
    rel = p - pivot
    t = rel.dot(direction)
    radial = math.sqrt(max(0.0, (rel.x - direction.x * t) ** 2 + (rel.z - direction.z * t) ** 2))
    w = smoothstep(-0.06, 0.22, t) * (1.0 - smoothstep(0.18, 0.34, radial))
    if w <= 0.0:
        continue
    q = Quaternion((0, 1, 0), math.radians(side * ARM_DROP_DEG))
    partial = Quaternion((1, 0, 0, 0)).slerp(q, w)
    v.co = pivot + partial @ rel

mesh.update()
zmin = min(v.co.z for v in mesh.vertices)
zmax = max(v.co.z for v in mesh.vertices)
scale = 1.80 / (zmax - zmin)
for v in mesh.vertices:
    v.co.x *= scale
    v.co.y *= scale
    v.co.z = (v.co.z - zmin) * scale
mesh.update()

# The supplied FBX contains a couple of loose vertices/edges. Unreal's static
# mesh importer rejects those, so strip anything not part of a face and
# triangulate for a clean MeshDescription.
bm = bmesh.new()
bm.from_mesh(mesh)
loose_verts = [v for v in bm.verts if not v.link_faces]
if loose_verts:
    bmesh.ops.delete(bm, geom=loose_verts, context="VERTS")
loose_edges = [e for e in bm.edges if not e.link_faces]
if loose_edges:
    bmesh.ops.delete(bm, geom=loose_edges, context="EDGES")
bmesh.ops.triangulate(bm, faces=list(bm.faces))
bm.to_mesh(mesh)
bm.free()
mesh.update()

obj.name = "StoryVictim"
mesh.name = "StoryVictimMesh"

# Stable ASCII material slot names for Unreal.
for index, material in enumerate(mesh.materials):
    if material is not None:
        material.name = "M_StoryVictim_%02d" % index

for poly in mesh.polygons:
    poly.use_smooth = True

for scene_obj in bpy.context.view_layer.objects:
    scene_obj.select_set(False)
obj.select_set(True)
bpy.context.view_layer.objects.active = obj

bpy.ops.export_scene.fbx(
    filepath=FBX,
    use_selection=True,
    object_types={"MESH"},
    apply_unit_scale=True,
    apply_scale_options="FBX_SCALE_ALL",
    axis_forward="-Z",
    axis_up="Y",
    use_mesh_modifiers=True,
    mesh_smooth_type="FACE",
    use_tspace=True,
    path_mode="COPY",
    embed_textures=True,
    add_leaf_bones=False,
    bake_anim=False,
)
print("VICTIM_FBX_OK", FBX, os.path.getsize(FBX))

scene = bpy.context.scene
scene.render.engine = "BLENDER_WORKBENCH"
scene.render.resolution_x = 650
scene.render.resolution_y = 850
scene.render.resolution_percentage = 100
try:
    scene.display.shading.light = "STUDIO"
    scene.display.shading.color_type = "MATERIAL"
except Exception:
    pass
cam_data = bpy.data.cameras.new("PreviewCamera")
cam = bpy.data.objects.new("PreviewCamera", cam_data)
scene.collection.objects.link(cam)
cam_data.type = "ORTHO"
cam_data.ortho_scale = 2.1
for tag, pos in (("front", (0.0, -5.0, 0.92)), ("back", (0.0, 5.0, 0.92)), ("threeq", (2.7, -4.2, 1.0))):
    cam.location = pos
    cam.rotation_euler = (Vector((0.0, 0.0, 0.92)) - cam.location).to_track_quat("-Z", "Y").to_euler()
    scene.camera = cam
    scene.render.filepath = os.path.join(WORK, "victim_posed_%s.png" % tag)
    bpy.ops.render.render(write_still=True)
print("VICTIM_PREVIEWS_DONE")
