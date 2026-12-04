# The '98 front end's art, made with Blender (docs/Doom98.md): a marine's head, sculpted here in
# code (one smooth surface pushed into a skull, jaw, brows, nose and cheeks, with eyes, lids and lips), rendered once per face state of Doom's status bar and packed into an atlas,
# plus one halftoned picture of him for the menu. Original work for this project: no imported
# meshes, textures or references.
#
#   blender --background --python Tools/Art98/make_art.py
#
# writes Art/Doom98/faces98.png (7 x 6 cells of 144 x 174, the order of FACES below; the C++ side's
# Doom98Hud.cpp reads the same order) and Art/Doom98/hero98.png (white ink with alpha, to be tinted).
# Then `-run=DoomContent -art98` imports both as textures.
import bpy, bmesh, math, os, sys
import numpy as np
from mathutils import Vector, Euler

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.normpath(os.path.join(HERE, '..', '..', 'Art', 'Doom98'))
TMP = os.path.join(OUT, 'tmp')
CELL_W, CELL_H = 144, 174          # 6 x Doom's 24 x 29 face
COLS, ROWS = 7, 6

# The atlas' order. Per health bracket 0 (healthy) .. 4 (nearly dead): looking ahead, right, left;
# turned right, turned left; ouch; evil grin; rampage. Then god mode and dead.
FACES = []
for bracket in range(5):
    FACES += [('look', bracket, 0), ('look', bracket, 1), ('look', bracket, -1), ('turn', bracket, 1), ('turn', bracket, -1),
              ('ouch', bracket, 0), ('grin', bracket, 0), ('kill', bracket, 0)]
FACES += [('god', 0, 0), ('dead', 4, 0)]
assert len(FACES) <= COLS * ROWS

SKIN = (0.72, 0.42, 0.28)
SKIN_PALE = (0.52, 0.40, 0.34)
HAIR = (0.09, 0.05, 0.025)
ARMOR = (0.10, 0.20, 0.09)
ARMOR_DARK = (0.08, 0.16, 0.08)
BLOOD = (0.30, 0.01, 0.01)
WHITE = (0.92, 0.92, 0.88)
DARK = (0.03, 0.02, 0.02)
IRIS = (0.10, 0.22, 0.38)
GOLD = (1.0, 0.55, 0.05)

_materials = {}


def material(color, emission=0.0):
    key = (tuple(round(c, 3) for c in color), emission)
    if key in _materials:
        return _materials[key]
    mat = bpy.data.materials.new('m%d' % len(_materials))
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes.get('Principled BSDF')
    bsdf.inputs['Base Color'].default_value = (color[0], color[1], color[2], 1.0)
    bsdf.inputs['Roughness'].default_value = 0.85
    if emission > 0:
        bsdf.inputs['Emission Color'].default_value = (color[0], color[1], color[2], 1.0)
        bsdf.inputs['Emission Strength'].default_value = emission
    _materials[key] = mat
    return mat


def finish(obj, color, parent, emission=0.0):
    obj.data.materials.append(material(color, emission))
    for poly in obj.data.polygons:
        poly.use_smooth = False     # facets: the low-poly look
    if parent is not None:
        obj.parent = parent
    return obj


def ball(loc, scale, color, parent, subdivisions=2, emission=0.0):
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=subdivisions, radius=1.0, location=loc)
    obj = bpy.context.active_object
    obj.scale = scale
    return finish(obj, color, parent, emission)


def box(loc, scale, color, parent, rot=(0, 0, 0)):
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=loc, rotation=rot)
    obj = bpy.context.active_object
    obj.scale = scale
    return finish(obj, color, parent)


def tube(loc, radius, depth, color, parent, sides=8):
    bpy.ops.mesh.primitive_cylinder_add(vertices=sides, radius=radius, depth=depth, location=loc)
    return finish(bpy.context.active_object, color, parent)


def clear_scene():
    bpy.ops.object.select_all(action='SELECT')
    bpy.ops.object.delete()
    for block in (bpy.data.meshes, bpy.data.cameras, bpy.data.lights):
        for item in list(block):
            if item.users == 0:
                block.remove(item)


def lerp(a, b, t):
    return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))


def skin_material(color, wet=False):
    """Skin, lips or blood: soft, with a little light passing under the surface."""
    key = ('skin', tuple(round(c, 3) for c in color), wet)
    if key in _materials:
        return _materials[key]
    mat = bpy.data.materials.new('s%d' % len(_materials))
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes.get('Principled BSDF')
    bsdf.inputs['Base Color'].default_value = (color[0], color[1], color[2], 1.0)
    bsdf.inputs['Roughness'].default_value = 0.25 if wet else 0.55
    for name, value in (('Subsurface Weight', 0.25), ('Subsurface Scale', 0.06)):
        if name in bsdf.inputs:
            bsdf.inputs[name].default_value = value
    if 'Subsurface Radius' in bsdf.inputs:
        bsdf.inputs['Subsurface Radius'].default_value = (1.0, 0.35, 0.2)
    _materials[key] = mat
    return mat


def smooth(obj, mat, parent, levels=0):
    obj.data.materials.append(mat)
    for poly in obj.data.polygons:
        poly.use_smooth = True
    if levels:
        mod = obj.modifiers.new('subd', 'SUBSURF')
        mod.levels = mod.render_levels = levels
    if parent is not None:
        obj.parent = parent
    return obj


def blob(loc, scale, mat, parent, rot=(0, 0, 0), segments=24, rings=14):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=segments, ring_count=rings, radius=1.0, location=loc, rotation=rot)
    obj = bpy.context.active_object
    obj.scale = scale
    return smooth(obj, mat, parent)


MOUTH_RING = 29                                   # the sphere's ring of edges the live head's mouth opens along
MOUTH_LINE = math.cos(math.pi * MOUTH_RING / 44)   # its height on the unit sphere
MOUTH_Z = MOUTH_LINE * 0.98 + 0.05                 # and on the head


def sculpt_head(mat, parent, grow=1.0, real=False):
    """The head as one surface: a sphere pushed into a skull, a jaw, brows, sockets, a nose, cheeks
    and a chin. x is across the face, -y its front, z up; about 1 unit from chin to crown.
    real: the live head (make_face_rig), which has no lips or chin laid on it: a narrower jaw,
    hollower cheeks, deeper sockets and lips of its own about MOUTH_LINE. Its vertices' places on
    the unit sphere are left in sculpt_head.unit for painting it."""
    bpy.ops.mesh.primitive_uv_sphere_add(segments=64, ring_count=44, radius=1.0, location=(0, 0, 0.05))
    obj = bpy.context.active_object
    mesh = obj.data
    co = np.empty(len(mesh.vertices) * 3, dtype=np.float32)
    mesh.vertices.foreach_get('co', co)
    co = co.reshape(-1, 3)
    x, y, z = co[:, 0].copy(), co[:, 1].copy(), co[:, 2].copy()

    def bump(v, centre, width):
        return np.exp(-((v - centre) / width) ** 2)
    front = np.clip(-y * 1.6, 0.0, 1.0)                      # 1 on the face, 0 behind the ears
    low = np.clip(-z, 0.0, 1.0)
    # the skull: narrower than deep, the back fuller, the crown a little flat
    sx = 0.78 * (1.0 - 0.2 * low ** 1.6)                    # the jaw narrows to the chin, not far
    sy = np.where(y > 0, 0.95, 0.84)
    sz = np.where(z > 0, 0.88, 0.98)
    px, py, pz = x * sx, y * sy, z * sz
    py -= 0.05 * low * front                                 # the jaw comes forward a little
    # brow ridge, eye sockets, cheekbones
    py -= 0.045 * bump(z, 0.3, 0.07) * front * bump(np.abs(x), 0.28, 0.3)
    socket = bump(np.abs(x), 0.3, 0.13) * bump(z, 0.15, 0.09) * front
    py += 0.075 * socket
    py -= 0.035 * bump(np.abs(x), 0.44, 0.14) * bump(z, -0.05, 0.12) * front
    # the nose: a bridge from between the brows, widening to the tip
    ridge = bump(x, 0.0, 0.075 + 0.05 * np.clip((0.2 - z) / 0.4, 0, 1)) * front
    length = np.clip((0.24 - z) / 0.36, 0.0, 1.0) * (z > -0.16)
    py -= (0.05 + 0.2 * length ** 1.5) * ridge * (z < 0.3)
    py -= 0.05 * bump(np.abs(x), 0.09, 0.05) * bump(z, -0.13, 0.05) * front      # nostrils' wings
    # the mouth's mound, the dip under the lip, the chin
    py -= 0.035 * bump(x, 0.0, 0.26) * bump(z, -0.42, 0.1) * front
    py += 0.02 * bump(x, 0.0, 0.2) * bump(z, -0.58, 0.05) * front
    py -= 0.07 * bump(x, 0.0, 0.26) * bump(z, -0.78, 0.12) * front
    px *= 1.0 + 0.06 * bump(z, -0.6, 0.18) * front                           # the jaw's corners
    # temples in, the neck's root at the back
    px *= 1.0 - 0.05 * bump(z, 0.35, 0.2) * bump(y, -0.2, 0.3)
    px *= 1.0 - 0.07 * np.clip((z - 0.25) / 0.6, 0.0, 1.0)                    # a skull narrower at the crown than at the cheeks
    if real:
        py += 0.05 * ridge * np.clip((-0.16 - z) / 0.08, 0.0, 1.0)               # the nose's ridge ends at the nose
        px *= 1.0 - 0.09 * np.clip((-z - 0.25) / 0.7, 0.0, 1.0) ** 1.3           # the jaw runs in to the chin
        # and is square across the front, not a prow: its corners pushed out
        corners = (2.0 * x * y) ** 2 / np.maximum((x * x + y * y) ** 2, 1e-6)
        square = 1.0 + 0.2 * np.clip((-z - 0.1) / 0.5, 0.0, 1.0) * front * corners
        px *= square
        py *= square
        py += 0.03 * bump(np.abs(x), 0.45, 0.13) * bump(z, -0.38, 0.15) * front  # cheeks hollow under the bone
        py += 0.03 * socket
        py -= 0.025 * bump(z, 0.31, 0.06) * front * bump(np.abs(x), 0.25, 0.3)   # a heavier brow
        py -= 0.032 * bump(x, 0.0, 0.2) * bump(z, MOUTH_LINE + 0.05, 0.035) * front    # the upper lip
        py -= 0.03 * bump(x, 0.0, 0.17) * bump(z, MOUTH_LINE - 0.055, 0.04) * front    # the lower, fuller and shorter
        py += 0.03 * bump(x, 0.0, 0.25) * bump(z, MOUTH_LINE, 0.014) * front           # the line between them
        py += 0.012 * bump(np.abs(x), 0.21, 0.04) * bump(z, -0.32, 0.12) * front       # the folds from nose to mouth
        py += 0.01 * bump(x, 0.0, 0.03) * bump(z, MOUTH_LINE + 0.11, 0.05) * front     # the groove under the nose
        sculpt_head.unit = np.stack([x, y, z], axis=1)
    co[:, 0], co[:, 1], co[:, 2] = px * grow, py * grow, pz * grow
    mesh.vertices.foreach_set('co', co.reshape(-1))
    mesh.update()
    return smooth(obj, mat, parent)


def build_marine(kind, bracket, side):
    """The marine facing -Y (towards the camera). Returns the head's pivot."""
    hurt = bracket / 4.0
    tone = lerp(SKIN, SKIN_PALE, hurt * (1.0 if kind != 'dead' else 1.4))
    skin = skin_material(tone)
    lip = skin_material(lerp(tone, (0.5, 0.16, 0.14), 0.45))
    hair_mat = material(HAIR)
    bpy.ops.object.empty_add(location=(0, 0, 0))
    head = bpy.context.active_object

    # the body stays put: neck, the armour's collar and shoulders, rounded off
    bpy.ops.mesh.primitive_cylinder_add(vertices=24, radius=0.43, depth=0.8, location=(0, 0.1, -1.05))
    smooth(bpy.context.active_object, skin_material(lerp(tone, DARK, 0.12)), None)
    for loc, size, color in (((0, 0.1, -2.05), (2.7, 1.15, 0.9), ARMOR), ((0, 0.05, -1.58), (1.5, 1.2, 0.34), ARMOR_DARK), ((0, -0.44, -1.9), (0.9, 0.22, 0.5), ARMOR_DARK)):
        bpy.ops.mesh.primitive_cube_add(size=1.0, location=loc)
        part = bpy.context.active_object
        part.scale = size
        bevel = part.modifiers.new('bevel', 'BEVEL')
        bevel.width = 0.09
        bevel.segments = 3
        smooth(part, material(color), None)

    sculpt_head(skin, head)
    # hair: the same skull, a little larger, kept above the hairline
    scalp = sculpt_head(hair_mat, head, grow=1.035)
    bm = bmesh.new()
    bm.from_mesh(scalp.data)
    gone = [v for v in bm.verts if v.co.z < 0.36 + 0.75 * max(-v.co.y, 0.0) ** 2 - 0.6 * max(v.co.y, 0.0)]
    bmesh.ops.delete(bm, geom=gone, context='VERTS')
    bm.to_mesh(scalp.data)
    bm.free()
    for sx in (-1, 1):
        ear = blob((sx * 0.76, 0.08, -0.02), (0.07, 0.14, 0.2), skin_material(lerp(tone, (0.6, 0.2, 0.15), 0.12)), head, rot=(0, 0, sx * 0.25))

    # eyes: balls in the sockets, iris and pupil turned where he looks, lids that close with the mood
    look = side if kind == 'look' else 0
    closed = kind == 'dead'
    lid_drop = {'ouch': -0.035, 'kill': 0.03, 'grin': 0.035, 'dead': 0.12}.get(kind, 0.0) + 0.012 * bracket
    for sx in (-1, 1):
        centre = Vector((sx * 0.3, -0.655, 0.15))
        if not closed:
            blob(centre, (0.135, 0.105, 0.1), material(WHITE), head)
            gaze = Vector((-look * 0.04, -0.09, 0.0))
            if kind == 'god':
                blob(centre + gaze, (0.06, 0.03, 0.06), material(GOLD, emission=5.0), head, segments=16, rings=10)
            else:
                blob(centre + gaze, (0.072, 0.025, 0.072), material(IRIS), head, segments=16, rings=10)
                blob(centre + gaze + Vector((0, -0.014, 0)), (0.036, 0.018, 0.036), material(DARK), head, segments=12, rings=8)
        # the upper lid and the lower: caps of skin over the ball
        blob(centre + Vector((0, -0.004, 0.13 - lid_drop)), (0.15, 0.115, 0.045 if not closed else 0.13), skin, head)
        blob(centre + Vector((0, -0.002, -0.128 + (0.02 if kind in ('kill', 'grin') else 0.0))), (0.145, 0.105, 0.035), skin, head)
        # brows: level, lifted for ouch, pulled down in the middle when angry
        tilt = {'kill': 22, 'grin': 16, 'ouch': -14, 'turn': 7, 'god': 9}.get(kind, 0) + bracket * 2
        lift = 0.06 if kind == 'ouch' else 0.0
        blob((sx * 0.3, -0.76, 0.375 + lift), (0.2, 0.055, 0.045), hair_mat, head, rot=(0.25, math.radians(sx * tilt), sx * 0.12), segments=16, rings=8)

    # mouth: lips that part, with the dark of the mouth and teeth behind them
    opening = {'ouch': 0.13, 'grin': 0.05, 'kill': 0.06, 'dead': 0.05}.get(kind, 0.0)
    width = {'ouch': 0.15, 'grin': 0.3, 'kill': 0.26}.get(kind, 0.24)
    corner = {'grin': 0.03, 'kill': -0.01}.get(kind, -0.006 * bracket)
    mouth_y, mouth_z = -0.83, -0.44
    if opening > 0:
        blob((0, mouth_y + 0.05, mouth_z - opening * 0.5), (width * 0.92, 0.07, opening * 0.7 + 0.01), material(DARK), head, segments=16, rings=8)
        if kind in ('grin', 'kill', 'ouch'):
            blob((0, mouth_y + 0.03, mouth_z - 0.012), (width * 0.82, 0.04, 0.03), material(WHITE), head, segments=16, rings=8)
            if kind == 'kill':
                blob((0, mouth_y + 0.03, mouth_z - opening + 0.012), (width * 0.8, 0.04, 0.03), material(WHITE), head, segments=16, rings=8)
    for half, z_off, thick in ((1, 0.014, 0.034), (-1, -opening - 0.026, 0.042)):
        lip_obj = blob((0, mouth_y, mouth_z + z_off), (width, 0.055, thick), lip, head, segments=20, rings=10)
        # the corners turn up or down with the mood
        for v in lip_obj.data.vertices:
            v.co.z += corner * abs(v.co.x) ** 2 * 4.0 / max(thick, 0.01) * 0.3

    # blood: more with every bracket, in the same places, wet
    wounds = [((-0.36, -0.7, -0.22), (0.07, 0.03, 0.17)), ((0.24, -0.71, 0.5), (0.17, 0.03, 0.06)),
              ((0.4, -0.66, -0.36), (0.08, 0.035, 0.2)), ((-0.07, -0.94, -0.2), (0.045, 0.03, 0.12)),
              ((-0.38, -0.62, 0.48), (0.1, 0.035, 0.16)), ((0.1, -0.82, -0.7), (0.13, 0.03, 0.09)),
              ((0.52, -0.5, 0.08), (0.05, 0.05, 0.22)), ((-0.2, -0.76, 0.36), (0.04, 0.03, 0.18))]
    blood = skin_material(BLOOD, wet=True)
    for loc, scale in wounds[:{0: 0, 1: 2, 2: 4, 3: 6, 4: 8}[bracket]]:
        blob(loc, scale, blood, head, segments=12, rings=8)

    yaw = {'look': side * 9, 'turn': side * 34}.get(kind, 0)
    pitch = {'ouch': -6, 'kill': 5, 'grin': 4, 'dead': 14}.get(kind, 0)
    roll = 12 if kind == 'dead' else 0
    head.rotation_euler = Euler((math.radians(pitch), math.radians(roll), math.radians(-yaw)), 'XYZ')
    return head


def setup_scene(width, height, eye, target, ortho_scale):
    scene = bpy.context.scene
    for engine in ('BLENDER_EEVEE', 'BLENDER_EEVEE_NEXT'):
        try:
            scene.render.engine = engine
            break
        except TypeError:
            continue
    scene.render.resolution_x = width
    scene.render.resolution_y = height
    scene.render.resolution_percentage = 100
    scene.render.film_transparent = True
    scene.render.image_settings.file_format = 'PNG'
    scene.render.image_settings.color_mode = 'RGBA'
    scene.view_settings.view_transform = 'Standard'
    try:
        scene.view_settings.look = 'None'
    except TypeError:
        pass
    cam_data = bpy.data.cameras.new('cam')
    cam_data.type = 'ORTHO'
    cam_data.ortho_scale = ortho_scale
    cam = bpy.data.objects.new('cam', cam_data)
    scene.collection.objects.link(cam)
    cam.location = eye
    direction = Vector(target) - Vector(eye)
    cam.rotation_euler = direction.to_track_quat('-Z', 'Y').to_euler()
    scene.camera = cam
    for name, energy, rot, color in (('key', 2.6, (55, 0, -32), (1.0, 0.95, 0.88)), ('fill', 0.9, (70, 0, 55), (0.7, 0.8, 1.0)),
                                     ('rim', 1.0, (-50, 0, 160), (1.0, 0.9, 0.8))):
        light_data = bpy.data.lights.new(name, 'SUN')
        light_data.energy = energy
        light_data.color = color
        light_data.angle = math.radians(12)   # a wide sun: soft-edged shadows on a face
        light = bpy.data.objects.new(name, light_data)
        scene.collection.objects.link(light)
        light.rotation_euler = Euler(tuple(math.radians(a) for a in rot), 'XYZ')
    world = scene.world or bpy.data.worlds.new('world')
    scene.world = world
    world.use_nodes = True
    background = world.node_tree.nodes.get('Background')
    if background:
        background.inputs[0].default_value = (0.05, 0.05, 0.06, 1.0)
        background.inputs[1].default_value = 1.0


def render(path):
    bpy.context.scene.render.filepath = path
    bpy.ops.render.render(write_still=True)


def read_image(path):
    """Pixels as (height, width, 4) floats, the top row first."""
    image = bpy.data.images.load(path)
    w, h = image.size
    pixels = np.array(image.pixels[:], dtype=np.float32).reshape(h, w, 4)[::-1].copy()
    bpy.data.images.remove(image)
    return pixels


def write_image(path, pixels):
    h, w, _ = pixels.shape
    image = bpy.data.images.new('out', w, h, alpha=True)
    image.alpha_mode = 'STRAIGHT'
    image.pixels = pixels[::-1].reshape(-1).tolist()
    image.filepath_raw = path
    image.file_format = 'PNG'
    image.save()
    bpy.data.images.remove(image)


def make_faces():
    atlas = np.zeros((ROWS * CELL_H, COLS * CELL_W, 4), dtype=np.float32)
    for index, (kind, bracket, side) in enumerate(FACES):
        clear_scene()
        build_marine(kind, bracket, side)
        setup_scene(CELL_W, CELL_H, (0, -8, -0.42), (0, 0, -0.42), 2.95)
        path = os.path.join(TMP, 'face%02d.png' % index)
        render(path)
        cell = read_image(path)
        row, col = divmod(index, COLS)
        atlas[row * CELL_H:(row + 1) * CELL_H, col * CELL_W:(col + 1) * CELL_W] = cell
    write_image(os.path.join(OUT, 'faces98.png'), atlas)


def make_hero():
    """The marine three-quarters on, as a one-ink halftone: white with alpha, tinted when drawn."""
    w, h = 384, 480
    clear_scene()
    head = build_marine('kill', 1, 0)
    head.rotation_euler = Euler((math.radians(4), 0, math.radians(-28)), 'XYZ')
    setup_scene(w, h, (0, -8, -0.55), (0, 0, -0.55), 4.2)
    path = os.path.join(TMP, 'hero.png')
    render(path)
    pixels = read_image(path)
    luma = pixels[..., 0] * 0.299 + pixels[..., 1] * 0.587 + pixels[..., 2] * 0.114
    alpha = pixels[..., 3]
    # a 45-degree dot screen, 6 pixels a cell: ink where the picture is darker than the dot's threshold
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    u = (xx + yy) / 6.0
    v = (xx - yy) / 6.0
    screen = 0.5 + 0.25 * (np.cos(u * 2 * math.pi) + np.cos(v * 2 * math.pi))
    tone = np.clip((luma - 0.04) / 0.62, 0.0, 1.0)
    ink = ((tone < screen * 0.9 + 0.05) & (alpha > 0.5)).astype(np.float32)
    out = np.zeros((h, w, 4), dtype=np.float32)
    out[..., 0:3] = 1.0
    out[..., 3] = ink
    write_image(os.path.join(OUT, 'hero98.png'), out)


# The signs over '98's doors: one row each, amber on nothing, a warning triangle and a word. The C++
# side's Doom98::NumSigns is the number of rows.
SIGNS = ['ACCESS', 'STORAGE', 'CONTROL', 'PROCESSING', 'MAINTENANCE', 'LOADING', 'COOLANT', 'SECURITY']
SIGN_W, SIGN_H = 384, 64


def make_signs():
    atlas = np.zeros((len(SIGNS) * SIGN_H, SIGN_W, 4), dtype=np.float32)
    amber = (1.0, 0.45, 0.04)
    for index, word in enumerate(SIGNS):
        clear_scene()
        # a warning triangle: an outline with a dot in it
        bpy.ops.mesh.primitive_circle_add(vertices=3, radius=0.36, fill_type='NGON', location=(-2.55, 0, -0.06))
        outer = bpy.context.active_object
        outer.rotation_euler = Euler((math.radians(90), 0, 0), 'XYZ')
        outer.data.materials.append(material(amber, emission=3.0))
        bpy.ops.mesh.primitive_circle_add(vertices=3, radius=0.2, fill_type='NGON', location=(-2.55, -0.01, -0.06))
        inner = bpy.context.active_object
        inner.rotation_euler = Euler((math.radians(90), 0, 0), 'XYZ')
        inner.data.materials.append(material((0, 0, 0)))
        bpy.ops.object.text_add(location=(-2.05, 0, -0.27), rotation=(math.radians(90), 0, 0))
        text = bpy.context.active_object
        text.data.body = word
        text.data.size = 0.72
        text.data.space_character = 1.12
        text.data.materials.append(material(amber, emission=3.0))
        bpy.context.view_layer.update()
        if text.dimensions.x > 4.5:     # a long word: squeezed to the plate
            text.scale.x = 4.5 / text.dimensions.x
        setup_scene(SIGN_W, SIGN_H, (0, -8, 0), (0, 0, 0), 6.0)
        path = os.path.join(TMP, 'sign%02d.png' % index)
        render(path)
        row = read_image(path)
        # the triangle's dark middle is a hole in the sign, not black paint
        dark = (row[..., 0] + row[..., 1] + row[..., 2]) < 0.15
        row[dark, 3] = 0.0
        atlas[index * SIGN_H:(index + 1) * SIGN_H] = row
    write_image(os.path.join(OUT, 'signs98.png'), atlas)


# The corner face as a live head (Doom98FaceRig.h): the same sculpted head, in parts bound to a few
# bones, so the game can turn it, move its eyes, blink it, raise its brows and drop its jaw every
# frame instead of choosing among still pictures. No wounds: blood is the game's own effect over it.
EYE_Y = -0.44    # how far forward the eyes' centres are
FACE_BONES = {
    'root': ((0, 0.1, -2.2), (0, 0.1, -1.6), None),
    'head': ((0, 0.1, -0.95), (0, 0.1, 0.0), 'root'),
    'jaw': ((0, -0.15, -0.3), (0, -0.8, -0.5), 'head'),
    'eye_l': ((0.3, EYE_Y, 0.15), (0.3, EYE_Y - 0.3, 0.15), 'head'),
    'eye_r': ((-0.3, EYE_Y, 0.15), (-0.3, EYE_Y - 0.3, 0.15), 'head'),
    'lid_l': ((0.3, EYE_Y, 0.232), (0.3, EYE_Y - 0.3, 0.232), 'head'),
    'lid_r': ((-0.3, EYE_Y, 0.232), (-0.3, EYE_Y - 0.3, 0.232), 'head'),
    'brow_l': ((0.3, -0.7, 0.34), (0.3, -0.95, 0.34), 'head'),
    'brow_r': ((-0.3, -0.7, 0.34), (-0.3, -0.95, 0.34), 'head'),
}


def live_head(mat):
    """The live head's skin: sculpted, painted by where each vertex is on the face, cut along the
    mouth, and hung on the head and jaw bones so that the jaw's drop opens the lips."""
    obj = sculpt_head(mat, None, real=True)
    unit = sculpt_head.unit
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    obj.data.materials.clear()
    x, y, z = unit[:, 0], unit[:, 1], unit[:, 2]

    def bump(v, centre, width):
        return np.exp(-((v - centre) / width) ** 2)
    front = np.clip(-y * 1.6, 0.0, 1.0)
    colour = np.tile(np.array(SKIN, dtype=np.float32), (len(x), 1))

    def tint(to, amount):
        colour[:] = colour + (np.array(to, dtype=np.float32) - colour) * np.clip(amount, 0.0, 1.0)[:, None]
    tint((0.45, 0.22, 0.17), 0.45 * bump(np.abs(x), 0.3, 0.14) * bump(z, 0.15, 0.1) * front)                   # the sockets' shade
    tint((0.78, 0.3, 0.22), 0.22 * bump(np.abs(x), 0.45, 0.16) * bump(z, -0.1, 0.16) * front)                  # blood in the cheeks
    tint((0.78, 0.3, 0.22), 0.2 * bump(x, 0.0, 0.1) * bump(z, -0.12, 0.08) * front)                            # and the nose's end
    tint((0.3, 0.25, 0.24), 0.42 * np.clip((-z - 0.22) / 0.25, 0.0, 1.0) * np.clip(-y * 1.2 + 0.25, 0.0, 1.0)  # a day's beard
         * (1.0 - bump(x, 0.0, 0.2) * bump(z, MOUTH_LINE, 0.07)))
    lip = bump(x, 0.0, 0.21) * np.maximum(bump(z, MOUTH_LINE + 0.04, 0.035), bump(z, MOUTH_LINE - 0.05, 0.04)) * front
    tint((0.5, 0.15, 0.13), 0.75 * lip)
    tint((0.12, 0.03, 0.03), 0.7 * bump(x, 0.0, 0.22) * bump(z, MOUTH_LINE, 0.008) * front)                    # the line of the mouth
    tint((0.3, 0.16, 0.12), 0.5 * np.clip((-z - 0.8) / 0.15, 0.0, 1.0))                                        # under the jaw
    seen = np.clip(colour, 0.0, 1.0) ** (1.0 / 2.2)
    attr = obj.data.color_attributes.new('Col', 'BYTE_COLOR', 'CORNER')
    for loop in obj.data.loops:
        c = seen[loop.vertex_index]
        attr.data[loop.index].color_srgb = (c[0], c[1], c[2], 1.0)

    # the cut: the mouth ring's edges across the front, so the lower lip can leave the upper
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bm.verts.ensure_lookup_table()
    on_line = {v.index for v in bm.verts if abs(z[v.index] - MOUTH_LINE) < 1e-3 and y[v.index] < 0 and abs(x[v.index]) < 0.3}
    cut = [e for e in bm.edges if e.verts[0].index in on_line and e.verts[1].index in on_line]
    bmesh.ops.split_edges(bm, edges=cut)
    bm.verts.ensure_lookup_table()
    head_w, jaw_w = [], []
    for v in bm.verts:
        faces_z = [f.calc_center_median().z for f in v.link_faces]
        below = (sum(faces_z) / max(len(faces_z), 1)) < MOUTH_Z - 1e-4 if abs(v.co.z - MOUTH_Z) < 2e-3 else v.co.z < MOUTH_Z
        weight = 0.0
        if below:
            weight = min(max(0.4 + (MOUTH_Z - v.co.z) / 0.12, 0.0), 1.0) * min(max((0.1 - v.co.y) / 0.5, 0.0), 1.0)
            if abs(v.co.z - MOUTH_Z) < 2e-3 and abs(v.co.x) < 0.17:
                weight = max(weight, 0.9)        # the lower lip itself
        jaw_w.append((v.index, weight))
        head_w.append((v.index, 1.0 - weight))
    bm.to_mesh(obj.data)
    bm.free()
    for bone, weights in (('head', head_w), ('jaw', jaw_w)):
        group = obj.vertex_groups.new(name=bone)
        for index, weight in weights:
            if weight > 0.0:
                group.add([index], weight, 'REPLACE')
    return obj


# The live head, since M22: a loft, not a pushed sphere. Half-width, depth forward and depth back of
# the skull are curves over its height, a ring of points at each height takes its shape from them,
# and the face is raised and sunk on that (brow, sockets, cheekbones, a nose with a tip and wings,
# lips about a line the mouth opens along, a chin). The hair is the same skin lifted and coloured,
# so the hairline fades as cropped hair does, and it is flat on top. Our own head, with a square
# jaw and a heavy brow as the brief's marine has, not a copy of anyone's picture.
H2_SEGS, H2_RINGS = 96, 72
H2_MOUTH_Z = -0.42
H2_SKIN = (0.62, 0.40, 0.29)
H2_HAIR = (0.33, 0.25, 0.13)


def h2_curve(points, z):
    """A smooth curve through (z, value) points: linear between them, then softened."""
    zs = np.array([p[0] for p in points], dtype=np.float64)
    vs = np.array([p[1] for p in points], dtype=np.float64)
    fine = np.linspace(zs[0], zs[-1], 400)
    v = np.interp(fine, zs, vs)
    for _ in range(3):
        v = np.convolve(np.pad(v, 6, mode='edge'), np.ones(13) / 13.0, mode='valid')
    return np.interp(z, fine, v)


def h2_bump(v, centre, width):
    return np.exp(-((v - centre) / width) ** 2)


def h2_build():
    """Returns (vertices (rings x segs x 3), colours (rings x segs x 3), weights dict) for the head's skin."""
    # ring heights: denser over the face, one ring exactly on the mouth's line
    zs = np.linspace(-0.97, 0.99, H2_RINGS)
    zs[np.argmin(np.abs(zs - H2_MOUTH_Z))] = H2_MOUTH_Z
    theta = np.linspace(0.0, 2.0 * math.pi, H2_SEGS, endpoint=False)     # 0 is the face's middle, going to his left
    Z, T = np.meshgrid(zs, theta, indexing='ij')
    # half-width, depth forward and depth back of the skull at each height (about y = 0.08)
    width = h2_curve([(-0.97, 0.0), (-0.93, 0.2), (-0.85, 0.33), (-0.72, 0.45), (-0.58, 0.54), (-0.42, 0.61), (-0.25, 0.655), (-0.05, 0.69), (0.15, 0.7),
                      (0.35, 0.71), (0.55, 0.69), (0.72, 0.6), (0.85, 0.45), (0.94, 0.26), (0.99, 0.0)], Z)
    front = h2_curve([(-0.97, 0.1), (-0.93, 0.42), (-0.85, 0.66), (-0.76, 0.75), (-0.62, 0.72), (-0.5, 0.75), (-0.42, 0.745), (-0.33, 0.765), (-0.22, 0.73),
                      (-0.05, 0.71), (0.12, 0.7), (0.28, 0.77), (0.45, 0.775), (0.62, 0.73), (0.78, 0.6), (0.9, 0.4), (0.99, 0.0)], Z)
    back = h2_curve([(-0.97, 0.0), (-0.9, 0.05), (-0.75, 0.16), (-0.6, 0.26), (-0.45, 0.42), (-0.3, 0.7), (-0.12, 0.86), (0.1, 0.93), (0.35, 0.95),
                     (0.58, 0.88), (0.76, 0.7), (0.9, 0.42), (0.99, 0.0)], Z)
    # the section: squarer low on the face (a jaw), rounder over the skull
    power = h2_curve([(-0.97, 0.9), (-0.75, 0.8), (-0.45, 0.84), (-0.1, 0.92), (0.3, 1.0), (0.99, 1.0)], Z)
    s, c = np.sin(T), np.cos(T)
    X = width * np.sign(s) * np.abs(s) ** power
    depth = np.where(c >= 0, front, back)
    Y = 0.08 - depth * np.sign(c) * np.abs(c) ** power
    face = np.clip((-Y - 0.1) * 2.2, 0.0, 1.0)                 # 1 on the face, 0 from the ears back
    ax = np.abs(X)

    def out(amount):                                            # forward is -y
        nonlocal Y
        Y = Y - amount * face
    # brow ridge over each eye, the dip between them, sockets, cheekbones
    out(0.06 * h2_bump(Z, 0.31, 0.055) * h2_bump(ax, 0.3, 0.26))
    out(-0.02 * h2_bump(Z, 0.3, 0.06) * h2_bump(X, 0.0, 0.07))
    socket = h2_bump(ax, 0.3, 0.16) * h2_bump(Z, 0.15, 0.085)
    out(-0.085 * socket)
    out(-0.012 * h2_bump(ax, 0.3, 0.13) * h2_bump(Z, 0.03, 0.035))                       # the crease under the eye
    out(0.04 * h2_bump(ax, 0.46, 0.13) * h2_bump(Z, -0.02, 0.1))
    out(-0.03 * h2_bump(ax, 0.42, 0.13) * h2_bump(Z, -0.36, 0.14))                       # the cheek's hollow
    # the nose: a bridge from the brow, its ridge, the ball of the tip, the wings, and tucked in underneath
    down = np.clip((0.24 - Z) / 0.37, 0.0, 1.0)
    onnose = (Z < 0.3) & (Z > -0.19)
    ridge = h2_bump(X, 0.0, 0.055 + 0.045 * down)
    out((0.03 + 0.145 * down ** 1.35) * ridge * onnose)
    out(0.05 * h2_bump(X, 0.0, 0.09) * h2_bump(Z, -0.12, 0.055))
    out(0.06 * h2_bump(ax, 0.11, 0.045) * h2_bump(Z, -0.135, 0.045))
    out(-0.035 * h2_bump(X, 0.0, 0.1) * h2_bump(Z, -0.215, 0.03))
    # the mouth: the muzzle, lips, the line between them, its corners; the dip and the chin
    out(0.03 * h2_bump(X, 0.0, 0.28) * h2_bump(Z, -0.42, 0.12))
    out(0.036 * h2_bump(X, 0.0, 0.17) * h2_bump(Z, H2_MOUTH_Z + 0.045, 0.032))
    out(-0.01 * h2_bump(X, 0.0, 0.03) * h2_bump(Z, H2_MOUTH_Z + 0.07, 0.022))            # the bow of the upper lip
    out(0.044 * h2_bump(X, 0.0, 0.15) * h2_bump(Z, H2_MOUTH_Z - 0.06, 0.042))
    out(-0.014 * h2_bump(X, 0.0, 0.16) * h2_bump(Z, H2_MOUTH_Z - 0.135, 0.03))           # and the fold under the lower one
    out(-0.03 * h2_bump(X, 0.0, 0.22) * h2_bump(Z, H2_MOUTH_Z, 0.012))
    out(-0.02 * h2_bump(ax, 0.2, 0.035) * h2_bump(Z, H2_MOUTH_Z, 0.03))
    out(-0.012 * h2_bump(ax, 0.2, 0.04) * h2_bump(Z, -0.3, 0.1))                        # the folds from nose to mouth
    out(-0.008 * h2_bump(X, 0.0, 0.025) * h2_bump(Z, -0.27, 0.045))                     # the groove under the nose
    out(0.045 * h2_bump(X, 0.0, 0.2) * h2_bump(Z, -0.78, 0.09))
    # the jaw's corners, the temples, a flat-topped haircut
    X = X * (1.0 + 0.06 * h2_bump(Z, -0.5, 0.14) * np.clip(1.0 - np.abs(Y + 0.1) * 2.0, 0.0, 1.0))
    X = X * (1.0 - 0.035 * h2_bump(Z, 0.36, 0.14) * h2_bump(Y, -0.42, 0.25))
    # hair: short, flat on top, faded down the sides and the back; the hairline squared off at the temples
    hairline = 0.6 - 0.14 * np.clip(ax / 0.55, 0.0, 1.0) ** 3                              # across the forehead
    side = np.clip((Y + 0.28) / 0.3, 0.0, 1.0)                                              # 0 on the face, 1 by the ear and behind
    hairline = hairline * (1.0 - side) + (0.1 - 0.5 * np.clip((Y - 0.1) / 0.7, 0.0, 1.0)) * side
    hair = np.clip((Z - hairline) / 0.07, 0.0, 1.0)
    crop = np.clip((Z - hairline) / 0.45, 0.0, 1.0)                                         # longest on top
    lift = 0.008 + 0.022 * crop
    R = np.sqrt(X ** 2 + (Y - 0.08) ** 2) + 1e-6
    X = X + hair * lift * X / R
    Y = Y + hair * lift * (Y - 0.08) / R
    Zs = Z + hair * 0.03 * crop
    Zs = np.where(hair > 0, np.minimum(Zs, 0.985 + 0.0 * Zs), Zs)
    top = np.clip((Zs - 0.8) / 0.18, 0.0, 1.0) * hair                                       # the flat top: out to a box's edge
    X = X * (1.0 + 0.07 * top)
    Y = 0.08 + (Y - 0.08) * (1.0 + 0.05 * top)
    Zs = np.where(top > 0, np.minimum(Zs, 0.955 + 0.02 * top), Zs)
    verts = np.stack([X, Y, Zs], axis=2)

    # paint: skin with the blood under it, the shade of the sockets, a day's beard, lips, brows, hair
    col = np.tile(np.array(H2_SKIN, dtype=np.float64), (H2_RINGS, H2_SEGS, 1))

    def tint(to, amount):
        nonlocal col
        col = col + (np.array(to, dtype=np.float64) - col) * np.clip(amount, 0.0, 1.0)[..., None]
    tint((0.42, 0.2, 0.16), 0.5 * socket * face)
    tint((0.74, 0.3, 0.22), 0.25 * h2_bump(ax, 0.44, 0.15) * h2_bump(Z, -0.08, 0.15) * face)
    tint((0.74, 0.32, 0.24), 0.22 * h2_bump(X, 0.0, 0.09) * h2_bump(Z, -0.12, 0.07) * face)
    tint((0.5, 0.33, 0.27), 0.25 * h2_bump(Z, 0.45, 0.12) * face)                           # a paler brow
    tint((0.36, 0.2, 0.2), 0.32 * h2_bump(ax, 0.3, 0.12) * h2_bump(Z, 0.035, 0.04) * face)   # tired under the eyes
    tint((0.3, 0.16, 0.13), 0.35 * h2_bump(ax, 0.3, 0.15) * h2_bump(Z, 0.235, 0.022) * face) # the fold of the upper lid
    mottle = np.sin(X * 23.0 + Z * 17.0) * np.sin(Y * 19.0 - Z * 29.0) + 0.6 * np.sin(X * 61.0 - Z * 47.0) * np.sin(Y * 53.0 + Z * 71.0)
    tint((0.7, 0.36, 0.28), 0.07 * np.clip(mottle, 0.0, 1.0))                               # skin is never one colour
    tint((0.48, 0.33, 0.25), 0.08 * np.clip(-mottle, 0.0, 1.0))
    tint((0.44, 0.25, 0.2), 0.22 * h2_bump(ax, 0.19, 0.04) * h2_bump(Z, -0.3, 0.1) * face)   # the folds from nose to mouth, shaded
    for k in range(3):                                                                       # lines across the forehead
        tint((0.46, 0.28, 0.22), 0.16 * h2_bump(Z + 0.012 * np.cos(X * 5.0), 0.43 + k * 0.045, 0.006) * h2_bump(X, 0.0, 0.3) * face)
    beard = np.clip((-Z - 0.2) / 0.22, 0.0, 1.0) * np.clip((-Y + 0.25) * 1.3, 0.0, 1.0) * (1.0 - h2_bump(X, 0.0, 0.17) * h2_bump(Z, H2_MOUTH_Z, 0.065))
    tint((0.27, 0.23, 0.22), 0.4 * beard)
    lip = h2_bump(X, 0.0, 0.18) * np.maximum(h2_bump(Z, H2_MOUTH_Z + 0.038, 0.03), h2_bump(Z, H2_MOUTH_Z - 0.05, 0.036)) * face
    tint((0.5, 0.22, 0.2), 0.75 * lip)
    tint((0.1, 0.03, 0.03), 0.75 * h2_bump(X, 0.0, 0.2) * h2_bump(Z, H2_MOUTH_Z, 0.007) * face)
    tint((0.2, 0.1, 0.08), 0.5 * h2_bump(ax, 0.1, 0.035) * h2_bump(Z, -0.175, 0.02) * face)  # nostrils
    # brows: thick by the nose, arching over the eye, thinning to nothing at the temple; hairs, not a bar
    along = np.clip((ax - 0.09) / 0.47, 0.0, 1.0)
    arch = 0.3 + 0.055 * np.sin(along * 2.4) - 0.03 * along ** 3
    brow = h2_bump(Z, arch + 0.025, 0.046 - 0.02 * along) * np.clip(along / 0.08, 0.0, 1.0) * np.clip((1.0 - along) / 0.2, 0.0, 1.0) * face
    tint(tuple(c * 0.36 for c in H2_HAIR), 1.9 * brow)
    tint((0.28, 0.15, 0.12), 0.5 * np.clip((-Z - 0.84) / 0.1, 0.0, 1.0))
    grain = np.sin(X * 91.0 + Z * 57.0) * np.sin(Y * 73.0 - Z * 113.0)
    shade = 0.85 + 0.25 * crop + 0.06 * grain
    tint((0.3, 0.2, 0.14), 0.35 * np.clip((Z - hairline + 0.1) / 0.1, 0.0, 1.0) * (1.0 - hair))   # the shaved edge under the hair
    col = col * (1.0 - hair[..., None]) + np.array(H2_HAIR)[None, None, :] * shade[..., None] * hair[..., None]

    # the jaw swings: below the mouth's line, most at the front; brows lift: about each brow
    below = Z < H2_MOUTH_Z - 1e-6
    jaw = np.where(below, np.clip(0.4 + (H2_MOUTH_Z - Z) / 0.12, 0.0, 1.0) * np.clip((0.1 - Y) / 0.5, 0.0, 1.0), 0.0)
    weights = {'jaw': jaw}
    for name, sx in (('brow_l', 1.0), ('brow_r', -1.0)):
        weights[name] = 0.85 * h2_bump(X, sx * 0.3, 0.2) * h2_bump(Z, 0.34, 0.07) * face * (1.0 - hair)
    return verts, col, weights, zs


def h2_mesh(name='Head2'):
    """The head as an object: a grid of quads closed at the chin and the crown, painted (alpha 1:
    skin, the game may draw blood on it), cut along the mouth, with its vertex groups."""
    verts, col, weights, zs = h2_build()
    rings, segs = verts.shape[0], verts.shape[1]
    bm = bmesh.new()
    grid = [[bm.verts.new(verts[r, s]) for s in range(segs)] for r in range(rings)]
    mouth_ring = int(np.argmin(np.abs(zs - H2_MOUTH_Z)))
    lower = {}                                                  # the mouth's own lower lip: a second row of vertices on its line
    for s in range(segs):
        x, y, _ = verts[mouth_ring, s]
        if y < 0 and abs(x) < 0.185:
            lower[s] = bm.verts.new(verts[mouth_ring, s])
    for r in range(rings - 1):
        for s in range(segs):
            s2 = (s + 1) % segs
            a, b = grid[r][s], grid[r][s2]
            c, d = grid[r + 1][s2], grid[r + 1][s]
            if r + 1 == mouth_ring:                             # the quads under the mouth hang from the lower lip
                c = lower.get(s2, c)
                d = lower.get(s, d)
            bm.faces.new((a, b, c, d))
    bm.faces.new([grid[0][s] for s in range(segs)][::-1])       # under the chin (the neck hides it)
    bm.faces.new([grid[rings - 1][s] for s in range(segs)])
    bm.normal_update()
    mesh = bpy.data.meshes.new(name)
    where = {}
    for r in range(rings):
        for s in range(segs):
            where[grid[r][s].index if grid[r][s].index >= 0 else id(grid[r][s])] = (r, s)
    bm.verts.index_update()
    where = {grid[r][s].index: (r, s) for r in range(rings) for s in range(segs)}
    for s, v in lower.items():
        where[v.index] = (mouth_ring, s)
    index_of = dict(where)
    lower_index = {v.index for v in lower.values()}
    bm.to_mesh(mesh)
    bm.free()
    for poly in mesh.polygons:
        poly.use_smooth = True
    attr = mesh.color_attributes.new('Col', 'BYTE_COLOR', 'CORNER')
    for loop in mesh.loops:
        r, s = index_of[loop.vertex_index]
        c = np.clip(col[r, s], 0.0, 1.0) ** (1.0 / 2.2)
        attr.data[loop.index].color_srgb = (c[0], c[1], c[2], 1.0)
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    groups = {name_: obj.vertex_groups.new(name=name_) for name_ in ('head', 'jaw', 'brow_l', 'brow_r')}
    for index, (r, s) in index_of.items():
        jaw = float(weights['jaw'][r, s])
        if index in lower_index:
            jaw = 0.92
        elif r == mouth_ring:
            jaw = 0.0 if s in lower else jaw
        brow_l, brow_r = float(weights['brow_l'][r, s]), float(weights['brow_r'][r, s])
        head = max(1.0 - jaw - brow_l - brow_r, 0.0)
        for name_, w in (('head', head), ('jaw', jaw), ('brow_l', brow_l), ('brow_r', brow_r)):
            if w > 0.001:
                groups[name_].add([index], w, 'REPLACE')
    return obj


def make_face_rig():
    clear_scene()
    pieces = []

    def part(obj, color, bone, skin=False):
        """Bakes the object, paints it one colour (as it should look) and binds it to one bone.
        skin: the game may draw blood on it (vertex alpha 1)."""
        bpy.context.view_layer.objects.active = obj
        bpy.ops.object.select_all(action='DESELECT')
        obj.select_set(True)
        if obj.modifiers:
            bpy.ops.object.convert(target='MESH')
        bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
        obj.data.materials.clear()
        seen = tuple(max(c, 0.0) ** (1.0 / 2.2) for c in color)
        attr = obj.data.color_attributes.new('Col', 'BYTE_COLOR', 'CORNER')
        for item in attr.data:
            item.color_srgb = (seen[0], seen[1], seen[2], 1.0 if skin else 0.0)
        group = obj.vertex_groups.new(name=bone)
        group.add([v.index for v in obj.data.vertices], 1.0, 'REPLACE')
        pieces.append(obj)
        return obj
    dummy = material((1, 1, 1))
    pieces.append(h2_mesh('HeadSkin'))
    ear_skin = lerp(H2_SKIN, (0.6, 0.2, 0.15), 0.18)
    for sx in (-1, 1):
        # an ear: the shell, its rim, and the dark of it
        part(blob((sx * 0.705, 0.16, 0.06), (0.045, 0.12, 0.19), dummy, None, rot=(0.12, sx * 0.1, sx * 0.3)), ear_skin, 'head', skin=True)
        part(blob((sx * 0.74, 0.17, 0.09), (0.03, 0.1, 0.16), dummy, None, rot=(0.12, sx * 0.1, sx * 0.3)), lerp(ear_skin, H2_SKIN, 0.5), 'head', skin=True)
        part(blob((sx * 0.745, 0.13, 0.05), (0.02, 0.05, 0.08), dummy, None, segments=12, rings=8), lerp(ear_skin, DARK, 0.6), 'head')
    # the neck: thick, leaning forward a little, with the muscles from behind the ears to the collar
    bpy.ops.mesh.primitive_cone_add(vertices=24, radius1=0.56, radius2=0.44, depth=1.0, location=(0, 0.22, -0.98), rotation=(math.radians(-6), 0, 0))
    part(smooth(bpy.context.active_object, dummy, None), lerp(H2_SKIN, DARK, 0.22), 'root', skin=True)
    for sx in (-1, 1):
        bpy.ops.mesh.primitive_cone_add(vertices=12, radius1=0.5, radius2=0.2, depth=1.1, location=(sx * 0.62, 0.3, -1.22),
                                        rotation=(0, math.radians(sx * 62), 0))
        part(smooth(bpy.context.active_object, dummy, None), ARMOR_DARK, 'root')                          # the shoulders' slope
    part(blob((0, -0.19, -1.06), (0.07, 0.06, 0.09), dummy, None, segments=12, rings=8), lerp(H2_SKIN, DARK, 0.18), 'root', skin=True)   # the throat
    for loc, size, color in (((0, 0.14, -1.9), (2.9, 1.25, 0.9), ARMOR), ((0, 0.12, -1.44), (1.5, 1.3, 0.3), ARMOR_DARK), ((0, -0.42, -1.72), (0.9, 0.22, 0.44), ARMOR_DARK)):
        bpy.ops.mesh.primitive_cube_add(size=1.0, location=loc)
        piece = bpy.context.active_object
        piece.scale = size
        bevel = piece.modifiers.new('bevel', 'BEVEL')
        bevel.width = 0.09
        bevel.segments = 3
        part(smooth(piece, dummy, None), color, 'root')
    lid_skin = lerp(H2_SKIN, (0.42, 0.2, 0.16), 0.35)
    for name, sx in (('l', 1), ('r', -1)):
        centre = Vector((sx * 0.3, EYE_Y, 0.15))
        part(blob(centre, (0.135, 0.105, 0.1), dummy, None), lerp(WHITE, (0.8, 0.62, 0.58), 0.25), 'eye_' + name)
        part(blob(centre + Vector((sx * 0.014, -0.082, 0)), (0.066, 0.024, 0.066), dummy, None, segments=20, rings=10), lerp(IRIS, DARK, 0.55), 'eye_' + name)   # the iris' dark rim
        part(blob(centre + Vector((sx * 0.014, -0.086, 0)), (0.057, 0.024, 0.057), dummy, None, segments=20, rings=10), IRIS, 'eye_' + name)
        part(blob(centre + Vector((sx * 0.014, -0.102, 0)), (0.026, 0.014, 0.026), dummy, None, segments=12, rings=8), DARK, 'eye_' + name)
        part(blob(centre + Vector((sx * 0.026, -0.108, 0.016)), (0.008, 0.005, 0.008), dummy, None, segments=8, rings=6), WHITE, 'eye_' + name)       # a light in it
        # lids: thin shells over the ball, the upper one moving
        part(blob(centre + Vector((0, -0.014, 0.1)), (0.165, 0.112, 0.062), dummy, None, rot=(0, sx * -0.1, 0)), lid_skin, 'lid_' + name, skin=True)
        part(blob(centre + Vector((0, -0.02, 0.078)), (0.15, 0.1, 0.045), dummy, None, rot=(0, sx * -0.1, 0)), lerp(lid_skin, DARK, 0.75), 'lid_' + name)   # lashes
        part(blob(centre + Vector((0, 0.004, -0.118)), (0.16, 0.1, 0.05), dummy, None, rot=(0, sx * 0.06, 0)), lerp(H2_SKIN, lid_skin, 0.45), 'head', skin=True)
        part(blob(centre + Vector((sx * -0.125, 0.03, -0.01)), (0.03, 0.05, 0.028), dummy, None, segments=10, rings=6), (0.62, 0.3, 0.28), 'head')          # the inner corner
    mouth_y, mouth_z, width = -0.72, H2_MOUTH_Z, 0.17
    part(blob((0, mouth_y + 0.2, mouth_z - 0.05), (width * 0.9, 0.07, 0.09), dummy, None, segments=16, rings=8), DARK, 'head')        # the mouth's dark
    part(blob((0, mouth_y + 0.13, mouth_z - 0.02), (width * 0.8, 0.04, 0.026), dummy, None, segments=16, rings=8), WHITE, 'head')   # upper teeth
    part(blob((0, mouth_y + 0.13, mouth_z - 0.05), (width * 0.76, 0.04, 0.026), dummy, None, segments=16, rings=8), WHITE, 'jaw')    # lower teeth

    bpy.ops.object.select_all(action='DESELECT')
    for obj in pieces:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = pieces[0]
    bpy.ops.object.join()
    body = bpy.context.active_object
    body.name = body.data.name = 'FaceRig'
    data = bpy.data.armatures.new('Armature')
    arm = bpy.data.objects.new('Armature', data)
    bpy.context.scene.collection.objects.link(arm)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.mode_set(mode='EDIT')
    for name, (head_at, tail_at, parent) in FACE_BONES.items():
        bone = data.edit_bones.new(name)
        bone.head, bone.tail = head_at, tail_at
        if parent:
            bone.parent = data.edit_bones[parent]
    bpy.ops.object.mode_set(mode='OBJECT')
    body.parent = arm
    body.modifiers.new('Armature', 'ARMATURE').object = arm
    # one action, so the importer makes the skeleton's animation: the game poses the bones itself
    arm.animation_data_create()
    action = bpy.data.actions.new('Idle')
    arm.animation_data.action = action
    for frame in (1, 30):
        for pbone in arm.pose.bones:
            pbone.rotation_mode = 'QUATERNION'
            pbone.keyframe_insert('rotation_quaternion', frame=frame)
    scene = bpy.context.scene
    scene.render.fps = 30
    scene.frame_start, scene.frame_end = 1, 30
    bpy.ops.object.select_all(action='DESELECT')
    arm.select_set(True)
    body.select_set(True)
    bpy.context.view_layer.objects.active = arm
    models = os.path.join(OUT, 'Models')
    os.makedirs(models, exist_ok=True)
    bpy.ops.export_scene.fbx(
        filepath=os.path.join(models, 'FaceRig.fbx'), use_selection=True, object_types={'ARMATURE', 'MESH'},
        add_leaf_bones=False, use_armature_deform_only=False, primary_bone_axis='Y', secondary_bone_axis='X',
        mesh_smooth_type='OFF', colors_type='SRGB', use_mesh_modifiers=True,
        bake_anim=True, bake_anim_use_all_bones=True, bake_anim_use_nla_strips=False, bake_anim_use_all_actions=True,
        bake_anim_force_startend_keying=True, bake_anim_step=1.0, bake_anim_simplify_factor=0.0)
    if '--preview' in sys.argv:
        # a look at it without the game: the vertex colours under a studio light
        setup_scene(576, 696, (0, -8, -0.21), (0, 0, -0.21), 2.6)
        scene.render.engine = 'BLENDER_WORKBENCH'
        scene.display.shading.light = 'STUDIO'
        scene.display.shading.color_type = 'VERTEX'
        render(os.path.normpath(os.path.join(HERE, '..', '..', 'Saved', 'facerig.png')))
        scene.camera.location = (-5, -6, -0.21)
        scene.camera.rotation_euler = (Vector((0, 0, -0.21)) - Vector((-5, -6, -0.21))).to_track_quat('-Z', 'Y').to_euler()
        render(os.path.normpath(os.path.join(HERE, '..', '..', 'Saved', 'facerig2.png')))
    print('art98: wrote FaceRig.fbx: %d triangles, %d bones' % (sum(len(p.vertices) - 2 for p in body.data.polygons), len(arm.data.bones)))


os.makedirs(TMP, exist_ok=True)
if '--rig-only' in sys.argv:
    make_face_rig()
else:
    if '--signs-only' not in sys.argv:
        make_faces()
        make_hero()
        make_face_rig()
    make_signs()
for name in os.listdir(TMP):
    os.remove(os.path.join(TMP, name))
os.rmdir(TMP)
print('art98: wrote faces98.png (%d faces), hero98.png and signs98.png (%d signs) to %s' % (len(FACES), len(SIGNS), OUT))
