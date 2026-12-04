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
#   <Monster>.fbx    the rest of the bestiary (BESTIARY below), each with Idle, Walk, Attack, Pain, Death;
#                    `-- --only Imp,Demon` builds just those (the three above are always built)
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
# How a monster's flesh is shaped as it is built (finish(), limb()); what is made (guns, straps,
# teeth and claws) and what is too small keep their edges whatever this is:
#   natural (the default, the owner's choice in M30): limbs smooth tapered cylinders with rounded
#           ends, blocks with softened edges; the plain shapes of a body, nothing bulging;
#   --blocky: boxes and prisms, as before M28;
#   --rounded: M28's, every block subdivided into a cushion, the masses under a bare hide added.
SHAPE = 'rounded' if '--rounded' in sys.argv else 'blocky' if '--blocky' in sys.argv else 'natural'
ROUNDED = SHAPE == 'rounded'
ORGANIC = [False]
MADE = set()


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
    if flesh(color, bone, glow) and max(obj.dimensions) > 0.075 and min(obj.dimensions) > 0.03 and SHAPE == 'natural':
        if len(mesh.vertices) <= 40:
            # a block's edges and a limb's ends softened (a limb's sides are smooth already, from
            # limb(): only the edges sharper than 40 degrees are cut)
            soft = obj.modifiers.new('soft', 'BEVEL')
            soft.width = min(obj.dimensions) * (0.28 if len(mesh.vertices) == 8 else 0.32)
            soft.segments = 3
            soft.limit_method = 'ANGLE'
            soft.angle_limit = math.radians(40)
            soft.harden_normals = False
            bpy.ops.object.modifier_apply(modifier=soft.name)
            mesh = obj.data
            # a narrow end (a limb tapering to almost nothing) bevels into slivers the importer
            # refuses (the pain elemental's): merged and dissolved away
            tidy = bmesh.new()
            tidy.from_mesh(mesh)
            bmesh.ops.remove_doubles(tidy, verts=tidy.verts, dist=0.0005)
            bmesh.ops.dissolve_degenerate(tidy, edges=tidy.edges, dist=0.0005)
            tidy.to_mesh(mesh)
            tidy.free()
        smooth = True
    elif flesh(color, bone, glow) and max(obj.dimensions) > 0.075 and min(obj.dimensions) > 0.03:
        if len(mesh.vertices) <= 20:
            # a box or a prism (a ball is round already). Rounding takes a good part of it away, and
            # the ends of a limb most, which would leave the joints open: grown first, about its middle
            boxed = len(mesh.vertices) == 8
            middle = sum((v.co for v in mesh.vertices), Vector()) / len(mesh.vertices)
            for v in mesh.vertices:
                v.co = middle + (v.co - middle) * (1.1 if boxed else 1.16)
            if boxed:
                # cut once before it is rounded: a cushion that keeps the block's shape, not a ball
                cut = obj.modifiers.new('cut', 'SUBSURF')
                cut.subdivision_type = 'SIMPLE'
                cut.levels = 1
                bpy.ops.object.modifier_apply(modifier=cut.name)
            rounding = obj.modifiers.new('round', 'SUBSURF')
            rounding.levels = 2 if not boxed and max(obj.dimensions) > 0.3 else 1
            bpy.ops.object.modifier_apply(modifier=rounding.name)
            mesh = obj.data
        smooth = True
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


def flesh(color, bone, glow=False):
    """Whether a part being built is a monster's flesh, to be shaped (SHAPE)."""
    return ORGANIC[0] and not glow and bone != 'gun' and tuple(color) not in MADE


def limb(p0, p1, r0, r1, color, bone, sides=6, smooth=True):
    """A tapered prism from p0 (radius r0) to p1 (radius r1)."""
    if SHAPE == 'natural' and flesh(color, bone):
        sides = max(sides, 12)                  # a limb is round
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


def bake_skin(name, body, grim=False):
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
    if grim:
        # a monster's finish: darker, greyer, its creases deep and its hide mottled, so that it is
        # mostly a shape in the dark with eyes (which glow by their vertex alpha, whatever this says)
        grey = out[..., 0:1] * 0.3 + out[..., 1:2] * 0.59 + out[..., 2:3] * 0.11
        coarse = np.kron(np.random.default_rng(7).random((SKIN_SIZE // 16, SKIN_SIZE // 16, 1), dtype=np.float32), np.ones((16, 16, 1), dtype=np.float32))
        out[..., 0:3] = np.clip((out[..., 0:3] * 0.6 + grey * 0.4) * 0.6 * (0.35 + 0.65 * shade ** 2) * (0.8 + 0.4 * coarse), 0.0, 1.0)
    if name.startswith('View'):
        # a weapon in the hand: its metal dark and a little blue, as gunmetal is, worn paler in
        # streaks; what has a colour of its own (skin, wood, paint, lights) is left alone
        spread = out[..., 0:3].max(axis=2, keepdims=True) - out[..., 0:3].min(axis=2, keepdims=True)
        metal = np.clip(1.0 - spread * 7.0, 0.0, 1.0)
        streak = np.kron(np.random.default_rng(31).random((SKIN_SIZE // 4, SKIN_SIZE // 32, 1), dtype=np.float32), np.ones((4, 32, 1), dtype=np.float32))
        worn = np.clip((streak - 0.82) * 5.0, 0.0, 1.0) * shade
        gunmetal = out[..., 0:3] * np.array([0.7, 0.75, 0.84], dtype=np.float32) * (0.85 + 0.6 * worn)
        out[..., 0:3] = np.clip(out[..., 0:3] * (1.0 - metal) + gunmetal * metal, 0.0, 1.0)
    out[..., 3] = 1.0
    skin = bpy.data.images.new(name + '_skin', SKIN_SIZE, SKIN_SIZE, alpha=False)
    skin.pixels = out.reshape(-1).tolist()
    skin.filepath_raw = os.path.join(OUT, name + '.png')
    skin.file_format = 'PNG'
    os.makedirs(OUT, exist_ok=True)
    skin.save()
    body.data.materials.clear()


def make(name, bones, build_mesh, animate, shots, camera, grim=False):
    """One model: mesh, armature, actions, FBX; and its preview pictures when asked."""
    clear_scene()
    HANDS.clear()
    MADE.update((STEEL, STEEL_LIGHT, STEEL_BRIGHT, WOOD, BORE, STRAP, GREEN_DARK))
    ORGANIC[0] = grim and SHAPE != 'blocky'
    try:
        build_mesh()
    finally:
        ORGANIC[0] = False
    body = join(name)
    bake_skin(name, body, grim)
    if HANDS:
        bones = dict(bones)
        for side, wrist, forearm, rides, grip, held in HANDS:
            bones['hand_' + side] = (wrist, at(wrist, (0, -0.05, 0)), rides)
            bones['arm_' + side] = (forearm, at(forearm, (0, -0.05, 0)), 'hand_' + side)
            bones['grip_' + side] = (grip, at(grip, (0, -0.05, 0)), 'hand_' + side)
            bones['axis_' + side] = (held, at(held, (0, -0.05, 0)), 'hand_' + side)
        # slot 0: the weapon and the forearms; slot 1: the hands
        body.data.materials.append(bpy.data.materials.new('Body98'))
        body.data.materials.append(bpy.data.materials.new('Hands98'))
        group = body.vertex_groups.get('hands98')
        if group:
            marked = {v.index for v in body.data.vertices if any(g.group == group.index for g in v.groups)}
            for poly in body.data.polygons:
                poly.material_index = 1 if all(v in marked for v in poly.vertices) else 0
            body.vertex_groups.remove(group)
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


def rbox(center, size, color, bone, taper=1.0, rot=(0, 0, 0), round_=0.22, smooth=True):
    """A box with its edges rounded off (round_: the share of its thinnest side), shaded smooth:
    what a machined or moulded part looks like, where box() is a plank."""
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=center, rotation=rot)
    obj = bpy.context.active_object
    obj.scale = size
    if taper != 1.0:
        for v in obj.data.vertices:
            if v.co.z > 0:
                v.co.x *= taper
                v.co.y *= taper
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    bevel = obj.modifiers.new('bevel', 'BEVEL')
    bevel.width = min(size) * round_
    bevel.segments = 2
    bpy.ops.object.modifier_apply(modifier='bevel')
    return finish(obj, color, bone, smooth=smooth)


HANDS = []          # the hands of the model being built: (side, wrist, a point up the forearm, the bone it rides)


def mark_hand(first):
    """Marks the parts made since `first` as hand: they get their own material slot (make()), which
    the game hides when it draws Unreal's hand there instead."""
    for obj in parts[first:]:
        group = obj.vertex_groups.new(name='hands98')
        group.add([v.index for v in obj.data.vertices], 1.0, 'REPLACE')


KNUCKLE = (0.56, 0.33, 0.24)
NAIL = (0.62, 0.48, 0.42)


def hand(grip, elbow, bone, fingers_side=1, axis=(0, 0, 1)):
    """A bare hand closed round a grip at `grip`: a palm, four fingers of three joints each wrapped
    round its front, a thumb over the other side, a band on the wrist and the forearm running to
    `elbow` out of view. fingers_side: which side of the grip the palm is on. axis: the way the thing
    held runs through the fist (up a pistol's grip, along a pump), for Unreal's hand to close round."""
    f = fingers_side
    first = len(parts)
    rbox(at(grip, (f * 0.02, 0.008, 0.0)), (0.03, 0.062, 0.088), ARM, bone, round_=0.4)                 # the palm
    rbox(at(grip, (f * 0.026, 0.03, -0.03)), (0.032, 0.04, 0.05), ARM, bone, round_=0.45)                # the heel of the hand
    for i in range(4):                                                                                  # index finger first, down the grip
        z = 0.03 - i * 0.0205
        r = 0.0105 - 0.0008 * i
        knuckle = at(grip, (f * 0.024, -0.02, z))
        middle = at(grip, (f * 0.01, -0.038, z - 0.002))
        last = at(grip, (-f * 0.01, -0.035, z - 0.003))
        tip = at(grip, (-f * 0.019, -0.018, z - 0.003))
        limb(knuckle, middle, r, r * 0.95, ARM, bone, sides=8)
        limb(middle, last, r * 0.95, r * 0.88, ARM, bone, sides=8)
        limb(last, tip, r * 0.88, r * 0.75, ARM, bone, sides=8)
        ball(knuckle, (r * 1.12, r * 1.12, r * 1.12), KNUCKLE, bone, subdivisions=1)
        ball(middle, (r, r, r), ARM, bone, subdivisions=1)
        ball(last, (r * 0.93, r * 0.93, r * 0.93), ARM, bone, subdivisions=1)
        ball(tip, (r * 0.8, r * 0.8, r * 0.8), ARM, bone, subdivisions=1)
        box(at(tip, (-f * 0.004, 0.006, 0.002)), (0.006, 0.01, r * 1.2), NAIL, bone)
    base = at(grip, (f * 0.022, 0.012, 0.04))                                                           # the thumb, over the top
    mid = at(grip, (-f * 0.004, -0.004, 0.05))
    end = at(grip, (-f * 0.018, -0.026, 0.044))
    limb(base, mid, 0.0135, 0.012, ARM, bone, sides=8)
    limb(mid, end, 0.012, 0.0095, ARM, bone, sides=8)
    ball(base, (0.0145, 0.0145, 0.0145), ARM, bone, subdivisions=1)
    ball(mid, (0.0122, 0.0122, 0.0122), KNUCKLE, bone, subdivisions=1)
    ball(end, (0.0098, 0.0098, 0.0098), ARM, bone, subdivisions=1)
    wrist = at(grip, (f * 0.022, 0.03, -0.055))

    def along(t):
        return [wrist[i] + (elbow[i] - wrist[i]) * t for i in range(3)]
    ball(wrist, (0.03, 0.03, 0.03), ARM, bone, subdivisions=2)
    mark_hand(first)
    # where Unreal's own hand goes when the game has it (Doom98ViewModel.h): a bone at the wrist and
    # one up the forearm, each with a speck so that the importer keeps it
    side = 'r' if f == 1 else 'l'
    through = Vector(axis).normalized() * 0.05
    held = (grip[0] + through.x, grip[1] + through.y, grip[2] + through.z)
    HANDS.append((side, tuple(wrist), tuple(along(0.3)), bone, tuple(grip), held))
    box(wrist, (0.002, 0.002, 0.002), ARM, 'hand_' + side)
    box(along(0.3), (0.002, 0.002, 0.002), ARM, 'arm_' + side)
    box(grip, (0.002, 0.002, 0.002), ARM, 'grip_' + side)
    box(held, (0.002, 0.002, 0.002), ARM, 'axis_' + side)
    limb(wrist, along(0.12), 0.029, 0.031, ARM, bone, sides=12)
    limb(along(0.1), along(0.2), 0.034, 0.036, STRAP, bone, sides=12, smooth=False)                     # the wristband
    limb(along(0.18), along(0.55), 0.033, 0.047, ARM, bone, sides=12)                                   # the forearm thickens to its muscle
    limb(along(0.55), elbow, 0.047, 0.05, ARM, bone, sides=12)


PG = (-0.085, -0.33, -0.075)     # the pistol's frame, from the eye
PISTOL_BONES = {
    'root': ((0, 0, 0), (0, -0.1, 0), None),
    'gun': (PG, at(PG, (0, -0.1, 0)), 'root'),
    'slide': (at(PG, (0, 0, 0.03)), at(PG, (0, -0.1, 0.03)), 'gun'),
    'flash': (at(PG, (0, -0.125, 0.03)), at(PG, (0, -0.2, 0.03)), 'gun'),
}


def pistol_mesh():
    # the frame: a rail under the barrel, the dust cover, the grip with ribbed panels and a floor plate
    rbox(at(PG, (0, -0.02, 0.006)), (0.026, 0.17, 0.018), GREEN, 'gun')
    rbox(at(PG, (0, -0.075, -0.006)), (0.022, 0.06, 0.012), GREEN_DARK, 'gun', round_=0.3)
    for i in range(3):
        box(at(PG, (0, -0.095 + i * 0.012, -0.013)), (0.023, 0.004, 0.004), STEEL, 'gun')              # the rail's slots
    limb(at(PG, (0, -0.1, 0.03)), at(PG, (0, -0.122, 0.03)), 0.0085, 0.0085, STEEL_LIGHT, 'gun', sides=12)   # the barrel's end
    limb(at(PG, (0, -0.119, 0.03)), at(PG, (0, -0.1225, 0.03)), 0.0055, 0.0055, BORE, 'gun', sides=10)
    rbox(at(PG, (0, 0.048, -0.05)), (0.027, 0.046, 0.105), GREEN_DARK, 'gun', rot=(-0.24, 0, 0), round_=0.35)   # the grip
    for sx in (-1, 1):
        rbox(at(PG, (sx * 0.0135, 0.05, -0.052)), (0.004, 0.034, 0.078), GREEN, 'gun', rot=(-0.24, 0, 0), round_=0.3)   # its panels
        for i in range(6):
            box(at(PG, (sx * 0.0158, 0.043 + i * 0.0032, -0.022 - i * 0.012)), (0.0015, 0.03, 0.003), GREEN_DARK, 'gun', rot=(-0.24, 0, 0))
    rbox(at(PG, (0, 0.062, -0.105)), (0.029, 0.05, 0.009), STEEL, 'gun', rot=(-0.24, 0, 0), round_=0.3)       # the magazine's plate
    rbox(at(PG, (0, 0.078, 0.004)), (0.02, 0.03, 0.022), GREEN_DARK, 'gun', round_=0.4)                         # the tang over the hand
    # the trigger and its guard, a loop
    limb(at(PG, (0, -0.035, -0.006)), at(PG, (0, -0.037, -0.034)), 0.003, 0.003, STEEL, 'gun', sides=6)
    limb(at(PG, (0, -0.037, -0.034)), at(PG, (0, 0.022, -0.038)), 0.003, 0.003, STEEL, 'gun', sides=6)
    limb(at(PG, (0, 0.022, -0.038)), at(PG, (0, 0.03, -0.012)), 0.003, 0.003, STEEL, 'gun', sides=6)
    box(at(PG, (0, 0.004, -0.018)), (0.005, 0.007, 0.022), STEEL_LIGHT, 'gun', rot=(0.3, 0, 0))
    # controls on the side the player sees: the slide stop, the catch for the magazine, the safety
    box(at(PG, (0.0138, -0.012, 0.012)), (0.003, 0.03, 0.005), STEEL, 'gun')
    limb(at(PG, (0.012, 0.022, -0.008)), at(PG, (0.016, 0.022, -0.008)), 0.004, 0.004, STEEL, 'gun', sides=8)
    box(at(PG, (0.0138, 0.058, 0.014)), (0.003, 0.014, 0.006), STEEL_LIGHT, 'gun')
    rbox(at(PG, (0, 0.078, 0.032)), (0.009, 0.014, 0.016), STEEL, 'gun', round_=0.4)                           # the hammer
    # the slide: flat-sided, rounded on top, cut for the port, grooved at the back, with both sights
    rbox(at(PG, (0, -0.02, 0.03)), (0.029, 0.185, 0.03), STEEL_BRIGHT, 'slide', taper=0.82, round_=0.18)
    for i in range(7):
        box(at(PG, (0, 0.03 + i * 0.006, 0.028)), (0.0303, 0.0028, 0.022), STEEL, 'slide')
    box(at(PG, (-0.007, -0.04, 0.041)), (0.017, 0.045, 0.01), BORE, 'slide')                                   # the port
    limb(at(PG, (-0.004, -0.06, 0.036)), at(PG, (-0.004, -0.022, 0.036)), 0.0065, 0.0065, STEEL_LIGHT, 'slide', sides=10)   # the barrel seen through it
    rbox(at(PG, (0, 0.062, 0.049)), (0.02, 0.01, 0.008), BORE, 'slide', round_=0.3)                            # rear sight
    for sx in (-1, 1):
        box(at(PG, (sx * 0.006, 0.0675, 0.05)), (0.003, 0.002, 0.004), FLAME_CORE, 'slide')                    # its two dots
    box(at(PG, (0, -0.104, 0.048)), (0.004, 0.01, 0.007), BORE, 'slide')                                       # front sight
    box(at(PG, (0, -0.0985, 0.049)), (0.003, 0.002, 0.004), FLAME_CORE, 'slide')
    hand(at(PG, (0, 0.05, -0.055)), (-0.2, 0.12, -0.42), 'gun', fingers_side=1, axis=(0, 0.24, 1))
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
    'flash': (at(SG, (0, -0.31, 0.014)), at(SG, (0, -0.385, 0.014)), 'gun'),
}


def shotgun_mesh():
    # the receiver: one rounded body, a rail of small vents along its top, the port and the bolt on the right
    rbox(at(SG, (0, 0, 0)), (0.034, 0.18, 0.052), GREEN, 'gun', taper=0.78, round_=0.3)
    rbox(at(SG, (0, 0.0, 0.029)), (0.018, 0.16, 0.007), GREEN_DARK, 'gun', round_=0.3)
    for i in range(9):
        box(at(SG, (0, -0.064 + i * 0.016, 0.0335)), (0.012, 0.008, 0.003), BORE, 'gun')                        # the vents
    box(at(SG, (-0.0165, -0.012, 0.008)), (0.003, 0.07, 0.02), BORE, 'gun')                                    # the ejection port
    rbox(at(SG, (-0.0175, -0.03, 0.008)), (0.004, 0.022, 0.016), STEEL_BRIGHT, 'gun', round_=0.3)              # the bolt in it
    limb(at(SG, (-0.018, -0.03, 0.008)), at(SG, (-0.03, -0.03, 0.006)), 0.004, 0.0045, STEEL, 'gun', sides=8)  # its handle
    for sx in (-1, 1):                                                                                        # pins and a plate on each side
        for y in (-0.05, 0.05):
            limb(at(SG, (sx * 0.0165, y, -0.012)), at(SG, (sx * 0.0178, y, -0.012)), 0.003, 0.003, STEEL, 'gun', sides=8)
    rbox(at(SG, (0.0165, 0.0, -0.002)), (0.003, 0.08, 0.02), GREEN_DARK, 'gun', round_=0.3)
    rbox(at(SG, (0, -0.092, 0.0)), (0.03, 0.03, 0.046), STEEL, 'gun', round_=0.3)                               # the block the barrel and the tube leave from
    # the barrel with a ventilated rib and a bead; the magazine tube under it with its cap, held by a band
    limb(at(SG, (0, -0.085, 0.014)), at(SG, (0, -0.3, 0.014)), 0.0118, 0.0112, STEEL_BRIGHT, 'gun', sides=14)
    limb(at(SG, (0, -0.296, 0.014)), at(SG, (0, -0.302, 0.014)), 0.0082, 0.0082, BORE, 'gun', sides=12)
    box(at(SG, (0, -0.19, 0.0305)), (0.006, 0.2, 0.0025), STEEL, 'gun')
    for i in range(7):
        box(at(SG, (0, -0.105 - i * 0.028, 0.0275)), (0.004, 0.004, 0.005), STEEL, 'gun')
    limb(at(SG, (0, -0.289, 0.031)), at(SG, (0, -0.289, 0.037)), 0.0028, 0.0028, FLAME_CORE, 'gun', sides=8)   # the bead
    limb(at(SG, (0, -0.085, -0.014)), at(SG, (0, -0.262, -0.014)), 0.0108, 0.0108, STEEL, 'gun', sides=14)
    limb(at(SG, (0, -0.262, -0.014)), at(SG, (0, -0.272, -0.014)), 0.0118, 0.0105, STEEL_LIGHT, 'gun', sides=14)
    rbox(at(SG, (0, -0.268, 0.001)), (0.014, 0.012, 0.042), STEEL, 'gun', round_=0.35)
    # the trigger in its guard
    limb(at(SG, (0, 0.0, -0.028)), at(SG, (0, 0.002, -0.05)), 0.003, 0.003, STEEL, 'gun', sides=6)
    limb(at(SG, (0, 0.002, -0.05)), at(SG, (0, 0.062, -0.05)), 0.003, 0.003, STEEL, 'gun', sides=6)
    limb(at(SG, (0, 0.062, -0.05)), at(SG, (0, 0.07, -0.028)), 0.003, 0.003, STEEL, 'gun', sides=6)
    box(at(SG, (0, 0.035, -0.034)), (0.005, 0.008, 0.02), STEEL_LIGHT, 'gun', rot=(0.3, 0, 0))
    # the stock: a wrist behind the receiver, then the butt dropping back past the eye, with its pad
    limb(at(SG, (0, 0.085, -0.004)), at(SG, (0, 0.155, -0.03)), 0.022, 0.02, GREEN_DARK, 'gun', sides=10)
    rbox(at(SG, (0, 0.25, -0.055)), (0.032, 0.2, 0.075), GREEN, 'gun', rot=(0.2, 0, 0), round_=0.4)
    rbox(at(SG, (0, 0.345, -0.076)), (0.033, 0.012, 0.08), BORE, 'gun', rot=(0.2, 0, 0), round_=0.3)
    # the pump: a sleeve on the tube with finger grooves round it and a steel collar at each end
    limb(at(SG, (0, -0.105, -0.016)), at(SG, (0, -0.225, -0.016)), 0.0215, 0.0215, GREEN, 'pump', sides=14)
    for i in range(8):
        limb(at(SG, (0, -0.113 - i * 0.0135, -0.016)), at(SG, (0, -0.118 - i * 0.0135, -0.016)), 0.0232, 0.0232, GREEN_DARK, 'pump', sides=14, smooth=False)
    for y in (-0.105, -0.225):
        limb(at(SG, (0, y + 0.003, -0.016)), at(SG, (0, y - 0.003, -0.016)), 0.0225, 0.0225, STEEL, 'pump', sides=14)
    box(at(SG, (0.012, -0.06, -0.02)), (0.004, 0.11, 0.006), STEEL, 'pump')                                    # the bar that works the action
    hand(at(SG, (0, 0.105, -0.045)), (-0.2, 0.2, -0.42), 'gun', fingers_side=1, axis=(0, 1, -0.35))   # the right hand on the wrist
    hand(at(SG, (0, -0.165, -0.05)), (0.24, -0.02, -0.4), 'pump', fingers_side=-1, axis=(0, 1, 0))    # the left hand under the pump
    flash(at(SG, (0, -0.31, 0.014)), 0.085, 'flash')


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


# ================================================================================ the bestiary =====
# The rest of the monsters, from three generators: a humanoid on the zombieman's skeleton with its
# own proportions, hide and gear; a floater (a body and a jaw); a walker (a body on four two-bone
# legs). Their shapes are this project's own: what a thing is in the game (a soldier, a clawed
# brute, a floating maw, a brain on legs) decides the kind, not any other game's art.
def glow_box(center, size, color, bone):
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=center)
    obj = bpy.context.active_object
    obj.scale = size
    return finish(obj, color, bone, glow=True)


def cone(p0, p1, r0, color, bone, sides=5):
    was, ORGANIC[0] = ORGANIC[0], False        # horns, claws and teeth stay sharp
    try:
        return limb(p0, p1, r0, 0.004, color, bone, sides=sides, smooth=False)
    finally:
        ORGANIC[0] = was


def humanoid(w=1.0, bulk=1.0, head=1.0, hunch=0.0, skin=SKIN, cloth=FATIGUES, cloth2=FATIGUES_DARK, vest=None, boots=BOOT, hair=None,
             eyes=(0.02, 0.01, 0.01), eye_glow=False, gun=None, horns=0.0, spikes=False, claws=False, jaw=False, cannon=None, attack='gun',
             launchers=False, belly=1.0):
    """A humanoid's bones, mesh builder and animator. w widens it, bulk thickens the limbs, head
    scales the head, hunch leans it forward (degrees); cannon is 'r' or 'both' for arm cannons."""
    bones = {}
    for name, (h, t, parent) in ZOMBIE_BONES.items():
        bones[name] = ((h[0] * w, h[1], h[2]), (t[0] * w, t[1], t[2]), parent)

    def hx(x):
        return x * w

    def hp(x, y, z):   # a point of the head, scaled about its middle
        return (x * head, y * head, 1.56 + (z - 1.56) * head + (head - 1.0) * 0.06)

    def mesh():
        for side, sx in (('l', 1), ('r', -1)):
            limb((hx(sx * 0.10), 0, 0.88), (hx(sx * 0.11), 0, 0.48), 0.095 * bulk, 0.075 * bulk, cloth, 'thigh_' + side)
            limb((hx(sx * 0.11), 0, 0.50), (hx(sx * 0.11), 0, 0.14), 0.075 * bulk, 0.06 * bulk, cloth2, 'shin_' + side)
            box((hx(sx * 0.11), -0.05, 0.07), (0.12 * bulk, 0.27, 0.14), boots, 'shin_' + side)
            if claws:
                for k in (-1, 0, 1):
                    cone((hx(sx * 0.11) + k * 0.04, -0.17, 0.05), (hx(sx * 0.11) + k * 0.05, -0.27, 0.02), 0.02, (0.85, 0.8, 0.65), 'shin_' + side)
            limb((hx(sx * 0.22), 0, 1.36), (hx(sx * 0.25), 0, 1.08), 0.07 * bulk, 0.06 * bulk, cloth if vest else skin, 'upperarm_' + side)
            armed = cannon == 'both' or (cannon == 'r' and sx == -1)
            if armed:
                limb((hx(sx * 0.25), 0.02, 1.09), (hx(sx * 0.25), -0.34, 0.97), 0.085 * bulk, 0.075 * bulk, STEEL, 'lowerarm_' + side, sides=8)
                limb((hx(sx * 0.25), -0.33, 0.972), (hx(sx * 0.25), -0.36, 0.964), 0.05 * bulk, 0.05 * bulk, BORE, 'lowerarm_' + side, sides=8)
            else:
                limb((hx(sx * 0.25), 0, 1.09), (hx(sx * 0.25), -0.22, 0.98), 0.058 * bulk, 0.045 * bulk, skin, 'lowerarm_' + side)
                box((hx(sx * 0.25), -0.25, 0.975), (0.07 * bulk, 0.09, 0.07 * bulk), skin, 'lowerarm_' + side)
                if claws:
                    for k in (-1, 0, 1):
                        cone((hx(sx * 0.25) + k * 0.022, -0.29, 0.975), (hx(sx * 0.25) + k * 0.03, -0.39, 0.95), 0.014, (0.85, 0.8, 0.65), 'lowerarm_' + side)
            ball((hx(sx * 0.22), 0, 1.37), (0.085 * bulk, 0.085 * bulk, 0.075 * bulk), vest or skin, 'spine', subdivisions=1)
            if spikes:
                cone((hx(sx * 0.22), 0.0, 1.42), (hx(sx * 0.3), 0.04, 1.62), 0.035, (0.85, 0.8, 0.65), 'spine')
                cone((hx(sx * 0.1), 0.1, 1.3), (hx(sx * 0.13), 0.26, 1.42), 0.03, (0.85, 0.8, 0.65), 'spine')
            if launchers:
                box((hx(sx * 0.2), 0.06, 1.5), (0.1, 0.22, 0.1), STEEL, 'spine')
                limb((hx(sx * 0.2), -0.05, 1.5), (hx(sx * 0.2), -0.12, 1.5), 0.03, 0.03, BORE, 'spine', sides=6)
        box((0, 0, 0.92), (hx(0.33), 0.20 * belly, 0.16), cloth2, 'pelvis')
        if ORGANIC[0]:
            for sx in (1, -1):                                                                  # the hips, so that the legs hang from something
                ball((hx(sx * 0.1), 0, 0.89), (0.105 * bulk, 0.11 * bulk, 0.1 * bulk), cloth2, 'pelvis', subdivisions=1)
            ball((0, 0, 1.04), (hx(0.16), 0.105 * belly, 0.09), cloth if vest else skin, 'spine', subdivisions=1)   # and the waist
        box((0, 0, 1.01), (hx(0.35), 0.22 * belly, 0.05), STRAP if vest else cloth2, 'pelvis')
        box((0, 0, 1.20), (hx(0.34), 0.20 * belly, 0.36), cloth if vest else skin, 'spine', taper=1.22)
        if belly > 1.2:
            ball((0, -0.06, 1.12), (hx(0.2), 0.2 * belly, 0.2), skin, 'spine')
        if vest:
            box((0, -0.015, 1.23), (hx(0.36), 0.22 * belly, 0.26), vest, 'spine', taper=1.2)
            box((hx(0.09), -0.125 * belly, 1.16), (0.09, 0.03, 0.09), STRAP, 'spine')
            box((hx(-0.09), -0.125 * belly, 1.16), (0.09, 0.03, 0.09), STRAP, 'spine')
        if not vest and ORGANIC[0] and ROUNDED:
            # what is under a bare hide: chest, the belly's rows, the slope from neck to shoulder, the
            # knobs of the spine, and the big muscles of each limb
            ridge = lerp_color(skin, (0, 0, 0), 0.3)
            for sx in (1, -1):
                ball((hx(sx * 0.085), -0.085 * belly, 1.29), (hx(0.1), 0.065, 0.08), skin, 'spine')
                ball((hx(sx * 0.11), 0.035, 1.4), (hx(0.1), 0.075, 0.055), skin, 'spine')
                ball((hx(sx * 0.1), 0.09 * belly, 1.26), (hx(0.085), 0.05, 0.1), skin, 'spine')        # the shoulder blades
                if belly <= 1.2:
                    for row in range(3):
                        ball((hx(sx * 0.045), -0.098 * belly, 1.175 - row * 0.058), (0.042, 0.032, 0.027), skin, 'spine', subdivisions=1)
                side = 'l' if sx == 1 else 'r'
                ball((hx(sx * 0.235), -0.02, 1.24), (0.06 * bulk, 0.065 * bulk, 0.1 * bulk), skin, 'upperarm_' + side)
                ball((hx(sx * 0.105), -0.035, 0.7), (0.09 * bulk, 0.095 * bulk, 0.16 * bulk), cloth, 'thigh_' + side)
                ball((hx(sx * 0.11), 0.04, 0.36), (0.065 * bulk, 0.075 * bulk, 0.12 * bulk), cloth2, 'shin_' + side)
                ball((hx(sx * 0.11), -0.05, 0.5), (0.05 * bulk, 0.05 * bulk, 0.05 * bulk), ridge, 'shin_' + side, subdivisions=1)   # the knee
            for i in range(6):
                ball((0, 0.105 * belly, 1.02 + i * 0.07), (0.024, 0.032, 0.027), ridge, 'spine', subdivisions=1)
            ball(hp(0, -0.075, 1.615), (0.1 * head, 0.045 * head, 0.03 * head), ridge, 'head', subdivisions=1)                       # a heavy brow
            for sx in (1, -1):
                ball(hp(sx * 0.07, -0.06, 1.545), (0.035 * head, 0.045 * head, 0.035 * head), skin, 'head', subdivisions=1)          # cheekbones
        limb((0, 0, 1.38), (0, 0, 1.46), 0.06 * bulk, 0.055 * bulk, skin, 'spine')
        ball(hp(0, 0, 1.56), (0.095 * head, 0.105 * head, 0.12 * head), skin, 'head')
        box(hp(0, -0.02, 1.485), (0.13 * head, 0.13 * head, 0.07 * head), skin, 'head', taper=1.15)
        box(hp(0, -0.105, 1.55), (0.03 * head, 0.04 * head, 0.05 * head), skin, 'head')
        for sx in (1, -1):
            maker = glow_box if eye_glow else (lambda c, s, col, b: box(c, s, col, b))
            maker(hp(sx * 0.04, -0.094, 1.585), (0.04 * head, 0.02 * head, 0.022 * head), eyes, 'head')
        if jaw:
            box(hp(0, -0.06, 1.47), (0.15 * head, 0.16 * head, 0.05 * head), lerp_color(skin, (0, 0, 0), 0.25), 'head')
            for k in range(-2, 3):
                cone(hp(k * 0.025, -0.125, 1.495), hp(k * 0.025, -0.13, 1.53), 0.011 * head, (0.9, 0.88, 0.75), 'head', sides=4)
        else:
            box(hp(0, -0.098, 1.505), (0.07 * head, 0.02 * head, 0.014 * head), (0.03, 0.01, 0.01), 'head')
        if hair:
            top = ball(hp(0, 0.012, 1.585), (0.1 * head, 0.11 * head, 0.115 * head), hair, 'head')
            cut = hp(0, 0, 1.60)[2]
            bm = bmesh.new()
            bm.from_mesh(top.data)
            bmesh.ops.delete(bm, geom=[v for v in bm.verts if v.co.z < cut and v.co.y < 0.04], context='VERTS')
            bm.to_mesh(top.data)
            bm.free()
        if horns > 0:
            for sx in (1, -1):
                cone(hp(sx * 0.07, 0.0, 1.64), hp(sx * (0.1 + horns * 0.5), -0.03, 1.64 + horns), 0.035 * head, (0.85, 0.8, 0.65), 'head', sides=6)
        if gun == 'rifle':
            box((-0.2, -0.28, 1.0), (0.05, 0.5, 0.075), STEEL, 'gun')
            limb((-0.2, -0.5, 1.012), (-0.2, -0.78, 1.012), 0.016, 0.016, STEEL, 'gun')
            box((-0.2, 0.05, 0.98), (0.045, 0.24, 0.1), WOOD, 'gun')
            box((-0.2, -0.22, 0.93), (0.035, 0.07, 0.12), STEEL, 'gun', rot=(0.25, 0, 0))
        elif gun == 'shotgun':
            box((-0.2, -0.2, 1.0), (0.055, 0.34, 0.08), STEEL, 'gun')
            limb((-0.2, -0.36, 1.015), (-0.2, -0.72, 1.015), 0.022, 0.022, STEEL_LIGHT, 'gun', sides=8)
            limb((-0.2, -0.4, 0.98), (-0.2, -0.58, 0.98), 0.03, 0.03, WOOD, 'gun', sides=8)
            box((-0.2, 0.08, 0.975), (0.05, 0.26, 0.1), WOOD, 'gun')
        elif gun == 'chaingun':
            box((-0.2, -0.16, 1.0), (0.1, 0.36, 0.13), STEEL, 'gun')
            for k in range(4):
                a = math.pi / 2 * k + 0.4
                limb((-0.2 + math.cos(a) * 0.03, -0.34, 1.0 + math.sin(a) * 0.03), (-0.2 + math.cos(a) * 0.03, -0.8, 1.0 + math.sin(a) * 0.03), 0.014, 0.014, STEEL_LIGHT, 'gun')
            box((-0.2, -0.1, 0.9), (0.09, 0.14, 0.1), GREEN_DARK, 'gun')
            box((-0.2, 0.1, 1.0), (0.05, 0.16, 0.08), STRAP, 'gun')
        elif gun is None and 'gun' in bones:
            # an empty gun bone still needs a vertex: a speck inside the chest
            box((0, 0, 1.2), (0.01, 0.01, 0.01), skin, 'gun')

    def animate(arm):
        # (about X a positive angle tips an upright bone forward, towards -Y)
        lean = [(X, hunch)] if hunch else []
        up = [(X, -hunch * 0.8)] if hunch else []

        def P(pose):
            out = dict(pose)
            out['spine'] = pose.get('spine', []) + lean
            out['head'] = pose.get('head', []) + up
            return out
        lengths = {}
        new_action(arm, 'Idle')
        for frame, t in ((1, 0.0), (16, 0.5), (31, 1.0), (46, 0.5), (61, 0.0)):
            key(arm, frame, P({'spine': [(X, -2 - 2 * t)], 'head': [(X, -4 + 3 * t), (Z, -8 + 16 * t)],
                               'upperarm_l': [(X, -2 * t)], 'upperarm_r': [(X, -2 * t)]}), {'pelvis': (0, 0, -0.008 * t)})
        lengths['Idle'] = 61
        new_action(arm, 'Walk')
        steps = 8
        for i in range(steps + 1):
            phase = 2 * math.pi * i / steps
            swing, lift = math.sin(phase), math.cos(phase)
            key(arm, 1 + i * 3, P({
                'thigh_l': [(X, -28 * swing)], 'shin_l': [(X, 24 * max(0.0, lift) + 6)],
                'thigh_r': [(X, 28 * swing)], 'shin_r': [(X, 24 * max(0.0, -lift) + 6)],
                'spine': [(X, -6), (Z, 6 * swing)], 'head': [(Z, -4 * swing)],
                'upperarm_l': [(X, 14 * swing)], 'upperarm_r': [(X, -14 * swing) if gun is None else (X, -3 * swing)]}),
                {'pelvis': (0, 0, -0.025 + 0.02 * abs(lift))})
        lengths['Walk'] = 1 + steps * 3
        new_action(arm, 'Attack')
        if attack == 'gun':
            aim = {'spine': [(X, 4), (Z, 14)], 'head': [(X, -4), (Z, -12)], 'upperarm_r': [(X, -38)], 'lowerarm_r': [(X, -30)],
                   'upperarm_l': [(X, -46), (Z, -18)], 'lowerarm_l': [(X, -24)], 'gun': [(X, -9), (Z, -14)]}
            kick = dict(aim)
            kick['spine'] = [(X, 9), (Z, 14)]
            key(arm, 1, P({}))
            key(arm, 6, P(aim), {'pelvis': (0, 0, -0.02)})
            key(arm, 8, P(kick), {'pelvis': (0, 0.02, -0.02)})
            key(arm, 11, P(aim), {'pelvis': (0, 0, -0.02)})
            key(arm, 17, P({}))
            lengths['Attack'] = 17
        elif attack == 'throw':
            key(arm, 1, P({}))
            key(arm, 6, P({'spine': [(X, 12)], 'upperarm_l': [(X, -150)], 'upperarm_r': [(X, -150)], 'lowerarm_l': [(X, 30)], 'lowerarm_r': [(X, 30)]}))
            key(arm, 9, P({'spine': [(X, -18)], 'head': [(X, 8)], 'upperarm_l': [(X, -70)], 'upperarm_r': [(X, -70)]}), {'pelvis': (0, -0.05, -0.03)})
            key(arm, 15, P({}))
            lengths['Attack'] = 15
        else:  # claw: wind up, swipe, and the weight goes with it
            key(arm, 1, P({}))
            key(arm, 5, P({'spine': [(Z, -22)], 'upperarm_r': [(X, -110), (Z, -20)], 'lowerarm_r': [(X, 20)]}))
            key(arm, 8, P({'spine': [(X, -16), (Z, 26)], 'head': [(X, 10)], 'upperarm_r': [(X, -45), (Z, 45)], 'upperarm_l': [(X, 25)]}), {'pelvis': (0, -0.12, -0.04)})
            key(arm, 14, P({}))
            lengths['Attack'] = 14
        new_action(arm, 'Pain')
        key(arm, 1, P({}))
        key(arm, 4, P({'spine': [(X, 20), (Z, -10)], 'head': [(X, 24)], 'upperarm_l': [(X, 30), (Y, -22)], 'upperarm_r': [(X, 18)],
                       'thigh_l': [(X, -10)], 'shin_l': [(X, 14)]}), {'pelvis': (0, 0.05, -0.03)})
        key(arm, 10, P({}))
        lengths['Pain'] = 10
        new_action(arm, 'Death')
        key(arm, 1, P({}))
        key(arm, 6, {'spine': [(X, 16)], 'head': [(X, 26)], 'thigh_l': [(X, -34)], 'shin_l': [(X, 62)], 'thigh_r': [(X, -22)], 'shin_r': [(X, 50)],
                     'upperarm_l': [(X, 30), (Y, -34)], 'upperarm_r': [(X, 24), (Y, 30)], 'gun': [(X, 30), (Z, 24)]}, {'pelvis': (0, 0.05, -0.22)})
        key(arm, 13, {'pelvis': [(X, 62)], 'spine': [(X, 16)], 'head': [(X, 14)], 'thigh_l': [(X, -52)], 'shin_l': [(X, 70)],
                      'thigh_r': [(X, -30)], 'shin_r': [(X, 40)], 'upperarm_l': [(X, 60), (Y, -60)], 'upperarm_r': [(X, 50), (Y, 54)],
                      'gun': [(X, 60), (Z, 50)]}, {'pelvis': (0, 0.3, -0.58)})
        down = {'pelvis': [(X, 90)], 'spine': [(X, 2)], 'head': [(X, -6), (Z, 22)], 'thigh_l': [(X, -8), (Y, -9)], 'shin_l': [(X, 6)],
                'thigh_r': [(X, -18), (Y, 12)], 'shin_r': [(X, 30)], 'upperarm_l': [(X, 20), (Y, -74)], 'upperarm_r': [(X, 12), (Y, 66)],
                'lowerarm_l': [(X, 20)], 'gun': [(X, 84), (Z, 70)]}
        for frame in (19, 22, 26):
            key(arm, frame, down, {'pelvis': (0, 0.45, -0.78)})
        lengths['Death'] = 26
        return lengths
    return bones, mesh, animate


def lerp_color(a, b, t):
    return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))


def floater(radius=0.5, hide=(0.3, 0.12, 0.4), eye=(1.0, 0.75, 0.1), eyes=1, horns=4, arms=False, flames=False, plated=False):
    """A floating body with a jaw: its bones, mesh builder and animator."""
    c = radius + 0.3
    bones = {'root': ((0, 0, 0), (0, 0, 0.2), None),
             'body': ((0, 0, c), (0, 0, c + 0.3), 'root'),
             'jaw': ((0, 0.05, c - radius * 0.3), (0, -radius, c - radius * 0.3), 'body')}
    tooth = (0.9, 0.88, 0.75)

    def mesh():
        ball((0, 0, c), (radius, radius * 0.95, radius * 0.92), hide, 'body', subdivisions=2)
        if plated:
            for k in range(5):
                a = math.pi * (0.15 + 0.175 * k)
                box((0, radius * 0.15 * math.cos(a) + 0.02, c + radius * 0.93 * math.sin(a) * 0.98), (radius * 0.9, radius * 0.3, radius * 0.1),
                    lerp_color(hide, (0, 0, 0), 0.35), 'body', rot=(math.pi / 2 - a, 0, 0))
        for i in range(eyes):
            ex = (i - (eyes - 1) / 2.0) * radius * 0.5
            ball((ex, -radius * 0.86, c + radius * 0.3), (radius * 0.16, radius * 0.1, radius * 0.16), (0.02, 0.02, 0.02), 'body', subdivisions=1)
            glow_box((ex, -radius * 0.93, c + radius * 0.3), (radius * 0.12, radius * 0.06, radius * 0.12), eye, 'body')
        for i in range(horns):
            a = 2 * math.pi * (i + 0.5) / max(horns, 1)
            cone((math.cos(a) * radius * 0.7, math.sin(a) * radius * 0.55, c + radius * 0.6),
                 (math.cos(a) * radius * 1.15, math.sin(a) * radius * 0.9, c + radius * 1.15), radius * 0.1, tooth, 'body', sides=5)
        # the mouth: a dark throat in the body, the upper teeth on it, the jaw below with its own
        box((0, -radius * 0.72, c - radius * 0.18), (radius * 1.0, radius * 0.5, radius * 0.2), (0.12, 0.01, 0.01), 'body')
        for k in range(-3, 4):
            cone((k * radius * 0.13, -radius * 0.9, c - radius * 0.1), (k * radius * 0.13, -radius * 0.93, c - radius * 0.28), radius * 0.05, tooth, 'body', sides=4)
        box((0, -radius * 0.5, c - radius * 0.45), (radius * 1.05, radius * 0.95, radius * 0.3), lerp_color(hide, (0, 0, 0), 0.2), 'jaw', taper=1.15)
        for k in range(-3, 4):
            cone((k * radius * 0.13, -radius * 0.92, c - radius * 0.34), (k * radius * 0.13, -radius * 0.95, c - radius * 0.17), radius * 0.05, tooth, 'jaw', sides=4)
        if arms:
            for sx in (1, -1):
                limb((sx * radius * 0.8, -radius * 0.2, c - radius * 0.2), (sx * radius * 1.05, -radius * 0.7, c - radius * 0.45), radius * 0.1, radius * 0.07, hide, 'body')
                cone((sx * radius * 1.05, -radius * 0.7, c - radius * 0.45), (sx * radius * 1.0, -radius * 0.95, c - radius * 0.5), radius * 0.06, tooth, 'body')
        if flames:
            for i in range(6):
                a = 2 * math.pi * i / 6
                obj = cone((math.cos(a) * radius * 0.5, radius * 0.3 + math.sin(a) * radius * 0.3, c + radius * 0.5),
                           (math.cos(a) * radius * 0.7, radius * 0.9 + math.sin(a) * radius * 0.4, c + radius * 1.2), radius * 0.22, FLAME, 'body')
                for item in obj.data.color_attributes['Col'].data:
                    item.color_srgb = (FLAME[0], FLAME[1], FLAME[2], 0.0)

    def animate(arm):
        lengths = {}
        new_action(arm, 'Idle')
        for frame, t in ((1, 0.0), (16, 1.0), (31, 0.0), (46, -1.0), (61, 0.0)):
            key(arm, frame, {'body': [(Z, 4 * t)], 'jaw': [(X, 4 + 3 * t)]}, {'body': (0, 0, 0.05 * t)})
        lengths['Idle'] = 61
        new_action(arm, 'Walk')
        for frame, t in ((1, 0.0), (7, 1.0), (13, 0.0), (19, -1.0), (25, 0.0)):
            key(arm, frame, {'body': [(X, -9), (Y, 4 * t)], 'jaw': [(X, 6)]}, {'body': (0, 0, 0.06 * t)})
        lengths['Walk'] = 25
        new_action(arm, 'Attack')
        key(arm, 1)
        key(arm, 5, {'body': [(X, 12)], 'jaw': [(X, 38)]}, {'body': (0, 0.08, 0.04)})
        key(arm, 8, {'body': [(X, -10)], 'jaw': [(X, 44)]}, {'body': (0, -0.1, 0)})
        key(arm, 14)
        lengths['Attack'] = 14
        new_action(arm, 'Pain')
        key(arm, 1)
        key(arm, 4, {'body': [(X, 18), (Z, 20)], 'jaw': [(X, 25)]}, {'body': (0, 0.1, 0.05)})
        key(arm, 10)
        lengths['Pain'] = 10
        new_action(arm, 'Death')
        key(arm, 1)
        key(arm, 6, {'body': [(X, 25), (Y, 20)], 'jaw': [(X, 40)]}, {'body': (0, 0.05, 0.08)})
        fallen = {'body': [(X, 20), (Y, 75)], 'jaw': [(X, 50)]}
        key(arm, 14, fallen, {'body': (0, 0, -(c - radius * 0.75))})
        key(arm, 17, fallen, {'body': (0, 0, -(c - radius * 0.85))})
        key(arm, 22, fallen, {'body': (0, 0, -(c - radius * 0.75))})
        lengths['Death'] = 22
        return lengths
    return bones, mesh, animate


def walker(body_w=0.9, height=0.8, shell=STEEL, brain=(0.62, 0.36, 0.38), eye=(0.2, 1.0, 0.3), gun='plasma'):
    """A body carried on four two-bone legs: its bones, mesh builder and animator."""
    legs = {}
    bones = {'root': ((0, 0, 0), (0, 0, 0.2), None),
             'body': ((0, 0, height), (0, 0, height + 0.3), 'root'),
             'gun': ((0, -body_w * 0.4, height - 0.12), (0, -body_w * 0.9, height - 0.12), 'body')}
    for name, sx, sy in (('fl', 1, -1), ('fr', -1, -1), ('bl', 1, 1), ('br', -1, 1)):
        hip = (sx * body_w * 0.42, sy * body_w * 0.3, height - 0.02)
        knee = (sx * body_w * 0.95, sy * body_w * 0.62, height + 0.28)
        foot = (sx * body_w * 1.2, sy * body_w * 0.8, 0.0)
        legs[name] = (hip, knee, foot, sx, sy)
        bones['upper_' + name] = (hip, knee, 'body')
        bones['lower_' + name] = (knee, foot, 'upper_' + name)

    def mesh():
        box((0, 0, height - 0.08), (body_w, body_w * 0.9, 0.2), shell, 'body', taper=0.85)
        ball((0, 0.04, height + 0.12), (body_w * 0.42, body_w * 0.42, body_w * 0.36), brain, 'body', subdivisions=2)
        box((0, 0.04, height + 0.14), (body_w * 0.04, body_w * 0.8, body_w * 0.7), lerp_color(brain, (0, 0, 0), 0.3), 'body')   # the brain's cleft
        box((0, -body_w * 0.4, height + 0.02), (body_w * 0.5, body_w * 0.12, 0.16), lerp_color(shell, (0, 0, 0), 0.4), 'body')     # a face plate
        for sx in (1, -1):
            glow_box((sx * body_w * 0.12, -body_w * 0.47, height + 0.04), (body_w * 0.1, 0.03, 0.05), eye, 'body')
        if gun == 'chaingun':
            for k in range(4):
                a = math.pi / 2 * k + 0.4
                limb((math.cos(a) * 0.04, -body_w * 0.4, height - 0.12 + math.sin(a) * 0.04), (math.cos(a) * 0.04, -body_w * 1.0, height - 0.12 + math.sin(a) * 0.04),
                     0.02, 0.02, STEEL_LIGHT, 'gun')
            box((0, -body_w * 0.42, height - 0.12), (0.16, 0.2, 0.16), shell, 'gun')
        else:
            limb((0, -body_w * 0.4, height - 0.12), (0, -body_w * 0.85, height - 0.12), 0.07, 0.05, STEEL_LIGHT, 'gun', sides=8)
            glow_box((0, -body_w * 0.87, height - 0.12), (0.06, 0.03, 0.06), eye, 'gun')
        for name, (hip, knee, foot, sx, sy) in legs.items():
            limb(hip, knee, 0.07, 0.055, shell, 'upper_' + name, sides=6)
            ball(knee, (0.075, 0.075, 0.075), lerp_color(shell, (0, 0, 0), 0.3), 'upper_' + name, subdivisions=1)
            limb(knee, foot, 0.05, 0.02, shell, 'lower_' + name, sides=6)

    def animate(arm):
        names = list(legs.keys())
        lengths = {}

        def stance(lift=None, splay=0.0, drop=0.0, tilt=None):
            pose, moves = {}, {'body': (0, 0, -drop)}
            for name in names:
                sx = legs[name][3]
                turns = [(Y, -sx * splay)] if splay else []
                if lift and name in lift:
                    turns.append((Y, -sx * 22))
                    turns.append((X, lift[name]))
                pose['upper_' + name] = turns
            if tilt:
                pose['body'] = tilt
            return pose, moves
        new_action(arm, 'Idle')
        for frame, t in ((1, 0.0), (16, 1.0), (31, 0.0), (46, -1.0), (61, 0.0)):
            pose, moves = stance(drop=0.02 * t, tilt=[(Z, 3 * t)])
            key(arm, frame, pose, moves)
        lengths['Idle'] = 61
        new_action(arm, 'Walk')
        for i, (pair, swing) in enumerate(((('fl', 'br'), -14), (None, 0), (('fr', 'bl'), -14), (None, 0), (('fl', 'br'), -14))):
            pose, moves = stance(lift={n: swing for n in pair} if pair else None, drop=0.0 if pair else 0.03, tilt=[(Y, 3 if i % 4 == 0 else -3 if i % 4 == 2 else 0)])
            key(arm, 1 + i * 5, pose, moves)
        lengths['Walk'] = 21
        new_action(arm, 'Attack')
        pose, moves = stance()
        key(arm, 1, pose, moves)
        pose, moves = stance(drop=0.05, tilt=[(X, 7)])
        pose['gun'] = [(X, -6)]
        moves['body'] = (0, 0.07, -0.05)
        key(arm, 4, pose, moves)
        key(arm, 7, pose, {'body': (0, 0.03, -0.05)})
        pose, moves = stance()
        key(arm, 13, pose, moves)
        lengths['Attack'] = 13
        new_action(arm, 'Pain')
        pose, moves = stance()
        key(arm, 1, pose, moves)
        pose, moves = stance(drop=0.1, tilt=[(X, 14), (Z, 10)])
        key(arm, 4, pose, moves)
        pose, moves = stance()
        key(arm, 10, pose, moves)
        lengths['Pain'] = 10
        new_action(arm, 'Death')
        pose, moves = stance()
        key(arm, 1, pose, moves)
        pose, moves = stance(splay=20, drop=height * 0.4, tilt=[(Y, 14)])
        key(arm, 7, pose, moves)
        pose, moves = stance(splay=48, drop=height - 0.2, tilt=[(Y, 8), (X, -6)])
        for frame in (14, 18, 24):
            key(arm, frame, pose, moves)
        lengths['Death'] = 24
        return lengths
    return bones, mesh, animate


FRONT = ((-3.2, -5.0, 1.6), (0, 0.2, 0.85), None)      # a monster, from its front left
EYE = ((0, 0, 0), (0, -1, -0.12), 90)                  # a view model, as the player sees it
MONSTER_SHOTS = (('Idle', 1), ('Walk', 7), ('Attack', 8), ('Death', 26))
BONE_SHOTS = (('Idle', 1), ('Attack', 8), ('Death', 22))

HIDE = (0.5, 0.32, 0.22)
BONE_WHITE = (0.78, 0.74, 0.62)
BESTIARY = {
    # soldiers
    'ShotgunGuy': humanoid(w=1.08, bulk=1.1, cloth=(0.16, 0.16, 0.18), cloth2=(0.1, 0.1, 0.12), vest=(0.36, 0.08, 0.06), gun='shotgun'),
    'Chaingunner': humanoid(w=1.2, bulk=1.25, belly=1.25, cloth=(0.24, 0.07, 0.06), cloth2=(0.14, 0.05, 0.05), vest=(0.12, 0.12, 0.14), gun='chaingun'),
    'WolfensteinSS': humanoid(cloth=(0.2, 0.26, 0.36), cloth2=(0.13, 0.17, 0.25), vest=(0.1, 0.1, 0.12), hair=(0.6, 0.5, 0.25), gun='rifle'),
    # clawed things that throw
    'Imp': humanoid(w=0.95, bulk=0.9, hunch=10, skin=(0.42, 0.25, 0.14), cloth=(0.42, 0.25, 0.14), cloth2=(0.34, 0.2, 0.11), boots=(0.3, 0.17, 0.1),
                    eyes=(1.0, 0.25, 0.05), eye_glow=True, spikes=True, claws=True, jaw=True, attack='throw'),
    'BaronOfHell': humanoid(w=1.3, bulk=1.4, head=1.1, skin=(0.62, 0.3, 0.3), cloth=(0.62, 0.3, 0.3), cloth2=(0.3, 0.2, 0.12), boots=(0.2, 0.13, 0.08),
                            eyes=(0.2, 1.0, 0.2), eye_glow=True, horns=0.22, claws=True, jaw=True, attack='throw'),
    'HellKnight': humanoid(w=1.3, bulk=1.4, head=1.1, skin=(0.5, 0.4, 0.3), cloth=(0.5, 0.4, 0.3), cloth2=(0.25, 0.2, 0.14), boots=(0.18, 0.14, 0.1),
                           eyes=(0.2, 1.0, 0.2), eye_glow=True, horns=0.2, claws=True, jaw=True, attack='throw'),
    'ArchVile': humanoid(w=0.9, bulk=0.75, head=0.95, skin=(0.72, 0.62, 0.42), cloth=(0.72, 0.62, 0.42), cloth2=(0.6, 0.5, 0.33), boots=(0.5, 0.42, 0.28),
                         eyes=(1.0, 0.85, 0.2), eye_glow=True, claws=True, attack='throw'),
    'Revenant': humanoid(w=0.95, bulk=0.6, head=0.95, skin=BONE_WHITE, cloth=BONE_WHITE, cloth2=(0.6, 0.56, 0.45), boots=(0.3, 0.3, 0.32),
                         eyes=(1.0, 0.2, 0.05), eye_glow=True, jaw=True, launchers=True, attack='claw'),
    # brutes
    'Demon': humanoid(w=1.35, bulk=1.5, head=1.6, hunch=32, belly=1.3, skin=(0.62, 0.36, 0.36), cloth=(0.62, 0.36, 0.36), cloth2=(0.5, 0.28, 0.28),
                      boots=(0.4, 0.22, 0.22), eyes=(1.0, 0.8, 0.1), eye_glow=True, horns=0.1, claws=True, jaw=True, attack='claw'),
    'Mancubus': humanoid(w=1.7, bulk=1.7, head=1.0, belly=2.0, skin=(0.55, 0.42, 0.3), cloth=(0.55, 0.42, 0.3), cloth2=(0.4, 0.3, 0.2), boots=(0.25, 0.2, 0.15),
                         eyes=(1.0, 0.3, 0.05), eye_glow=True, jaw=True, cannon='both'),
    'Cyberdemon': humanoid(w=1.4, bulk=1.6, head=1.15, skin=(0.5, 0.3, 0.22), cloth=(0.5, 0.3, 0.22), cloth2=(0.22, 0.23, 0.26), boots=(0.12, 0.12, 0.14),
                           vest=None, eyes=(1.0, 0.15, 0.05), eye_glow=True, horns=0.3, jaw=True, cannon='r'),
    # floaters
    'Cacodemon': floater(radius=0.52, hide=(0.3, 0.14, 0.42), eye=(0.3, 1.0, 0.4), eyes=3, horns=6),
    'PainElemental': floater(radius=0.5, hide=(0.4, 0.24, 0.14), eye=(1.0, 0.2, 0.1), eyes=1, horns=2, arms=True, plated=True),
    'LostSoul': floater(radius=0.3, hide=BONE_WHITE, eye=(1.0, 0.45, 0.05), eyes=2, horns=2, flames=True),
    # brains on legs
    'Arachnotron': walker(body_w=0.9, height=0.75, shell=(0.3, 0.32, 0.36), eye=(0.2, 1.0, 0.3), gun='plasma'),
    'SpiderMastermind': walker(body_w=1.4, height=1.0, shell=(0.2, 0.21, 0.24), brain=(0.66, 0.4, 0.42), eye=(1.0, 0.2, 0.1), gun='chaingun'),
}

# ==================================================================================== the props ====
# The things that aren't monsters (Doom98ThingModel.h): pickups, the barrel, lamps. One bone and one
# still action each, so they go through the same export and import as everything else; the game
# turns and bobs the pickups itself, by Doom's tics. Each is built about a metre tall, standing on
# the origin: the game scales a prop to the height its table gives, so only the proportions matter.
PROP_BONES = {'root': ((0, 0, 0), (0, 0, 0.2), None)}
PROP_CAM = ((-2.4, -3.6, 1.7), (0, 0, 0.5), None)
R = 'root'
RED = (0.5, 0.03, 0.03)
BLUE = (0.05, 0.15, 0.6)
YELLOW = (0.7, 0.5, 0.03)
WHITE = (0.8, 0.8, 0.78)
OLIVE = (0.22, 0.26, 0.12)
BRASS = (0.6, 0.42, 0.12)
TAN = (0.5, 0.38, 0.22)
GLOW_GREEN = (0.3, 1.0, 0.25)
GLOW_BLUE = (0.25, 0.6, 1.0)
GLOW_RED = (1.0, 0.15, 0.08)
GLOW_YELLOW = (1.0, 0.8, 0.15)
GLOW_WHITE = (1.0, 0.97, 0.85)


def cyl(p0, p1, r0, r1, color, sides=12, glow=False, smooth=True):
    """A round or tapered column from p0 to p1; glow: it shines whatever the room's light."""
    p0, p1 = Vector(p0), Vector(p1)
    axis = p1 - p0
    bpy.ops.mesh.primitive_cone_add(vertices=sides, radius1=r0, radius2=r1, depth=axis.length, location=(p0 + p1) / 2)
    obj = bpy.context.active_object
    obj.rotation_mode = 'QUATERNION'
    obj.rotation_quaternion = Vector((0, 0, 1)).rotation_difference(axis.normalized())
    return finish(obj, color, R, smooth=smooth, glow=glow)


def glow_ball(center, scale, color):
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=2, radius=1.0, location=center)
    obj = bpy.context.active_object
    obj.scale = scale
    return finish(obj, color, R, smooth=True, glow=True)


def cross(center, size, color, facing='top'):
    """A medical cross lying on a top face or standing on a front one."""
    cx, cy, cz = center
    if facing == 'top':
        box(center, (size, size * 0.3, 0.02), color, R)
        box(center, (size * 0.3, size, 0.02), color, R)
    else:
        box(center, (size, 0.02, size * 0.3), color, R)
        box(center, (size * 0.3, 0.02, size), color, R)


def prop_barrel():
    cyl((0, 0, 0), (0, 0, 1.0), 0.36, 0.36, (0.13, 0.14, 0.15), sides=14)
    for z in (0.06, 0.5, 0.94):
        cyl((0, 0, z - 0.04), (0, 0, z + 0.04), 0.385, 0.385, STEEL_LIGHT, sides=14)
    cyl((0, 0, 0.995), (0, 0, 1.02), 0.3, 0.3, GLOW_GREEN, sides=14, glow=True)        # what is in it
    box((0, -0.37, 0.72), (0.3, 0.03, 0.22), YELLOW, R)                                    # a hazard plate
    box((0, -0.385, 0.72), (0.2, 0.02, 0.05), BORE, R)
    box((0, -0.385, 0.72), (0.05, 0.02, 0.16), BORE, R)


def prop_stimpack():
    box((0, 0, 0.3), (0.7, 0.5, 0.6), WHITE, R)
    box((0, 0, 0.62), (0.74, 0.54, 0.06), (0.6, 0.6, 0.6), R)
    cross((0, 0, 0.66), 0.36, RED)
    cross((0, -0.26, 0.3), 0.3, RED, facing='front')


def prop_medikit():
    box((0, 0, 0.32), (1.1, 0.7, 0.64), WHITE, R)
    box((0, 0, 0.66), (1.14, 0.74, 0.06), (0.6, 0.6, 0.6), R)
    cross((0, 0, 0.7), 0.5, RED)
    cross((0, -0.36, 0.32), 0.4, RED, facing='front')
    for sx in (-1, 1):
        box((sx * 0.2, 0, 0.78), (0.05, 0.08, 0.16), STEEL, R)                             # the handle
    box((0, 0, 0.86), (0.45, 0.08, 0.05), STEEL, R)
    for sx in (-1, 1):
        box((sx * 0.4, -0.36, 0.5), (0.1, 0.03, 0.12), STEEL_LIGHT, R)                     # clasps


def prop_health_bonus():
    cyl((0, 0, 0), (0, 0, 0.08), 0.22, 0.22, STEEL, sides=10)
    cyl((0, 0, 0.08), (0, 0, 0.7), 0.17, 0.17, GLOW_BLUE, sides=10, glow=True)
    cyl((0, 0, 0.7), (0, 0, 0.82), 0.19, 0.1, STEEL_LIGHT, sides=10)
    cyl((0, 0, 0.82), (0, 0, 1.0), 0.07, 0.07, STEEL, sides=8)
    for a in (0, 120, 240):                                                                # a cage round the vial
        x, y = 0.19 * math.cos(math.radians(a)), 0.19 * math.sin(math.radians(a))
        box((x, y, 0.4), (0.03, 0.03, 0.66), STEEL_LIGHT, R)


def prop_armor_bonus():
    ball((0, 0, 0.5), (0.48, 0.52, 0.5), GREEN, R)
    box((0, 0, 0.16), (1.0, 1.1, 0.34), GREEN_DARK, R, taper=0.9)
    glow_box((0, -0.45, 0.45), (0.6, 0.14, 0.14), GLOW_GREEN, R)   # the visor
    box((0, 0.05, 0.98), (0.1, 0.7, 0.08), GREEN_DARK, R)                                   # a ridge over the crown


def prop_armor(color, dark, glow):
    def build():
        box((0, 0, 0.5), (0.9, 0.42, 0.9), color, R, taper=1.15)                           # the chest
        box((0, -0.2, 0.62), (0.7, 0.1, 0.4), dark, R)                                     # a plate on it
        glow_box((0, -0.26, 0.62), (0.34, 0.03, 0.08), glow, R)
        for sx in (-1, 1):
            box((sx * 0.6, 0, 0.88), (0.36, 0.5, 0.2), dark, R, rot=(0, math.radians(-sx * 18), 0))   # shoulders
            box((sx * 0.3, -0.22, 0.2), (0.24, 0.06, 0.3), dark, R)                        # the belly's plates
        box((0, 0, 0.03), (0.8, 0.4, 0.06), STEEL, R)                                      # a stand's foot
        cyl((0, 0, 0.98), (0, 0, 1.06), 0.2, 0.17, STEEL, sides=10)                         # the collar
    return build


def prop_clip():
    box((0, 0, 0.45), (0.3, 0.5, 0.9), STEEL, R, rot=(math.radians(8), 0, 0))
    box((0, -0.05, 0.93), (0.24, 0.4, 0.08), BRASS, R)
    for z in (0.25, 0.5):
        box((0, 0, z), (0.32, 0.52, 0.04), STEEL_LIGHT, R, rot=(math.radians(8), 0, 0))


def prop_bullet_box():
    box((0, 0, 0.35), (1.0, 0.6, 0.7), OLIVE, R)
    box((0, 0, 0.74), (1.04, 0.64, 0.1), GREEN_DARK, R)
    box((0, -0.31, 0.38), (0.6, 0.02, 0.2), YELLOW, R)
    box((0, 0, 0.84), (0.4, 0.06, 0.06), STEEL, R)
    for sx in (-1, 1):
        box((sx * 0.5, 0, 0.5), (0.04, 0.2, 0.2), STEEL, R)


def prop_shells():
    for i, x in enumerate((-0.33, -0.11, 0.11, 0.33)):
        cyl((x, 0, 0), (x, 0, 0.22), 0.1, 0.1, BRASS, sides=8)
        cyl((x, 0, 0.22), (x, 0, 0.85), 0.095, 0.095, RED, sides=8)


def prop_shell_box():
    box((0, 0, 0.3), (1.0, 0.6, 0.6), TAN, R)
    box((0, -0.31, 0.3), (0.8, 0.02, 0.3), RED, R)
    box((0, 0, 0.62), (1.02, 0.62, 0.05), (0.4, 0.3, 0.17), R)
    for x in (-0.3, 0, 0.3):
        cyl((x, 0, 0.6), (x, 0, 0.74), 0.09, 0.09, BRASS, sides=8)


def rocket_at(x, y, z0, length, r):
    cyl((x, y, z0), (x, y, z0 + length * 0.72), r, r, (0.5, 0.5, 0.48), sides=8)
    cyl((x, y, z0 + length * 0.72), (x, y, z0 + length), r, 0.01, RED, sides=8)
    cyl((x, y, z0), (x, y, z0 + length * 0.1), r * 1.05, r * 1.05, STEEL, sides=8)
    for a in (0, 90):
        box((x, y, z0 + length * 0.1), (r * 3.2 if a == 0 else 0.02, 0.02 if a == 0 else r * 3.2, length * 0.2), STEEL, R)


def prop_rocket():
    rocket_at(0, 0, 0, 1.0, 0.12)


def prop_rocket_box():
    box((0, 0, 0.25), (1.0, 0.6, 0.5), (0.25, 0.2, 0.12), R)
    for sx in (-1, 1):
        box((sx * 0.5, 0, 0.25), (0.05, 0.64, 0.54), STEEL, R)
    for x in (-0.28, 0, 0.28):
        rocket_at(x, 0, 0.3, 0.6, 0.09)


def prop_cell(big):
    def build():
        w = 0.9 if big else 0.5
        box((0, 0, 0.4), (w, 0.5, 0.8), STEEL, R)
        box((0, 0, 0.84), (w * 0.9, 0.44, 0.08), STEEL_LIGHT, R)
        for x in ((-0.22, 0.22) if big else (0,)):
            glow_box((x, -0.26, 0.42), (0.22, 0.03, 0.56), GLOW_GREEN, R)
            cyl((x, 0, 0.88), (x, 0, 1.0), 0.08, 0.08, BRASS, sides=8)
    return build


def prop_backpack():
    box((0, 0, 0.45), (0.8, 0.45, 0.9), OLIVE, R, taper=0.85)
    box((0, -0.05, 0.9), (0.72, 0.5, 0.2), GREEN_DARK, R, taper=0.8)                        # the flap
    box((0, -0.26, 0.3), (0.5, 0.12, 0.36), GREEN_DARK, R)                                  # a pocket
    for sx in (-1, 1):
        box((sx * 0.46, 0, 0.35), (0.14, 0.3, 0.44), GREEN_DARK, R)
        box((sx * 0.2, -0.24, 0.72), (0.06, 0.03, 0.44), STRAP, R)
        box((sx * 0.2, 0.24, 0.5), (0.08, 0.04, 0.8), STRAP, R)
    box((0, -0.3, 0.76), (0.12, 0.03, 0.08), BRASS, R)


def prop_card(color, glow):
    def build():
        box((0, 0, 0.5), (0.62, 0.06, 1.0), color, R)
        glow_box((0, -0.04, 0.78), (0.44, 0.02, 0.14), glow, R)
        glow_box((0, 0.04, 0.78), (0.44, 0.02, 0.14), glow, R)
        box((0, -0.04, 0.4), (0.3, 0.02, 0.24), BRASS, R)                                   # the chip
        box((0, -0.04, 0.12), (0.5, 0.02, 0.05), BORE, R)                                   # the stripe
    return build


def prop_skull(glow):
    def build():
        ball((0, 0, 0.6), (0.4, 0.44, 0.4), BONE_WHITE, R)
        box((0, -0.12, 0.22), (0.42, 0.4, 0.3), BONE_WHITE, R, taper=0.8)                   # the jaw
        for sx in (-1, 1):
            glow_ball((sx * 0.15, -0.36, 0.6), (0.09, 0.06, 0.1), glow)
        box((0, -0.4, 0.44), (0.07, 0.04, 0.1), BORE, R)
        for x in (-0.12, -0.04, 0.04, 0.12):
            box((x, -0.31, 0.24), (0.06, 0.03, 0.1), WHITE, R)
        box((0, 0, 0.03), (0.3, 0.3, 0.06), STEEL, R)
    return build


def prop_gun(barrels=1, length=1.6, barrel_r=0.05, body=STEEL, grip=WOOD, stock=True, glow=None, drum=False, fat=1.0):
    """A weapon lying on its side as a pickup: along X, raised a little on a rest."""
    def build():
        z = 0.55
        box((-0.1, 0, z), (length * 0.4, 0.14 * fat, 0.26 * fat), body, R)                 # the receiver
        for i in range(barrels):
            y = (i - (barrels - 1) / 2) * barrel_r * 2.2
            cyl((0.1, y, z + 0.04), (length * 0.55, y, z + 0.04), barrel_r, barrel_r, STEEL_LIGHT if barrels > 2 else STEEL, sides=8)
            cyl((length * 0.55 - 0.02, y, z + 0.04), (length * 0.55 + 0.005, y, z + 0.04), barrel_r * 0.6, barrel_r * 0.6, BORE, sides=6)
        if stock:
            box((-length * 0.38, 0, z - 0.08), (length * 0.28, 0.1, 0.2), grip, R, rot=(0, math.radians(-10), 0))
        box((-0.12, 0, z - 0.25), (0.12, 0.09, 0.3), grip, R, rot=(0, math.radians(15), 0))  # the grip
        box((0.2, 0, z - 0.12), (0.34, 0.11, 0.1), grip, R)                                # the fore-end
        if drum:
            cyl((0.05, 0, z - 0.3), (0.05, 0, z - 0.1), 0.2, 0.2, STEEL, sides=10)
        if glow:
            glow_box((0.0, -0.075 * fat, z + 0.02), (length * 0.3, 0.02, 0.08 * fat), glow, R)
            glow_box((0.0, 0.075 * fat, z + 0.02), (length * 0.3, 0.02, 0.08 * fat), glow, R)
        for x in (-0.3, 0.3):                                                               # the rest it lies on
            box((x, 0, 0.18), (0.06, 0.3, 0.36), STEEL, R)
        box((0, 0, 0.02), (0.8, 0.34, 0.04), STEEL, R)
    return build


def prop_chainsaw():
    z = 0.55
    box((-0.3, 0, z), (0.6, 0.3, 0.4), (0.45, 0.2, 0.05), R)                               # the engine
    box((0.4, 0, z), (0.9, 0.05, 0.2), STEEL_LIGHT, R)                                     # the bar
    box((0.4, 0, z + 0.11), (0.9, 0.07, 0.03), BORE, R)
    box((0.4, 0, z - 0.11), (0.9, 0.07, 0.03), BORE, R)
    box((-0.3, 0, z + 0.3), (0.4, 0.06, 0.06), STEEL, R)
    for x in (-0.48, -0.12):
        box((x, 0, z + 0.25), (0.05, 0.06, 0.12), STEEL, R)
    for x in (-0.3, 0.3):
        box((x, 0, 0.18), (0.06, 0.3, 0.36), STEEL, R)
    box((0, 0, 0.02), (0.8, 0.34, 0.04), STEEL, R)


def prop_sphere(glow, ring):
    def build():
        glow_ball((0, 0, 0.5), (0.4, 0.4, 0.4), glow)
        for rot in ((0, 0, 0), (math.radians(90), 0, 0), (0, math.radians(90), 0)):          # a cage of three hoops
            bpy.ops.mesh.primitive_torus_add(major_radius=0.46, minor_radius=0.035, major_segments=20, minor_segments=5, location=(0, 0, 0.5), rotation=rot)
            finish(bpy.context.active_object, ring, R, smooth=True)
    return build


def prop_berserk():
    box((0, 0, 0.32), (1.0, 0.7, 0.64), (0.06, 0.06, 0.07), R)
    box((0, 0, 0.66), (1.04, 0.74, 0.06), STEEL, R)
    cross((0, 0, 0.7), 0.5, GLOW_RED)
    glow_box((0, -0.36, 0.32), (0.4, 0.02, 0.12), GLOW_RED, R)
    glow_box((0, -0.36, 0.32), (0.12, 0.02, 0.4), GLOW_RED, R)


def prop_lamp(height, head):
    """A lamp on a pole, a metre tall whatever it stands for: the pole's share is what differs."""
    def build():
        cyl((0, 0, 0), (0, 0, 0.06), 0.2, 0.16, STEEL, sides=10)
        cyl((0, 0, 0.06), (0, 0, height), 0.045, 0.045, STEEL_LIGHT, sides=8)
        if head == 'ball':
            glow_ball((0, 0, height + (1.0 - height) / 2), (0.16, 0.16, (1.0 - height) / 2), GLOW_WHITE)
        else:
            cyl((0, 0, height), (0, 0, 1.0), 0.11, 0.11, GLOW_WHITE if head == 'white' else GLOW_BLUE, sides=10, glow=True)
            for z in (height, 0.98):
                cyl((0, 0, z - 0.02), (0, 0, z + 0.02), 0.14, 0.14, STEEL, sides=10)
    return build


def prop_tech_column():
    cyl((0, 0, 0), (0, 0, 1.0), 0.1, 0.1, STEEL, sides=10)
    for z in (0.0, 0.94):
        cyl((0, 0, z), (0, 0, z + 0.06), 0.14, 0.14, STEEL_LIGHT, sides=10)
    for z in (0.25, 0.5, 0.75):
        cyl((0, 0, z - 0.03), (0, 0, z + 0.03), 0.115, 0.115, GLOW_BLUE, sides=10, glow=True)


def prop_animate(arm):
    new_action(arm, 'Idle')
    key(arm, 1)
    key(arm, 2)
    return {'Idle': 2}


PROPS = {
    'Barrel': prop_barrel,
    'Stimpack': prop_stimpack, 'Medikit': prop_medikit, 'HealthBonus': prop_health_bonus, 'ArmorBonus': prop_armor_bonus,
    'GreenArmor': prop_armor(GREEN, GREEN_DARK, GLOW_GREEN), 'BlueArmor': prop_armor((0.1, 0.2, 0.5), (0.06, 0.12, 0.32), GLOW_BLUE),
    'Clip': prop_clip, 'BoxOfBullets': prop_bullet_box, 'Shells': prop_shells, 'BoxOfShells': prop_shell_box,
    'Rocket': prop_rocket, 'BoxOfRockets': prop_rocket_box, 'Cell': prop_cell(False), 'CellPack': prop_cell(True), 'Backpack': prop_backpack,
    'BlueCard': prop_card(BLUE, GLOW_BLUE), 'YellowCard': prop_card(YELLOW, GLOW_YELLOW), 'RedCard': prop_card(RED, GLOW_RED),
    'BlueSkull': prop_skull(GLOW_BLUE), 'YellowSkull': prop_skull(GLOW_YELLOW), 'RedSkull': prop_skull(GLOW_RED),
    'Shotgun': prop_gun(barrels=1, length=1.7, barrel_r=0.055), 'SuperShotgun': prop_gun(barrels=2, length=1.5, barrel_r=0.06),
    'Chaingun': prop_gun(barrels=4, length=1.6, barrel_r=0.035, stock=False, grip=STEEL, drum=True, fat=1.3),
    'RocketLauncher': prop_gun(barrels=1, length=1.7, barrel_r=0.13, stock=False, body=OLIVE, grip=STEEL, fat=1.5),
    'PlasmaGun': prop_gun(barrels=1, length=1.4, barrel_r=0.09, stock=False, body=(0.3, 0.32, 0.36), grip=STEEL, glow=GLOW_BLUE, fat=1.6),
    'BFG9000': prop_gun(barrels=1, length=1.6, barrel_r=0.17, stock=False, body=(0.34, 0.36, 0.38), grip=STEEL, glow=GLOW_GREEN, fat=2.0),
    'Chainsaw': prop_chainsaw,
    'Soulsphere': prop_sphere(GLOW_BLUE, STEEL_LIGHT), 'Megasphere': prop_sphere((1.0, 0.75, 0.45), BRASS), 'Berserk': prop_berserk,
    'FloorLamp': prop_lamp(0.72, 'ball'), 'TallTechLamp': prop_lamp(0.78, 'white'), 'ShortTechLamp': prop_lamp(0.6, 'blue'),
    'TechColumn': prop_tech_column,
}

# --- the rest of what stands and lies about: fire, pillars, trees, what was done to people, the last
# power-ups. Several things share a model (three pools of blood, the bodies): the game's table says which.
GLOW_FIRE = (1.0, 0.55, 0.12)
STONE_GREEN = (0.16, 0.26, 0.16)
STONE_RED = (0.32, 0.1, 0.08)
BARK = (0.12, 0.08, 0.05)
FLESH = (0.42, 0.12, 0.1)


def flame_at(center, size, glow):
    """A flame: a fat cone with a hotter one inside it, both glowing."""
    cx, cy, cz = center
    cyl((cx, cy, cz), (cx, cy, cz + size), size * 0.42, 0.01, glow, sides=7, glow=True, smooth=False)
    cyl((cx, cy, cz), (cx, cy, cz + size * 0.6), size * 0.24, 0.01, tuple(min(c * 1.3 + 0.25, 1.0) for c in glow), sides=6, glow=True, smooth=False)


def prop_torch(stem, glow):
    def build():
        cyl((0, 0, 0), (0, 0, 0.05), 0.16, 0.13, STEEL, sides=10)
        cyl((0, 0, 0.05), (0, 0, stem), 0.05, 0.04, STEEL_LIGHT, sides=8)
        cyl((0, 0, stem), (0, 0, stem + 0.1), 0.06, 0.15, STEEL, sides=10)          # the bowl
        flame_at((0, 0, stem + 0.08), 1.0 - stem - 0.08, glow)
    return build


def prop_candle():
    cyl((0, 0, 0), (0, 0, 0.7), 0.16, 0.14, WHITE, sides=8)
    flame_at((0, 0, 0.7), 0.3, GLOW_FIRE)


def prop_candelabra():
    cyl((0, 0, 0), (0, 0, 0.04), 0.2, 0.16, BRASS, sides=10)
    cyl((0, 0, 0.04), (0, 0, 0.62), 0.03, 0.03, BRASS, sides=8)
    box((0, 0, 0.62), (0.5, 0.03, 0.03), BRASS, R)
    for x in (-0.24, 0, 0.24):
        cyl((x, 0, 0.62), (x, 0, 0.82), 0.03, 0.03, WHITE, sides=6)
        flame_at((x, 0, 0.82), 0.18, GLOW_FIRE)


def prop_burning_barrel():
    cyl((0, 0, 0), (0, 0, 0.62), 0.3, 0.3, (0.2, 0.09, 0.05), sides=12)
    for z in (0.08, 0.54):
        cyl((0, 0, z - 0.03), (0, 0, z + 0.03), 0.32, 0.32, STEEL, sides=12)
    for x, y, s in ((0, 0, 0.42), (0.12, 0.05, 0.3), (-0.1, -0.08, 0.34), (0.02, 0.13, 0.26)):
        flame_at((x, y, 0.58), s, GLOW_FIRE)


def prop_evil_eye():
    cyl((0, 0, 0), (0, 0, 0.62), 0.16, 0.1, STONE_GREEN, sides=8)
    glow_ball((0, 0, 0.8), (0.2, 0.2, 0.2), GLOW_GREEN)
    glow_ball((0, -0.17, 0.8), (0.08, 0.05, 0.1), (0.9, 0.1, 0.05))
    flame_at((0, 0, 0.92), 0.08, GLOW_GREEN)


def skull_at(center, size, eyes):
    cx, cy, cz = center
    ball(center, (size, size * 1.1, size), BONE_WHITE, R)
    box((cx, cy - size * 0.3, cz - size * 0.85), (size * 1.0, size * 0.9, size * 0.6), BONE_WHITE, R, taper=0.8)
    for sx in (-1, 1):
        if eyes:
            glow_ball((cx + sx * size * 0.38, cy - size * 0.9, cz), (size * 0.2, size * 0.14, size * 0.24), eyes)
        else:
            box((cx + sx * size * 0.38, cy - size * 0.95, cz), (size * 0.34, size * 0.2, size * 0.4), BORE, R)


def prop_floating_skull():
    cyl((0, 0, 0), (0, 0, 0.3), 0.2, 0.14, STEEL, sides=8)
    skull_at((0, 0, 0.62), 0.2, GLOW_FIRE)
    for x, y in ((0.14, 0.1), (-0.14, 0.1), (0, -0.05)):
        flame_at((x, y, 0.28), 0.16, GLOW_FIRE)


def prop_pillar(color, top=None):
    def build():
        box((0, 0, 0.04), (0.5, 0.5, 0.08), lerp_color(color, BORE, 0.3), R)
        cyl((0, 0, 0.08), (0, 0, 0.9), 0.19, 0.17, color, sides=10)
        for z in (0.3, 0.6):
            cyl((0, 0, z - 0.02), (0, 0, z + 0.02), 0.2, 0.2, lerp_color(color, BORE, 0.4), sides=10)
        box((0, 0, 0.95), (0.46, 0.46, 0.1), lerp_color(color, WHITE, 0.15), R)
        if top == 'heart':
            glow_ball((0, 0, 1.12), (0.14, 0.12, 0.15), (0.9, 0.08, 0.06))
        elif top == 'skull':
            skull_at((0, 0, 1.16), 0.15, None)
    return build


def prop_tree(big):
    def build():
        cyl((0, 0, 0), (0.03, 0, 0.55), 0.13 if big else 0.08, 0.08 if big else 0.05, BARK, sides=7, smooth=False)
        for a, tilt, z0, length in ((20, 40, 0.5, 0.5), (140, 50, 0.45, 0.42), (250, 35, 0.52, 0.48), (80, 65, 0.32, 0.3), (310, 60, 0.36, 0.28)) if big \
                else ((30, 40, 0.5, 0.5), (200, 50, 0.42, 0.4), (290, 62, 0.3, 0.3)):
            dx, dy = math.cos(math.radians(a)), math.sin(math.radians(a))
            reach = math.sin(math.radians(tilt)) * length
            end = (dx * reach, dy * reach, z0 + math.cos(math.radians(tilt)) * length)
            cyl((0.02, 0, z0), end, 0.05, 0.012, BARK, sides=5, smooth=False)
            cyl(end, (end[0] + dx * 0.1, end[1] + dy * 0.1 + 0.05, end[2] + 0.12), 0.012, 0.004, BARK, sides=4, smooth=False)
    return build


def prop_stalagmite():
    cyl((0, 0, 0), (0.02, 0, 1.0), 0.26, 0.02, (0.2, 0.17, 0.14), sides=7, smooth=False)
    cyl((0.16, 0.1, 0), (0.18, 0.1, 0.45), 0.14, 0.02, (0.17, 0.14, 0.12), sides=6, smooth=False)


def prop_pole(what):
    def build():
        cyl((0, 0, 0), (0, 0, 0.95), 0.03, 0.02, WOOD, sides=6)
        box((0, 0, 0.02), (0.2, 0.2, 0.04), STEEL, R)
        if what == 'body':
            box((0, -0.02, 0.56), (0.3, 0.16, 0.36), FATIGUES, R, taper=1.2)                # the torso, run through
            box((0, -0.02, 0.36), (0.26, 0.15, 0.1), FATIGUES_DARK, R)
            ball((0, -0.03, 0.84), (0.09, 0.1, 0.1), SKIN, R)
            for sx in (-1, 1):
                cyl((sx * 0.17, 0, 0.7), (sx * 0.24, 0.02, 0.38), 0.04, 0.03, SKIN, sides=6)   # arms hanging
                cyl((sx * 0.08, 0, 0.32), (sx * 0.11, 0.03, 0.06), 0.05, 0.035, FATIGUES_DARK, sides=6)
            box((0, -0.1, 0.5), (0.1, 0.02, 0.2), BLOOD, R)
        elif what == 'skull':
            skull_at((0, 0, 0.9), 0.11, None)
        else:   # skulls down the pole
            for z in (0.86, 0.66, 0.46):
                skull_at((0, 0, z), 0.085, None)
    return build


def prop_skull_pile():
    for x, y, z in ((0, 0, 0.16), (0.24, 0.05, 0.14), (-0.22, 0.08, 0.14), (0.1, -0.2, 0.13), (0.06, 0.02, 0.4)):
        skull_at((x, y, z), 0.13, None)
    for x, y in ((-0.3, -0.15), (0.32, 0.2), (0.0, 0.3)):
        cyl((x, y, 0), (x, y, 0.05), 0.02, 0.02, WHITE, sides=5)
        flame_at((x, y, 0.05), 0.1, GLOW_FIRE)


def prop_hanging_body():
    cyl((0, 0, 0.82), (0, 0, 1.0), 0.012, 0.012, STEEL, sides=5)                              # the chain
    box((0, 0, 0.8), (0.06, 0.06, 0.04), STEEL, R)
    box((0, 0, 0.56), (0.26, 0.15, 0.42), FLESH, R, taper=0.8)                                # hung by the feet: the legs up
    for sx in (-1, 1):
        cyl((sx * 0.07, 0, 0.78), (sx * 0.08, 0, 0.56), 0.035, 0.05, FLESH, sides=6)
        cyl((sx * 0.14, 0, 0.4), (sx * 0.2, 0.02, 0.08), 0.04, 0.03, SKIN, sides=6)             # arms down
    ball((0, 0, 0.26), (0.085, 0.09, 0.1), SKIN, R)
    box((0, -0.08, 0.5), (0.12, 0.02, 0.3), BLOOD, R)


def prop_remains():
    for x, y, s in ((0, 0, 0.3), (0.3, 0.1, 0.2), (-0.28, -0.05, 0.22), (0.05, 0.3, 0.18), (-0.1, -0.3, 0.16)):
        ball((x, y, s * 0.35), (s, s * 0.9, s * 0.4), FLESH, R)
    cyl((0, 0, 0), (0, 0, 0.012), 0.7, 0.7, BLOOD, sides=14)
    cyl((-0.2, 0.2, 0.1), (0.3, -0.1, 0.16), 0.025, 0.02, BONE_WHITE, sides=5)                  # a bone or two
    cyl((0.1, 0.2, 0.08), (0.35, 0.3, 0.2), 0.02, 0.015, BONE_WHITE, sides=5)
    box((-0.3, -0.25, 0.06), (0.2, 0.12, 0.1), FATIGUES_DARK, R, rot=(0, 0, 0.5))


def prop_blood_pool():
    cyl((0, 0, 0), (0, 0, 0.012), 0.6, 0.6, BLOOD, sides=14)
    cyl((0.45, 0.2, 0), (0.45, 0.2, 0.012), 0.28, 0.28, BLOOD, sides=10)
    cyl((-0.35, -0.3, 0), (-0.35, -0.3, 0.012), 0.22, 0.22, BLOOD, sides=10)
    cyl((0, 0, 0.012), (0, 0, 0.016), 0.25, 0.25, (0.5, 0.05, 0.04), sides=10)


def prop_suit():
    box((0, 0, 0.42), (0.5, 0.28, 0.5), WHITE, R, taper=1.1)
    ball((0, 0, 0.84), (0.19, 0.2, 0.2), WHITE, R)
    glow_box((0, -0.17, 0.85), (0.24, 0.06, 0.12), GLOW_YELLOW, R)                              # the visor
    for sx in (-1, 1):
        cyl((sx * 0.3, 0, 0.62), (sx * 0.36, 0, 0.26), 0.07, 0.06, WHITE, sides=7)
        cyl((sx * 0.12, 0, 0.18), (sx * 0.13, 0, 0.0), 0.08, 0.08, (0.5, 0.5, 0.5), sides=7)
    box((0, 0.17, 0.5), (0.3, 0.1, 0.34), (0.5, 0.5, 0.5), R)                                   # the tank on its back
    box((0, -0.15, 0.42), (0.16, 0.02, 0.16), YELLOW, R)


def prop_computer_map():
    box((0, 0, 0.5), (0.8, 0.07, 0.6), STEEL, R, rot=(math.radians(-12), 0, 0))
    glow_box((0, -0.05, 0.5), (0.68, 0.02, 0.48), (0.2, 0.9, 0.5), R)
    box((0, 0.05, 0.1), (0.3, 0.3, 0.2), STEEL, R, taper=0.6)
    for x, z in ((-0.2, 0.6), (0.1, 0.45), (0.22, 0.62)):
        glow_box((x, -0.065, z), (0.1, 0.01, 0.04), GLOW_WHITE, R)


def prop_goggles():
    for sx in (-1, 1):
        cyl((sx * 0.2, -0.12, 0.5), (sx * 0.2, 0.2, 0.5), 0.16, 0.18, STEEL, sides=10)
        cyl((sx * 0.2, -0.14, 0.5), (sx * 0.2, -0.12, 0.5), 0.13, 0.13, GLOW_GREEN, sides=10, glow=True)
    box((0, 0.1, 0.5), (0.2, 0.2, 0.1), STEEL_LIGHT, R)
    box((0, 0.24, 0.5), (0.84, 0.05, 0.12), STRAP, R)
    box((0, 0, 0.2), (0.3, 0.3, 0.04), STEEL, R)
    cyl((0, 0.1, 0.22), (0, 0.1, 0.4), 0.03, 0.03, STEEL, sides=6)


PROPS.update({
    'TorchTallBlue': prop_torch(0.62, GLOW_BLUE), 'TorchTallGreen': prop_torch(0.62, GLOW_GREEN), 'TorchTallRed': prop_torch(0.62, GLOW_RED),
    'TorchShortBlue': prop_torch(0.45, GLOW_BLUE), 'TorchShortGreen': prop_torch(0.45, GLOW_GREEN), 'TorchShortRed': prop_torch(0.45, GLOW_RED),
    'Candle': prop_candle, 'Candelabra': prop_candelabra, 'BurningBarrel': prop_burning_barrel, 'EvilEye': prop_evil_eye, 'FloatingSkull': prop_floating_skull,
    'PillarGreen': prop_pillar(STONE_GREEN), 'PillarRed': prop_pillar(STONE_RED), 'PillarHeart': prop_pillar(STONE_GREEN, 'heart'), 'PillarSkull': prop_pillar(STONE_RED, 'skull'),
    'TreeBurnt': prop_tree(False), 'TreeBig': prop_tree(True), 'Stalagmite': prop_stalagmite,
    'PoleBody': prop_pole('body'), 'PoleSkull': prop_pole('skull'), 'PoleSkulls': prop_pole('skulls'), 'SkullPile': prop_skull_pile,
    'HangingBody': prop_hanging_body, 'Remains': prop_remains, 'BloodPool': prop_blood_pool,
    'Invulnerability': prop_sphere(GLOW_GREEN, STEEL), 'Invisibility': prop_sphere((1.0, 0.25, 0.2), BORE),
    'RadiationSuit': prop_suit, 'ComputerMap': prop_computer_map, 'LightAmp': prop_goggles,
})

# --- what flies: the monsters' and the player's projectiles (Doom98ThingModel.h, on ADoomProjectile).
# Each points along -Y, the way a model faces, with whatever trails it behind on +Y, centred on the
# origin's height of half a metre so that the game can put its middle on the missile's.
def shot_ball(core, halo, tail=True, big=False):
    def build():
        r = 0.34 if big else 0.26
        glow_ball((0, 0, 0.5), (r, r, r), core)
        for a in range(0, 360, 60 if big else 90):                                      # a ragged corona
            dx, dz = math.cos(math.radians(a)), math.sin(math.radians(a))
            cyl((dx * r * 0.7, 0, 0.5 + dz * r * 0.7), (dx * r * 1.5, 0.08, 0.5 + dz * r * 1.5), r * 0.3, 0.01, halo, sides=4, glow=True, smooth=False)
        if tail:
            cyl((0, r * 0.4, 0.5), (0, r * 3.2, 0.5), r * 0.8, 0.01, halo, sides=6, glow=True, smooth=False)
            cyl((0, r * 0.4, 0.5), (0, r * 2.0, 0.5), r * 0.5, 0.01, core, sides=5, glow=True, smooth=False)
    return build


def shot_rocket(small=False):
    def build():
        r = 0.07 if small else 0.1
        cyl((0, 0.3, 0.5), (0, -0.3, 0.5), r, r, (0.5, 0.5, 0.48), sides=8)
        cyl((0, -0.3, 0.5), (0, -0.5, 0.5), r, 0.01, RED, sides=8)
        for rot in (0, 90):
            box((0, 0.26, 0.5), (r * 3.4 if rot == 0 else 0.015, 0.14, 0.015 if rot == 0 else r * 3.4), STEEL, R)
        cyl((0, 0.3, 0.5), (0, 0.75, 0.5), r * 0.9, 0.01, GLOW_FIRE, sides=6, glow=True, smooth=False)   # the motor's flame
        cyl((0, 0.3, 0.5), (0, 0.5, 0.5), r * 0.55, 0.01, GLOW_WHITE, sides=5, glow=True, smooth=False)
    return build


PROPS.update({
    'ShotFire': shot_ball(GLOW_WHITE, GLOW_FIRE), 'ShotPurple': shot_ball((1.0, 0.7, 1.0), (0.75, 0.2, 1.0)), 'ShotGreen': shot_ball((0.8, 1.0, 0.8), GLOW_GREEN),
    'ShotPlasma': shot_ball((0.85, 0.95, 1.0), GLOW_BLUE, tail=False), 'ShotPlasmaGreen': shot_ball((0.85, 1.0, 0.85), GLOW_GREEN, tail=False),
    'ShotBFG': shot_ball((0.9, 1.0, 0.9), GLOW_GREEN, tail=False, big=True),
    'ShotRocket': shot_rocket(), 'ShotTracer': shot_rocket(small=True),
})

# --- and what they end in: a burst, a ball of light thrown out in spikes, that the game swells and
# shrinks in a third of a second where a projectile lands.
def burst(core, halo):
    def build():
        glow_ball((0, 0, 0.5), (0.2, 0.2, 0.2), core)
        count = 16
        for i in range(count):                                   # spikes all round, long and short
            z = 1.0 - 2.0 * (i + 0.5) / count
            r = math.sqrt(max(1.0 - z * z, 0.0))
            a = i * 2.399963
            d = (r * math.cos(a), r * math.sin(a), z)
            reach = 0.5 if i % 3 == 0 else 0.34
            cyl((d[0] * 0.12, d[1] * 0.12, 0.5 + d[2] * 0.12), (d[0] * reach, d[1] * reach, 0.5 + d[2] * reach), 0.09, 0.005, halo if i % 2 else core, sides=4, glow=True, smooth=False)
    return build


PROPS.update({
    'BurstFire': burst(GLOW_WHITE, GLOW_FIRE), 'BurstBlue': burst((0.85, 0.95, 1.0), GLOW_BLUE),
    'BurstGreen': burst((0.85, 1.0, 0.85), GLOW_GREEN), 'BurstPurple': burst((1.0, 0.8, 1.0), (0.75, 0.2, 1.0)),
})

# ============================================================================ the other weapons ====
# The rest of the weapons in the hand (Doom98ViewModel.h), from one generator: a receiver, barrels,
# a part that moves, a muzzle's flash or glow and one or two hands, with an Idle sway and a Fire as
# long as the weapon's shot. From the eye, like the pistol and the shotgun: -Y is ahead, -X right.
VG = (-0.10, -0.25, -0.095)


def view_bones(origin, muzzle):
    return {
        'root': ((0, 0, 0), (0, -0.1, 0), None),
        'gun': (origin, at(origin, (0, -0.1, 0)), 'root'),
        'mover': (at(origin, (0, -0.12, 0)), at(origin, (0, -0.22, 0)), 'gun'),
        'flash': (at(origin, (0, -muzzle, 0.012)), at(origin, (0, -muzzle - 0.08, 0.012)), 'gun'),
    }


def view_idle(arm, sway=1.0):
    new_action(arm, 'Idle')
    for frame, t in ((1, 0.0), (23, 1.0), (45, 0.0), (67, -1.0), (89, 0.0)):
        key(arm, frame, {'gun': [(X, 0.4 * sway * t), (Z, 0.3 * sway * t)]}, {'gun': (0.001 * t, 0, 0.002 * abs(t))}, {'flash': 0.001})
    return 89


def view_gun(body=(0.04, 0.2, 0.06), body_color=STEEL, trim=STEEL_LIGHT, barrels=((0, 0.012, 0.011),), barrel_len=0.2, barrel_color=STEEL_BRIGHT,
             moving='none', stock=True, left_hand=True, flame=0.08, glow=None, muzzle_glow=None, strips=None,
             kick=10.0, back=0.04, frames=16, origin=VG, extras=None, side_grip=None):
    """barrels: (across, up, radius) each. moving: 'spin' (the barrels turn, a chaingun), 'break' (they
    drop open and shut, a double barrel), 'none'. muzzle_glow: a ball of light in place of a flame.
    extras: what makes this weapon itself, built after the rest: extras(origin, body, muzzle, bone_of_barrels).
    side_grip: (across, where its arm leaves the body, where the grip is), from the origin: an upright
    grip out on the left for the left hand, in view, in place of a fore-end under the barrels (where
    a wide gun hides the hand)."""
    muzzle = body[1] / 2 + barrel_len

    def mesh():
        bone_of_barrels = 'mover' if moving in ('spin', 'break') else 'gun'
        rbox(at(origin, (0, 0, 0)), body, body_color, 'gun', taper=0.85)                                 # the receiver
        rbox(at(origin, (0, -body[1] * 0.42, -body[2] * 0.1)), (body[0] * 0.8, body[1] * 0.3, body[2] * 0.75), trim, 'gun')        # the block the barrels leave from
        box(at(origin, (0, body[1] * 0.38, body[2] / 2 + 0.012)), (0.01, 0.01, 0.009), BORE, 'gun')                              # a rear sight
        box(at(origin, (0, -muzzle + 0.02, max(b[1] + b[2] for b in barrels) + 0.008)), (0.005, 0.012, 0.012), BORE, bone_of_barrels)   # the front sight
        limb(at(origin, (0, body[1] * 0.12, -body[2] * 0.55)), at(origin, (0, body[1] * 0.26, -body[2] * 0.55)), 0.004, 0.004, STEEL, 'gun', sides=6)   # the trigger guard
        limb(at(origin, (0, body[1] * 0.12, -body[2] * 0.55)), at(origin, (0, body[1] * 0.1, -body[2] * 0.3)), 0.004, 0.004, STEEL, 'gun', sides=6)
        box(at(origin, (0, body[1] * 0.2, -body[2] * 0.42)), (0.005, 0.008, 0.022), STEEL_LIGHT, 'gun', rot=(0.3, 0, 0))             # the trigger
        box(at(origin, (0, 0.01, body[2] / 2)), (body[0] * 0.7, body[1] * 0.7, 0.008), trim, 'gun')       # a rail on it
        for i in range(4):
            box(at(origin, (0, -body[1] * 0.3 + i * body[1] * 0.2, body[2] * 0.15)), (body[0] * 1.03, 0.008, body[2] * 0.4), trim, 'gun')
        for across, up, radius in barrels:
            start = at(origin, (across, -body[1] / 2 + 0.01, up))
            end = at(origin, (across, -muzzle, up))
            limb(start, end, radius, radius, barrel_color, bone_of_barrels, sides=14)
            limb(at(end, (0, 0.03, 0)), at(end, (0, 0.0, 0)), radius * 1.18, radius * 1.18, STEEL, bone_of_barrels, sides=14)      # a collar at the muzzle
            limb(at(end, (0, 0.004, 0)), at(end, (0, -0.002, 0)), radius * 0.7, radius * 0.7, BORE, bone_of_barrels, sides=8)
        if bone_of_barrels == 'gun':
            box(at(origin, (body[0] * 0.5, -0.02, 0.0)), (0.008, 0.03, 0.012), trim, 'mover')             # a charging handle, so the bone has something
        if strips:
            for sx in (-1, 1):
                glow_box(at(origin, (sx * body[0] * 0.52, 0, 0)), (0.004, body[1] * 0.6, body[2] * 0.3), strips, 'gun')
        rbox(at(origin, (0, body[1] * 0.3, -body[2] * 0.9)), (0.026, 0.04, 0.09), GREEN_DARK, 'gun', rot=(-0.24, 0, 0), round_=0.4)   # the grip
        if stock:
            rbox(at(origin, (0, body[1] / 2 + 0.11, -0.04)), (0.03, 0.2, 0.065), GREEN, 'gun', rot=(0.2, 0, 0), round_=0.4)
        hand(at(origin, (0, body[1] * 0.3, -body[2] * 0.95)), (-0.2, 0.2, -0.42), 'gun', fingers_side=1, axis=(0, 0.24, 1))
        if left_hand and side_grip:
            across, mount, forward = side_grip
            rbox(at(origin, ((body[0] / 2 + across) / 2, mount, 0.02)), (across - body[0] / 2 + 0.02, 0.022, 0.016), STEEL, 'gun', round_=0.3)   # its arm off the body
            if abs(forward - mount) > 0.02:
                rbox(at(origin, (across, (mount + forward) / 2, 0.02)), (0.02, abs(forward - mount) + 0.02, 0.016), STEEL, 'gun', round_=0.3)
            rbox(at(origin, (across, forward, -0.03)), (0.028, 0.034, 0.104), GREEN_DARK, 'gun', round_=0.4)                                      # the grip
            for i in range(4):
                box(at(origin, (across, forward, -0.062 + i * 0.021)), (0.0295, 0.0355, 0.004), BORE, 'gun')                                      # ribbed
            hand(at(origin, (across, forward, -0.03)), (0.3, 0.0, -0.42), 'gun', fingers_side=-1)
        elif left_hand:
            rbox(at(origin, (0, -body[1] / 2 - 0.06, -body[2] * 0.45)), (0.034, 0.11, 0.03), GREEN_DARK, 'gun', round_=0.45)     # the fore-end it holds
            hand(at(origin, (0, -body[1] / 2 - 0.06, -body[2] * 0.45 - 0.035)), (0.24, -0.02, -0.4), 'gun', fingers_side=-1, axis=(0, 1, 0))
        centre = at(origin, (0, -muzzle - 0.01, 0.012))
        if muzzle_glow:
            bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=2, radius=flame, location=centre)
            finish(bpy.context.active_object, muzzle_glow, 'flash', smooth=True, glow=True)
        else:
            flash(centre, flame, 'flash')
        if glow:
            glow_box(at(origin, (0, -body[1] * 0.2, body[2] / 2 + 0.006)), (0.012, 0.05, 0.006), glow, 'gun')
        if extras:
            extras(origin, body, muzzle, bone_of_barrels)

    def animate(arm):
        lengths = {'Idle': view_idle(arm)}
        new_action(arm, 'Fire')
        last = max(frames, 3)
        key(arm, 1, None, None, {'flash': 0.001})
        spin = {'mover': [(Y, 45)]} if moving == 'spin' else {}
        key(arm, 2, dict({'gun': [(X, -kick * 0.6)]}, **spin), {'gun': (0, back * 0.7, back * 0.15)}, {'flash': 1.0})
        if last > 5:
            key(arm, 4, dict({'gun': [(X, -kick)]}, **({'mover': [(Y, 90)]} if moving == 'spin' else {})), {'gun': (0, back, back * 0.3)}, {'flash': 0.001})
            if moving == 'break' and last > 30:
                # break it open, two shells in, shut: the barrels drop on their hinge and the gun rolls to the hand
                third = last // 3
                key(arm, third, {'gun': [(X, -6), (Y, -10)]}, {'gun': (0, back * 0.4, -0.01)}, {'flash': 0.001})
                key(arm, third + 5, {'gun': [(X, -8), (Y, -16)], 'mover': [(X, 32)]}, {'gun': (0, back * 0.4, -0.015)}, {'flash': 0.001})
                key(arm, 2 * third + 4, {'gun': [(X, -8), (Y, -16)], 'mover': [(X, 32)]}, {'gun': (0, back * 0.4, -0.015)}, {'flash': 0.001})
                key(arm, 2 * third + 9, {'gun': [(X, -5), (Y, -8)]}, {'gun': (0, back * 0.2, -0.005)}, {'flash': 0.001})
            else:
                key(arm, (4 + last) // 2, {'gun': [(X, -kick * 0.35)]}, {'gun': (0, back * 0.3, back * 0.1)}, {'flash': 0.001})
        key(arm, last, {'mover': [(Y, 90)]} if moving == 'spin' else None, None, {'flash': 0.001})
        lengths['Fire'] = last
        return lengths
    return view_bones(origin, muzzle), mesh, animate


WRAP = (0.62, 0.56, 0.44)


def fist(origin, elbow, bone, side):
    """A fist as a boxer's: the hand closed, cloth wound round the palm and the wrist, and a bar of
    steel with four studs across the knuckles."""
    hand(origin, elbow, bone, fingers_side=side)
    first = len(parts)
    for z, w in ((-0.012, 0.074), (-0.034, 0.07)):                                                  # the winding round the palm
        rbox(at(origin, (side * 0.012, 0.006, z)), (0.066, w, 0.019), WRAP, bone, round_=0.45)
    rbox(at(origin, (side * 0.02, 0.028, -0.06)), (0.07, 0.072, 0.03), WRAP, bone, round_=0.45)     # and the wrist
    box(at(origin, (side * 0.012, -0.031, -0.023)), (0.05, 0.004, 0.006), (0.5, 0.44, 0.34), bone)  # where it crosses
    rbox(at(origin, (side * 0.024, -0.034, -0.001)), (0.014, 0.012, 0.092), STEEL, bone, round_=0.4)   # the bar over the knuckles
    for i in range(4):
        ball(at(origin, (side * 0.024, -0.042, 0.03 - i * 0.0205)), (0.0075, 0.0075, 0.0075), STEEL_BRIGHT, bone, subdivisions=1)
    mark_hand(first)


def view_fist():
    origin = (-0.15, -0.3, -0.11)
    guard = (0.16, -0.29, -0.135)      # the other fist, held up on the left

    def mesh():
        fist(origin, (-0.26, 0.2, -0.46), 'gun', 1)
        fist(guard, (0.3, 0.18, -0.5), 'mover', -1)
        box(at(origin, (0, -0.2, 0.0)), (0.002, 0.002, 0.002), ARM, 'flash')       # nothing to flash: a speck for the bone

    def animate(arm):
        new_action(arm, 'Idle')       # a guard that breathes: the two fists a little out of step
        for frame, t in ((1, 0.0), (23, 1.0), (45, 0.0), (67, -1.0), (89, 0.0)):
            key(arm, frame, {'gun': [(X, 0.9 * t), (Z, 0.6 * t)], 'mover': [(X, -0.7 * t)]},
                {'gun': (0.002 * t, 0, 0.004 * abs(t)), 'mover': (0, 0, 0.003 * (1.0 - abs(t)))}, {'flash': 0.001})
        lengths = {'Idle': 89}
        new_action(arm, 'Fire')       # Doom's punch: 22 tics, out by the ninth; the guard tucks in as the right goes
        key(arm, 1, None, None, {'flash': 0.001})
        key(arm, 3, {'gun': [(X, 14)], 'mover': [(X, 4)]}, {'gun': (0, 0.06, -0.03), 'mover': (0.01, 0.02, 0.01)}, {'flash': 0.001})
        key(arm, 7, {'gun': [(X, -22), (Z, -10)], 'mover': [(X, 6), (Z, 6)]}, {'gun': (0.06, -0.26, 0.11), 'mover': (0.02, 0.04, 0.02)}, {'flash': 0.001})
        key(arm, 10, {'gun': [(X, -18), (Z, -8)], 'mover': [(X, 5), (Z, 5)]}, {'gun': (0.05, -0.22, 0.1), 'mover': (0.02, 0.035, 0.02)}, {'flash': 0.001})
        key(arm, 18, None, None, {'flash': 0.001})
        lengths['Fire'] = 18
        return lengths
    return view_bones(origin, 0.2), mesh, animate


SAW_ORANGE = (0.5, 0.2, 0.04)


def view_saw():
    origin = (-0.14, -0.33, -0.19)     # low and to the right, so the blade runs out past the engine into view

    def mesh():
        # the engine: a rounded housing, a dark cover on it, fins down one flank, the starter and its
        # cord's handle on the other, a fuel cap, an exhaust
        rbox(origin, (0.11, 0.17, 0.1), SAW_ORANGE, 'gun', round_=0.3)
        rbox(at(origin, (0, 0.005, 0.052)), (0.08, 0.12, 0.014), STEEL, 'gun', round_=0.4)
        for i in range(6):
            box(at(origin, (0.056, -0.05 + i * 0.02, 0.0)), (0.006, 0.008, 0.07), STEEL, 'gun')
        bpy.ops.mesh.primitive_cone_add(vertices=14, radius1=0.036, radius2=0.036, depth=0.012, location=at(origin, (-0.058, 0.01, 0.0)), rotation=(0, math.radians(90), 0))
        finish(bpy.context.active_object, STEEL, 'gun', smooth=True)
        for i in range(6):                                                                         # the starter's vents, round its hub
            ang = math.radians(i * 60)
            box(at(origin, (-0.0645, 0.01 + math.cos(ang) * 0.022, math.sin(ang) * 0.022)), (0.002, 0.008, 0.008), BORE, 'gun')
        rbox(at(origin, (-0.07, 0.05, 0.03)), (0.016, 0.03, 0.012), BORE, 'gun', round_=0.4)       # the cord's handle
        limb(at(origin, (0.025, 0.06, 0.05)), at(origin, (0.025, 0.06, 0.066)), 0.014, 0.014, BORE, 'gun', sides=10)   # the fuel cap
        rbox(at(origin, (-0.04, -0.092, -0.02)), (0.03, 0.02, 0.03), STEEL_LIGHT, 'gun', round_=0.3)                    # the exhaust
        box(at(origin, (-0.04, -0.1035, -0.02)), (0.018, 0.002, 0.016), BORE, 'gun')
        rbox(at(origin, (0, -0.1, 0.0)), (0.05, 0.03, 0.08), STEEL, 'gun', round_=0.3)             # the clutch cover the bar leaves from
        for z in (-0.02, 0.02):
            limb(at(origin, (-0.026, -0.1, z)), at(origin, (-0.029, -0.1, z)), 0.006, 0.006, STEEL_BRIGHT, 'gun', sides=6)   # its two nuts
        # the bar: a blade with a round nose, the chain round all of it
        rbox(at(origin, (0, -0.27, 0.0)), (0.01, 0.34, 0.062), STEEL_BRIGHT, 'mover', round_=0.2)
        bpy.ops.mesh.primitive_cone_add(vertices=16, radius1=0.031, radius2=0.031, depth=0.01, location=at(origin, (0, -0.44, 0.0)), rotation=(0, math.radians(90), 0))
        finish(bpy.context.active_object, STEEL_BRIGHT, 'mover', smooth=True)
        box(at(origin, (0.0055, -0.27, 0.0)), (0.002, 0.26, 0.012), STEEL, 'mover')               # the groove along the blade
        for z in (-0.034, 0.034):
            box(at(origin, (0, -0.27, z)), (0.013, 0.34, 0.006), BORE, 'mover')                   # the chain's run
        for i in range(15):
            for z in (-0.039, 0.039):
                box(at(origin, (0, -0.105 - i * 0.0235, z)), (0.015, 0.011, 0.007), STEEL, 'mover', rot=(0.5 if z > 0 else -0.5, 0, 0))
        for i in range(7):                                                                         # and round the nose
            ang = math.radians(-90 + i * 30)
            box(at(origin, (0, -0.44 - math.cos(ang) * 0.036, math.sin(ang) * 0.036)), (0.015, 0.011, 0.007), STEEL, 'mover', rot=(ang, 0, 0))
        # the handles: a bar wrapped over the engine with a guard ahead of it, a loop behind with the trigger
        limb(at(origin, (-0.07, 0.0, 0.1)), at(origin, (0.07, 0.0, 0.1)), 0.011, 0.011, BORE, 'gun', sides=10)
        for sx in (-1, 1):
            limb(at(origin, (sx * 0.07, 0.0, 0.1)), at(origin, (sx * 0.058, 0.0, 0.03)), 0.011, 0.011, BORE, 'gun', sides=10)
        rbox(at(origin, (0, -0.055, 0.105)), (0.13, 0.008, 0.06), BORE, 'gun', rot=(0.25, 0, 0), round_=0.3)           # the hand guard
        limb(at(origin, (0, 0.085, 0.03)), at(origin, (0, 0.2, 0.01)), 0.012, 0.012, BORE, 'gun', sides=10)
        limb(at(origin, (0, 0.2, 0.01)), at(origin, (0, 0.19, -0.05)), 0.012, 0.012, BORE, 'gun', sides=10)
        limb(at(origin, (0, 0.19, -0.05)), at(origin, (0, 0.085, -0.04)), 0.012, 0.012, BORE, 'gun', sides=10)
        box(at(origin, (0, 0.125, 0.006)), (0.008, 0.03, 0.012), SAW_ORANGE, 'gun')                # the trigger
        hand(at(origin, (0.035, 0.0, 0.1)), (0.26, 0.1, -0.4), 'gun', fingers_side=-1, axis=(1, 0, 0))
        hand(at(origin, (0, 0.14, 0.02)), (-0.2, 0.26, -0.42), 'gun', fingers_side=1, axis=(0, 1, -0.15))
        box(at(origin, (0, -0.48, 0.0)), (0.002, 0.002, 0.002), STEEL, 'flash')

    def animate(arm):
        new_action(arm, 'Idle')       # it idles shaking, the chain creeping
        for frame in range(1, 10):
            t = 1.0 if frame % 2 else -1.0
            key(arm, frame, {'gun': [(Y, 0.6 * t)]}, {'gun': (0, 0, 0.0015 * t), 'mover': (0, 0.002 * t, 0)}, {'flash': 0.001})
        new_action(arm, 'Fire')       # and bites harder, pushed in
        for frame in range(1, 6):
            t = 1.0 if frame % 2 else -1.0
            key(arm, frame, {'gun': [(Y, 2.0 * t), (X, -3)]}, {'gun': (0.003 * t, -0.03, 0.004 * t), 'mover': (0, 0.008 * t, 0)}, {'flash': 0.001})
        return {'Idle': 9, 'Fire': 5}
    return view_bones(origin, 0.48), mesh, animate


def ring(centre, radius, length, color, bone, glow=False, sides=14):
    """A band round the line of fire at `centre`: a short drum along Y."""
    c = Vector(centre)
    bpy.ops.mesh.primitive_cone_add(vertices=sides, radius1=radius, radius2=radius, depth=length, location=c, rotation=(math.radians(90), 0, 0))
    return finish(bpy.context.active_object, color, bone, smooth=True, glow=glow)


def ssg_extras(origin, body, muzzle, barrels_bone):
    box(at(origin, (0, -body[1] / 2 - 0.1, 0.026)), (0.006, 0.19, 0.004), STEEL, barrels_bone)                   # the rib between the barrels
    rbox(at(origin, (0, -muzzle + 0.03, 0.012)), (0.058, 0.014, 0.03), STEEL, barrels_bone, round_=0.35)         # the band at their end
    rbox(at(origin, (0, -body[1] / 2 - 0.07, -0.012)), (0.05, 0.12, 0.026), WOOD, barrels_bone, round_=0.45)     # the wood under them
    for sx in (-1, 1):
        rbox(at(origin, (sx * 0.012, body[1] / 2 - 0.012, body[2] / 2 + 0.01)), (0.008, 0.02, 0.016), STEEL_LIGHT, 'gun', rot=(0.5, 0, 0), round_=0.4)   # two hammers
        limb(at(origin, (sx * 0.026, -0.02, -0.004)), at(origin, (sx * 0.0275, -0.02, -0.004)), 0.004, 0.004, STEEL, 'gun', sides=8)
    rbox(at(origin, (0, body[1] / 2 - 0.04, body[2] / 2 + 0.006)), (0.008, 0.04, 0.006), STEEL_LIGHT, 'gun', round_=0.4)                         # the lever that breaks it


def chaingun_extras(origin, body, muzzle, barrels_bone):
    for y in (-body[1] / 2 - 0.03, -body[1] / 2 - 0.11, -muzzle + 0.025):                                        # the bands that hold the barrels
        ring(at(origin, (0, y, 0.0)), 0.031, 0.012, STEEL, barrels_bone)
    ring(at(origin, (0, -body[1] / 2 - 0.005, 0.0)), 0.036, 0.02, STEEL_LIGHT, 'gun')                             # the housing they turn in
    for x in (-0.02, 0.02):                                                                                      # a carrying handle
        box(at(origin, (0, x * 3.0, body[2] / 2 + 0.018)), (0.008, 0.008, 0.03), STEEL, 'gun')
    rbox(at(origin, (0, 0, body[2] / 2 + 0.034)), (0.012, 0.14, 0.01), STEEL, 'gun', round_=0.45)
    rbox(at(origin, (0.062, 0.0, -0.03)), (0.06, 0.1, 0.07), OLIVE, 'gun', round_=0.25)                          # the ammunition box, on the left
    box(at(origin, (0.062, 0.0, 0.006)), (0.062, 0.102, 0.006), GREEN_DARK, 'gun')
    for i in range(6):                                                                                           # the belt from it into the gun
        limb(at(origin, (0.058 - i * 0.008, -0.01, 0.012 + i * 0.004)), at(origin, (0.058 - i * 0.008, -0.045, 0.012 + i * 0.004)), 0.0038, 0.0038, BRASS, 'gun', sides=6)


def rocket_extras(origin, body, muzzle, barrels_bone):
    ring(at(origin, (0, -muzzle + 0.012, 0.0)), 0.046, 0.03, STEEL, 'gun')                                       # the flared mouth
    ring(at(origin, (0, -muzzle + 0.04, 0.0)), 0.04, 0.012, YELLOW, 'gun')                                       # a warning band
    ring(at(origin, (0, body[1] / 2 + 0.03, 0.0)), 0.042, 0.06, STEEL, 'gun')                                    # the vent at the back
    ring(at(origin, (0, body[1] / 2 + 0.064, 0.0)), 0.03, 0.01, BORE, 'gun')
    for i in range(5):                                                                                           # a shield along the tube, slotted
        box(at(origin, (0, -0.1 + i * 0.045, body[2] / 2 + 0.006)), (0.05, 0.03, 0.006), GREEN_DARK, 'gun')
    box(at(origin, (0.03, -0.02, body[2] / 2 + 0.03)), (0.006, 0.01, 0.04), STEEL, 'gun')                        # a sight that folds up
    box(at(origin, (0.03, -0.02, body[2] / 2 + 0.052)), (0.022, 0.006, 0.014), BORE, 'gun')


def plasma_extras(origin, body, muzzle, barrels_bone):
    for i in range(4):                                                                                           # coils round the barrel, alight
        ring(at(origin, (0, -body[1] / 2 - 0.015 - i * 0.022, 0.0)), 0.033, 0.008, GLOW_BLUE, 'gun', glow=True)
        ring(at(origin, (0, -body[1] / 2 - 0.026 - i * 0.022, 0.0)), 0.03, 0.012, STEEL, 'gun')
    for i in range(7):                                                                                           # fins to shed the heat
        box(at(origin, (0, -0.07 + i * 0.022, body[2] / 2 + 0.014)), (body[0] * 0.8, 0.006, 0.022), STEEL_LIGHT, 'gun')
    rbox(at(origin, (0, 0.03, -body[2] / 2 - 0.02)), (0.04, 0.07, 0.04), STEEL, 'gun', round_=0.3)               # the cell under it
    glow_box(at(origin, (0, 0.03, -body[2] / 2 - 0.02)), (0.042, 0.05, 0.012), GLOW_BLUE, 'gun')


def bfg_extras(origin, body, muzzle, barrels_bone):
    for i, r in enumerate((0.062, 0.07, 0.078)):                                                                 # the mouth: rings widening, the widest alight
        ring(at(origin, (0, -muzzle + 0.05 - i * 0.03, 0.0)), r, 0.014, STEEL if i < 2 else GLOW_GREEN, 'gun', glow=i == 2, sides=18)
    for sx in (-1, 1):
        glow_ball_at = at(origin, (sx * (body[0] / 2 + 0.012), -0.04, 0.01))                                     # a charge cell on each side
        bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=2, radius=0.024, location=glow_ball_at)
        finish(bpy.context.active_object, GLOW_GREEN, 'gun', smooth=True, glow=True)
        ring(at(origin, (sx * (body[0] / 2 + 0.012), -0.04, 0.01)), 0.028, 0.012, STEEL, 'gun')
        for i in range(4):                                                                                       # vents down each flank
            box(at(origin, (sx * (body[0] / 2 + 0.001), 0.04 + i * 0.022, 0.0)), (0.004, 0.012, body[2] * 0.5), BORE, 'gun')
    for y in (-0.06, 0.06):                                                                                      # the handle on top
        box(at(origin, (0, y, body[2] / 2 + 0.02)), (0.012, 0.012, 0.04), STEEL, 'gun')
    rbox(at(origin, (0, 0, body[2] / 2 + 0.044)), (0.016, 0.16, 0.012), STEEL, 'gun', round_=0.45)


VIEWS = {
    'ViewFist': view_fist(),
    'ViewChainsaw': view_saw(),
    'ViewSuperShotgun': view_gun(body=(0.05, 0.16, 0.055), body_color=GREEN, barrels=((-0.013, 0.012, 0.0125), (0.013, 0.012, 0.0125)), barrel_len=0.2,
                                 moving='break', flame=0.11, kick=18.0, back=0.07, frames=46, extras=ssg_extras),
    'ViewChaingun': view_gun(body=(0.06, 0.2, 0.075), body_color=STEEL, barrels=((0.014, 0.014, 0.007), (-0.014, 0.014, 0.007), (0.014, -0.014, 0.007), (-0.014, -0.014, 0.007),
                                                                                (0, 0.02, 0.007), (0, -0.02, 0.007)),
                             barrel_len=0.22, barrel_color=STEEL_LIGHT, moving='spin', stock=False, flame=0.07, kick=2.5, back=0.012, frames=4, extras=chaingun_extras,
                             side_grip=(0.078, -0.085, -0.16)),
    'ViewRocketLauncher': view_gun(body=(0.075, 0.3, 0.08), body_color=GREEN, trim=GREEN_DARK, barrels=((0, 0.0, 0.034),), barrel_len=0.16, barrel_color=STEEL,
                                   stock=False, flame=0.1, kick=9.0, back=0.06, frames=16, extras=rocket_extras),
    'ViewPlasma': view_gun(body=(0.07, 0.24, 0.08), body_color=(0.3, 0.32, 0.36), barrels=((0, 0.0, 0.026),), barrel_len=0.1, barrel_color=STEEL,
                           stock=False, flame=0.035, muzzle_glow=(0.3, 0.6, 1.0), strips=(0.25, 0.6, 1.0), kick=2.0, back=0.01, frames=3, extras=plasma_extras),
    'ViewBFG': view_gun(body=(0.11, 0.3, 0.11), body_color=(0.34, 0.36, 0.38), barrels=((0, 0.0, 0.045),), barrel_len=0.1, barrel_color=STEEL,
                        stock=False, flame=0.09, muzzle_glow=(0.3, 1.0, 0.3), strips=(0.3, 1.0, 0.25), kick=14.0, back=0.08, frames=20,
                        origin=(-0.11, -0.26, -0.13), extras=bfg_extras, side_grip=(0.104, -0.125, -0.125)),
}

only = sys.argv[sys.argv.index('--only') + 1].split(',') if '--only' in sys.argv else None
props_only, views_only = '--props' in sys.argv or '--two' in sys.argv, '--views' in sys.argv or '--hands' in sys.argv or '--two' in sys.argv
if '--hands' in sys.argv or '--two' in sys.argv:      # everything held in a hand (--two: just the two built by hand): the two built by hand, then VIEWS below
    make('ViewPistol', PISTOL_BONES, pistol_mesh, pistol_animate, (('Idle', 1), ('Fire', 2), ('Fire', 4)), EYE)
    make('ViewShotgun', SHOTGUN_BONES, shotgun_mesh, shotgun_animate, (('Idle', 1), ('Fire', 2), ('Fire', 18)), EYE)
if not props_only and not views_only:
    make('Zombieman', ZOMBIE_BONES, zombie_mesh, zombie_animate,
         (('Idle', 1), ('Walk', 7), ('Attack', 8), ('Pain', 4), ('Death', 13), ('Death', 26)), FRONT, grim=True)
    make('ViewPistol', PISTOL_BONES, pistol_mesh, pistol_animate, (('Idle', 1), ('Fire', 2), ('Fire', 4)), EYE)
    make('ViewShotgun', SHOTGUN_BONES, shotgun_mesh, shotgun_animate, (('Idle', 1), ('Fire', 2), ('Fire', 18)), EYE)
    for monster, (monster_bones, monster_mesh, monster_animate) in BESTIARY.items():
        if only is None or monster in only:
            make(monster, monster_bones, monster_mesh, monster_animate, MONSTER_SHOTS if 'pelvis' in monster_bones else BONE_SHOTS, FRONT, grim=True)
if not props_only:
    for view, (view_bones_of, view_mesh, view_animate) in VIEWS.items():
        if only is None or view in only:
            make(view, view_bones_of, view_mesh, view_animate, (('Idle', 1), ('Fire', 2)), EYE)
if not views_only:
    for prop, prop_mesh in PROPS.items():
        if only is None or prop in only:
            make(prop, PROP_BONES, prop_mesh, prop_animate, (('Idle', 1),), PROP_CAM)
