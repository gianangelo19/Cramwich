"""Shared helpers for building Cramwich's low-poly retro characters in Blender.

Every character is built the same way:
  1. Low-poly parts are made with bmesh and given chunky pixel textures (nearest filtering).
  2. Each part is weighted to a bone (rigid, PS1-style), limbs are tubes that bend at the joint.
  3. Parts are joined into ONE skinned mesh on ONE armature (what Unreal wants for a Skeletal Mesh).
  4. Animations are sampled every frame from small Python functions, one Action per clip.
  5. The result is saved as .blend and exported as .fbx (Unreal) and .glb (anything else).

Conventions: meters, character faces -Y (Blender "front"), feet on Z=0, left side is +X.
Animations are in place (the root bone never moves) so the engine drives movement.
"""
import bpy
import bmesh
import math
import os
import random
import numpy as np
from mathutils import Vector, Matrix, Quaternion, Euler

FPS = 24


# --------------------------------------------------------------------------- scene

def reset_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    sc.render.fps = FPS
    sc.unit_settings.system = 'METRIC'
    sc.unit_settings.scale_length = 1.0
    return sc


def srgb_to_lin(c):
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


# --------------------------------------------------------------------------- textures

class Tex:
    """Tiny numpy painter. Arrays are (h, w, 3) floats in sRGB, row 0 = bottom (Blender order)."""

    def __init__(self, w, h, base, seed=0):
        self.w, self.h = w, h
        self.rng = np.random.default_rng(seed)
        self.px = np.ones((h, w, 3)) * np.array(base, dtype=float)

    def noise(self, amount):
        n = self.rng.normal(0, amount, (self.h, self.w, 1))
        self.px += n
        return self

    def blotch(self, color, count, rmin=1, rmax=3, alpha=1.0):
        yy, xx = np.mgrid[0:self.h, 0:self.w]
        for _ in range(count):
            cx, cy = self.rng.uniform(0, self.w), self.rng.uniform(0, self.h)
            r = self.rng.uniform(rmin, rmax)
            # wrap so tiling stays seamless
            dx = np.minimum(abs(xx - cx), self.w - abs(xx - cx))
            dy = np.minimum(abs(yy - cy), self.h - abs(yy - cy))
            m = (dx ** 2 + dy ** 2) <= r ** 2
            self.px[m] = self.px[m] * (1 - alpha) + np.array(color) * alpha
        return self

    def speckle(self, color, density):
        m = self.rng.random((self.h, self.w)) < density
        self.px[m] = color
        return self

    def save(self, path, name):
        os.makedirs(path, exist_ok=True)
        img = bpy.data.images.new(name, self.w, self.h, alpha=False)
        rgba = np.ones((self.h, self.w, 4))
        rgba[..., :3] = np.clip(self.px, 0, 1)
        img.pixels.foreach_set(rgba.astype(np.float32).ravel())
        fp = os.path.join(path, name + ".png")
        img.filepath_raw = fp
        img.file_format = 'PNG'
        img.save()
        img.filepath = fp
        return img


def material(name, img, rough=0.85, metal=0.0):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    bsdf = nt.nodes.get("Principled BSDF")
    t = nt.nodes.new("ShaderNodeTexImage")
    t.image = img
    t.interpolation = 'Closest'   # crisp pixels = retro look
    t.location = (-400, 200)
    nt.links.new(t.outputs["Color"], bsdf.inputs["Base Color"])
    bsdf.inputs["Roughness"].default_value = rough
    bsdf.inputs["Metallic"].default_value = metal
    # flat colour fallback for engines that ignore textures
    avg = np.array(img.pixels[:]).reshape(-1, 4)[:, :3].mean(axis=0)
    m.diffuse_color = (*avg, 1.0)
    return m


def solid_tex(texdir, name, color, noise=0.035, seed=1, size=16, extra=None):
    t = Tex(size, size, color, seed).noise(noise)
    if extra:
        extra(t)
    return material("M_" + name, t.save(texdir, "T_" + name))


# --------------------------------------------------------------------------- geometry

def box_uv(bm, scale=2.0, offset=(0, 0)):
    uvl = bm.loops.layers.uv.verify()
    ox, oy = offset
    for f in bm.faces:
        n = f.normal
        ax = max(range(3), key=lambda i: abs(n[i]))
        for l in f.loops:
            c = l.vert.co
            if ax == 0:
                u, v = c.y, c.z
            elif ax == 1:
                u, v = c.x, c.z
            else:
                u, v = c.x, c.y
            l[uvl].uv = (u * scale + ox, v * scale + oy)


def cyl_uv(bm, z0, z1, front_u=0.5):
    """Wrap U around Z (front -Y lands on front_u), V along height. Caps get box UVs."""
    uvl = bm.loops.layers.uv.verify()
    for f in bm.faces:
        if abs(f.normal.z) > 0.8:
            for l in f.loops:
                l[uvl].uv = (l.vert.co.x * 2 + 0.5, l.vert.co.y * 2 + 0.5)
            continue
        us = []
        for l in f.loops:
            c = l.vert.co
            a = math.atan2(c.x, -c.y)  # 0 at front (-Y)
            us.append(a / (2 * math.pi) + front_u)
        if max(us) - min(us) > 0.5:
            us = [u + 1 if u < 0.5 + (front_u - 0.5) else u for u in us]
        for l, u in zip(f.loops, us):
            l[uvl].uv = (u, (l.vert.co.z - z0) / (z1 - z0))


def flat_jitter(bm, amount, seed=0, verts=None):
    rng = random.Random(seed)
    for v in (verts or bm.verts):
        v.co += Vector((rng.uniform(-amount, amount) for _ in range(3)))


class Part:
    """A mesh part on its way into the final skinned mesh."""

    def __init__(self, name, bm, mats, bone=None, weights=None):
        me = bpy.data.meshes.new(name)
        bm.normal_update()
        bm.to_mesh(me)
        bm.free()
        for m in mats:
            me.materials.append(m)
        for p in me.polygons:
            p.use_smooth = False
        ob = bpy.data.objects.new(name, me)
        bpy.context.scene.collection.objects.link(ob)
        self.ob = ob
        if weights is not None:
            # weights: callable(vertex_co) -> {bone: w}
            groups = {}
            for v in me.vertices:
                for b, w in weights(v.co).items():
                    if w <= 0:
                        continue
                    g = groups.get(b) or ob.vertex_groups.new(name=b)
                    groups[b] = g
                    g.add([v.index], w, 'REPLACE')
        elif bone:
            g = ob.vertex_groups.new(name=bone)
            g.add(list(range(len(me.vertices))), 1.0, 'REPLACE')


def bm_box(size, loc=(0, 0, 0), rot=(0, 0, 0), bevel=0.0):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.scale(bm, vec=Vector(size), verts=bm.verts)
    if bevel > 0:
        bmesh.ops.bevel(bm, geom=bm.edges[:], offset=bevel, segments=1, affect='EDGES', profile=0.5)
    _xform(bm, loc, rot)
    return bm


def bm_sphere(radius, loc=(0, 0, 0), scale=(1, 1, 1), segs=8, rings=6, rot=(0, 0, 0)):
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=segs, v_segments=rings, radius=radius)
    bmesh.ops.scale(bm, vec=Vector(scale), verts=bm.verts)
    _xform(bm, loc, rot)
    return bm


def bm_cyl(radius, depth, loc=(0, 0, 0), rot=(0, 0, 0), segs=6, r2=None):
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=segs,
                          radius1=radius, radius2=radius if r2 is None else r2, depth=depth)
    _xform(bm, loc, rot)
    return bm


def bm_lathe(profile, segs=8, loc=(0, 0, 0), scale=(1, 1, 1), phase=0.0):
    """profile: list of (radius, z) from bottom to top. Ends are capped."""
    bm = bmesh.new()
    rings = []
    for r, z in profile:
        ring = []
        for i in range(segs):
            a = 2 * math.pi * i / segs + phase
            ring.append(bm.verts.new((math.sin(a) * r * scale[0], -math.cos(a) * r * scale[1], z * scale[2])))
        rings.append(ring)
    for ra, rb in zip(rings, rings[1:]):
        for i in range(segs):
            j = (i + 1) % segs
            bm.faces.new((ra[i], ra[j], rb[j], rb[i]))
    for ring, flip in ((rings[0], True), (rings[-1], False)):
        if ring[0].co.xy.length < 1e-6:
            continue
        bm.faces.new(list(reversed(ring)) if flip else ring)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    _xform(bm, loc, (0, 0, 0))
    return bm


def bm_extrude_poly(pts, z0, z1):
    """Prism from a 2D polygon (counter-clockwise) between z0 and z1."""
    bm = bmesh.new()
    bot = [bm.verts.new((x, y, z0)) for x, y in pts]
    top = [bm.verts.new((x, y, z1)) for x, y in pts]
    bm.faces.new(list(reversed(bot)))
    bm.faces.new(top)
    n = len(pts)
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new((bot[i], bot[j], top[j], top[i]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def bm_torus(major, minor, segs=8, sides=4, loc=(0, 0, 0), rot=(0, 0, 0), scale=(1, 1, 1)):
    bm = bmesh.new()
    rings = []
    for i in range(segs):
        a = 2 * math.pi * i / segs
        ring = []
        for k in range(sides):
            b = 2 * math.pi * k / sides + math.pi / sides
            r = major + minor * math.cos(b)
            ring.append(bm.verts.new((r * math.cos(a), r * math.sin(a), minor * math.sin(b))))
        rings.append(ring)
    for i in range(segs):
        j = (i + 1) % segs
        for k in range(sides):
            l = (k + 1) % sides
            bm.faces.new((rings[i][k], rings[j][k], rings[j][l], rings[i][l]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bmesh.ops.scale(bm, vec=Vector(scale), verts=bm.verts)
    _xform(bm, loc, rot)
    return bm


def _xform(bm, loc, rot):
    if any(rot):
        m = Matrix.Rotation(math.radians(rot[0]), 4, 'X')
        m = Matrix.Rotation(math.radians(rot[1]), 4, 'Y') @ m
        m = Matrix.Rotation(math.radians(rot[2]), 4, 'Z') @ m
        bmesh.ops.transform(bm, matrix=m, verts=bm.verts)
    bmesh.ops.translate(bm, vec=Vector(loc), verts=bm.verts)


def limb_tube(name, pts, radii, bones, mat, sides=6, uv_scale=3.0):
    """A bendy limb: rings at each joint. pts=[start, joint, end], bones=[upper, lower].
    The joint ring is shared 50/50, plus extra rings near the joint so the elbow keeps volume."""
    p0, p1, p2 = (Vector(p) for p in pts)
    r0, r1, r2 = radii
    # ring centres + weights (upper weight)
    stations = [
        (p0, r0, 1.0),
        (p1.lerp(p0, 0.25), (r0 + r1) / 2, 1.0),
        (p1, r1, 0.5),
        (p1.lerp(p2, 0.25), (r1 + r2) / 2, 0.0),
        (p2, r2, 0.0),
    ]
    bm = bmesh.new()
    rings, ws = [], []
    for idx, (c, r, w) in enumerate(stations):
        if idx == 0:
            d = (stations[1][0] - c).normalized()
        elif idx == len(stations) - 1:
            d = (c - stations[idx - 1][0]).normalized()
        else:
            d = (stations[idx + 1][0] - stations[idx - 1][0]).normalized()
        q = Vector((0, 0, 1)).rotation_difference(d)
        ring = []
        for i in range(sides):
            a = 2 * math.pi * i / sides
            off = q @ Vector((math.cos(a) * r, math.sin(a) * r, 0))
            v = bm.verts.new(c + off)
            ring.append(v)
            ws.append(w)
        rings.append(ring)
    for ra, rb in zip(rings, rings[1:]):
        for i in range(sides):
            j = (i + 1) % sides
            bm.faces.new((ra[i], ra[j], rb[j], rb[i]))
    bm.faces.new(list(reversed(rings[0])))
    bm.faces.new(rings[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    box_uv(bm, uv_scale)
    bm.verts.index_update()
    weight_by_index = ws[:]
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    me.materials.append(mat)
    for p in me.polygons:
        p.use_smooth = False
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    gu = ob.vertex_groups.new(name=bones[0])
    gl = ob.vertex_groups.new(name=bones[1])
    for v in me.vertices:
        w = weight_by_index[v.index]
        if w > 0:
            gu.add([v.index], w, 'REPLACE')
        if w < 1:
            gl.add([v.index], 1 - w, 'REPLACE')
    return ob


# --------------------------------------------------------------------------- rig

def build_rig(char_name, bones, parts_objs):
    """bones: list of (name, head, tail, parent). Joins parts into one mesh skinned to the rig."""
    arm_data = bpy.data.armatures.new(char_name + "_Skeleton")
    arm = bpy.data.objects.new("Armature", arm_data)  # UE treats an object named 'Armature' as the scene root
    bpy.context.scene.collection.objects.link(arm)
    bpy.context.view_layer.objects.active = arm
    arm.select_set(True)
    bpy.ops.object.mode_set(mode='EDIT')
    eb = arm_data.edit_bones
    for name, head, tail, parent in bones:
        b = eb.new(name)
        b.head, b.tail = Vector(head), Vector(tail)
        b.roll = 0.0
        if parent:
            b.parent = eb[parent]
            b.use_connect = False
    bpy.ops.object.mode_set(mode='OBJECT')
    arm_data.display_type = 'STICK'
    arm.show_in_front = True

    # join every part into one mesh
    bpy.ops.object.select_all(action='DESELECT')
    for o in parts_objs:
        o.select_set(True)
    body = parts_objs[0]
    bpy.context.view_layer.objects.active = body
    bpy.ops.object.join()
    body.name = "SK_" + char_name
    body.data.name = "SK_" + char_name
    # merge duplicate materials created per part
    bpy.ops.object.select_all(action='DESELECT')
    body.parent = arm
    mod = body.modifiers.new("Armature", 'ARMATURE')
    mod.object = arm
    # every vertex group must match a bone
    bone_names = {b[0] for b in bones}
    missing = [g.name for g in body.vertex_groups if g.name not in bone_names]
    assert not missing, f"vertex groups without bones: {missing}"
    return arm, body


# --------------------------------------------------------------------------- animation

def _rest3(arm, bname):
    return arm.data.bones[bname].matrix_local.to_3x3()


def world_rot(arm, bname, *axis_deg):
    """Compose rotations given in armature (world) axes into the bone's local pose quaternion."""
    R = _rest3(arm, bname)
    Ri = R.inverted()
    q = Quaternion()
    for axis, deg in axis_deg:
        a = Vector({'X': (1, 0, 0), 'Y': (0, 1, 0), 'Z': (0, 0, 1)}[axis])
        q = Quaternion(Ri @ a, math.radians(deg)) @ q
    return q


def world_loc(arm, bname, v):
    return _rest3(arm, bname).inverted() @ Vector(v)


def world_scale(arm, bname, s):
    """Map a world-axis scale (sx, sy, sz) onto the bone's local axes."""
    R = _rest3(arm, bname)
    out = [1.0, 1.0, 1.0]
    for li in range(3):
        col = R.col[li]
        wi = max(range(3), key=lambda k: abs(col[k]))
        out[li] = s[wi]
    return Vector(out)


# Bones the game drives at runtime (filling stack). Clips never key them, so code can move them freely.
RUNTIME_BONES = {"stack_base", "lid_lift", "face_lift"}


def make_action(arm, name, frames, loop, pose_fn):
    """pose_fn(t, f) -> {bone: dict(rot=[('X',deg),...], loc=(x,y,z), scale=(sx,sy,sz))}.
    t runs 0..1 over the clip (for loops, frame `frames` would equal frame 0)."""
    act = bpy.data.actions.new(name)
    act.use_fake_user = True
    if arm.animation_data is None:
        arm.animation_data_create()
    arm.animation_data.action = act
    pbs = arm.pose.bones
    last = frames - 1 if loop else frames
    for f in range(0, last + 1):
        t = f / frames
        pose = pose_fn(t, f)
        for pb in pbs:
            if pb.name in RUNTIME_BONES:
                continue
            spec = pose.get(pb.name, {})
            pb.rotation_mode = 'QUATERNION'
            pb.rotation_quaternion = world_rot(arm, pb.name, *spec.get('rot', []))
            pb.location = world_loc(arm, pb.name, spec.get('loc', (0, 0, 0)))
            pb.scale = world_scale(arm, pb.name, spec.get('scale', (1, 1, 1)))
            pb.keyframe_insert('rotation_quaternion', frame=f)
            pb.keyframe_insert('location', frame=f)
            pb.keyframe_insert('scale', frame=f)
    act.use_frame_range = True
    act.frame_start = 0
    act.frame_end = last
    act.use_cyclic = loop
    return act


def reset_pose(arm):
    for pb in arm.pose.bones:
        pb.rotation_quaternion = Quaternion()
        pb.location = Vector()
        pb.scale = Vector((1, 1, 1))


def sin(t, cycles=1.0, phase=0.0):
    return math.sin(2 * math.pi * (t * cycles + phase))


def ease(x):
    x = max(0.0, min(1.0, x))
    return x * x * (3 - 2 * x)


def keys(t, pts):
    """Eased piecewise curve through [(t0, v0), (t1, v1), ...]."""
    if t <= pts[0][0]:
        return pts[0][1]
    for (ta, va), (tb, vb) in zip(pts, pts[1:]):
        if t <= tb:
            return va + (vb - va) * ease((t - ta) / (tb - ta))
    return pts[-1][1]


def bm_beam(a, b, w, d=None, segs=None):
    """Box (or cylinder if segs) stretched from point a to point b."""
    a, b = Vector(a), Vector(b)
    d = w if d is None else d
    L = (b - a).length
    if segs:
        bm = bmesh.new()
        bmesh.ops.create_cone(bm, cap_ends=True, segments=segs, radius1=w, radius2=w, depth=L)
    else:
        bm = bmesh.new()
        bmesh.ops.create_cube(bm, size=1.0)
        bmesh.ops.scale(bm, vec=Vector((w, d, L)), verts=bm.verts)
    q = Vector((0, 0, 1)).rotation_difference((b - a).normalized())
    bmesh.ops.transform(bm, matrix=q.to_matrix().to_4x4(), verts=bm.verts)
    bmesh.ops.translate(bm, vec=(a + b) / 2, verts=bm.verts)
    return bm


def env(t, a, b):
    """0 before a, ramps to 1 at b."""
    return ease((t - a) / (b - a)) if b != a else float(t >= a)


# --------------------------------------------------------------------------- export + render

def export_all(char_name, outdir, arm, body):
    os.makedirs(outdir, exist_ok=True)
    arm.animation_data.action = None
    reset_pose(arm)
    bpy.context.scene.frame_set(0)
    bpy.ops.object.select_all(action='DESELECT')
    arm.select_set(True)
    body.select_set(True)
    bpy.context.view_layer.objects.active = arm

    bpy.ops.export_scene.fbx(
        filepath=os.path.join(outdir, f"SK_{char_name}.fbx"),
        use_selection=True,
        object_types={'ARMATURE', 'MESH'},
        apply_scale_options='FBX_SCALE_UNITS',
        mesh_smooth_type='FACE',
        add_leaf_bones=False,
        primary_bone_axis='Y', secondary_bone_axis='X',
        armature_nodetype='NULL',
        bake_anim=True,
        bake_anim_use_all_actions=True,
        bake_anim_use_nla_strips=False,
        bake_anim_force_startend_keying=True,
        bake_anim_simplify_factor=0.0,
        path_mode='COPY',
        embed_textures=True,
    )
    bpy.ops.export_scene.gltf(
        filepath=os.path.join(outdir, f"SK_{char_name}.glb"),
        export_format='GLB',
        use_selection=True,
        export_animations=True,
        export_animation_mode='ACTIONS',
        export_force_sampling=True,
    )


def setup_render(res=(720, 720)):
    sc = bpy.context.scene
    sc.render.engine = 'BLENDER_EEVEE'
    sc.render.resolution_x, sc.render.resolution_y = res
    sc.render.resolution_percentage = 100
    sc.render.film_transparent = False
    sc.view_settings.view_transform = 'Standard'
    teal = [srgb_to_lin(c) for c in (0.16, 0.36, 0.40)]
    w = bpy.data.worlds.new("World")
    sc.world = w
    w.use_nodes = True
    bg = w.node_tree.nodes.get("Background")
    bg.inputs[0].default_value = (*teal, 1)
    bg.inputs[1].default_value = 0.9
    # ground that takes shadows, same teal as background
    bpy.ops.mesh.primitive_plane_add(size=60, location=(0, 0, 0))
    g = bpy.context.active_object
    g.name = "_Ground"
    gm = bpy.data.materials.new("_GroundMat")
    gm.use_nodes = True
    gb = gm.node_tree.nodes.get("Principled BSDF")
    gb.inputs["Base Color"].default_value = (*[c * 0.95 for c in teal], 1)
    gb.inputs["Roughness"].default_value = 1.0
    g.data.materials.append(gm)
    # key + fill
    bpy.ops.object.light_add(type='SUN', rotation=(math.radians(50), math.radians(10), math.radians(-35)))
    sun = bpy.context.active_object
    sun.name = "_Key"
    sun.data.energy = 3.2
    sun.data.angle = math.radians(3)
    bpy.ops.object.light_add(type='SUN', rotation=(math.radians(70), 0, math.radians(150)))
    fill = bpy.context.active_object
    fill.name = "_Fill"
    fill.data.energy = 0.8
    fill.data.use_shadow = False
    return [g, sun, fill]


def add_camera(target, distance, height, ortho_scale=None, yaw=-18, fov=30):
    cam_data = bpy.data.cameras.new("_Cam")
    cam = bpy.data.objects.new("_Cam", cam_data)
    bpy.context.scene.collection.objects.link(cam)
    t = Vector(target)
    a = math.radians(yaw)
    cam.location = t + Vector((math.sin(a) * distance, -math.cos(a) * distance, height))
    cam.rotation_euler = (t - cam.location).to_track_quat('-Z', 'Y').to_euler()
    if ortho_scale:
        cam_data.type = 'ORTHO'
        cam_data.ortho_scale = ortho_scale
    else:
        cam_data.angle = math.radians(fov)
    bpy.context.scene.camera = cam
    return cam


def pixelate(path, factor):
    """Nearest-neighbour upscale of a rendered PNG so it reads as chunky pixels."""
    img = bpy.data.images.load(path)
    w, h = img.size
    px = np.array(img.pixels[:], dtype=np.float32).reshape(h, w, 4)
    px = np.repeat(np.repeat(px, factor, axis=0), factor, axis=1)
    out = bpy.data.images.new(os.path.basename(path) + "_px", w * factor, h * factor, alpha=True)
    out.pixels.foreach_set(px.ravel())
    out.filepath_raw = path
    out.file_format = 'PNG'
    out.save()
    bpy.data.images.remove(img)
    bpy.data.images.remove(out)


def render_still(path, scale_up=2):
    sc = bpy.context.scene
    sc.render.filepath = path
    bpy.ops.render.render(write_still=True)
    if scale_up > 1:
        pixelate(path, scale_up)


def render_sheet(arm, path, clips, cols=6, cell=(200, 200)):
    """Contact sheet: one row per clip, `cols` evenly spaced frames."""
    sc = bpy.context.scene
    old = (sc.render.resolution_x, sc.render.resolution_y)
    sc.render.resolution_x, sc.render.resolution_y = cell
    tmp = bpy.app.tempdir
    rows = []
    for clip in clips:
        act = bpy.data.actions[clip]
        arm.animation_data.action = act
        f0, f1 = int(act.frame_start), int(act.frame_end)
        row = []
        for i in range(cols):
            f = round(f0 + (f1 - f0) * i / (cols - 1))
            sc.frame_set(f)
            p = os.path.join(tmp, f"cell_{clip}_{i}.png")
            sc.render.filepath = p
            bpy.ops.render.render(write_still=True)
            im = bpy.data.images.load(p)
            row.append(np.array(im.pixels[:], dtype=np.float32).reshape(cell[1], cell[0], 4))
            bpy.data.images.remove(im)
        rows.append(np.concatenate(row, axis=1))
    sheet = np.concatenate(list(reversed(rows)), axis=0)  # first clip on top
    h, w = sheet.shape[:2]
    out = bpy.data.images.new("sheet", w, h, alpha=True)
    out.pixels.foreach_set(sheet.ravel())
    out.filepath_raw = path
    out.file_format = 'PNG'
    out.save()
    sc.render.resolution_x, sc.render.resolution_y = old
    arm.animation_data.action = None
    reset_pose(arm)


# --------------------------------------------------------------------------- easy checking

CLIPS = ["Idle", "Run", "Attack", "Hit", "Death"]


def setup_showreel(arm, clips=CLIPS, gap=10):
    """Lay every clip end to end on the timeline (looping clips play twice) with a named
    marker at the start of each, so pressing Space in Blender plays them all in order."""
    sc = bpy.context.scene
    ad = arm.animation_data or arm.animation_data_create()
    ad.action = None
    reset_pose(arm)
    for t in list(ad.nla_tracks):
        ad.nla_tracks.remove(t)
    track = ad.nla_tracks.new()
    track.name = "Showreel (all clips in order)"
    sc.timeline_markers.clear()
    f = 1
    for name in clips:
        act = bpy.data.actions[name]
        strip = track.strips.new(name, f, act)
        if act.use_cyclic:
            strip.repeat = 2
        sc.timeline_markers.new(name, frame=f)
        f = int(math.ceil(strip.frame_end)) + gap
    sc.frame_start = 1
    sc.frame_end = f - gap
    sc.frame_set(1)
    return sc.frame_end


def render_video(path, res=(540, 540)):
    """Render the showreel to an MP4, with the clip name stamped in the corner."""
    sc = bpy.context.scene
    r = sc.render
    r.resolution_x, r.resolution_y = res
    s = r.image_settings
    if hasattr(s, "media_type"):
        s.media_type = 'VIDEO'
    s.file_format = 'FFMPEG'
    r.ffmpeg.format = 'MPEG4'
    r.ffmpeg.codec = 'H264'
    r.ffmpeg.constant_rate_factor = 'HIGH'
    for k in [a for a in dir(r) if a.startswith("use_stamp_")]:
        try:
            setattr(r, k, False)
        except Exception:
            pass
    r.use_stamp = True
    r.use_stamp_marker = True
    r.use_stamp_frame = True
    r.stamp_font_size = 22
    r.filepath = path
    bpy.ops.render.render(animation=True)
    return r.frame_path(frame=sc.frame_start)


def setup_viewport(arm, target_z, distance):
    """Make the saved file open looking at the character with textures on and bones tucked away."""
    arm.show_in_front = False
    for scr in bpy.data.screens:
        for area in scr.areas:
            if area.type != 'VIEW_3D':
                continue
            sp = area.spaces.active
            sp.shading.type = 'MATERIAL'
            r3d = sp.region_3d
            r3d.view_perspective = 'PERSP'
            r3d.view_location = (0, 0, target_z)
            r3d.view_distance = distance
            r3d.view_rotation = Euler((math.radians(78), 0, math.radians(-25))).to_quaternion()


def finish_for_checking(arm, outdir, target_z, distance):
    setup_showreel(arm)
    video = render_video(os.path.join(outdir, "animations.mp4"))
    setup_viewport(arm, target_z, distance)
    return video
