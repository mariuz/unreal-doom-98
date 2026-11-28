# '98's monsters as models (docs/Doom98.md): a low-poly former human, modelled, rigged and animated
# here with Blender, exported as FBX for Unreal to import as a skeletal mesh with its animations.
# Original work for this project: no imported meshes, rigs or motion.
#
#   blender --background --python Tools/Art98/make_models.py
#
# writes Art/Doom98/Models/Zombieman.fbx: one skinned mesh (vertex colours, no textures), an
# armature of 13 bones and five actions: Idle, Walk, Attack, Pain, Death.
# Then `-run=DoomContent -models98` imports it into /Game/Doom/Models.
#
# The model stands on the origin, faces -Y (Blender's front view) and is 1.68 units tall: Doom's
# 56-unit zombieman at DoomUE's 3 cm a unit. The game scales and turns it to fit anyway.
import bpy, bmesh, math, os
from mathutils import Vector, Quaternion, Matrix

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.normpath(os.path.join(HERE, '..', '..', 'Art', 'Doom98', 'Models'))

SKIN = (0.55, 0.42, 0.34)
HAIR = (0.10, 0.07, 0.05)
FATIGUES = (0.20, 0.24, 0.16)
FATIGUES_DARK = (0.13, 0.16, 0.11)
VEST = (0.24, 0.17, 0.10)
BOOT = (0.05, 0.045, 0.04)
STEEL = (0.10, 0.10, 0.12)
WOOD = (0.22, 0.12, 0.06)
BLOOD = (0.30, 0.02, 0.02)
STRAP = (0.08, 0.07, 0.06)

parts = []


def clear_scene():
    bpy.ops.object.select_all(action='SELECT')
    bpy.ops.object.delete()
    for block in (bpy.data.meshes, bpy.data.armatures, bpy.data.actions):
        for item in list(block):
            block.remove(item)


def finish(obj, color, bone, smooth=False):
    """Bakes the object's transform, paints it one colour and binds every vertex to one bone."""
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    mesh = obj.data
    attr = mesh.color_attributes.new('Col', 'BYTE_COLOR', 'CORNER')
    for item in attr.data:
        item.color_srgb = (color[0], color[1], color[2], 1.0)
    group = obj.vertex_groups.new(name=bone)
    group.add([v.index for v in mesh.vertices], 1.0, 'REPLACE')
    for poly in mesh.polygons:
        poly.use_smooth = smooth
    parts.append(obj)
    return obj


def box(center, size, color, bone, taper=1.0, rot=(0, 0, 0)):
    """A box; taper scales its top face (a chest wider than its waist is taper > 1 upside down)."""
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=center, rotation=rot)
    obj = bpy.context.active_object
    obj.scale = size
    if taper != 1.0:
        for v in obj.data.vertices:
            if v.co.z > 0:
                v.co.x *= taper
                v.co.y *= taper
    return finish(obj, color, bone)


def limb(p0, p1, r0, r1, color, bone, sides=6):
    """A tapered prism from p0 (radius r0) to p1 (radius r1)."""
    p0, p1 = Vector(p0), Vector(p1)
    axis = p1 - p0
    bpy.ops.mesh.primitive_cone_add(vertices=sides, radius1=r0, radius2=r1, depth=axis.length, location=(p0 + p1) / 2)
    obj = bpy.context.active_object
    obj.rotation_mode = 'QUATERNION'
    obj.rotation_quaternion = Vector((0, 0, 1)).rotation_difference(axis.normalized())
    return finish(obj, color, bone, smooth=True)


def ball(center, scale, color, bone, subdivisions=2):
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=subdivisions, radius=1.0, location=center)
    obj = bpy.context.active_object
    obj.scale = scale
    return finish(obj, color, bone, smooth=True)


# ---- the skeleton: name -> (head, tail, parent) in metres, facing -Y -----------------------------
BONES = {
    'root': ((0, 0, 0), (0, 0, 0.2), None),
    'pelvis': ((0, 0, 0.88), (0, 0, 1.02), 'root'),
    'spine': ((0, 0, 1.02), (0, 0, 1.38), 'pelvis'),
    'head': ((0, 0, 1.42), (0, 0, 1.68), 'spine'),
    'upperarm_l': ((0.22, 0, 1.36), (0.25, 0, 1.08), 'spine'),
    'lowerarm_l': ((0.25, 0, 1.08), (0.25, -0.22, 0.98), 'upperarm_l'),
    'upperarm_r': ((-0.22, 0, 1.36), (-0.25, 0, 1.08), 'spine'),
    'lowerarm_r': ((-0.25, 0, 1.08), (-0.25, -0.22, 0.98), 'upperarm_r'),
    'thigh_l': ((0.10, 0, 0.88), (0.11, 0, 0.48), 'pelvis'),
    'shin_l': ((0.11, 0, 0.48), (0.11, 0, 0.08), 'thigh_l'),
    'thigh_r': ((-0.10, 0, 0.88), (-0.11, 0, 0.48), 'pelvis'),
    'shin_r': ((-0.11, 0, 0.48), (-0.11, 0, 0.08), 'thigh_r'),
    'gun': ((-0.2, -0.2, 1.0), (-0.2, -0.6, 1.0), 'spine'),
}


def build_mesh():
    # legs and boots
    for side, sx in (('l', 1), ('r', -1)):
        limb((sx * 0.10, 0, 0.88), (sx * 0.11, 0, 0.48), 0.095, 0.075, FATIGUES, 'thigh_' + side)
        limb((sx * 0.11, 0, 0.50), (sx * 0.11, 0, 0.14), 0.075, 0.06, FATIGUES_DARK, 'shin_' + side)
        box((sx * 0.11, -0.05, 0.07), (0.12, 0.27, 0.14), BOOT, 'shin_' + side)
        box((sx * 0.11, 0, 0.47), (0.13, 0.13, 0.08), STRAP, 'shin_' + side)       # knee pad
        # arms: the upper arm hangs, the forearm reaches forward to the rifle
        limb((sx * 0.22, 0, 1.36), (sx * 0.25, 0, 1.08), 0.07, 0.06, FATIGUES, 'upperarm_' + side)
        limb((sx * 0.25, 0, 1.09), (sx * 0.25, -0.22, 0.98), 0.058, 0.045, SKIN, 'lowerarm_' + side)
        box((sx * 0.25, -0.25, 0.975), (0.07, 0.09, 0.07), SKIN, 'lowerarm_' + side)   # hand
        ball((sx * 0.22, 0, 1.37), (0.085, 0.085, 0.075), VEST, 'spine', subdivisions=1)  # shoulder
    # pelvis, belt, torso, vest
    box((0, 0, 0.92), (0.33, 0.20, 0.16), FATIGUES_DARK, 'pelvis')
    box((0, 0, 1.01), (0.35, 0.22, 0.05), STRAP, 'pelvis')
    box((0, 0, 1.20), (0.34, 0.20, 0.36), FATIGUES, 'spine', taper=1.22)
    box((0, -0.015, 1.23), (0.36, 0.22, 0.26), VEST, 'spine', taper=1.2)
    box((0.09, -0.125, 1.16), (0.09, 0.03, 0.09), STRAP, 'spine')                   # pouches
    box((-0.09, -0.125, 1.16), (0.09, 0.03, 0.09), STRAP, 'spine')
    box((0.06, -0.128, 1.29), (0.1, 0.02, 0.07), BLOOD, 'spine', rot=(0, 0.3, 0))   # a wound
    limb((0, 0, 1.38), (0, 0, 1.46), 0.06, 0.055, SKIN, 'spine')                     # neck
    # head: skull, jaw, nose, eyes sunk dark, hair
    ball((0, 0, 1.56), (0.095, 0.105, 0.12), SKIN, 'head')
    box((0, -0.02, 1.485), (0.13, 0.13, 0.07), SKIN, 'head', taper=1.15)
    box((0, -0.105, 1.55), (0.03, 0.04, 0.05), SKIN, 'head')
    for sx in (1, -1):
        box((sx * 0.04, -0.092, 1.585), (0.04, 0.02, 0.022), (0.02, 0.01, 0.01), 'head')
    box((0, -0.098, 1.505), (0.07, 0.02, 0.014), (0.03, 0.01, 0.01), 'head')         # mouth
    hair = ball((0, 0.012, 1.585), (0.1, 0.11, 0.115), HAIR, 'head')
    bm = bmesh.new()
    bm.from_mesh(hair.data)
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if v.co.z < 1.60 and v.co.y < 0.04], context='VERTS')
    bm.to_mesh(hair.data)
    bm.free()
    box((0.05, -0.09, 1.63), (0.06, 0.03, 0.03), BLOOD, 'head')                      # a gash
    # the rifle, held across the hips
    box((-0.2, -0.28, 1.0), (0.05, 0.5, 0.075), STEEL, 'gun')
    limb((-0.2, -0.5, 1.012), (-0.2, -0.78, 1.012), 0.016, 0.016, STEEL, 'gun')
    box((-0.2, 0.05, 0.98), (0.045, 0.24, 0.1), WOOD, 'gun')                         # stock
    box((-0.2, -0.22, 0.93), (0.035, 0.07, 0.12), STEEL, 'gun', rot=(0.25, 0, 0))    # magazine
    box((-0.2, -0.38, 0.975), (0.04, 0.16, 0.035), WOOD, 'gun')                      # handguard

    bpy.ops.object.select_all(action='DESELECT')
    for obj in parts:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.join()
    body = bpy.context.active_object
    body.name = 'Zombieman'
    body.data.name = 'Zombieman'
    return body


def build_armature():
    data = bpy.data.armatures.new('Armature')
    arm = bpy.data.objects.new('Armature', data)
    bpy.context.scene.collection.objects.link(arm)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.mode_set(mode='EDIT')
    for name, (head, tail, parent) in BONES.items():
        bone = data.edit_bones.new(name)
        bone.head = head
        bone.tail = tail
        if parent:
            bone.parent = data.edit_bones[parent]
    bpy.ops.object.mode_set(mode='OBJECT')
    return arm


def turn(arm, name, axis, degrees):
    """The pose rotation that turns a bone about a world axis (as the model stands at rest)."""
    rest = arm.data.bones[name].matrix_local.to_3x3()
    world = Quaternion(Vector(axis), math.radians(degrees)).to_matrix()
    return (rest.inverted() @ world @ rest).to_quaternion()


X, Y, Z = (1, 0, 0), (0, 1, 0), (0, 0, 1)


def key(arm, frame, pose, pelvis=(0, 0, 0)):
    """Keys every bone at a frame. pose: bone -> list of (axis, degrees), applied in order.
    The model faces -Y: about X, a negative angle swings a hanging limb forward."""
    for pbone in arm.pose.bones:
        q = Quaternion()
        for axis, degrees in pose.get(pbone.name, []):
            q = turn(arm, pbone.name, axis, degrees) @ q
        pbone.rotation_mode = 'QUATERNION'
        pbone.rotation_quaternion = q
        pbone.keyframe_insert('rotation_quaternion', frame=frame)
        if pbone.name == 'pelvis':
            rest = arm.data.bones['pelvis'].matrix_local.to_3x3()
            pbone.location = rest.inverted() @ Vector(pelvis)
            pbone.keyframe_insert('location', frame=frame)


def new_action(arm, name):
    arm.animation_data_create()
    action = bpy.data.actions.new(name)
    action.use_fake_user = True
    arm.animation_data.action = action
    return action


def animate(arm):
    lengths = {}
    # Idle: breathing, the head hanging and turning a little, the rifle drifting
    new_action(arm, 'Idle')
    for frame, t in ((1, 0.0), (16, 0.5), (31, 1.0), (46, 0.5), (61, 0.0)):
        key(arm, frame, {'spine': [(X, -2 - 2 * t)], 'head': [(X, -8 + 3 * t), (Z, -10 + 20 * t)],
                         'upperarm_l': [(X, -2 * t)], 'upperarm_r': [(X, -2 * t)], 'gun': [(X, 1.5 * t)]}, (0, 0, -0.008 * t))
    lengths['Idle'] = 61
    # Walk: a shamble, one leg dragging less than a march would
    new_action(arm, 'Walk')
    steps = 8
    for i in range(steps + 1):
        phase = 2 * math.pi * i / steps
        swing, lift = math.sin(phase), math.cos(phase)
        key(arm, 1 + i * 3, {
            'thigh_l': [(X, -26 * swing)], 'shin_l': [(X, 22 * max(0.0, lift) + 6)],
            'thigh_r': [(X, 26 * swing)], 'shin_r': [(X, 22 * max(0.0, -lift) + 6)],
            'spine': [(X, -7), (Z, 5 * swing), (Y, 2.5 * swing)], 'head': [(X, -6), (Z, -4 * swing)],
            'upperarm_l': [(X, 5 * swing)], 'upperarm_r': [(X, -3 * swing)], 'gun': [(Z, 3 * swing)],
        }, (0, 0, -0.025 + 0.02 * abs(lift)))
    lengths['Walk'] = 1 + steps * 3
    # Attack: the rifle comes up to the shoulder, kicks, comes down
    new_action(arm, 'Attack')
    aim = {'spine': [(X, 4), (Z, 14)], 'head': [(X, -4), (Z, -12)], 'upperarm_r': [(X, -38)], 'lowerarm_r': [(X, -30)],
           'upperarm_l': [(X, -46), (Z, -18)], 'lowerarm_l': [(X, -24)], 'gun': [(X, -9), (Z, -14)]}
    kick = dict(aim)
    kick['spine'] = [(X, 9), (Z, 14)]
    kick['gun'] = [(X, -16), (Z, -14)]
    key(arm, 1, {})
    key(arm, 6, aim, (0, 0, -0.02))
    key(arm, 8, kick, (0, 0.02, -0.02))
    key(arm, 11, aim, (0, 0, -0.02))
    key(arm, 17, {})
    lengths['Attack'] = 17
    # Pain: knocked back from the chest
    new_action(arm, 'Pain')
    key(arm, 1, {})
    key(arm, 4, {'spine': [(X, 20), (Z, -10)], 'head': [(X, 24)], 'upperarm_l': [(X, 30), (Y, -22)], 'upperarm_r': [(X, 18)],
                 'thigh_l': [(X, -10)], 'shin_l': [(X, 14)], 'gun': [(X, 14)]}, (0, 0.05, -0.03))
    key(arm, 10, {})
    lengths['Pain'] = 10
    # Death: knees give, then down on his face
    new_action(arm, 'Death')
    key(arm, 1, {})
    key(arm, 6, {'spine': [(X, 16)], 'head': [(X, 26)], 'thigh_l': [(X, -34)], 'shin_l': [(X, 62)], 'thigh_r': [(X, -22)], 'shin_r': [(X, 50)],
                 'upperarm_l': [(X, 30), (Y, -34)], 'upperarm_r': [(X, 24), (Y, 30)], 'gun': [(X, 30), (Z, 24)]}, (0, 0.05, -0.22))
    key(arm, 13, {'pelvis': [(X, 62)], 'spine': [(X, 16)], 'head': [(X, 14)], 'thigh_l': [(X, -52)], 'shin_l': [(X, 70)],
                  'thigh_r': [(X, -30)], 'shin_r': [(X, 40)], 'upperarm_l': [(X, 60), (Y, -60)], 'upperarm_r': [(X, 50), (Y, 54)],
                  'gun': [(X, 60), (Z, 50)]}, (0, 0.3, -0.58))
    down = {'pelvis': [(X, 90)], 'spine': [(X, 2)], 'head': [(X, -6), (Z, 22)], 'thigh_l': [(X, -8), (Y, -9)], 'shin_l': [(X, 6)],
            'thigh_r': [(X, -18), (Y, 12)], 'shin_r': [(X, 30)], 'upperarm_l': [(X, 20), (Y, -74)], 'upperarm_r': [(X, 12), (Y, 66)],
            'lowerarm_l': [(X, 20)], 'gun': [(X, 84), (Z, 70)]}
    key(arm, 19, down, (0, 0.45, -0.78))
    key(arm, 22, down, (0, 0.45, -0.775))
    key(arm, 26, down, (0, 0.45, -0.78))
    lengths['Death'] = 26
    return lengths


def export(arm, body, lengths):
    os.makedirs(OUT, exist_ok=True)
    scene = bpy.context.scene
    scene.render.fps = 30
    scene.frame_start = 1
    scene.frame_end = max(lengths.values())
    for action in bpy.data.actions:
        action.frame_range  # each action exports over its own keys
    bpy.ops.object.select_all(action='DESELECT')
    arm.select_set(True)
    body.select_set(True)
    bpy.context.view_layer.objects.active = arm
    path = os.path.join(OUT, 'Zombieman.fbx')
    bpy.ops.export_scene.fbx(
        filepath=path, use_selection=True, object_types={'ARMATURE', 'MESH'},
        add_leaf_bones=False, use_armature_deform_only=False, primary_bone_axis='Y', secondary_bone_axis='X',
        mesh_smooth_type='FACE', colors_type='SRGB', use_mesh_modifiers=True,
        bake_anim=True, bake_anim_use_all_bones=True, bake_anim_use_nla_strips=False, bake_anim_use_all_actions=True,
        bake_anim_force_startend_keying=True, bake_anim_step=1.0, bake_anim_simplify_factor=0.0)
    return path


clear_scene()
body = build_mesh()
arm = build_armature()
body.parent = arm
modifier = body.modifiers.new('Armature', 'ARMATURE')
modifier.object = arm
lengths = animate(arm)
arm.animation_data.action = bpy.data.actions['Idle']
path = export(arm, body, lengths)
print('models98: wrote %s: %d triangles, %d bones, actions %s' % (
    path, sum(len(p.vertices) - 2 for p in body.data.polygons), len(arm.data.bones), ', '.join('%s (%d)' % kv for kv in lengths.items())))


def preview(folder):
    """-- --preview <folder>: pictures of a few poses, to look at the model without the game."""
    scene = bpy.context.scene
    for engine in ('BLENDER_EEVEE', 'BLENDER_EEVEE_NEXT'):
        try:
            scene.render.engine = engine
            break
        except TypeError:
            continue
    scene.render.resolution_x, scene.render.resolution_y = 420, 480
    scene.view_settings.view_transform = 'Standard'
    material = bpy.data.materials.new('preview')
    material.use_nodes = True
    nodes = material.node_tree.nodes
    attribute = nodes.new('ShaderNodeVertexColor')
    attribute.layer_name = 'Col'
    material.node_tree.links.new(attribute.outputs['Color'], nodes['Principled BSDF'].inputs['Base Color'])
    body.data.materials.append(material)
    camera_data = bpy.data.cameras.new('cam')
    camera_data.type = 'ORTHO'
    camera_data.ortho_scale = 2.3
    camera = bpy.data.objects.new('cam', camera_data)
    scene.collection.objects.link(camera)
    camera.location = (-3.2, -5.0, 1.6)
    camera.rotation_euler = (Vector((0, 0.2, 0.85)) - Vector(camera.location)).to_track_quat('-Z', 'Y').to_euler()
    scene.camera = camera
    sun_data = bpy.data.lights.new('sun', 'SUN')
    sun_data.energy = 3.0
    sun = bpy.data.objects.new('sun', sun_data)
    scene.collection.objects.link(sun)
    sun.rotation_euler = (math.radians(50), 0, math.radians(-40))
    scene.world = scene.world or bpy.data.worlds.new('world')
    scene.world.use_nodes = True
    scene.world.node_tree.nodes['Background'].inputs[0].default_value = (0.25, 0.25, 0.28, 1.0)
    for action, frame in (('Idle', 1), ('Walk', 7), ('Attack', 8), ('Pain', 4), ('Death', 13), ('Death', 26)):
        arm.animation_data.action = bpy.data.actions[action]
        scene.frame_set(frame)
        scene.render.filepath = os.path.join(folder, 'zombieman_%s_%02d.png' % (action, frame))
        bpy.ops.render.render(write_still=True)


import sys
if '--preview' in sys.argv:
    preview(sys.argv[sys.argv.index('--preview') + 1])
