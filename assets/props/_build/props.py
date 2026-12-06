"""Gameplay props for the Unreal prototype: pickups, projectiles and effect meshes.

Run:  blender -b --factory-startup --python assets/props/_build/props.py -- <out_dir>

Same retro recipe as the characters: low-poly bmesh parts with tiny pixel textures (nearest filtering).
Each prop is exported as its own FBX (origin at its centre, so it can spin and fly) plus a .blend for
tweaking, and props_manifest.json lists every material with its texture for the Unreal import.

| Mesh                 | Used for                                                     |
|----------------------|--------------------------------------------------------------|
| SM_Crumb             | XP crumb dropped by enemies (tinted per tier in game)         |
| SM_Crouton           | Big XP crumb from elites and bosses                           |
| SM_TipCoin           | Tips: a crimped bottle cap                                    |
| SM_JamPacket         | Heals                                                         |
| SM_Magnet            | Pulls every crumb on the floor to the player                  |
| SM_Toothpick         | The sandwich's thrown toothpick (points along +X)             |
| SM_TomatoSlice       | Tomato lob projectile                                         |
| SM_Splat             | Tomato puddle left on the floor                               |
| SM_Ring              | Shockwaves, pickup radius and lunchbox beacons                |
| SM_Cube              | Debris and spark particles                                    |
| SM_Bubble            | Cheese shield bubble                                          |
"""
import bpy
import bmesh
import json
import math
import os
import random
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "characters", "_build"))
import common as C  # noqa: E402
from mathutils import Vector  # noqa: E402

argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OUT = os.path.abspath(argv[0] if argv else os.path.join(os.path.dirname(__file__), "..", "pickups"))
TEX = os.path.join(OUT, "textures")
os.makedirs(TEX, exist_ok=True)

C.reset_scene()
MATS = {}
MANIFEST = {"props": [], "materials": {}}


def mat(name, w, h, base, paint=None, noise=0.03, rough=0.8, metal=0.0, emit=0.0, alpha=1.0, seed=7):
    t = C.Tex(w, h, base, seed)
    if noise:
        t.noise(noise)
    if paint:
        paint(t)
    img = t.save(TEX, "T_" + name)
    m = C.material("M_" + name, img, rough, metal)
    MATS[name] = m
    MANIFEST["materials"]["M_" + name] = {"texture": "T_" + name + ".png", "rough": rough, "metal": metal,
                                          "alpha": alpha, "emit": emit}
    return m


def rect(t, x0, y0, x1, y1, col):
    t.px[y0:y1, x0:x1] = col


def make_materials():
    mat("Crumb", 16, 16, (0.93, 0.80, 0.55), lambda t: (t.speckle((0.72, 0.50, 0.26), 0.18),
                                                       t.speckle((1.0, 0.92, 0.72), 0.12)), 0.04)
    mat("CrumbCrust", 16, 16, (0.62, 0.36, 0.15), lambda t: t.speckle((0.45, 0.24, 0.09), 0.2), 0.04)
    mat("Crouton", 16, 16, (0.86, 0.60, 0.25), lambda t: (t.speckle((0.62, 0.38, 0.12), 0.25),
                                                         t.speckle((0.98, 0.84, 0.48), 0.1),
                                                         t.speckle((0.25, 0.45, 0.15), 0.03)), 0.05)
    mat("CapGold", 16, 16, (0.98, 0.76, 0.18), lambda t: (t.speckle((1.0, 0.95, 0.6), 0.08),
                                                         t.speckle((0.72, 0.50, 0.08), 0.08)), 0.03,
        rough=0.25, metal=0.85)

    def cap_top(t):
        # a chunky "T" for Tips on the cap face
        rect(t, 4, 11, 12, 13, (0.62, 0.36, 0.04))
        rect(t, 7, 3, 9, 11, (0.62, 0.36, 0.04))
    mat("CapTop", 16, 16, (0.99, 0.82, 0.26), cap_top, 0.02, rough=0.25, metal=0.85)

    def packet(t):
        rect(t, 0, 0, 32, 32, (0.80, 0.08, 0.16))
        rect(t, 0, 12, 32, 20, (0.98, 0.95, 0.88))
        for x in range(3, 30, 6):  # little strawberry dots on the label
            rect(t, x, 15, x + 2, 17, (0.86, 0.10, 0.18))
        rect(t, 0, 0, 32, 2, (0.55, 0.04, 0.10))
        rect(t, 0, 30, 32, 32, (0.55, 0.04, 0.10))
    mat("JamPacket", 32, 32, (0.80, 0.08, 0.16), packet, 0.02, rough=0.3)
    mat("MagnetRed", 16, 16, (0.90, 0.10, 0.10), lambda t: t.speckle((1.0, 0.45, 0.4), 0.06), 0.03, rough=0.35)
    mat("MagnetTip", 16, 16, (0.82, 0.84, 0.88), lambda t: t.speckle((1, 1, 1), 0.1), 0.03, rough=0.25, metal=0.9)
    mat("Toothpick", 16, 16, (0.93, 0.80, 0.55), lambda t: t.speckle((0.80, 0.64, 0.40), 0.15), 0.03)

    def frill(t):
        for x in range(16):
            col = (0.95, 0.15, 0.20) if (x // 2) % 2 == 0 else (1.0, 0.85, 0.20)
            t.px[:, x] = col
    mat("Frill", 16, 16, (0.95, 0.15, 0.2), frill, 0.0, rough=0.4)

    def tomato(t):
        yy, xx = [a - 7.5 for a in __import__("numpy").mgrid[0:16, 0:16]]
        r = (xx ** 2 + yy ** 2) ** 0.5
        t.px[r > 6.5] = (0.78, 0.06, 0.04)
        t.px[(r > 2.0) & (r < 4.5)] = (0.98, 0.34, 0.22)
        t.px[r <= 2.0] = (1.0, 0.62, 0.42)
        for a in range(0, 360, 60):  # seed pockets
            cx, cy = 7.5 + 3.3 * math.cos(math.radians(a)), 7.5 + 3.3 * math.sin(math.radians(a))
            t.px[int(cy), int(cx)] = (1.0, 0.92, 0.55)
    mat("TomatoSlice", 16, 16, (0.92, 0.18, 0.12), tomato, 0.02, rough=0.3)
    mat("TomatoSkin", 16, 16, (0.80, 0.07, 0.05), None, 0.03, rough=0.3)
    mat("Splat", 16, 16, (0.86, 0.12, 0.08), lambda t: t.speckle((1.0, 0.45, 0.32), 0.12), 0.03, rough=0.15)
    mat("Glow", 8, 8, (1.0, 1.0, 1.0), None, 0.0, rough=1.0, emit=4.0)
    mat("Cheese", 16, 16, (1.0, 0.80, 0.22), lambda t: t.blotch((0.95, 0.66, 0.12), 4, 1, 2), 0.02,
        rough=0.2, alpha=0.35)


def obj(name, parts):
    """parts: list of (bmesh, material) -> one mesh object."""
    bm_all = bmesh.new()
    mats = []
    for bm, m in parts:
        if m not in mats:
            mats.append(m)
        idx = mats.index(m)
        me = bpy.data.meshes.new("tmp")
        bm.normal_update()
        bm.to_mesh(me)
        bm.free()
        for p in me.polygons:
            p.material_index = idx
        bm_all.from_mesh(me)
        bpy.data.meshes.remove(me)
    me = bpy.data.meshes.new(name)
    bm_all.to_mesh(me)
    bm_all.free()
    for m in mats:
        me.materials.append(m)
    for p in me.polygons:
        p.use_smooth = False
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    return ob


def uv_box(bm, s=4.0):
    C.box_uv(bm, s)
    return bm


def crumb():
    bm = C.bm_box((0.13, 0.11, 0.09), bevel=0.02)
    C.flat_jitter(bm, 0.018, seed=3)
    bm2 = C.bm_box((0.07, 0.06, 0.05), loc=(0.05, 0.03, 0.04), rot=(20, 10, 30))
    C.flat_jitter(bm2, 0.01, seed=4)
    return obj("SM_Crumb", [(uv_box(bm, 6), MATS["Crumb"]), (uv_box(bm2, 6), MATS["CrumbCrust"])])


def crouton():
    bm = C.bm_box((0.24, 0.24, 0.22), bevel=0.035)
    C.flat_jitter(bm, 0.015, seed=9)
    return obj("SM_Crouton", [(uv_box(bm, 3), MATS["Crouton"])])


def tip_coin():
    bm = bmesh.new()
    segs, r0, r1, h = 18, 0.13, 0.115, 0.05
    top, bot = [], []
    for i in range(segs):
        a = 2 * math.pi * i / segs
        r = r0 if i % 2 == 0 else r1
        top.append(bm.verts.new((math.cos(a) * r, math.sin(a) * r, h / 2)))
        bot.append(bm.verts.new((math.cos(a) * r, math.sin(a) * r, -h / 2)))
    face_top = bm.faces.new(top)
    bm.faces.new(list(reversed(bot)))
    for i in range(segs):
        j = (i + 1) % segs
        bm.faces.new((bot[i], bot[j], top[j], top[i]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    uvl = bm.loops.layers.uv.verify()
    for f in bm.faces:
        for l in f.loops:
            c = l.vert.co
            l[uvl].uv = (c.x * 3.6 + 0.5, c.y * 3.6 + 0.5) if abs(f.normal.z) > 0.5 else (math.atan2(c.y, c.x), c.z * 4)
    # stand it on edge so it rolls/spins like a coin around Z
    bmesh.ops.rotate(bm, verts=bm.verts, matrix=__import__("mathutils").Matrix.Rotation(math.radians(90), 4, 'X'))
    caps = [f for f in bm.faces if abs(f.normal.y) > 0.5]
    rim = [f for f in bm.faces if abs(f.normal.y) <= 0.5]
    bm_rim = bm.copy()
    bmesh.ops.delete(bm_rim, geom=[f for f in bm_rim.faces if abs(f.normal.y) > 0.5], context='FACES')
    bmesh.ops.delete(bm, geom=rim, context='FACES')
    del caps, face_top
    return obj("SM_TipCoin", [(bm, MATS["CapTop"]), (bm_rim, MATS["CapGold"])])


def jam_packet():
    bm = C.bm_box((0.30, 0.20, 0.07), bevel=0.025)
    for v in bm.verts:  # pillow it out
        v.co.z *= 1.0 - 0.45 * (abs(v.co.x) / 0.15) ** 2
    uvl = bm.loops.layers.uv.verify()
    for f in bm.faces:
        for l in f.loops:
            c = l.vert.co
            l[uvl].uv = (c.x / 0.30 + 0.5, c.y / 0.20 + 0.5)
    return obj("SM_JamPacket", [(bm, MATS["JamPacket"])])


def magnet():
    parts = []
    bm = bmesh.new()
    # U made of a half torus (square section) plus two legs
    segs, R, w = 8, 0.11, 0.06
    rings = []
    for i in range(segs + 1):
        a = math.pi * i / segs
        cx, cz = math.cos(a) * R, math.sin(a) * R + 0.10
        n = Vector((math.cos(a), 0, math.sin(a)))
        ring = []
        for dx, dy in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
            p = Vector((cx, 0, cz)) + n * dx * w / 2 + Vector((0, dy * w / 2, 0))
            ring.append(bm.verts.new(p))
        rings.append(ring)
    for a, b in zip(rings, rings[1:]):
        for k in range(4):
            l = (k + 1) % 4
            bm.faces.new((a[k], b[k], b[l], a[l]))
    bm.faces.new(rings[0])
    bm.faces.new(list(reversed(rings[-1])))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    parts.append((uv_box(bm, 8), MATS["MagnetRed"]))
    for x in (-R, R):
        parts.append((uv_box(C.bm_box((w, w, 0.10), loc=(x, 0, 0.05)), 8), MATS["MagnetRed"]))
        parts.append((uv_box(C.bm_box((w * 1.02, w * 1.02, 0.05), loc=(x, 0, -0.02)), 8), MATS["MagnetTip"]))
    ob = obj("SM_Magnet", parts)
    ob.data.transform(__import__("mathutils").Matrix.Translation((0, 0, -0.08)))
    return ob


def toothpick():
    L, r = 0.56, 0.022
    parts = []
    body = C.bm_cyl(r, L * 0.8, rot=(0, 90, 0), segs=6)
    parts.append((uv_box(body, 8), MATS["Toothpick"]))
    for sgn in (1, -1):
        tip = C.bm_cyl(r, L * 0.1, loc=(sgn * L * 0.45, 0, 0), rot=(0, 90 * sgn, 0), segs=6, r2=0.002)
        parts.append((uv_box(tip, 8), MATS["Toothpick"]))
    # the party frill at the back, like the club sandwich flag
    for k in range(6):
        a = 2 * math.pi * k / 6
        fr = C.bm_box((0.05, 0.012, 0.05), loc=(-L * 0.28, math.cos(a) * 0.035, math.sin(a) * 0.035),
                      rot=(math.degrees(a), 0, 0))
        parts.append((uv_box(fr, 10), MATS["Frill"]))
    return obj("SM_Toothpick", parts)


def tomato_slice():
    bm = C.bm_cyl(0.18, 0.045, segs=12)
    uvl = bm.loops.layers.uv.verify()
    for f in bm.faces:
        for l in f.loops:
            c = l.vert.co
            l[uvl].uv = (c.x / 0.36 + 0.5, c.y / 0.36 + 0.5)
    caps = bm.copy()
    bmesh.ops.delete(caps, geom=[f for f in caps.faces if abs(f.normal.z) < 0.5], context='FACES')
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if abs(f.normal.z) >= 0.5], context='FACES')
    return obj("SM_TomatoSlice", [(caps, MATS["TomatoSlice"]), (uv_box(bm, 4), MATS["TomatoSkin"])])


def splat():
    rng = random.Random(11)
    bm = bmesh.new()
    centre_t = bm.verts.new((0, 0, 0.012))
    n = 16
    ring = []
    for i in range(n):
        a = 2 * math.pi * i / n
        r = 1.0 * (0.75 + 0.35 * rng.random())
        ring.append(bm.verts.new((math.cos(a) * r, math.sin(a) * r, 0.0)))
    for i in range(n):
        bm.faces.new((centre_t, ring[i], ring[(i + 1) % n]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return obj("SM_Splat", [(uv_box(bm, 2), MATS["Splat"])])


def ring():
    bm = C.bm_torus(1.0, 0.05, segs=24, sides=4, scale=(1, 1, 0.6))
    return obj("SM_Ring", [(uv_box(bm, 1), MATS["Glow"])])


def cube():
    bm = C.bm_box((0.1, 0.1, 0.1))
    return obj("SM_Cube", [(uv_box(bm, 1), MATS["Glow"])])


def bubble():
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=1, radius=1.0)
    return obj("SM_Bubble", [(uv_box(bm, 1), MATS["Cheese"])])


make_materials()
props = [crumb(), crouton(), tip_coin(), jam_packet(), magnet(), toothpick(), tomato_slice(),
         splat(), ring(), cube(), bubble()]

os.makedirs(os.path.join(OUT, "meshes"), exist_ok=True)
for i, ob in enumerate(props):
    ob.location = (i * 0.8 - 4, 0, 0.3)  # laid out in a row in the .blend
    bpy.ops.object.select_all(action='DESELECT')
    # export at the origin
    loc = ob.location.copy()
    ob.location = (0, 0, 0)
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob
    path = os.path.join(OUT, "meshes", ob.name + ".fbx")
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={'MESH'},
                             apply_scale_options='FBX_SCALE_UNITS', mesh_smooth_type='FACE',
                             path_mode='STRIP', embed_textures=False, bake_anim=False)
    ob.location = loc
    MANIFEST["props"].append({"name": ob.name, "fbx": os.path.relpath(path, OUT),
                              "materials": [m.name for m in ob.data.materials],
                              "tris": sum(len(p.vertices) - 2 for p in ob.data.polygons)})

with open(os.path.join(OUT, "props_manifest.json"), "w") as f:
    json.dump(MANIFEST, f, indent=1)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "Props.blend"))
print("PROPS", [(p["name"], p["tris"]) for p in MANIFEST["props"]])
