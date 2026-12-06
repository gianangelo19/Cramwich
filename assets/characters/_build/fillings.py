"""Fillings the player earns during a run. Each is its own static mesh that stacks between Toast's slices.

Every filling:
  * has its origin at the bottom centre, sized to Toast's bread (0.9 x 0.72 m),
  * carries a socket "Top" (an empty named SOCKET_Top) at its upper surface,
  * so the game attaches filling #1 to Toast's `stack_base` bone, and every next filling
    to the previous filling's "Top" socket, in whatever order the player earned them.

  /Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python assets/characters/_build/fillings.py
"""
import sys, os, math, random, json
sys.path.insert(0, os.path.dirname(__file__))
import importlib, common
importlib.reload(common)
from common import *
import sandwich
from sandwich import slice_outline, zigzag_outline
import bmesh
from mathutils import Vector

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "fillings"))
W, D = 0.9, 0.72   # Toast's slice size


def tex_mat(tex, name, color, size, painter, rough=0.8):
    t = Tex(size, size, color, sum(map(ord, name))).noise(0.025)
    painter(t)
    return material("M_" + name, t.save(tex, "T_" + name), rough=rough)


# --------------------------------------------------------------------------- the fillings
# each builder returns (list of (bmesh, material_key)), thickness, materials dict

def lettuce(tex):
    m = tex_mat(tex, "Lettuce", (0.50, 0.68, 0.18), 16,
                lambda t: t.speckle((0.33, 0.5, 0.1), 0.12).speckle((0.68, 0.82, 0.32), 0.06))
    h = 0.04
    pts = zigzag_outline(W * 1.02, D * 1.0, teeth=28, amp=0.04)
    # leaf "wings" flare out at the left and right (the glide filling)
    pts = [(x * (1.0 + 0.14 * max(0.0, abs(x) / (W / 2) - 0.55) / 0.45), y) for x, y in pts]
    bm = bm_extrude_poly(pts, 0.0, h)
    for i, v in enumerate(bm.verts):
        v.co.z += 0.012 * math.sin(i * 1.7) + 0.02 * max(0.0, abs(v.co.x) - W * 0.45)
    box_uv(bm, 2.0)
    return [(bm, m)], h


def tomato(tex):
    m = tex_mat(tex, "Tomato", (0.83, 0.18, 0.10), 16,
                lambda t: t.blotch((0.95, 0.42, 0.25), 7, 1, 2, 0.7).speckle((0.6, 0.08, 0.05), 0.05))
    h = 0.055
    out = []
    for (x, y, r) in ((-0.25, -0.2, 0.2), (0.25, -0.2, 0.2), (0.0, 0.12, 0.21)):
        bm = bm_cyl(r, h, (x, y, h / 2), segs=10)
        flat_jitter(bm, 0.004, int(x * 100))
        box_uv(bm, 2.5)
        out.append((bm, m))
    return out, h


def cheese(tex):
    m = tex_mat(tex, "Cheese", (0.97, 0.74, 0.14), 16,
                lambda t: t.blotch((0.86, 0.55, 0.08), 5, 0.8, 1.8, 0.8).speckle((1.0, 0.86, 0.35), 0.05))
    h = 0.025
    s = W * 0.52
    r = math.radians(7)
    sq = [(-s, -s), (s, -s), (s, s), (-s, s)]
    sq = [(x * math.cos(r) - y * math.sin(r), x * math.sin(r) + y * math.cos(r) + 0.12) for x, y in sq]
    bm = bm_extrude_poly(sq, 0.0, h)
    bmesh.ops.subdivide_edges(bm, edges=[e for e in bm.edges if abs(e.verts[0].co.z - e.verts[1].co.z) < 1e-4],
                              cuts=3, use_grid_fill=True)
    for v in bm.verts:  # corners that stick out past the bread droop over the edge
        over = max(abs(v.co.x) - W * 0.46, abs(v.co.y) - D * 0.44, 0)
        v.co.z -= min(over * 0.9, 0.07)
    box_uv(bm, 2.0)
    return [(bm, m)], h


def pickle_chips(tex):
    m = tex_mat(tex, "PickleChip", (0.45, 0.6, 0.16), 16,
                lambda t: t.speckle((0.7, 0.78, 0.36), 0.1).speckle((0.3, 0.44, 0.08), 0.08))
    h = 0.035
    out = []
    for (x, y) in ((-0.38, -0.29), (0.39, -0.27), (0.0, -0.3), (-0.14, 0.12), (0.18, 0.16)):
        out.append((chip_bm(0.12, h, (x, y)), m))
    return out, h


def chip_bm(r, h, xy):
    n = 12
    pts = [(xy[0] + math.cos(2 * math.pi * i / n) * r * (1.0 if i % 2 else 0.9),
            xy[1] + math.sin(2 * math.pi * i / n) * r * (1.0 if i % 2 else 0.9)) for i in range(n)]
    bm = bm_extrude_poly(pts, 0.0, h)
    box_uv(bm, 3.0)
    return bm


def butter(tex):
    m = tex_mat(tex, "Butter", (0.98, 0.88, 0.50), 16,
                lambda t: t.speckle((1.0, 0.95, 0.7), 0.08).speckle((0.92, 0.78, 0.38), 0.04), rough=0.3)
    h = 0.022
    bm = bm_extrude_poly(slice_outline(W * 0.97, D * 0.96), 0.0, h)
    box_uv(bm, 2.0)
    out = [(bm, m)]
    # melty drips running down the front edge
    rng = random.Random(4)
    for x in (-0.33, -0.12, 0.28, 0.4):
        L = rng.uniform(0.04, 0.08)
        d = bm_sphere(0.022, (x, -D * 0.48, h * 0.5 - L * 0.45), (1, 0.7, L / 0.044), 6, 4)
        box_uv(d, 3)
        out.append((d, m))
    return out, h


def ham(tex):
    m = tex_mat(tex, "Ham", (0.91, 0.55, 0.56), 16,
                lambda t: t.blotch((0.97, 0.78, 0.76), 6, 0.8, 2, 0.7).speckle((0.8, 0.42, 0.45), 0.06))
    h = 0.03
    base = slice_outline(W * 1.06, D * 1.04)
    # resample the outline evenly so the edge can ripple
    per = [(Vector(a), Vector(b)) for a, b in zip(base, base[1:] + base[:1])]
    total = sum((b - a).length for a, b in per)
    pts = []
    n = 40
    for i in range(n):
        dd = total * i / n
        for a, b in per:
            L = (b - a).length
            if dd <= L:
                p = a.lerp(b, dd / L)
                break
            dd -= L
        pts.append((p.x, p.y))
    bm = bm_extrude_poly(pts, 0.0, h)
    for v in bm.verts:  # floppy wavy rim
        a = math.atan2(v.co.y, v.co.x)
        rim = min(1.0, Vector((v.co.x / (W / 2), v.co.y / (D / 2))).length)
        v.co.z += 0.02 * math.sin(a * 7) * rim ** 3 - 0.01 * rim ** 4
    box_uv(bm, 2.0)
    return [(bm, m)], h


FILLINGS = [  # order of the in-game preview stack
    ("Lettuce", lettuce),
    ("Tomato", tomato),
    ("Cheese", cheese),
    ("Pickle", pickle_chips),
    ("Ham", ham),
    ("Butter", butter),
]


# --------------------------------------------------------------------------- build + export

def make_object(name, pieces):
    obs = []
    for i, (bm, m) in enumerate(pieces):
        obs.append(Part(f"{name}_{i}", bm, [m]).ob)
    bpy.ops.object.select_all(action='DESELECT')
    for o in obs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = obs[0]
    if len(obs) > 1:
        bpy.ops.object.join()
    ob = obs[0]
    ob.name = ob.data.name = name
    return ob


def add_socket(ob, h):
    s = bpy.data.objects.new("SOCKET_Top", None)   # Unreal imports SOCKET_<name> empties as sockets
    s.empty_display_type = 'ARROWS'
    s.empty_display_size = 0.15
    bpy.context.scene.collection.objects.link(s)
    s.parent = ob
    s.location = (0, 0, h)
    return s


def export_static(ob, sock, outdir, name):
    bpy.ops.object.select_all(action='DESELECT')
    ob.select_set(True)
    sock.select_set(True)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.export_scene.fbx(
        filepath=os.path.join(outdir, f"{name}.fbx"), use_selection=True,
        object_types={'MESH', 'EMPTY'}, apply_scale_options='FBX_SCALE_UNITS',
        mesh_smooth_type='FACE', bake_anim=False, path_mode='COPY', embed_textures=True)
    bpy.ops.export_scene.gltf(filepath=os.path.join(outdir, f"{name}.glb"), export_format='GLB', use_selection=True)


def build_one(name, fn):
    reset_scene()
    outdir = os.path.join(ROOT, name.lower())
    tex = os.path.join(outdir, "textures")
    pieces, h = fn(tex)
    sm = f"SM_Filling_{name}"
    ob = make_object(sm, pieces)
    sock = add_socket(ob, h)
    export_static(ob, sock, outdir, sm)
    tris = sum(len(p.vertices) - 2 for p in ob.data.polygons)
    if name == "Pickle":  # a single chip, for the boomerang attack
        reset_scene()
        m = tex_mat(tex, "PickleChip", (0.45, 0.6, 0.16), 16,
                    lambda t: t.speckle((0.7, 0.78, 0.36), 0.1).speckle((0.3, 0.44, 0.08), 0.08))
        bm = chip_bm(0.12, 0.035, (0, 0))
        bmesh.ops.translate(bm, vec=(0, 0, -0.0175), verts=bm.verts)
        chip = Part("SM_Projectile_PickleChip", bm, [m]).ob
        bpy.ops.object.select_all(action='DESELECT')
        chip.select_set(True)
        bpy.ops.export_scene.fbx(filepath=os.path.join(outdir, "SM_Projectile_PickleChip.fbx"), use_selection=True,
                                 object_types={'MESH'}, apply_scale_options='FBX_SCALE_UNITS', mesh_smooth_type='FACE',
                                 bake_anim=False, path_mode='COPY', embed_textures=True)
        reset_scene()
        pieces, h = fn(tex)
        ob = make_object(sm, pieces)
        sock = add_socket(ob, h)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(outdir, f"{sm}.blend"))
    return dict(name=name, mesh=sm, thickness_m=h, thickness_cm=round(h * 100, 1), tris=tris)


if __name__ == "__main__":
    os.makedirs(ROOT, exist_ok=True)
    info = [build_one(n, fn) for n, fn in FILLINGS]
    with open(os.path.join(ROOT, "fillings.json"), "w") as f:
        json.dump(info, f, indent=2)
    print("FILLINGS", json.dumps(info))
