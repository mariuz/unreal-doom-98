# '98's models (docs/Doom98.md): low-poly meshes modelled, rigged and animated here with Blender and
# exported as FBX for Unreal to import as skeletal meshes with their animations. Original work for
# this project: no imported meshes, rigs or motion.
#
#   blender --background --python Tools/Art98/make_models.py [-- --preview <folder>]
#
# writes to Art/Doom98/Models, each one skinned mesh (vertex colours, no textures), an armature and
# its actions:
#   Zombieman.fbx    the former human: 13 bones; Idle, Walk, Attack, Pain, Death
#   ViewPistol.fbx   the pistol in the player's hand, seen from the eye: Idle, Fire
#   ViewShotgun.fbx  the shotgun in both hands: Idle, Fire (the shot, then the pump)
# and beside each a texture, <name>.png: the model's colours with the shade of its creases baked in.
# Then `-run=DoomContent -models98` imports them into /Game/Doom/Models. --preview renders a few
# poses of each into a folder, to look at them without the game.
#
# A monster stands on the origin, faces -Y (Blender's front view) and is as tall in metres as Doom's
# thing is at DoomUE's 3 cm a unit; the game scales it to fit anyway. A view model is built around
# the eye: the camera is the origin, looking along -Y, with -X on its right, in metres.
# A vertex colour's alpha of 0 marks a face that glows (the muzzle flash): the game doesn't light it.
import bpy, bmesh, math, os, sys
import numpy as np
from mathutils import Vector, Quaternion

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.normpath(os.path.join(HERE, '..', '..', 'Art', 'Doom98', 'Models'))
PREVIEW = sys.argv[sys.argv.index('--preview') + 1] if '--preview' in sys.argv else None

SKIN = (0.55, 0.42, 0.34)
HAIR = (0.10, 0.07, 0.05)
FATIGUES = (0.20, 0.24, 0.16)
FATIGUES_DARK = (0.13, 0.16, 0.11)
VEST = (0.24, 0.17, 0.10)
BOOT = (0.05, 0.045, 0.04)
STEEL = (0.10, 0.10, 0.12)
STEEL_LIGHT = (0.19, 0.20, 0.23)
WOOD = (0.22, 0.12, 0.06)
BLOOD = (0.30, 0.02, 0.02)
STRAP = (0.08, 0.07, 0.06)
GLOVE = (0.16, 0.11, 0.07)
SLEEVE = (0.17, 0.21, 0.14)
BORE = (0.01, 0.01, 0.01)
GREEN = (0.36, 0.46, 0.10)
GREEN_DARK = (0.20, 0.27, 0.06)
STEEL_BRIGHT = (0.50, 0.52, 0.55)
ARM = (0.50, 0.31, 0.20)
FLAME = (1.0, 0.72, 0.25)
FLAME_CORE = (1.0, 0.96, 0.75)

X, Y, Z = (1, 0, 0), (0, 1, 0), (0, 0, 1)
parts = []


def clear_scene():
    parts.clear()
    bpy.ops.object.select_all(action='SELECT')
    bpy.ops.object.delete()
    for block in (bpy.data.meshes, bpy.data.armatures, bpy.data.actions, bpy.data.cameras, bpy.data.lights):
        for item in list(block):
            block.remove(item)


def finish(obj, color, bone, smooth=False, glow=False):
    """Bakes the object's transform, paints it one colour and binds every vertex to one bone."""
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    mesh = obj.data
    attr = mesh.color_attributes.new('Col', 'BYTE_COLOR', 'CORNER')
    for item in attr.data:
        item.color_srgb = (color[0], color[1], color[2], 0.0 if glow else 1.0)
    group = obj.vertex_groups.new(name=bone)
    group.add([v.index for v in mesh.vertices], 1.0, 'REPLACE')
    for poly in mesh.polygons:
        poly.use_smooth = smooth
    parts.append(obj)
    return obj


def box(center, size, color, bone, taper=1.0, rot=(0, 0, 0)):
    """A box; taper scales its top face."""
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=center, rotation=rot)
    obj = bpy.context.active_object
    obj.scale = size
    if taper != 1.0:
        for v in obj.data.vertices:
            if v.co.z > 0:
                v.co.x *= taper
                v.co.y *= taper
    return finish(obj, color, bone)


def limb(p0, p1, r0, r1, color, bone, sides=6, smooth=True):
    """A tapered prism from p0 (radius r0) to p1 (radius r1)."""
    p0, p1 = Vector(p0), Vector(p1)
    axis = p1 - p0
    bpy.ops.mesh.primitive_cone_add(vertices=sides, radius1=r0, radius2=r1, depth=axis.length, location=(p0 + p1) / 2)
    obj = bpy.context.active_object
    obj.rotation_mode = 'QUATERNION'
    obj.rotation_quaternion = Vector((0, 0, 1)).rotation_difference(axis.normalized())
    return finish(obj, color, bone, smooth=smooth)


def ball(center, scale, color, bone, subdivisions=2):
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=subdivisions, radius=1.0, location=center)
    obj = bpy.context.active_object
    obj.scale = scale
    return finish(obj, color, bone, smooth=True)


def flash(center, radius, bone):
    """A muzzle flash: a star of flame across the barrel and a spike along it, both glowing."""
    mesh = bpy.data.meshes.new('flash')
    bm = bmesh.new()
    c = Vector(center)
    points = 8
    hub = bm.verts.new(c)
    rim = []
    for i in range(points * 2):
        a = math.pi * i / points
        r = radius * (1.0 if i % 4 == 0 else 0.7 if i % 2 == 0 else 0.32)
        rim.append(bm.verts.new(c + Vector((math.sin(a) * r, 0, math.cos(a) * r))))
    for i in range(points * 2):
        bm.faces.new((hub, rim[i], rim[(i + 1) % (points * 2)]))
    tip = bm.verts.new(c + Vector((0, -radius * 1.5, 0)))
    ring = [bm.verts.new(c + Vector((math.sin(math.pi * i / 2) * radius * 0.3, 0, math.cos(math.pi * i / 2) * radius * 0.3))) for i in range(4)]
    for i in range(4):
        bm.faces.new((tip, ring[i], ring[(i + 1) % 4]))
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new('flash', mesh)
    bpy.context.scene.collection.objects.link(obj)
    finish(obj, FLAME, bone, glow=True)
    attr = mesh.color_attributes['Col']
    for poly in mesh.polygons:
        for loop in poly.loop_indices:
            if (mesh.vertices[mesh.loops[loop].vertex_index].co - c).length < radius * 0.05:
                attr.data[loop].color_srgb = (FLAME_CORE[0], FLAME_CORE[1], FLAME_CORE[2], 0.0)
    return obj


def join(name):
    bpy.ops.object.select_all(action='DESELECT')
    for obj in parts:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.join()
    body = bpy.context.active_object
    body.name = name
    body.data.name = name
    return body


def build_armature(bones):
    data = bpy.data.armatures.new('Armature')
    arm = bpy.data.objects.new('Armature', data)
    bpy.context.scene.collection.objects.link(arm)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.mode_set(mode='EDIT')
    for name, (head, tail, parent) in bones.items():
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


def key(arm, frame, pose=None, moves=None, scales=None):
    """Keys every bone at a frame.
    pose: bone -> list of (world axis, degrees), applied in order. A model faces -Y: about X, a
          negative angle swings a hanging limb forward and lifts a muzzle.
    moves: bone -> world offset. scales: bone -> size (1 at rest)."""
    pose, moves, scales = pose or {}, moves or {}, scales or {}
    for pbone in arm.pose.bones:
        q = Quaternion()
        for axis, degrees in pose.get(pbone.name, []):
            q = turn(arm, pbone.name, axis, degrees) @ q
        pbone.rotation_mode = 'QUATERNION'
        pbone.rotation_quaternion = q
        pbone.keyframe_insert('rotation_quaternion', frame=frame)
        rest = arm.data.bones[pbone.name].matrix_local.to_3x3()
        pbone.location = rest.inverted() @ Vector(moves.get(pbone.name, (0, 0, 0)))
        pbone.keyframe_insert('location', frame=frame)
        s = scales.get(pbone.name, 1.0)
        pbone.scale = (s, s, s)
        pbone.keyframe_insert('scale', frame=frame)


def new_action(arm, name):
    arm.animation_data_create()
    action = bpy.data.actions.new(name)
    action.use_fake_user = True
    arm.animation_data.action = action
    return action


def export(name, arm, body, last_frame):
    os.makedirs(OUT, exist_ok=True)
    scene = bpy.context.scene
    scene.render.fps = 30
    scene.frame_start = 1
    scene.frame_end = last_frame
    bpy.ops.object.select_all(action='DESELECT')
    arm.select_set(True)
    body.select_set(True)
    bpy.context.view_layer.objects.active = arm
    path = os.path.join(OUT, name + '.fbx')
    bpy.ops.export_scene.fbx(
        filepath=path, use_selection=True, object_types={'ARMATURE', 'MESH'},
        add_leaf_bones=False, use_armature_deform_only=False, primary_bone_axis='Y', secondary_bone_axis='X',
        mesh_smooth_type='FACE', colors_type='SRGB', use_mesh_modifiers=True,
        bake_anim=True, bake_anim_use_all_bones=True, bake_anim_use_nla_strips=False, bake_anim_use_all_actions=True,
        bake_anim_force_startend_keying=True, bake_anim_step=1.0, bake_anim_simplify_factor=0.0)
    return path


SKIN_SIZE = 512


def bake_skin(name, body):
    """The model's texture, <name>.png beside its FBX: its colours with the shade of its own
    creases baked in (ambient occlusion, by Cycles) and a little grain. Unwraps the mesh for it."""
    scene = bpy.context.scene
    bpy.ops.object.select_all(action='DESELECT')
    body.select_set(True)
    bpy.context.view_layer.objects.active = body
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=0.012)
    bpy.ops.object.mode_set(mode='OBJECT')
    material = bpy.data.materials.new(name + '_bake')
    material.use_nodes = True
    nodes = material.node_tree.nodes
    colours = nodes.new('ShaderNodeVertexColor')
    colours.layer_name = 'Col'
    material.node_tree.links.new(colours.outputs['Color'], nodes['Principled BSDF'].inputs['Base Color'])
    target = nodes.new('ShaderNodeTexImage')
    body.data.materials.clear()
    body.data.materials.append(material)
    scene.render.engine = 'CYCLES'
    scene.cycles.device = 'CPU'
    scene.cycles.samples = 24
    scene.render.bake.margin = 6
    passes = {}
    for kind in ('AO', 'DIFFUSE'):
        image = bpy.data.images.new('%s_%s' % (name, kind), SKIN_SIZE, SKIN_SIZE, alpha=False)
        target.image = image
        nodes.active = target
        if kind == 'DIFFUSE':
            bpy.ops.object.bake(type='DIFFUSE', pass_filter={'COLOR'})
        else:
            bpy.ops.object.bake(type='AO')
        passes[kind] = np.array(image.pixels[:], dtype=np.float32).reshape(SKIN_SIZE, SKIN_SIZE, 4)
    shade = passes['AO'][..., 0:1]
    grain = np.random.default_rng(98).random((SKIN_SIZE, SKIN_SIZE, 1), dtype=np.float32)
    out = passes['DIFFUSE'].copy()
    out[..., 0:3] = np.clip(out[..., 0:3] * (0.35 + 0.65 * shade) * (0.94 + 0.12 * grain), 0.0, 1.0)
    out[..., 3] = 1.0
    skin = bpy.data.images.new(name + '_skin', SKIN_SIZE, SKIN_SIZE, alpha=False)
    skin.pixels = out.reshape(-1).tolist()
    skin.filepath_raw = os.path.join(OUT, name + '.png')
    skin.file_format = 'PNG'
    os.makedirs(OUT, exist_ok=True)
    skin.save()
    body.data.materials.clear()


def make(name, bones, build_mesh, animate, shots, camera):
    """One model: mesh, armature, actions, FBX; and its preview pictures when asked."""
    clear_scene()
    build_mesh()
    body = join(name)
    bake_skin(name, body)
    arm = build_armature(bones)
    body.parent = arm
    modifier = body.modifiers.new('Armature', 'ARMATURE')
    modifier.object = arm
    lengths = animate(arm)
    path = export(name, arm, body, max(lengths.values()))
    print('models98: wrote %s: %d triangles, %d bones, actions %s' % (
        path, sum(len(p.vertices) - 2 for p in body.data.polygons), len(arm.data.bones), ', '.join('%s (%d)' % kv for kv in lengths.items())))
    if PREVIEW:
        preview(name, arm, body, shots, camera)


def preview(name, arm, body, shots, camera):
    scene = bpy.context.scene
    for engine in ('BLENDER_EEVEE', 'BLENDER_EEVEE_NEXT'):
        try:
            scene.render.engine = engine
            break
        except TypeError:
            continue
    scene.render.resolution_x, scene.render.resolution_y = 480, 400
    scene.view_settings.view_transform = 'Standard'
    material = bpy.data.materials.new('preview')
    material.use_nodes = True
    nodes = material.node_tree.nodes
    attribute = nodes.new('ShaderNodeVertexColor')
    attribute.layer_name = 'Col'
    material.node_tree.links.new(attribute.outputs['Color'], nodes['Principled BSDF'].inputs['Base Color'])
    body.data.materials.append(material)
    camera_data = bpy.data.cameras.new('cam')
    eye, target, lens = camera
    if lens is None:
        camera_data.type = 'ORTHO'
        camera_data.ortho_scale = 2.3
    else:
        camera_data.sensor_fit = 'HORIZONTAL'
        camera_data.angle = math.radians(lens)
        camera_data.clip_start = 0.02
    cam = bpy.data.objects.new('cam', camera_data)
    scene.collection.objects.link(cam)
    cam.location = eye
    cam.rotation_euler = (Vector(target) - Vector(eye)).to_track_quat('-Z', 'Y').to_euler()
    scene.camera = cam
    sun_data = bpy.data.lights.new('sun', 'SUN')
    sun_data.energy = 3.0
    sun = bpy.data.objects.new('sun', sun_data)
    scene.collection.objects.link(sun)
    sun.rotation_euler = (math.radians(50), 0, math.radians(-40))
    scene.world = scene.world or bpy.data.worlds.new('world')
    scene.world.use_nodes = True
    scene.world.node_tree.nodes['Background'].inputs[0].default_value = (0.25, 0.25, 0.28, 1.0)
    for action, frame in shots:
        arm.animation_data.action = bpy.data.actions[action]
        scene.frame_set(frame)
        scene.render.filepath = os.path.join(PREVIEW, '%s_%s_%02d.png' % (name, action, frame))
        bpy.ops.render.render(write_still=True)


# ================================================================================ the zombieman ====
ZOMBIE_BONES = {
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


def zombie_mesh():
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


def zombie_animate(arm):
    lengths = {}
    # Idle: breathing, the head hanging and turning a little, the rifle drifting
    new_action(arm, 'Idle')
    for frame, t in ((1, 0.0), (16, 0.5), (31, 1.0), (46, 0.5), (61, 0.0)):
        key(arm, frame, {'spine': [(X, -2 - 2 * t)], 'head': [(X, -8 + 3 * t), (Z, -10 + 20 * t)],
                         'upperarm_l': [(X, -2 * t)], 'upperarm_r': [(X, -2 * t)], 'gun': [(X, 1.5 * t)]}, {'pelvis': (0, 0, -0.008 * t)})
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
        }, {'pelvis': (0, 0, -0.025 + 0.02 * abs(lift))})
    lengths['Walk'] = 1 + steps * 3
    # Attack: the rifle comes up to the shoulder, kicks, comes down
    new_action(arm, 'Attack')
    aim = {'spine': [(X, 4), (Z, 14)], 'head': [(X, -4), (Z, -12)], 'upperarm_r': [(X, -38)], 'lowerarm_r': [(X, -30)],
           'upperarm_l': [(X, -46), (Z, -18)], 'lowerarm_l': [(X, -24)], 'gun': [(X, -9), (Z, -14)]}
    kick = dict(aim)
    kick['spine'] = [(X, 9), (Z, 14)]
    kick['gun'] = [(X, -16), (Z, -14)]
    key(arm, 1)
    key(arm, 6, aim, {'pelvis': (0, 0, -0.02)})
    key(arm, 8, kick, {'pelvis': (0, 0.02, -0.02)})
    key(arm, 11, aim, {'pelvis': (0, 0, -0.02)})
    key(arm, 17)
    lengths['Attack'] = 17
    # Pain: knocked back from the chest
    new_action(arm, 'Pain')
    key(arm, 1)
    key(arm, 4, {'spine': [(X, 20), (Z, -10)], 'head': [(X, 24)], 'upperarm_l': [(X, 30), (Y, -22)], 'upperarm_r': [(X, 18)],
                 'thigh_l': [(X, -10)], 'shin_l': [(X, 14)], 'gun': [(X, 14)]}, {'pelvis': (0, 0.05, -0.03)})
    key(arm, 10)
    lengths['Pain'] = 10
    # Death: knees give, then down on his face
    new_action(arm, 'Death')
    key(arm, 1)
    key(arm, 6, {'spine': [(X, 16)], 'head': [(X, 26)], 'thigh_l': [(X, -34)], 'shin_l': [(X, 62)], 'thigh_r': [(X, -22)], 'shin_r': [(X, 50)],
                 'upperarm_l': [(X, 30), (Y, -34)], 'upperarm_r': [(X, 24), (Y, 30)], 'gun': [(X, 30), (Z, 24)]}, {'pelvis': (0, 0.05, -0.22)})
    key(arm, 13, {'pelvis': [(X, 62)], 'spine': [(X, 16)], 'head': [(X, 14)], 'thigh_l': [(X, -52)], 'shin_l': [(X, 70)],
                  'thigh_r': [(X, -30)], 'shin_r': [(X, 40)], 'upperarm_l': [(X, 60), (Y, -60)], 'upperarm_r': [(X, 50), (Y, 54)],
                  'gun': [(X, 60), (Z, 50)]}, {'pelvis': (0, 0.3, -0.58)})
    down = {'pelvis': [(X, 90)], 'spine': [(X, 2)], 'head': [(X, -6), (Z, 22)], 'thigh_l': [(X, -8), (Y, -9)], 'shin_l': [(X, 6)],
            'thigh_r': [(X, -18), (Y, 12)], 'shin_r': [(X, 30)], 'upperarm_l': [(X, 20), (Y, -74)], 'upperarm_r': [(X, 12), (Y, 66)],
            'lowerarm_l': [(X, 20)], 'gun': [(X, 84), (Z, 70)]}
    key(arm, 19, down, {'pelvis': (0, 0.45, -0.78)})
    key(arm, 22, down, {'pelvis': (0, 0.45, -0.775)})
    key(arm, 26, down, {'pelvis': (0, 0.45, -0.78)})
    lengths['Death'] = 26
    return lengths


# ================================================================================ view models =====
def at(origin, offset):
    return (origin[0] + offset[0], origin[1] + offset[1], origin[2] + offset[2])


def hand(grip, elbow, bone, fingers_side=1):
    """A bare fist around a grip at `grip`, a band on the wrist, the forearm running to `elbow` out of view."""
    box(grip, (0.05, 0.055, 0.075), ARM, bone)
    for i in range(4):   # knuckles, down the front of the grip
        box(at(grip, (0, -0.033, 0.026 - i * 0.018)), (0.052, 0.022, 0.016), ARM, bone)
    box(at(grip, (fingers_side * 0.03, -0.012, 0.03)), (0.016, 0.05, 0.02), ARM, bone)   # thumb
    wrist = at(grip, (0, 0.02, -0.04))

    def along(t):
        return [wrist[i] + (elbow[i] - wrist[i]) * t for i in range(3)]
    limb(wrist, along(0.12), 0.03, 0.034, ARM, bone, sides=8)
    limb(along(0.1), along(0.2), 0.037, 0.039, STRAP, bone, sides=8, smooth=False)     # the wristband
    limb(along(0.18), elbow, 0.036, 0.052, ARM, bone, sides=8)


PG = (-0.085, -0.33, -0.075)     # the pistol's frame, from the eye
PISTOL_BONES = {
    'root': ((0, 0, 0), (0, -0.1, 0), None),
    'gun': (PG, at(PG, (0, -0.1, 0)), 'root'),
    'slide': (at(PG, (0, 0, 0.03)), at(PG, (0, -0.1, 0.03)), 'gun'),
    'flash': (at(PG, (0, -0.125, 0.03)), at(PG, (0, -0.2, 0.03)), 'gun'),
}


def pistol_mesh():
    box(at(PG, (0, -0.02, 0.006)), (0.026, 0.17, 0.018), GREEN, 'gun')                       # frame
    box(at(PG, (0, -0.092, -0.004)), (0.02, 0.03, 0.012), GREEN_DARK, 'gun')                      # dust cover
    limb(at(PG, (0, -0.1, 0.03)), at(PG, (0, -0.118, 0.03)), 0.008, 0.008, BORE, 'gun', sides=8)   # muzzle
    box(at(PG, (0, 0.048, -0.05)), (0.027, 0.046, 0.105), GREEN_DARK, 'gun', rot=(-0.24, 0, 0))   # grip
    box(at(PG, (0, 0.0, -0.034)), (0.006, 0.06, 0.005), STEEL, 'gun')                        # trigger guard
    box(at(PG, (0, -0.03, -0.018)), (0.006, 0.005, 0.034), STEEL, 'gun')
    box(at(PG, (0, 0.004, -0.018)), (0.005, 0.008, 0.022), STEEL_LIGHT, 'gun', rot=(0.3, 0, 0))   # trigger
    box(at(PG, (0, 0.075, 0.03)), (0.01, 0.014, 0.018), STEEL, 'gun')                        # hammer
    # the slide: flat-topped, with grooves at the back and both sights
    box(at(PG, (0, -0.02, 0.03)), (0.029, 0.185, 0.03), STEEL_BRIGHT, 'slide', taper=0.82)
    for i in range(5):
        box(at(PG, (0, 0.035 + i * 0.008, 0.028)), (0.0305, 0.004, 0.022), STEEL, 'slide')
    box(at(PG, (0, -0.045, 0.036)), (0.0305, 0.05, 0.012), STEEL, 'slide')                   # ejection port
    box(at(PG, (0, 0.062, 0.048)), (0.018, 0.01, 0.007), BORE, 'slide')                      # rear sight
    box(at(PG, (0, -0.104, 0.048)), (0.004, 0.008, 0.007), BORE, 'slide')                    # front sight
    hand(at(PG, (0, 0.05, -0.055)), (-0.2, 0.12, -0.42), 'gun', fingers_side=1)
    flash(at(PG, (0, -0.125, 0.03)), 0.05, 'flash')


def pistol_animate(arm):
    lengths = {}
    new_action(arm, 'Idle')
    for frame, t in ((1, 0.0), (23, 1.0), (45, 0.0), (67, -1.0), (89, 0.0)):
        key(arm, frame, {'gun': [(X, 0.5 * t), (Z, 0.4 * t)]}, {'gun': (0.0015 * t, 0, 0.002 * abs(t))}, {'flash': 0.001})
    lengths['Idle'] = 89
    # Fire: Doom's pistol takes 19 tics a shot (0.54 s): the kick, the slide, back on target
    new_action(arm, 'Fire')
    key(arm, 1, None, None, {'flash': 0.001})
    key(arm, 2, {'gun': [(X, -9)]}, {'gun': (0, 0.022, 0.006), 'slide': (0, 0.04, 0)}, {'flash': 1.0})
    key(arm, 4, {'gun': [(X, -13)]}, {'gun': (0, 0.028, 0.012), 'slide': (0, 0.042, 0)}, {'flash': 0.001})
    key(arm, 6, {'gun': [(X, -10)]}, {'gun': (0, 0.02, 0.01)}, {'flash': 0.001})
    key(arm, 11, {'gun': [(X, -3)]}, {'gun': (0, 0.005, 0.002)}, {'flash': 0.001})
    key(arm, 16, None, None, {'flash': 0.001})
    lengths['Fire'] = 16
    return lengths


SG = (-0.10, -0.23, -0.088)     # the shotgun's receiver, from the eye
SHOTGUN_BONES = {
    'root': ((0, 0, 0), (0, -0.1, 0), None),
    'gun': (SG, at(SG, (0, -0.1, 0)), 'root'),
    'pump': (at(SG, (0, -0.16, -0.016)), at(SG, (0, -0.26, -0.016)), 'gun'),
    'flash': (at(SG, (0, -0.275, 0.014)), at(SG, (0, -0.35, 0.014)), 'gun'),
}


def shotgun_mesh():
    for i in range(6):   # the receiver's ribs
        box(at(SG, (0, -0.06 + i * 0.024, 0.027)), (0.027, 0.012, 0.006), GREEN_DARK, 'gun')
    box(at(SG, (0, 0, 0)), (0.031, 0.17, 0.05), GREEN, 'gun', taper=0.8)             # receiver
    box(at(SG, (-0.0155, -0.01, 0.006)), (0.002, 0.07, 0.018), BORE, 'gun')                  # ejection port
    limb(at(SG, (0, -0.085, 0.014)), at(SG, (0, -0.265, 0.014)), 0.0115, 0.011, STEEL_BRIGHT, 'gun', sides=10)    # barrel
    limb(at(SG, (0, -0.262, 0.014)), at(SG, (0, -0.268, 0.014)), 0.008, 0.008, BORE, 'gun', sides=10)
    limb(at(SG, (0, -0.085, -0.014)), at(SG, (0, -0.245, -0.014)), 0.0105, 0.0105, STEEL, 'gun', sides=10)  # magazine tube
    box(at(SG, (0, -0.25, 0.0)), (0.012, 0.012, 0.036), STEEL, 'gun')                        # barrel band
    box(at(SG, (0, -0.258, 0.029)), (0.004, 0.006, 0.007), BORE, 'gun')                      # bead
    box(at(SG, (0, 0.03, -0.034)), (0.006, 0.07, 0.005), STEEL, 'gun')                       # trigger guard
    box(at(SG, (0, 0.035, -0.022)), (0.005, 0.008, 0.02), STEEL, 'gun', rot=(0.3, 0, 0))
    # the stock: a wrist behind the receiver, then the butt dropping back past the eye
    limb(at(SG, (0, 0.08, -0.004)), at(SG, (0, 0.15, -0.03)), 0.021, 0.019, GREEN_DARK, 'gun', sides=8)
    box(at(SG, (0, 0.25, -0.055)), (0.032, 0.2, 0.075), GREEN, 'gun', rot=(0.2, 0, 0))
    # the pump: a ribbed wooden sleeve on the tube
    limb(at(SG, (0, -0.1, -0.016)), at(SG, (0, -0.215, -0.016)), 0.021, 0.021, GREEN, 'pump', sides=10)
    for i in range(5):
        limb(at(SG, (0, -0.112 - i * 0.021, -0.016)), at(SG, (0, -0.12 - i * 0.021, -0.016)), 0.0235, 0.0235, GREEN_DARK, 'pump', sides=10, smooth=False)
    hand(at(SG, (0, 0.105, -0.045)), (-0.2, 0.2, -0.42), 'gun', fingers_side=1)              # the right hand on the wrist
    hand(at(SG, (0, -0.16, -0.05)), (0.24, -0.02, -0.4), 'pump', fingers_side=-1)            # the left hand under the pump
    flash(at(SG, (0, -0.275, 0.014)), 0.085, 'flash')


def shotgun_animate(arm):
    lengths = {}
    new_action(arm, 'Idle')
    for frame, t in ((1, 0.0), (23, 1.0), (45, 0.0), (67, -1.0), (89, 0.0)):
        key(arm, frame, {'gun': [(X, 0.4 * t), (Z, 0.3 * t)]}, {'gun': (0.001 * t, 0, 0.002 * abs(t))}, {'flash': 0.001})
    lengths['Idle'] = 89
    # Fire: Doom's shotgun takes 37 tics a shot (1.06 s): the shot and its kick, then the pump back and forward
    new_action(arm, 'Fire')
    key(arm, 1, None, None, {'flash': 0.001})
    key(arm, 2, {'gun': [(X, -8)]}, {'gun': (0, 0.04, 0.008)}, {'flash': 1.0})
    key(arm, 4, {'gun': [(X, -14)]}, {'gun': (0, 0.055, 0.02)}, {'flash': 0.001})
    key(arm, 9, {'gun': [(X, -7)]}, {'gun': (0, 0.025, 0.01)}, {'flash': 0.001})
    key(arm, 13, {'gun': [(X, -5), (Y, -7)]}, {'gun': (0, 0.012, 0.004)}, {'flash': 0.001})
    key(arm, 18, {'gun': [(X, -9), (Y, -12)]}, {'gun': (0, 0.02, -0.004), 'pump': (0, 0.062, 0)}, {'flash': 0.001})
    key(arm, 21, {'gun': [(X, -9), (Y, -12)]}, {'gun': (0, 0.02, -0.004), 'pump': (0, 0.062, 0)}, {'flash': 0.001})
    key(arm, 26, {'gun': [(X, -3), (Y, -5)]}, {'gun': (0, 0.004, 0)}, {'flash': 0.001})
    key(arm, 32, None, None, {'flash': 0.001})
    lengths['Fire'] = 32
    return lengths


FRONT = ((-3.2, -5.0, 1.6), (0, 0.2, 0.85), None)      # a monster, from its front left
EYE = ((0, 0, 0), (0, -1, -0.12), 90)                  # a view model, as the player sees it

make('Zombieman', ZOMBIE_BONES, zombie_mesh, zombie_animate,
     (('Idle', 1), ('Walk', 7), ('Attack', 8), ('Pain', 4), ('Death', 13), ('Death', 26)), FRONT)
make('ViewPistol', PISTOL_BONES, pistol_mesh, pistol_animate, (('Idle', 1), ('Fire', 2), ('Fire', 4)), EYE)
make('ViewShotgun', SHOTGUN_BONES, shotgun_mesh, shotgun_animate, (('Idle', 1), ('Fire', 2), ('Fire', 18)), EYE)
