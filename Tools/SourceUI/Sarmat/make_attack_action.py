"""Author Sarmat's knife-attack animation on the existing Sarmat rig.

Run with Blender 5.3:
  blender -b --factory-startup --python Tools/SourceUI/Sarmat/make_attack_action.py
Outputs Sarmat_Attack.fbx and four preview renders under Saved/attack_work/.
"""
import math
import os

import bpy
from mathutils import Quaternion, Vector


ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
WORK = os.path.join(ROOT, "Saved", "attack_work")
os.makedirs(WORK, exist_ok=True)
BLEND = os.path.join(os.path.dirname(__file__), "sarmat_animated.blend")
FBX = os.path.join(WORK, "Sarmat_Attack.fbx")

bpy.ops.wm.open_mainfile(filepath=BLEND)
scene = bpy.context.scene
arm = bpy.data.objects["TeenRig"]
scene.render.fps = 24
scene.frame_start = 1
scene.frame_end = 17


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


def arm_pose(side, swing, down, bend, forward=0.0):
    # Same basis as the original Idle/Walk exporter, plus a forward/back sweep
    # around Z so the knife can actually cross in front of the body.
    rotate("UpperArm." + side, ((0, 0, 1), forward), ((1, 0, 0), swing), ((0, 1, 0), down))
    rotate("LowerArm." + side, ((0, 1, 0), bend))


ANIMATED = [
    "Hips", "Spine", "Chest", "Head",
    "Shoulder.L", "Shoulder.R",
    "UpperArm.L", "LowerArm.L", "Hand.L",
    "UpperArm.R", "LowerArm.R", "Hand.R",
    "Thigh.L", "Shin.L", "Foot.L",
    "Thigh.R", "Shin.R", "Foot.R",
]


def apply_idle(t=0.0):
    breathe = math.sin(2 * math.pi * t)
    rotate("Spine", ((1, 0, 0), 2.0))
    rotate("Chest", ((1, 0, 0), 0.7 * breathe))
    rotate("Head", ((1, 0, 0), -1.5 + 0.5 * breathe))
    arm_pose("L", -2.0 + 0.7 * breathe, 78.0, 8.0)
    arm_pose("R", -2.0 - 0.7 * breathe, -78.0, -8.0)


def apply_attack_pose(phase):
    if phase == "idle":
        apply_idle(0.0)
        return
    # All three attack poses lean and twist from the hips/chest. Sarmat's
    # right arm rolls back over the shoulder, then cuts diagonally forward.
    if phase == "windup":
        rotate("Hips", ((0, 0, 1), -5.0))
        rotate("Spine", ((1, 0, 0), 4.0), ((0, 0, 1), -12.0))
        rotate("Chest", ((1, 0, 0), 2.0), ((0, 0, 1), -18.0))
        rotate("Head", ((1, 0, 0), -2.0), ((0, 0, 1), 10.0))
        arm_pose("R", -28.0, 34.0, -68.0, forward=-18.0)
        arm_pose("L", -18.0, 62.0, 28.0, forward=14.0)
    elif phase == "strike":
        rotate("Hips", ((0, 0, 1), 6.0))
        rotate("Spine", ((1, 0, 0), 8.0), ((0, 0, 1), 12.0))
        rotate("Chest", ((1, 0, 0), 6.0), ((0, 0, 1), 18.0))
        rotate("Head", ((1, 0, 0), -4.0), ((0, 0, 1), -8.0))
        arm_pose("R", -20.0, -22.0, -14.0, forward=78.0)
        rotate("Hand.R", ((1, 0, 0), 16.0))
        arm_pose("L", 12.0, 58.0, 16.0, forward=-10.0)
    elif phase == "follow":
        rotate("Hips", ((0, 0, 1), 8.0))
        rotate("Spine", ((1, 0, 0), 10.0), ((0, 0, 1), 14.0))
        rotate("Chest", ((1, 0, 0), 9.0), ((0, 0, 1), 22.0))
        rotate("Head", ((1, 0, 0), -4.0), ((0, 0, 1), -12.0))
        arm_pose("R", -8.0, -48.0, -24.0, forward=86.0)
        rotate("Hand.R", ((1, 0, 0), 22.0))
        arm_pose("L", 16.0, 55.0, 20.0, forward=-16.0)


arm.animation_data_create()
attack = bpy.data.actions.new("Sarmat_Attack")
attack.use_fake_user = True
arm.animation_data.action = attack

# A fast wind-up, an aggressive forward cut and a short recovery. 24 fps.
for frame, phase in ((1, "idle"), (4, "windup"), (8, "strike"), (11, "follow"), (17, "idle")):
    scene.frame_set(frame)
    reset_pose()
    apply_attack_pose(phase)
    for bone_name in ANIMATED:
        pb = arm.pose.bones[bone_name]
        pb.keyframe_insert(data_path="rotation_quaternion", frame=frame)

# Keep only the attack action in the exported file. Leave Idle/Walk in the .blend.
arm.animation_data.action = attack
scene.frame_set(1)
for obj in bpy.context.view_layer.objects:
    obj.select_set(False)
arm.select_set(True)
for obj in bpy.data.objects:
    if obj.type == "MESH":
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
    use_tspace=True,
    path_mode="AUTO",
    add_leaf_bones=False,
    primary_bone_axis="Y",
    secondary_bone_axis="X",
    armature_nodetype="NULL",
    bake_anim=True,
    bake_anim_use_all_bones=True,
    bake_anim_use_nla_strips=False,
    bake_anim_use_all_actions=False,
    bake_anim_force_startend_keying=True,
    bake_anim_step=1.0,
    bake_anim_simplify_factor=0.0,
)
print("ATTACK_FBX_OK", FBX, os.path.getsize(FBX))

# Keep a working copy with the new action.
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(WORK, "sarmat_attack.blend"))

# Quick workbench previews for visual verification of the pose.
scene.render.engine = "BLENDER_WORKBENCH"
scene.render.resolution_x = 560
scene.render.resolution_y = 640
scene.render.resolution_percentage = 100
scene.display.shading.light = "STUDIO"
try:
    scene.display.shading.color_type = "MATERIAL"
except Exception:
    pass
world = bpy.data.worlds.new("PreviewWorld")
scene.world = world
cam_data = bpy.data.cameras.new("PreviewCamera")
cam = bpy.data.objects.new("PreviewCamera", cam_data)
scene.collection.objects.link(cam)
cam.location = (1.7, -3.4, 1.4)
target = Vector((0.0, 0.0, 1.05))
cam.rotation_euler = (target - cam.location).to_track_quat("-Z", "Y").to_euler()
scene.camera = cam
for frame in (1, 4, 8, 11, 17):
    scene.frame_set(frame)
    scene.render.filepath = os.path.join(WORK, "attack_%02d.png" % frame)
    bpy.ops.render.render(write_still=True)
print("ATTACK_PREVIEWS_DONE")
