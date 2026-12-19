"""Build the original first-person arm asset for the story chapter.

The detailed right arm, clothed sleeve and hand are lifted from the Sarmat
character rig and re-skinned as a standalone first-person mesh. Two actions are
authored for it: a breathing idle with the knife held low, and the slow-to-fast
stab. The kitchen knife is attached in-engine to the Hand_R socket.

Run with Blender 5.3:
  blender -b --factory-startup --python Tools/SourceUI/Story/make_story_arm.py
"""
import math
import os

import bmesh
import bpy
from mathutils import Matrix, Quaternion, Vector


ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
WORKSPACE = os.path.abspath(os.path.join(ROOT, ".."))
WORK = os.path.join(ROOT, "Saved", "story_work")
os.makedirs(WORK, exist_ok=True)
FBX = os.path.join(WORK, "SK_StoryArm.fbx")
BLEND = os.path.join(ROOT, "Tools", "SourceUI", "Sarmat", "sarmat_animated.blend")
KNIFE = os.path.join(WORKSPACE, "kitchen-knife", "out", "kitchen_knife.fbx")

bpy.ops.wm.open_mainfile(filepath=BLEND)
scene = bpy.context.scene
scene.render.fps = 24
arm = bpy.data.objects["TeenRig"]
ARM_GROUPS = {"Shoulder.R", "UpperArm.R", "LowerArm.R", "Hand.R"}

# Keep only right-arm geometry from the body and hoodie.
copies = []
for source_name in ("Body", "Hoodie"):
    src = bpy.data.objects[source_name]
    dup = src.copy()
    dup.data = src.data.copy()
    scene.collection.objects.link(dup)
    group_names = {g.index: g.name for g in dup.vertex_groups}
    keep = set()
    for v in dup.data.vertices:
        arm_weight = sum(g.weight for g in v.groups if group_names.get(g.group) in ARM_GROUPS)
        if arm_weight > 0.40 and v.co.x < -0.11:
            keep.add(v.index)
    bm = bmesh.new()
    bm.from_mesh(dup.data)
    bm.verts.ensure_lookup_table()
    doomed = [v for v in bm.verts if v.index not in keep]
    bmesh.ops.delete(bm, geom=doomed, context="VERTS")
    bm.to_mesh(dup.data)
    bm.free()
    copies.append(dup)

for obj in bpy.context.view_layer.objects:
    obj.select_set(False)
for dup in copies:
    dup.select_set(True)
bpy.context.view_layer.objects.active = copies[1]
bpy.ops.object.join()
arm_mesh = bpy.context.view_layer.objects.active
arm_mesh.name = "StoryArm"
arm_mesh.data.name = "StoryArmMesh"
print("STORY_ARM_GEOMETRY", len(arm_mesh.data.vertices), len(arm_mesh.data.polygons),
      [m.name if m else None for m in arm_mesh.data.materials])


# The source hand is modelled open, flat along the handle axis. Curl the four
# separate finger islands and the thumb into arcs around the knife handle,
# which lies across the palm (hand-local X) at this grip position.
HANDLE_LOCAL_Y = 0.050
HANDLE_LOCAL_Z = 0.0
hand_rest_matrix = arm.data.bones["Hand.R"].matrix_local.copy()
hand_inv_matrix = hand_rest_matrix.inverted()
hand_group = arm_mesh.vertex_groups.get("Hand.R")
hand_group_index = hand_group.index if hand_group else -1

bm = bmesh.new()
bm.from_mesh(arm_mesh.data)
bm.verts.ensure_lookup_table()
seen_ids = set()
mesh_components = []
for bv in bm.verts:
    if bv.index in seen_ids:
        continue
    stack = [bv]
    seen_ids.add(bv.index)
    comp_indices = []
    while stack:
        current = stack.pop()
        comp_indices.append(current.index)
        for edge in current.link_edges:
            other = edge.other_vert(current)
            if other.index not in seen_ids:
                seen_ids.add(other.index)
                stack.append(other)
    mesh_components.append(comp_indices)
bm.free()

curled_finger_count = 0
for comp_indices in mesh_components:
    if len(comp_indices) not in (32, 40):
        continue
    local_points = [hand_inv_matrix @ arm_mesh.data.vertices[i].co for i in comp_indices]
    avg_hand_weight = sum(
        next((g.weight for g in arm_mesh.data.vertices[i].groups if g.group == hand_group_index), 0.0)
        for i in comp_indices
    ) / len(comp_indices)
    y_base = min(p.y for p in local_points)
    if avg_hand_weight < 0.60 or y_base < 0.0:
        continue
    base_points = [p for p in local_points if p.y < y_base + 0.002]
    z_center = sum(p.z for p in base_points) / len(base_points)
    radius = math.hypot(y_base - HANDLE_LOCAL_Y, z_center - HANDLE_LOCAL_Z)
    theta0 = math.atan2(z_center - HANDLE_LOCAL_Z, y_base - HANDLE_LOCAL_Y)
    for vertex_index, p in zip(comp_indices, local_points):
        along = p.y - y_base
        theta = theta0 - along / radius
        radial_offset = p.z - z_center
        new_y = HANDLE_LOCAL_Y + (radius + radial_offset) * math.cos(theta)
        new_z = HANDLE_LOCAL_Z + (radius + radial_offset) * math.sin(theta)
        arm_mesh.data.vertices[vertex_index].co = hand_rest_matrix @ Vector((p.x, new_y, new_z))
    curled_finger_count += 1
arm_mesh.data.update()
print("STORY_ARM_CURLED_PARTS", curled_finger_count)

# Hide all original full-body meshes; export and preview only the arm.
for obj in scene.objects:
    if obj.type == "MESH" and obj != arm_mesh:
        obj.hide_set(True)
        obj.hide_render = True

for action in list(bpy.data.actions):
    bpy.data.actions.remove(action)
arm.animation_data_create()
arm.animation_data.action = None

def reset_pose():
    for pb in arm.pose.bones:
        pb.rotation_mode = "QUATERNION"
        pb.rotation_quaternion = Quaternion((1, 0, 0, 0))
        pb.location = Vector((0, 0, 0))
        pb.scale = Vector((1, 1, 1))
    bpy.context.view_layer.update()


def aim_bone(name, direction, twist_deg=0.0):
    """Aim a bone's local +Y along direction (metres, armature space)."""
    pb = arm.pose.bones[name]
    target = Vector(direction).normalized()
    rest_rot = pb.bone.matrix_local.to_quaternion()
    rest_y = (rest_rot @ Vector((0, 1, 0))).normalized()
    q_delta = rest_y.rotation_difference(target)
    q_des = Quaternion(target, math.radians(twist_deg)) @ q_delta @ rest_rot
    mat = q_des.to_matrix().to_4x4()
    mat.translation = pb.head.copy()
    pb.matrix = mat
    bpy.context.view_layer.update()


def aim_hand(hand_dir, blade_dir):
    """Orient Hand.R: local +Y along the fingers, local -X along the blade."""
    pb = arm.pose.bones["Hand.R"]
    y_axis = Vector(hand_dir).normalized()
    x_axis = -Vector(blade_dir)
    x_axis = (x_axis - y_axis * x_axis.dot(y_axis)).normalized()
    z_axis = x_axis.cross(y_axis).normalized()
    mat = Matrix((
        (x_axis.x, y_axis.x, z_axis.x),
        (x_axis.y, y_axis.y, z_axis.y),
        (x_axis.z, y_axis.z, z_axis.z),
    )).to_4x4()
    mat.translation = pb.head.copy()
    pb.matrix = mat
    bpy.context.view_layer.update()


def pose_directions(upper, lower, hand_dir, blade_dir):
    reset_pose()
    aim_bone("UpperArm.R", upper)
    aim_bone("LowerArm.R", lower)
    aim_hand(hand_dir, blade_dir)


# Directions are in armature space: +X = screen left, -X = screen right,
# -Y = forward (away from the first-person camera), +Z = up.
# The knife is gripped across the palm, blade leaving the thumb side.
IDLE_U = Vector((-0.34, -0.82, -0.25))
IDLE_L = Vector((0.34, -0.85, 0.40))
IDLE_H = Vector((0.93, -0.15, 0.33))
IDLE_B = Vector((0.22, -0.74, 0.63))
WIND_U = Vector((-0.28, -0.82, 0.05))
WIND_L = Vector((0.22, -0.84, 0.26))
WIND_H = Vector((0.86, 0.05, 0.50))
WIND_B = Vector((0.08, -0.52, 0.85))
HIT_U = Vector((-0.06, -0.96, 0.16))
HIT_L = Vector((0.82, -0.55, 0.16))
HIT_H = Vector((0.82, 0.02, 0.57))
HIT_B = Vector((0.04, -0.90, -0.42))
IDLE_POSE = (IDLE_U, IDLE_L, IDLE_H, IDLE_B)
WIND_POSE = (WIND_U, WIND_L, WIND_H, WIND_B)
HIT_POSE = (HIT_U, HIT_L, HIT_H, HIT_B)


def blend_pose(a, b, t):
    return tuple(va.lerp(vb, t) for va, vb in zip(a, b))

KEYED = ["UpperArm.R", "LowerArm.R", "Hand.R"]
scene.frame_start = 1
scene.frame_end = 85


def key_arm(frame):
    for name in KEYED:
        pb = arm.pose.bones[name]
        pb.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        pb.keyframe_insert(data_path="location", frame=frame)


def create_action(name, keys):
    action = bpy.data.actions.new(name)
    action.use_fake_user = True
    arm.animation_data.action = action
    previous_quats = {}
    for frame, pose in keys:
        scene.frame_set(frame)
        pose_directions(*pose)
        # Keep the quaternion signs continuous so the fast wind-up -> thrust
        # transition never interpolates the long way around.
        for bone_name in KEYED:
            pb = arm.pose.bones[bone_name]
            q = pb.rotation_quaternion.copy()
            if bone_name in previous_quats and previous_quats[bone_name].dot(q) < 0.0:
                q.negate()
                pb.rotation_quaternion = q
            previous_quats[bone_name] = q.copy()
        key_arm(frame)
    return action


idle_keys = []
for frame in range(1, 49, 2):
    t = (frame - 1) / 47.0
    breath = math.sin(2 * math.pi * t)
    idle_keys.append((
        frame,
        (IDLE_U + Vector((0.010 * breath, 0.0, 0.020 * breath)),
         IDLE_L + Vector((0.0, 0.0, 0.025 * breath)),
         IDLE_H + Vector((0.0, 0.0, 0.020 * breath)),
         IDLE_B + Vector((0.0, 0.0, 0.020 * breath))),
    ))
idle_keys.append((49, idle_keys[0][1]))
idle_action = create_action("StoryArm_Idle", idle_keys)

# Slow draw: ~2.15 s to the fully raised knife, then a fast thrust.
stab_keys = [
    (1, IDLE_POSE),
    (20, blend_pose(IDLE_POSE, WIND_POSE, 0.30)),
    (40, blend_pose(IDLE_POSE, WIND_POSE, 0.80)),
    (52, WIND_POSE),
    (55, (WIND_U + Vector((-0.015, -0.06, 0.02)), WIND_L, WIND_H, WIND_B)),
    (59, HIT_POSE),
    (62, (HIT_U + Vector((0.0, -0.04, -0.015)), HIT_L, HIT_H, HIT_B + Vector((0.0, 0.0, -0.06)))),
    (70, (HIT_U + Vector((0.0, -0.045, -0.03)), HIT_L, HIT_H, HIT_B + Vector((0.0, 0.0, -0.08)))),
    (85, IDLE_POSE),
]
stab_action = create_action("StoryArm_Stab", stab_keys)
print("STORY_ARM_ACTIONS", [(a.name, tuple(a.frame_range)) for a in bpy.data.actions])

# Export only the arm mesh and its skeleton/actions.
arm.animation_data.action = idle_action
scene.frame_set(1)
for obj in bpy.context.view_layer.objects:
    obj.select_set(False)
arm_mesh.select_set(True)
arm.select_set(True)
bpy.context.view_layer.objects.active = arm
bpy.ops.export_scene.fbx(
    filepath=FBX,
    use_selection=True,
    object_types={"ARMATURE", "MESH"},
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
    primary_bone_axis="Y",
    secondary_bone_axis="X",
    armature_nodetype="NULL",
    bake_anim=True,
    bake_anim_use_all_bones=True,
    bake_anim_use_nla_strips=False,
    bake_anim_use_all_actions=True,
    bake_anim_force_startend_keying=True,
    bake_anim_step=1.0,
    bake_anim_simplify_factor=0.0,
)
print("STORY_ARM_FBX_OK", FBX, os.path.getsize(FBX))
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(WORK, "story_arm_rigged.blend"))

# Add the kitchen knife for preview only (it is not exported in the arm FBX).
bpy.ops.import_scene.fbx(filepath=KNIFE, use_anim=False)
knife = next(o for o in bpy.context.selected_objects if o.type == "MESH")
hand_rest = arm.data.bones["Hand.R"].matrix_local
local = Matrix.Translation(Vector((-0.073, 0.05, -0.025))) @ Matrix.Rotation(math.radians(180.0), 4, "Z")
knife.matrix_world = arm.matrix_world @ hand_rest @ local
vg = knife.vertex_groups.new(name="Hand.R")
vg.add(list(range(len(knife.data.vertices))), 1.0, "REPLACE")
mod = knife.modifiers.new("HandGrip", "ARMATURE")
mod.object = arm

# First-person preview camera at Sarmat's eye height, looking straight ahead.
scene.render.engine = "BLENDER_WORKBENCH"
scene.render.resolution_x = 960
scene.render.resolution_y = 540
scene.render.resolution_percentage = 100
preview_world = bpy.data.worlds.new("StoryArmPreviewWorld")
preview_world.color = (0.10, 0.14, 0.18)
scene.world = preview_world
try:
    scene.display.shading.light = "STUDIO"
    scene.display.shading.color_type = "MATERIAL"
    scene.display.shading.background_type = "WORLD"
except Exception:
    pass
cam_data = bpy.data.cameras.new("FPCamera")
cam_data.angle = math.radians(86.0)
cam = bpy.data.objects.new("FPCamera", cam_data)
scene.collection.objects.link(cam)
cam.location = (0.0, 0.0, 1.60)
cam.rotation_euler = (Vector((0.0, -1.0, 0.0))).to_track_quat("-Z", "Y").to_euler()
scene.camera = cam

arm.animation_data.action = idle_action
for frame in (1, 25, 49):
    scene.frame_set(frame)
    scene.render.filepath = os.path.join(WORK, "story_arm_idle_%02d.png" % frame)
    bpy.ops.render.render(write_still=True)
arm.animation_data.action = stab_action
for frame in (1, 40, 52, 56, 57, 58, 59, 70, 85):
    scene.frame_set(frame)
    scene.render.filepath = os.path.join(WORK, "story_arm_stab_%02d.png" % frame)
    bpy.ops.render.render(write_still=True)
print("STORY_ARM_PREVIEWS_DONE")
