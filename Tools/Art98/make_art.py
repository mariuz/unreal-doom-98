# The '98 front end's art, made with Blender (docs/Doom98.md): a low-poly marine's head, modelled
# here from primitives, rendered once per face state of Doom's status bar and packed into an atlas,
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


def build_marine(kind, bracket, side):
    """The marine facing -Y (towards the camera). Returns the head's pivot."""
    hurt = bracket / 4.0
    skin = lerp(SKIN, SKIN_PALE, hurt * (1.0 if kind != 'dead' else 1.3))
    bpy.ops.object.empty_add(location=(0, 0, 0))
    head = bpy.context.active_object

    # the body stays put: neck, collar, shoulders
    tube((0, 0.05, -1.15), 0.42, 0.7, lerp(skin, DARK, 0.15), None)
    tube((0, 0.05, -1.62), 0.86, 0.42, ARMOR, None, sides=10)
    box((0, 0.1, -2.1), (2.6, 1.1, 0.8), ARMOR, None)
    box((0, -0.42, -1.95), (0.9, 0.2, 0.5), ARMOR_DARK, None)

    # the head
    ball((0, 0, 0.05), (0.78, 0.86, 0.98), skin, head)
    box((0, -0.12, -0.6), (1.06, 1.1, 0.62), skin, head)                 # jaw
    box((0, -0.62, -0.84), (0.6, 0.3, 0.22), skin, head)                  # chin
    box((0, -0.86, -0.12), (0.2, 0.3, 0.42), lerp(skin, DARK, 0.08), head, rot=(math.radians(-18), 0, 0))  # nose
    for sx in (-1, 1):
        ball((sx * 0.8, 0.05, -0.05), (0.1, 0.16, 0.24), lerp(skin, DARK, 0.1), head, subdivisions=1)     # ears
    # hair: a flat top, the skull's cap pushed out
    hair = ball((0, 0.03, 0.09), (0.82, 0.9, 1.0), HAIR, head)
    bm = bmesh.new()
    bm.from_mesh(hair.data)
    doomed = [v for v in bm.verts if not (v.co.z > 0.42 or (v.co.y > 0.25 and v.co.z > -0.25))]
    bmesh.ops.delete(bm, geom=doomed, context='VERTS')
    for v in bm.verts:
        if v.co.z > 0.8:
            v.co.z = 0.86        # the flat top
    bm.to_mesh(hair.data)
    bm.free()

    # eyes
    look = side if kind == 'look' else 0
    closed = kind == 'dead'
    wide = kind == 'ouch'
    for sx in (-1, 1):
        if closed:
            box((sx * 0.3, -0.8, 0.12), (0.26, 0.05, 0.035), DARK, head)
        else:
            h = 0.12 if wide else 0.085 if kind in ('kill', 'grin') else 0.1
            ball((sx * 0.3, -0.74, 0.14), (0.17, 0.08, h), WHITE, head, subdivisions=2)
            if kind == 'god':
                ball((sx * 0.3, -0.8, 0.14), (0.12, 0.06, 0.09), GOLD, head, subdivisions=1, emission=3.0)
            else:
                ball((sx * 0.3 - look * 0.07, -0.8, 0.14), (0.075, 0.05, 0.075), IRIS, head, subdivisions=1)
                ball((sx * 0.3 - look * 0.075, -0.84, 0.14), (0.035, 0.03, 0.035), DARK, head, subdivisions=1)
        # brows: level, raised for ouch, pulled down in the middle when angry
        tilt = {'kill': 24, 'grin': 18, 'ouch': -14, 'turn': 8, 'god': 10}.get(kind, 0) + bracket * 2
        lift = 0.07 if wide else 0.0
        box((sx * 0.3, -0.8, 0.33 + lift), (0.3, 0.1, 0.07), HAIR, head, rot=(0, math.radians(sx * tilt), 0))

    # mouth
    if kind == 'ouch':
        box((0, -0.8, -0.52), (0.26, 0.1, 0.26), DARK, head)
        box((0, -0.82, -0.42), (0.2, 0.08, 0.05), WHITE, head)
    elif kind == 'grin':
        box((0, -0.8, -0.5), (0.5, 0.1, 0.16), DARK, head)
        box((0, -0.83, -0.5), (0.44, 0.08, 0.1), WHITE, head)
        for sx in (-1, 1):
            box((sx * 0.28, -0.8, -0.44), (0.1, 0.1, 0.05), DARK, head, rot=(0, math.radians(sx * -30), 0))
    elif kind == 'kill':
        box((0, -0.8, -0.52), (0.42, 0.1, 0.17), DARK, head)
        box((0, -0.83, -0.52), (0.36, 0.08, 0.11), WHITE, head)
        box((0, -0.85, -0.52), (0.38, 0.06, 0.02), DARK, head)
    elif kind == 'dead':
        box((0.03, -0.8, -0.54), (0.24, 0.1, 0.1), DARK, head, rot=(0, math.radians(8), 0))
    else:
        box((0, -0.8, -0.52), (0.32, 0.1, 0.045 + 0.01 * bracket), DARK, head)
        if bracket >= 2:
            for sx in (-1, 1):   # a grimace as he gets hurt
                box((sx * 0.19, -0.8, -0.545), (0.08, 0.1, 0.04), DARK, head, rot=(0, math.radians(sx * 28), 0))

    # blood: more with every bracket (the same places each time, so the faces animate cleanly)
    wounds = [((-0.34, -0.78, -0.2), (0.11, 0.04, 0.2)), ((0.26, -0.8, 0.52), (0.2, 0.04, 0.09)),
              ((0.42, -0.7, -0.38), (0.12, 0.05, 0.22)), ((-0.1, -0.9, -0.3), (0.07, 0.04, 0.16)),
              ((-0.4, -0.72, 0.5), (0.14, 0.05, 0.2)), ((0.12, -0.82, -0.7), (0.16, 0.04, 0.12)),
              ((0.5, -0.62, 0.1), (0.08, 0.06, 0.26)), ((-0.2, -0.84, 0.3), (0.06, 0.04, 0.22))]
    count = {0: 0, 1: 2, 2: 4, 3: 6, 4: 8}[bracket]
    for loc, scale in wounds[:count]:
        ball(loc, scale, BLOOD, head, subdivisions=1)

    # where he looks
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
    for name, energy, rot, color in (('key', 2.3, (50, 0, -35), (1.0, 0.96, 0.9)), ('fill', 0.7, (70, 0, 60), (0.7, 0.8, 1.0)),
                                     ('rim', 1.0, (-50, 0, 160), (1.0, 0.9, 0.8))):
        light_data = bpy.data.lights.new(name, 'SUN')
        light_data.energy = energy
        light_data.color = color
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


os.makedirs(TMP, exist_ok=True)
if '--signs-only' not in sys.argv:
    make_faces()
    make_hero()
make_signs()
for name in os.listdir(TMP):
    os.remove(os.path.join(TMP, name))
os.rmdir(TMP)
print('art98: wrote faces98.png (%d faces), hero98.png and signs98.png (%d signs) to %s' % (len(FACES), len(SIGNS), OUT))
