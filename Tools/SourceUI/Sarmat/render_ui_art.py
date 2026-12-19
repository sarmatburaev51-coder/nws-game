import bpy, math, os
from mathutils import Vector, Quaternion
model = r"C:\Users\BushidoPC\Documents\deepseek-harness\default-workspace\teen-character\out\teen_character.blend1"
outdir = r"C:\Users\BushidoPC\Documents\deepseek-harness\default-workspace\NWS\Saved\sarmat_work"
bpy.ops.wm.open_mainfile(filepath=model)
arm = bpy.data.objects['TeenRig']
scene = bpy.context.scene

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
    pb.rotation_mode = 'QUATERNION'
    pb.rotation_quaternion = q_world(pb, (1,0,0), swing) @ q_world(pb, (0,1,0), down)
    lb = arm.pose.bones['LowerArm.' + side]
    lb.rotation_mode = 'QUATERNION'
    lb.rotation_quaternion = q_world(lb, (0,1,0), bend)

def reset_pose():
    for pb in arm.pose.bones:
        pb.rotation_mode = 'QUATERNION'
        pb.rotation_quaternion = Quaternion((1,0,0,0))
        pb.location = Vector((0,0,0))

def apply_hero_pose():
    reset_pose()
    set_rot('Spine', (1,0,0), 5.0)
    set_rot('Chest', (1,0,0), 2.0)
    # Head: slight tilt and turn for a watchful, uneasy look.
    hb = arm.pose.bones['Head']
    hb.rotation_mode = 'QUATERNION'
    hb.rotation_quaternion = q_world(hb, (1,0,0), -2.0) @ q_world(hb, (0,1,0), 7.0) @ q_world(hb, (0,0,1), -5.0)
    arm_pose('L', -1.0, 80.0, 10.0)
    arm_pose('R', -3.0, -80.0, -10.0)

# scene render setup
scene.render.engine = 'BLENDER_EEVEE'
scene.render.film_transparent = True
scene.render.image_settings.file_format = 'PNG'
scene.render.image_settings.color_mode = 'RGBA'
scene.render.image_settings.compression = 30
scene.view_settings.look = 'AgX - Medium High Contrast'
scene.render.resolution_percentage = 100
world = scene.world or bpy.data.worlds.new('NWS_World')
scene.world = world
world.use_nodes = True
bg = world.node_tree.nodes.get('Background')
bg.inputs['Color'].default_value = (0.003, 0.003, 0.005, 1.0)
bg.inputs['Strength'].default_value = 0.22

def add_area(name, loc, energy, color, size):
    data = bpy.data.lights.new(name, 'AREA'); data.energy = energy; data.color = color; data.size = size
    ob = bpy.data.objects.new(name, data); scene.collection.objects.link(ob)
    ob.location = loc; ob.rotation_euler = (Vector((0,0,1.1)) - Vector(loc)).to_track_quat('-Z','Y').to_euler()
    return ob

def add_camera(name, loc, target, lens):
    cam_data = bpy.data.cameras.new(name); cam_data.lens = lens
    cam = bpy.data.objects.new(name, cam_data); scene.collection.objects.link(cam)
    cam.location = loc; cam.rotation_euler = (Vector(target) - Vector(loc)).to_track_quat('-Z','Y').to_euler()
    return cam

add_area('Key', (-2.0, -3.4, 2.8), 760, (0.82, 0.88, 1.0), 2.4)
add_area('RimRed', (1.8, 1.9, 2.7), 820, (1.0, 0.06, 0.035), 2.1)
add_area('Fill', (2.2, -2.4, 1.2), 160, (0.5, 0.58, 0.8), 2.0)
add_area('UnderRed', (0.2, -0.6, 0.15), 35, (0.8, 0.04, 0.02), 1.0)

apply_hero_pose()

# hero full body
hero_cam = add_camera('CamHero', (1.9, -3.75, 1.25), (0, 0, 0.93), 55)
scene.camera = hero_cam
scene.render.resolution_x = 900
scene.render.resolution_y = 1400
scene.render.filepath = os.path.join(outdir, 'sarmat_hero.png')
bpy.ops.render.render(write_still=True)

# portrait, waist-up
portrait_cam = add_camera('CamPortrait', (1.1, -2.35, 1.52), (0, 0, 1.33), 62)
scene.camera = portrait_cam
scene.render.resolution_x = 900
scene.render.resolution_y = 1100
scene.render.filepath = os.path.join(outdir, 'sarmat_portrait.png')
bpy.ops.render.render(write_still=True)

# also render a dark-background preview exactly as composed for UI review
scene.render.film_transparent = False
scene.camera = hero_cam
bg.inputs['Color'].default_value = (0.004, 0.004, 0.006, 1.0)
scene.render.resolution_x = 900
scene.render.resolution_y = 1400
scene.render.filepath = os.path.join(outdir, 'sarmat_hero_dark_preview.png')
bpy.ops.render.render(write_still=True)
print('UI_ART_RENDERS_OK')
