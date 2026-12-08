"""Render the 2D art the Unreal prototype's interface needs, straight from the 3D assets.

Run:  blender -b --factory-startup --python assets/props/_build/icons.py -- <out_dir> <font.ttf>

  icons/T_Icon_<Name>.png   96 px pixel-art icons (no anti-aliasing, 1 px dark outline, transparent)
                            for upgrade cards and the HUD: every filling, the toothpick, condiments
                            (props borrowed from the fridge level), pickups and character portraits
  T_Logo.png                the CRAMWICH title, extruded in 3D from the Crumb Pixel font
  T_Minimap.png             orthographic top-down render of the fridge floor (5 px per metre, ceiling hidden;
                            the floor size comes from assets/levels/fridge/stats.json)

Add --minimap-only after the arguments to render just the minimap (after the level changes).
"""
import bpy
import math
import os
import sys
import numpy as np
from mathutils import Vector

argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OUT = os.path.abspath(argv[0] if argv else "ui_art")
FONT = argv[1] if len(argv) > 1 else None
HERE = os.path.dirname(os.path.abspath(__file__))
ASSETS = os.path.abspath(os.path.join(HERE, "..", ".."))
os.makedirs(os.path.join(OUT, "icons"), exist_ok=True)

CHAR = os.path.join(ASSETS, "characters")
LEVEL = os.path.join(ASSETS, "levels", "fridge", "Fridge.blend")
PROPS = os.path.join(ASSETS, "props", "pickups", "Props.blend")

# name -> (blend file, object names or None for every mesh, yaw, pitch)
ICONS = {
    # fillings (each one is a weapon / ability in the prototype)
    "Lettuce": (f"{CHAR}/fillings/lettuce/SM_Filling_Lettuce.blend", None, 25, 50),
    "Tomato": (f"{CHAR}/fillings/tomato/SM_Filling_Tomato.blend", None, 25, 50),
    "Cheese": (f"{CHAR}/fillings/cheese/SM_Filling_Cheese.blend", None, 25, 50),
    "Pickle": (f"{CHAR}/fillings/pickle/SM_Filling_Pickle.blend", None, 25, 50),
    "Ham": (f"{CHAR}/fillings/ham/SM_Filling_Ham.blend", None, 25, 50),
    "Butter": (f"{CHAR}/fillings/butter/SM_Filling_Butter.blend", None, 25, 50),
    "Toothpick": (PROPS, ["SM_Toothpick"], 35, 35),
    # condiments (stat upgrades), borrowed from the fridge level
    "HotSauce": (LEVEL, ["SM_Bottle_HotSauce"], 20, 15),
    "Mustard": (LEVEL, ["SM_Bottle_Mustard"], 20, 15),
    "Ketchup": (LEVEL, ["SM_Bottle_Ketchup_01"], 20, 15),
    "Juice": (LEVEL, ["SM_Bottle_Juice"], 20, 15),
    "Cookie": (LEVEL, ["SM_Cookie"], 20, 55),
    "Grapes": (LEVEL, ["SM_Grapes"], 20, 20),
    "GoldCap": (LEVEL, ["SM_BottleCap_Gold"], 20, 50),
    "IceCube": (LEVEL, ["SM_IceCube_A_01"], 30, 30),
    "Egg": (LEVEL, ["SM_CrackedEgg"], 20, 50),
    "Cheddar": (LEVEL, ["SM_CheddarBlock"], 30, 30),
    "Chopsticks": (LEVEL, ["SM_Chopsticks"], 30, 45),
    "Jello": (LEVEL, ["SM_JelloPad_Red"], 20, 30),
    "Carrot": (LEVEL, ["SM_CarrotLog"], 30, 40),
    "Milk": (LEVEL, ["SM_MilkCarton"], 30, 25),
    "Cracker": (LEVEL, ["SM_CrackerStairs"], 40, 30),
    "Pizza": (LEVEL, ["SM_PizzaSlice_Ramp"], 20, 40),
    "Lunchbox": (LEVEL, ["SM_Lunchbox_01"], 25, 25),
    "DeliCounter": (LEVEL, ["SM_DeliCounter"], 25, 20),
    # pickups
    "Crumb": (PROPS, ["SM_Crumb"], 30, 35),
    "Crouton": (PROPS, ["SM_Crouton"], 30, 35),
    "TipCoin": (PROPS, ["SM_TipCoin"], 25, 10),
    "JamPacket": (PROPS, ["SM_JamPacket"], 25, 45),
    "Magnet": (PROPS, ["SM_Magnet"], 25, 15),
    # portraits
    "Toast": (f"{CHAR}/toast/Toast.blend", None, 20, 10),
    "PickleEnemy": (f"{CHAR}/pickle/Pickle.blend", None, 20, 10),
    "SodaCan": (f"{CHAR}/soda_can/SodaCan.blend", None, 20, 10),
    "ClubSandwich": (f"{CHAR}/club_sandwich/ClubSandwich.blend", None, 20, 10),
}


def clear():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def setup_render(w, h, aa=False):
    sc = bpy.context.scene
    sc.render.engine = 'BLENDER_EEVEE'
    sc.render.resolution_x, sc.render.resolution_y = w, h
    sc.render.resolution_percentage = 100
    sc.render.film_transparent = True
    sc.render.filter_size = 1.5 if aa else 0.01
    sc.view_settings.view_transform = 'Standard'
    sc.render.image_settings.file_format = 'PNG'
    sc.render.image_settings.color_mode = 'RGBA'
    try:
        sc.eevee.taa_render_samples = 16 if aa else 1
    except Exception:
        pass
    world = bpy.data.worlds.new("W")
    world.use_nodes = True
    bg = world.node_tree.nodes["Background"]
    bg.inputs["Color"].default_value = (0.55, 0.62, 0.72, 1)
    bg.inputs["Strength"].default_value = 0.9
    sc.world = world
    sun = bpy.data.objects.new("Sun", bpy.data.lights.new("Sun", 'SUN'))
    sun.data.energy = 3.2
    sun.rotation_euler = (math.radians(40), math.radians(-25), math.radians(-35))
    sc.collection.objects.link(sun)
    return sc


def append(path, names):
    with bpy.data.libraries.load(path, link=False) as (src, dst):
        dst.objects = [n for n in src.objects if names is None or n in names]
    objs = []
    for o in dst.objects:
        if o is None:
            continue
        bpy.context.scene.collection.objects.link(o)
        objs.append(o)
    return objs


def frame(objs, yaw, pitch, pad=1.18):
    meshes = [o for o in objs if o.type == 'MESH']
    arm = next((o for o in objs if o.type == 'ARMATURE'), None)
    if arm:
        arm.animation_data_clear() if arm.animation_data else None
        for pb in arm.pose.bones:
            pb.location, pb.rotation_quaternion, pb.scale = (0, 0, 0), (1, 0, 0, 0), (1, 1, 1)
            pb.rotation_euler = (0, 0, 0)
    bpy.context.view_layer.update()
    dg = bpy.context.evaluated_depsgraph_get()
    pts = []
    for o in meshes:
        ev = o.evaluated_get(dg)
        me = ev.to_mesh()
        pts += [ev.matrix_world @ v.co for v in me.vertices]
        ev.to_mesh_clear()
    lo = Vector((min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts)))
    hi = Vector((max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts)))
    centre = (lo + hi) / 2
    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
    bpy.context.scene.collection.objects.link(cam)
    cam.data.type = 'ORTHO'
    # camera looks at the object from the front (-Y), rotated by yaw, tilted down by pitch
    y, p = math.radians(yaw), math.radians(pitch)
    d = Vector((math.sin(y) * math.cos(p), -math.cos(y) * math.cos(p), math.sin(p)))
    cam.location = centre + d * 50
    cam.rotation_euler = (-d).to_track_quat('-Z', 'Y').to_euler()
    cam.data.clip_end = 200
    bpy.context.view_layer.update()
    # fit: project the bounding points onto the camera plane
    inv = cam.matrix_world.inverted()
    loc = [inv @ q for q in pts]
    w = max(q.x for q in loc) - min(q.x for q in loc)
    h = max(q.y for q in loc) - min(q.y for q in loc)
    cx = (max(q.x for q in loc) + min(q.x for q in loc)) / 2
    cy = (max(q.y for q in loc) + min(q.y for q in loc)) / 2
    cam.location = cam.matrix_world @ Vector((cx, cy, 0))
    cam.data.ortho_scale = max(w, h) * pad
    bpy.context.scene.camera = cam


def outline(path, color=(0.07, 0.05, 0.10)):
    img = bpy.data.images.load(path)
    w, h = img.size
    px = np.array(img.pixels[:], dtype=np.float32).reshape(h, w, 4)
    a = px[..., 3] > 0.5
    px[..., 3] = np.where(a, 1.0, 0.0)
    grown = a.copy()
    for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        grown |= np.roll(np.roll(a, dx, axis=1), dy, axis=0)
    ring = grown & ~a
    px[ring] = (*color, 1.0)
    img.pixels.foreach_set(px.ravel())
    img.filepath_raw = path
    img.save()


def render_icons():
    for name, (path, names, yaw, pitch) in ICONS.items():
        clear()
        setup_render(96, 96)
        objs = append(path, names)
        if not objs:
            print("ICON MISSING", name)
            continue
        for o in objs:
            if o.type == 'EMPTY':
                o.hide_render = True
        frame(objs, yaw, pitch)
        fp = os.path.join(OUT, "icons", f"T_Icon_{name}.png")
        bpy.context.scene.render.filepath = fp
        bpy.ops.render.render(write_still=True)
        outline(fp)
        print("ICON", name)


def render_logo():
    """CRAMWICH built from the font's own pixels as voxels: yellow face fading to orange, dark outline."""
    clear()
    sc = setup_render(1600, 440, aa=True)
    sys.path.insert(0, os.path.join(ASSETS, "..", "CramwichGame", "Tools"))
    import make_pixel_font as F
    import bmesh
    word = "CRAMWICH"
    bm = bmesh.new()
    col = bm.loops.layers.color.new("Col")
    s, depth, gap = 1.0, 1.6, 1
    x0 = 0
    cells = set()
    for i, ch in enumerate(word):
        bits = F.bold(F.G[ch], ch)
        lift = (1 if i % 2 else 0)  # letters bob up and down a little
        for r, row in enumerate(bits):
            for c, on in enumerate(row):
                if on:
                    cells.add((x0 + c, 6 - r + lift))
        x0 += len(bits[0]) + gap
    top_row = max(y for _, y in cells)

    def shade(y, face):
        t = y / max(top_row, 1)
        front = (1.0, 0.62 + 0.30 * t, 0.10 + 0.18 * t, 1)
        if face == "front":
            return front
        if face == "top":
            return (1.0, 0.95, 0.55, 1)
        return (0.78, 0.30, 0.05, 1)
    for (x, y) in cells:
        def quad(pts, face):
            vs = [bm.verts.new(p) for p in pts]
            f = bm.faces.new(vs)
            for l in f.loops:
                l[col] = shade(y, face)
        X, Y = x * s, y * s
        # front (-Y in Blender = towards the camera), back, and the four sides where there is no neighbour
        quad([(X, 0, Y), (X + s, 0, Y), (X + s, 0, Y + s), (X, 0, Y + s)], "front")
        quad([(X, depth, Y), (X, depth, Y + s), (X + s, depth, Y + s), (X + s, depth, Y)], "side")
        if (x, y + 1) not in cells:
            quad([(X, 0, Y + s), (X + s, 0, Y + s), (X + s, depth, Y + s), (X, depth, Y + s)], "top")
        if (x, y - 1) not in cells:
            quad([(X, 0, Y), (X, depth, Y), (X + s, depth, Y), (X + s, 0, Y)], "side")
        if (x - 1, y) not in cells:
            quad([(X, 0, Y), (X, 0, Y + s), (X, depth, Y + s), (X, depth, Y)], "side")
        if (x + 1, y) not in cells:
            quad([(X + s, 0, Y), (X + s, depth, Y), (X + s, depth, Y + s), (X + s, 0, Y + s)], "side")
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-4)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new("Logo")
    bm.to_mesh(me)
    bm.free()
    ob = bpy.data.objects.new("Logo", me)
    sc.collection.objects.link(ob)
    w = x0 - gap
    ob.location = (-w * s / 2, 0, -(top_row + 1) * s / 2)
    m = bpy.data.materials.new("LogoMat")
    m.use_nodes = True
    nt = m.node_tree
    bsdf = nt.nodes["Principled BSDF"]
    vc = nt.nodes.new("ShaderNodeVertexColor")
    vc.layer_name = "Col"
    nt.links.new(vc.outputs["Color"], bsdf.inputs["Base Color"])
    nt.links.new(vc.outputs["Color"], bsdf.inputs["Emission Color"])
    bsdf.inputs["Emission Strength"].default_value = 0.55
    bsdf.inputs["Roughness"].default_value = 0.6
    me.materials.append(m)
    dark = bpy.data.materials.new("Outline")
    dark.use_nodes = True
    dark.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.04, 0.02, 0.05, 1)
    dark.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = 1.0
    dark.use_backface_culling = True
    me.materials.append(dark)
    sol = ob.modifiers.new("Outline", 'SOLIDIFY')
    sol.thickness = 0.45
    sol.offset = 1.0
    sol.use_flip_normals = True
    sol.use_rim = False
    sol.material_offset = 1
    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
    sc.collection.objects.link(cam)
    cam.data.type = 'ORTHO'
    cam.data.ortho_scale = w * s * 1.08
    cam.location = (w * s * 0.06, -60, 4.0)
    cam.rotation_euler = (math.radians(86), 0, math.radians(4))
    sc.camera = cam
    sc.render.filepath = os.path.join(OUT, "T_Logo.png")
    bpy.ops.render.render(write_still=True)
    print("LOGO")


def render_minimap():
    bpy.ops.wm.open_mainfile(filepath=LEVEL)
    sc = bpy.context.scene
    for o in sc.objects:
        if o.name in ("SM_GlassShelf", "SM_UpperShelf_Groceries", "SM_Fridge_Vent", "SM_FridgeLamp",
                      "SM_DoorBin_High", "SM_Fridge_ShelfRails") or o.type == 'EMPTY':
            o.hide_render = True
    for o in [o for o in sc.objects if o.type in ('CAMERA', 'LIGHT')]:
        bpy.data.objects.remove(o)
    sc.render.engine = 'BLENDER_EEVEE'
    import json
    with open(os.path.join(os.path.dirname(LEVEL), "stats.json")) as f:
        fw, fd, fh = json.load(f)["size_m"]
    sc.render.resolution_x, sc.render.resolution_y = int(round(fw * 5)), int(round(fd * 5))
    sc.render.resolution_percentage = 100
    sc.render.film_transparent = False
    sc.render.filter_size = 0.01
    sc.view_settings.view_transform = 'Standard'
    world = bpy.data.worlds.new("W")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.8, 0.85, 0.9, 1)
    world.node_tree.nodes["Background"].inputs["Strength"].default_value = 1.0
    sc.world = world
    sun = bpy.data.objects.new("Sun", bpy.data.lights.new("Sun", 'SUN'))
    sun.data.energy = 2.0
    sun.rotation_euler = (math.radians(20), math.radians(10), 0)
    sc.collection.objects.link(sun)
    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
    sc.collection.objects.link(cam)
    cam.data.type = 'ORTHO'
    cam.data.ortho_scale = max(fw, fd)
    cam.data.clip_end = 200
    cam.location = (0, 0, fh - 2.5)
    cam.rotation_euler = (0, 0, 0)
    sc.camera = cam
    sc.render.filepath = os.path.join(OUT, "T_Minimap.png")
    bpy.ops.render.render(write_still=True)
    print("MINIMAP")


if "--minimap-only" not in sys.argv:
    if "--logo-only" not in sys.argv:
        render_icons()
    if FONT:
        render_logo()
render_minimap()
