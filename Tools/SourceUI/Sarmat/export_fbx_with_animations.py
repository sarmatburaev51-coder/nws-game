# -*- coding: utf-8 -*-
import bpy, math, os
from mathutils import Vector, Quaternion

model = r"C:\Users\BushidoPC\Documents\deepseek-harness\default-workspace\teen-character\out\teen_character.blend1"
outdir = r"C:\Users\BushidoPC\Documents\deepseek-harness\default-workspace\NWS\Saved\sarmat_work"
fbx_path = os.path.join(outdir, "SK_Sarmat.fbx")
bpy.ops.wm.open_mainfile(filepath=model)
scene = bpy.context.scene
arm = bpy.data.objects['TeenRig']
scene.render.fps = 24
scene.frame_start = 1
scene.frame_end = 49

meshes = [o for o in bpy.data.objects if o.type == 'MESH']

def q_world(pb, axis, deg):
    q_rest = pb.bone.matrix_local.to_quaternion()
    axis_local = q_rest.inverted() @ Vector(axis)
    return Quaternion(axis_local, math.radians(deg))

def set_rot(name, axis, deg):
    pb = arm.pose.bones[name]
    pb.rotation_mode = 'QUATERNION'
    pb.rotation_quaternion = q_world(pb, axis, deg)

def arm_pose(side, swing, down, bend):
    pb = arm.pose.bones['UpperArm.' + side]
    q = q_world(pb, (1, 0, 0), swing) @ q_world(pb, (0, 1, 0), down)
    pb.rotation_mode = 'QUATERNION'
    pb.rotation_quaternion = q
    lb = arm.pose.bones['LowerArm.' + side]
    lb.rotation_mode = 'QUATERNION'
    lb.rotation_quaternion = q_world(lb, (0, 1, 0), bend)

def reset_pose():
    for pb in arm.pose.bones:
        pb.rotation_mode = 'QUATERNION'
        pb.rotation_quaternion = Quaternion((1, 0, 0, 0))
        pb.location = Vector((0, 0, 0))

def apply_idle(t):
    breathe = math.sin(2 * math.pi * t)
    set_rot('Spine', (1, 0, 0), 2.0)
    set_rot('Chest', (1, 0, 0), 0.7 * breathe)
    set_rot('Head', (1, 0, 0), -1.5 + 0.5 * breathe)
    arm_pose('L', -2.0 + 0.7 * breathe, 78.0, 8.0)
    arm_pose('R', -2.0 - 0.7 * breathe, -78.0, -8.0)

def apply_walk(t):
    ph = 2 * math.pi * t
    c = math.cos(ph)
    s = math.sin(ph)
    set_rot('Spine', (1, 0, 0), 4.0)
    set_rot('Chest', (1, 0, 0), 1.0)
    set_rot('Head', (1, 0, 0), -3.0)
    arm_pose('L', 20.0 * c, 78.0, 12.0)
    arm_pose('R', -20.0 * c, -78.0, -12.0)
    set_rot('Thigh.L', (1, 0, 0), -25.0 * c)
    set_rot('Thigh.R', (1, 0, 0), 25.0 * c)
    set_rot('Shin.L', (1, 0, 0), 6.0 + 34.0 * max(0.0, -s))
    set_rot('Shin.R', (1, 0, 0), 6.0 + 34.0 * max(0.0, s))

animated_bones = ['Spine', 'Chest', 'Head',
                  'UpperArm.L', 'UpperArm.R', 'LowerArm.L', 'LowerArm.R',
                  'Thigh.L', 'Thigh.R', 'Shin.L', 'Shin.R']

arm.animation_data_create()

def create_action(name, frame_count, pose_fn):
    action = bpy.data.actions.new(name)
    action.use_fake_user = True
    arm.animation_data.action = action
    for frame in range(1, frame_count + 1, 2):
        scene.frame_set(frame)
        reset_pose()
        pose_fn((frame - 1) / (frame_count - 1))
        for bone_name in animated_bones:
            pb = arm.pose.bones[bone_name]
            pb.keyframe_insert(data_path='rotation_quaternion', frame=frame)
        # keep all bones keyed at start/end for clean loops
    return action

idle = create_action('Sarmat_Idle', 49, apply_idle)
walk = create_action('Sarmat_Walk', 25, apply_walk)
print('ACTIONS', [a.name for a in bpy.data.actions])
for a in bpy.data.actions:
    print('ACTION', a.name, tuple(round(v, 2) for v in a.frame_range), 'slots', len(a.slots) if hasattr(a, 'slots') else 'n/a')

arm.animation_data.action = idle
scene.frame_start = 1
scene.frame_end = 49
scene.frame_set(1)

# select only the character rig and meshes
for obj in bpy.context.view_layer.objects:
    obj.select_set(False)
for obj in meshes + [arm]:
    obj.select_set(True)
bpy.context.view_layer.objects.active = arm

bpy.ops.export_scene.fbx(
    filepath=fbx_path,
    use_selection=True,
    object_types={'ARMATURE', 'MESH'},
    apply_unit_scale=True,
    apply_scale_options='FBX_SCALE_ALL',
    axis_forward='-Z',
    axis_up='Y',
    use_mesh_modifiers=True,
    mesh_smooth_type='FACE',
    use_tspace=True,
    path_mode='COPY',
    embed_textures=True,
    add_leaf_bones=False,
    primary_bone_axis='Y',
    secondary_bone_axis='X',
    armature_nodetype='NULL',
    bake_anim=True,
    bake_anim_use_all_bones=True,
    bake_anim_use_nla_strips=False,
    bake_anim_use_all_actions=True,
    bake_anim_force_startend_keying=True,
    bake_anim_step=1.0,
    bake_anim_simplify_factor=0.0,
)
print('FBX_OK', fbx_path, os.path.getsize(fbx_path))
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(outdir, 'sarmat_animated.blend'))
print('BLEND_SAVED')
