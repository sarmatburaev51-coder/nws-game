"""Rig and animate the supplied teen_girl.fbx for the Varya survivor.

The source FBX is a static T/A-pose mesh set without an armature. This script
builds a lightweight humanoid rig, paints procedural weights from the character
generator's dimensions, authors Idle/Walk actions and exports SK_Varya.fbx.

Run with Blender 5.3:
  blender -b --factory-startup --python Tools/SourceUI/Varya/make_varya_rig.py
"""
import math
import os

import bpy
from mathutils import Matrix, Vector, Quaternion


ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
WORKSPACE = os.path.abspath(os.path.join(ROOT, ".."))
SOURCE = os.path.join(WORKSPACE, "teen-girl", "out", "teen_girl.fbx")
WORK = os.path.join(ROOT, "Saved", "varya_work")
os.makedirs(WORK, exist_ok=True)
FBX = os.path.join(WORK, "SK_Varya.fbx")

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=SOURCE, use_anim=False)
scene = bpy.context.scene
scene.render.fps = 24
scene.frame_start = 1
scene.frame_end = 49

# Joint positions follow the generator constants: height 1.65 m, shoulders at
# (±0.155, 0, 1.265), A-pose arms at 43° below horizontal, wrist 0.51 m away.
ARM_ANG = math.radians(43.0)
SHOULDER_X = 0.155
SHOULDER_Z = 1.265
ARM_LEN = 0.510


def arm_frame(side):
    d = Vector((side * math.cos(ARM_ANG), 0.0, -math.sin(ARM_ANG)))
    return Vector((side * SHOULDER_X, 0.0, SHOULDER_Z)), d


BONES = {
    "Root": ((0.0, 0.0, 0.0), (0.0, -0.12, 0.0), None),
    "Hips": ((0.0, 0.006, 0.93), (0.0, 0.006, 1.03), "Root"),
    "Spine": ((0.0, 0.006, 1.03), (0.0, 0.006, 1.155), "Hips"),
    "Chest": ((0.0, 0.006, 1.155), (0.0, 0.006, 1.33), "Spine"),
    "Neck": ((0.0, 0.006, 1.35), (0.0, 0.006, 1.46), "Chest"),
    "Head": ((0.0, 0.006, 1.44), (0.0, 0.006, 1.64), "Neck"),
}
for _side_name, _side in (("L", 1.0), ("R", -1.0)):
    _s, _d = arm_frame(_side)
    _e = _s + _d * 0.255
    _w = _s + _d * ARM_LEN
    _hand_end = _w + _d * 0.10
    BONES["Shoulder." + _side_name] = ((_side * 0.045, 0.006, 1.31), tuple(_s), "Chest")
    BONES["UpperArm." + _side_name] = (tuple(_s), tuple(_e), "Shoulder." + _side_name)
    BONES["LowerArm." + _side_name] = (tuple(_e), tuple(_w), "UpperArm." + _side_name)
    BONES["Hand." + _side_name] = (tuple(_w), tuple(_hand_end), "LowerArm." + _side_name)
    BONES["Thigh." + _side_name] = ((_side * 0.086, 0.010, 0.925), (_side * 0.088, 0.014, 0.50), "Hips")
    BONES["Shin." + _side_name] = ((_side * 0.088, 0.014, 0.50), (_side * 0.090, 0.018, 0.10), "Thigh." + _side_name)
    BONES["Foot." + _side_name] = ((_side * 0.090, 0.018, 0.10), (_side * 0.090, -0.085, 0.035), "Shin." + _side_name)
    BONES["Toe." + _side_name] = ((_side * 0.090, -0.085, 0.035), (_side * 0.090, -0.155, 0.030), "Foot." + _side_name)

arm_data = bpy.data.armatures.new("VaryaRig")
arm = bpy.data.objects.new("VaryaRig", arm_data)
scene.collection.objects.link(arm)
bpy.context.view_layer.objects.active = arm
arm.select_set(True)
bpy.ops.object.mode_set(mode="EDIT")
edit_bones = {}
for name, (head, tail, parent) in BONES.items():
    bone = arm_data.edit_bones.new(name)
    bone.head = head
    bone.tail = tail
    bone.use_deform = name != "Root"
    edit_bones[name] = bone
for name, (head, tail, parent) in BONES.items():
    if parent:
        edit_bones[name].parent = edit_bones[parent]
        edit_bones[name].use_connect = False
bpy.ops.object.mode_set(mode="OBJECT")


def clamp01(x):
    return max(0.0, min(1.0, x))


def smoothstep(a, b, x):
    if a == b:
        return 1.0 if x >= b else 0.0
    t = clamp01((x - a) / (b - a))
    return t * t * (3.0 - 2.0 * t)


def torso_weights(z):
    hip = 1.0 - smoothstep(0.99, 1.08, z)
    spine = smoothstep(0.99, 1.08, z) * (1.0 - smoothstep(1.10, 1.20, z))
    chest = smoothstep(1.10, 1.20, z) * (1.0 - smoothstep(1.31, 1.37, z))
    neck = smoothstep(1.31, 1.37, z)
    return {"Hips": hip, "Spine": spine, "Chest": chest, "Neck": neck}


def skin_weights(obj):
    name = obj.name
    result = {}
    if name in ("Head", "Hair", "HairStrands", "Ears", "Eyelashes", "Eyelids", "Eyes"):
        for v in obj.data.vertices:
            result[v.index] = {"Head": 1.0}
        return result
    if name == "Neck":
        for v in obj.data.vertices:
            result[v.index] = {"Neck": 1.0}
        return result
    if name in ("Hands", "Nails"):
        for v in obj.data.vertices:
            result[v.index] = {"Hand.L" if v.co.x >= 0 else "Hand.R": 1.0}
        return result
    if name == "Shoes":
        for v in obj.data.vertices:
            side = "L" if v.co.x >= 0 else "R"
            toe = 0.55 * smoothstep(-0.065, -0.135, v.co.y)
            result[v.index] = {"Foot." + side: 1.0 - toe, "Toe." + side: toe}
        return result
    if name == "Tights":
        for v in obj.data.vertices:
            side = "L" if v.co.x >= 0 else "R"
            thigh = smoothstep(0.46, 0.56, v.co.z)
            foot = 1.0 - smoothstep(0.08, 0.16, v.co.z)
            shin = max(0.0, 1.0 - thigh - foot)
            result[v.index] = {
                "Thigh." + side: thigh,
                "Shin." + side: shin,
                "Foot." + side: foot,
            }
        return result
    if name == "Skirt":
        for v in obj.data.vertices:
            w_leg = 0.58 * smoothstep(0.88, 0.56, v.co.z)
            w_hip = 1.0 - w_leg
            weights = {"Hips": w_hip}
            if abs(v.co.x) < 0.035:
                weights["Thigh.L"] = w_leg * 0.5
                weights["Thigh.R"] = w_leg * 0.5
            else:
                side = "L" if v.co.x > 0 else "R"
                weights["Thigh." + side] = w_leg
            result[v.index] = weights
        return result
    if name == "Sweater":
        for v in obj.data.vertices:
            p = v.co
            side = 1.0 if p.x >= 0 else -1.0
            s, d = arm_frame(side)
            t = (p - s).dot(d)
            radial = ((p - s) - d * t).length
            arm_amount = smoothstep(0.005, 0.095, t) * (1.0 - smoothstep(0.07, 0.13, radial))
            weights = {}
            if arm_amount > 0.0:
                lower = smoothstep(0.20, 0.31, t)
                key_side = "L" if side > 0 else "R"
                if lower < 1.0:
                    weights["UpperArm." + key_side] = arm_amount * (1.0 - lower)
                if lower > 0.0:
                    weights["LowerArm." + key_side] = arm_amount * lower
            if arm_amount < 1.0:
                torso = torso_weights(p.z)
                for key, value in torso.items():
                    if value > 0.0:
                        weights[key] = weights.get(key, 0.0) + (1.0 - arm_amount) * value
            result[v.index] = weights
        return result
    # Unknown accessory: follow the head rather than leaving it unskinned.
    return {v.index: {"Head": 1.0} for v in obj.data.vertices}


mesh_objects = []
for obj in list(scene.objects):
    if obj.type != "MESH":
        continue
    mesh_objects.append(obj)
    for group in list(obj.vertex_groups):
        obj.vertex_groups.remove(group)
    weights = skin_weights(obj)
    by_bone = {}
    for index, values in weights.items():
        total = sum(values.values())
        if total <= 0.0:
            values = {"Hips": 1.0}
            total = 1.0
        for bone_name, weight in values.items():
            if weight > 1e-5:
                by_bone.setdefault(bone_name, []).append((index, weight / total))
    for bone_name, items in by_bone.items():
        group = obj.vertex_groups.new(name=bone_name)
        for index, weight in items:
            group.add([index], weight, "REPLACE")
    obj.parent = arm
    obj.matrix_parent_inverse = Matrix.Identity(4)
    modifier = obj.modifiers.new("Armature", "ARMATURE")
    modifier.object = arm
    modifier.use_vertex_groups = True


def q_world(pb, axis, deg):
    q_rest = pb.bone.matrix_local.to_quaternion()
    axis_local = q_rest.inverted() @ Vector(axis)
    return Quaternion(axis_local, math.radians(deg))


def reset_pose():
    for pb in arm.pose.bones:
        pb.rotation_mode = "QUATERNION"
        pb.rotation_quaternion = Quaternion((1, 0, 0, 0))
        pb.location = Vector((0, 0, 0))


def rotate(name, *parts):
    pb = arm.pose.bones[name]
    pb.rotation_mode = "QUATERNION"
    q = Quaternion((1, 0, 0, 0))
    for axis, deg in parts:
        q = q @ q_world(pb, axis, deg)
    pb.rotation_quaternion = q


def arm_pose(side, swing, down, bend):
    # The rest pose is already an A-pose, so `down` only nudges the arms closer
    # to the body; swing is a relaxed forward/backward walk cycle.
    rotate("UpperArm." + side, ((1, 0, 0), swing), ((0, 1, 0), down))
    rotate("LowerArm." + side, ((0, 1, 0), bend))


ANIMATED = [
    "Hips", "Spine", "Chest", "Head",
    "Shoulder.L", "Shoulder.R",
    "UpperArm.L", "LowerArm.L", "Hand.L",
    "UpperArm.R", "LowerArm.R", "Hand.R",
    "Thigh.L", "Shin.L", "Foot.L",
    "Thigh.R", "Shin.R", "Foot.R",
]


def apply_idle(t):
    breathe = math.sin(2 * math.pi * t)
    rotate("Spine", ((1, 0, 0), 1.5))
    rotate("Chest", ((1, 0, 0), 0.6 * breathe), ((0, 0, 1), 1.2 * breathe))
    rotate("Head", ((1, 0, 0), -1.0 + 0.4 * breathe), ((0, 0, 1), 2.5 * breathe))
    arm_pose("L", 0.8 * breathe, 26.0, 4.0)
    arm_pose("R", -0.8 * breathe, -26.0, -4.0)


def apply_walk(t):
    ph = 2 * math.pi * t
    c = math.cos(ph)
    s = math.sin(ph)
    rotate("Spine", ((1, 0, 0), 3.0), ((0, 0, 1), -2.0 * c))
    rotate("Chest", ((1, 0, 0), 1.0), ((0, 0, 1), 4.0 * c))
    rotate("Head", ((1, 0, 0), -2.0), ((0, 0, 1), -2.0 * c))
    arm_pose("L", 12.0 * c, 24.0, 4.0)
    arm_pose("R", -12.0 * c, -24.0, -4.0)
    rotate("Thigh.L", ((1, 0, 0), -20.0 * c))
    rotate("Thigh.R", ((1, 0, 0), 20.0 * c))
    rotate("Shin.L", ((1, 0, 0), 5.0 + 28.0 * max(0.0, -s)))
    rotate("Shin.R", ((1, 0, 0), 5.0 + 28.0 * max(0.0, s)))
    rotate("Foot.L", ((1, 0, 0), -4.0 * c))
    rotate("Foot.R", ((1, 0, 0), 4.0 * c))
    rotate("Hips", ((1, 0, 0), 0.9 * s))


arm.animation_data_create()


def create_action(name, frame_count, pose_fn):
    action = bpy.data.actions.new(name)
    action.use_fake_user = True
    arm.animation_data.action = action
    for frame in range(1, frame_count + 1, 2):
        scene.frame_set(frame)
        reset_pose()
        pose_fn((frame - 1) / (frame_count - 1))
        for bone_name in ANIMATED:
            pb = arm.pose.bones[bone_name]
            pb.keyframe_insert(data_path="rotation_quaternion", frame=frame)
    return action


idle = create_action("Varya_Idle", 49, apply_idle)
walk = create_action("Varya_Walk", 25, apply_walk)
print("VARIA_ACTIONS", [(a.name, tuple(a.frame_range)) for a in bpy.data.actions])

arm.animation_data.action = idle
scene.frame_set(1)
for obj in bpy.context.view_layer.objects:
    obj.select_set(False)
for obj in mesh_objects + [arm]:
    obj.select_set(True)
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
print("VARIA_FBX_OK", FBX, os.path.getsize(FBX))
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(WORK, "varya_rigged.blend"))

# Workbench previews so the rig deformation can be inspected quickly.
scene.render.engine = "BLENDER_WORKBENCH"
scene.render.resolution_x = 540
scene.render.resolution_y = 720
scene.render.resolution_percentage = 100
scene.display.shading.light = "STUDIO"
try:
    scene.display.shading.color_type = "MATERIAL"
except Exception:
    pass
cam_data = bpy.data.cameras.new("PreviewCamera")
cam = bpy.data.objects.new("PreviewCamera", cam_data)
scene.collection.objects.link(cam)
cam.location = (0.45, -3.2, 1.15)
target = Vector((0.0, 0.0, 0.88))
cam.rotation_euler = (target - cam.location).to_track_quat("-Z", "Y").to_euler()
scene.camera = cam
arm.animation_data.action = idle
for frame in (1, 25):
    scene.frame_set(frame)
    scene.render.filepath = os.path.join(WORK, "varya_idle_%02d.png" % frame)
    bpy.ops.render.render(write_still=True)
arm.animation_data.action = walk
for frame in (1, 7, 13, 19):
    scene.frame_set(frame)
    scene.render.filepath = os.path.join(WORK, "varya_walk_%02d.png" % frame)
    bpy.ops.render.render(write_still=True)
print("VARIA_PREVIEWS_DONE")
