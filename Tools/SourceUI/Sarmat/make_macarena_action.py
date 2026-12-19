# -*- coding: utf-8 -*-
import bpy, math, os
from mathutils import Vector, Quaternion

model = r"C:\Users\BushidoPC\Documents\deepseek-harness\default-workspace\teen-character\out\teen_character.blend1"
outdir = r"C:\Users\BushidoPC\Documents\deepseek-harness\default-workspace\NWS\Saved\emote_work"
bpy.ops.wm.open_mainfile(filepath=model)
scene = bpy.context.scene
arm = bpy.data.objects['TeenRig']
scene.render.fps = 24
arm.animation_data_create()

ARM_BONES = ['UpperArm.L', 'UpperArm.R', 'LowerArm.L', 'LowerArm.R']
BODY_BONES = ['Hips', 'Spine', 'Chest', 'Head', 'Thigh.L', 'Thigh.R']

def q_world(pb, axis, deg):
    q_rest = pb.bone.matrix_local.to_quaternion()
    return Quaternion(q_rest.inverted() @ Vector(axis), math.radians(deg))

def bone_q(name, rots):
    pb = arm.pose.bones[name]
    q = Quaternion((1, 0, 0, 0))
    for axis, deg in rots:
        q = q @ q_world(pb, axis, deg)
    return q

def arm_pose(ul, ll, ur, lr):
    return {
        'UpperArm.L': bone_q('UpperArm.L', ul),
        'LowerArm.L': bone_q('LowerArm.L', ll),
        'UpperArm.R': bone_q('UpperArm.R', ur),
        'LowerArm.R': bone_q('LowerArm.R', lr),
    }

# Macarena-inspired arm poses: R arm forward, L bent at the chest; mirrored; arms out; hands on head; hands at hips.
poses = {
    'A': arm_pose(
        [((0, 1, 0), 55), ((0, 0, 1), -20)], [((0, 0, 1), -100)],
        [((1, 0, 0), 5), ((0, 0, 1), 85)], []),
    'B': arm_pose(
        [((1, 0, 0), 5), ((0, 0, 1), -85)], [],
        [((0, 1, 0), -55), ((0, 0, 1), 20)], [((0, 0, 1), 100)]),
    'C': arm_pose(
        [((0, 1, 0), 60)], [((0, 0, 1), -60)],
        [((0, 1, 0), -10)], []),
    'D': arm_pose(
        [((0, 1, 0), 10)], [],
        [((0, 1, 0), -60)], [((0, 0, 1), 60)]),
    'E': arm_pose(
        [((0, 1, 0), -30), ((0, 0, 1), -20)], [((0, 1, 0), -110)],
        [((0, 1, 0), 30), ((0, 0, 1), 20)], [((0, 1, 0), 110)]),
    'F': arm_pose(
        [((0, 1, 0), 60)], [((0, 0, 1), -60)],
        [((0, 1, 0), -60)], [((0, 0, 1), 60)]),
    'H': arm_pose(
        [((0, 1, 0), 20)], [],
        [((0, 1, 0), -20)], []),
}

BEAT_POSES = ['A', 'B', 'A', 'B', 'C', 'D', 'C', 'D', 'E', 'F', 'E', 'F', 'H', 'H', 'H', 'H']
BEAT_FRAMES = 12
TOTAL_FRAMES = 16 * BEAT_FRAMES + 1  # 193

def smoothstep(t):
    t = max(0.0, min(1.0, t))
    return t * t * (3.0 - 2.0 * t)

def slerp_pose(a, b, alpha):
    out = {}
    for name in ARM_BONES:
        qa = a[name]
        qb = b[name]
        if qa.dot(qb) < 0.0:
            qb = Quaternion((-qb.w, -qb.x, -qb.y, -qb.z))
        out[name] = qa.slerp(qb, alpha)
    return out

def arm_pose_at(frame):
    # 0-based frame, 0..192 (193 is the loop-closing duplicate of frame 0)
    f = frame - 1
    beat = f // BEAT_FRAMES
    local = f % BEAT_FRAMES
    if f >= 189:
        # Blend the final hip-wiggle pose back into pose A before the loop wraps.
        alpha = smoothstep((f - 188) / 5.0)
        return slerp_pose(poses['H'], poses['A'], alpha)
    current = poses[BEAT_POSES[beat]]
    if beat == 0 or local >= 4:
        return current
    previous = poses[BEAT_POSES[beat - 1]]
    return slerp_pose(previous, current, smoothstep(local / 4.0))

def set_identity_all():
    for pb in arm.pose.bones:
        pb.rotation_mode = 'QUATERNION'
        pb.rotation_quaternion = Quaternion((1, 0, 0, 0))
        pb.location = Vector((0, 0, 0))

def apply_frame_pose(frame):
    set_identity_all()
    f = frame - 1
    b = f / float(BEAT_FRAMES)
    # Continuous groove.
    fast = b >= 12.0
    phase = (2.0 * math.pi if fast else math.pi) * b
    hips_y = (9.0 if fast else 5.0) * math.sin(phase)
    beat_sin = math.sin(2.0 * math.pi * b)
    twist = math.sin(2.0 * math.pi * b)
    spine_x = 2.0 + 1.2 * beat_sin
    chest_x = 0.8 * beat_sin
    head_x = -2.0 + 2.0 * beat_sin
    spine_y = -0.35 * hips_y
    chest_y = -0.15 * hips_y
    head_y = -0.5 * hips_y
    spine_z = (7.0 if fast else 5.0) * twist
    chest_z = (4.0 if fast else 3.0) * twist
    head_z = -0.8 * (spine_z + chest_z)

    arm_q = arm_pose_at(frame)
    for name, q in arm_q.items():
        pb = arm.pose.bones[name]
        pb.rotation_mode = 'QUATERNION'
        pb.rotation_quaternion = q

    body = {
        'Hips': [((0, 1, 0), hips_y)],
        'Spine': [((1, 0, 0), spine_x), ((0, 1, 0), spine_y), ((0, 0, 1), spine_z)],
        'Chest': [((1, 0, 0), chest_x), ((0, 1, 0), chest_y), ((0, 0, 1), chest_z)],
        'Head': [((1, 0, 0), head_x), ((0, 1, 0), head_y), ((0, 0, 1), head_z)],
        'Thigh.L': [((0, 1, 0), -0.9 * hips_y)],
        'Thigh.R': [((0, 1, 0), -0.9 * hips_y)],
    }
    for name, rots in body.items():
        pb = arm.pose.bones[name]
        pb.rotation_mode = 'QUATERNION'
        pb.rotation_quaternion = bone_q(name, rots)

# Build the action.
action = bpy.data.actions.new('Sarmat_Macarena')
action.use_fake_user = True
arm.animation_data.action = action
all_bones = ARM_BONES + BODY_BONES
for frame in range(1, TOTAL_FRAMES + 1):
    scene.frame_set(frame)
    apply_frame_pose(frame)
    for name in all_bones:
        arm.pose.bones[name].keyframe_insert(data_path='rotation_quaternion', frame=frame)

# Keep the loop exact: final frame is pose A with the neutral body pose.
scene.frame_set(TOTAL_FRAMES)
apply_frame_pose(TOTAL_FRAMES)
print('ACTION_RANGE', tuple(round(v, 2) for v in action.frame_range))

# --- Render a few preview frames for visual inspection. ---
for pb in arm.pose.bones:
    pb.rotation_mode = 'QUATERNION'

scene.render.engine = 'BLENDER_EEVEE'
scene.render.film_transparent = True
scene.render.image_settings.file_format = 'PNG'
scene.render.image_settings.color_mode = 'RGBA'
scene.render.resolution_x = 420
scene.render.resolution_y = 600
scene.render.resolution_percentage = 100
world = scene.world or bpy.data.worlds.new('W')
scene.world = world
world.use_nodes = True
bg = world.node_tree.nodes.get('Background')
bg.inputs['Color'].default_value = (0.005, 0.005, 0.008, 1.0)
bg.inputs['Strength'].default_value = 0.25
def add_area(name, loc, energy, color, size):
    data = bpy.data.lights.new(name, 'AREA'); data.energy = energy; data.color = color; data.size = size
    ob = bpy.data.objects.new(name, data); scene.collection.objects.link(ob)
    ob.location = loc; ob.rotation_euler = (Vector((0, 0, 1.1)) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()
add_area('Key', (-2.2, -3.5, 2.8), 550, (0.85, 0.9, 1.0), 2.5)
add_area('RimRed', (1.8, 1.8, 2.6), 650, (1.0, 0.08, 0.04), 2.0)
add_area('Fill', (2.2, -2.5, 1.3), 110, (0.55, 0.6, 0.8), 2.0)
cam_data = bpy.data.cameras.new('Cam'); cam_data.lens = 50
cam = bpy.data.objects.new('Cam', cam_data); scene.collection.objects.link(cam)
cam.location = (0.8, -4.4, 1.35); cam.rotation_euler = (Vector((0, 0, 0.95)) - cam.location).to_track_quat('-Z', 'Y').to_euler()
scene.camera = cam

for frame in (1, 17, 53, 65, 101, 113, 149, 173, 191):
    scene.frame_set(frame)
    scene.render.filepath = os.path.join(outdir, 'macarena_frame_%03d.png' % frame)
    bpy.ops.render.render(write_still=True)

# Save a working blend and export an animation FBX (single active action).
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(outdir, 'sarmat_macarena.blend'))

for obj in bpy.context.view_layer.objects:
    obj.select_set(False)
for obj in [o for o in bpy.data.objects if o.type == 'MESH'] + [arm]:
    obj.select_set(True)
bpy.context.view_layer.objects.active = arm
scene.frame_start = 1
scene.frame_end = TOTAL_FRAMES
scene.frame_set(1)
fbx_path = os.path.join(outdir, 'Sarmat_Macarena.fbx')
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
    path_mode='AUTO',
    embed_textures=False,
    add_leaf_bones=False,
    primary_bone_axis='Y',
    secondary_bone_axis='X',
    armature_nodetype='NULL',
    bake_anim=True,
    bake_anim_use_all_bones=True,
    bake_anim_use_nla_strips=False,
    bake_anim_use_all_actions=False,
    bake_anim_force_startend_keying=True,
    bake_anim_step=1.0,
    bake_anim_simplify_factor=0.0,
)
print('MACARENA_FBX_OK', fbx_path, os.path.getsize(fbx_path))
