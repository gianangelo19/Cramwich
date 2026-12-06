"""Toast (the player: an empty sandwich + a toothpick) and Club Sandwich (a pre-built loaded variant).

The player starts as Toast with nothing between the slices. Fillings are separate models
(see fillings.py) that the game stacks on the `stack_base` bone; the game then raises the
`lid_lift` bone by the stack height and `face_lift` by half of it. Both lift bones point
along +Y with no roll, so their local axes match the mesh's axes (Z = up) in Blender and Unreal.

Run from the project root:
  /Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup \
      --python assets/characters/_build/sandwich.py -- toast
  ... -- club
"""
import sys, os, math
sys.path.insert(0, os.path.dirname(__file__))
import importlib, common
importlib.reload(common)
from common import *
import bmesh
from mathutils import Vector

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))


# --------------------------------------------------------------------------- per-variant layout

def cfg_toast():
    W, D, T = 0.9, 0.72, 0.15
    zb = 0.34
    return dict(
        name="Toast", folder="toast", W=W, D=D, T=T,
        z_bottom=zb, layers=[],  # empty: fillings are added in-game
        lid_yaw=4, eye_r=0.12, eye_z=None, eye_x=0.165, pupil_r=0.062, pupil_drop=0.015,
        brows=False, mouth=("frown", 0.07, 0.022),
        hip_x=0.2, leg_r=0.033, foot=(0.12, 0.2, 0.075), stance=0.0,
        arm_r=0.03, fist_r=0.065,
        armL=[(0.45, -0.02, None), (0.58, -0.06, -0.1), (0.63, -0.15, -0.04)],
        armR=[(-0.45, -0.02, None), (-0.57, -0.05, -0.11), (-0.6, -0.1, -0.22)],
        pick=(0.5, 0.012), flag=("pennant", 0.2, 0.13),
        attack=dict(wind=(-110, -20, 40), strike=(-35, 0, 125)),
    )


def cfg_club():
    W, D, T = 1.0, 0.8, 0.16
    zb = 0.40
    return dict(
        name="ClubSandwich", folder="club_sandwich", W=W, D=D, T=T,
        z_bottom=zb, layers=[("lettuce", 0.04), ("tomato", 0.075), ("cheese", 0.03)],
        lid_yaw=-5, eye_r=0.135, eye_z=None, eye_x=0.19, pupil_r=0.07, pupil_drop=0.03,
        brows=True, mouth=("frown", 0.09, 0.03),
        hip_x=0.26, leg_r=0.04, foot=(0.14, 0.24, 0.085), stance=0.08,
        arm_r=0.036, fist_r=0.075,
        armL=[(0.5, 0.0, None), (0.66, -0.05, 0.16), (0.7, -0.1, 0.34)],
        armR=[(-0.5, 0.0, None), (-0.68, -0.06, -0.1), (-0.72, -0.17, -0.2)],
        pick=(0.62, 0.014), flag=("swallow", 0.26, 0.15),
        attack=dict(wind=(-35, -10, -20), strike=(100, 0, -10)),
    )


# --------------------------------------------------------------------------- textures

def make_mats(texdir):
    M = {}

    def crumb(t):
        t.blotch((0.74, 0.49, 0.24), 12, 1, 3, 0.55).speckle((0.96, 0.84, 0.62), 0.06).speckle((0.58, 0.35, 0.16), 0.03)

    def crust(t):
        t.blotch((0.42, 0.22, 0.08), 7, 1, 2.5, 0.45).speckle((0.68, 0.42, 0.2), 0.035)

    def inner(t):
        t.speckle((0.98, 0.9, 0.72), 0.08).speckle((0.8, 0.66, 0.44), 0.05)

    def cheese(t):
        t.blotch((0.93, 0.58, 0.10), 6, 1, 2.5, 0.5).speckle((1.0, 0.86, 0.35), 0.05)

    def tomato(t):
        t.blotch((0.95, 0.42, 0.25), 7, 1, 2, 0.7).speckle((0.6, 0.08, 0.05), 0.05)

    def lettuce(t):
        t.speckle((0.33, 0.5, 0.1), 0.12).speckle((0.68, 0.82, 0.32), 0.06)

    def wood(t):
        for x in range(0, t.w, 3):
            t.px[:, x] *= 0.88
        t.speckle((0.7, 0.5, 0.26), 0.05)

    M["crumb"] = solid_tex(texdir, "BreadCrumb", (0.87, 0.67, 0.40), 0.03, 1, 32, crumb)
    M["crust"] = solid_tex(texdir, "BreadCrust", (0.57, 0.32, 0.13), 0.025, 2, 32, crust)
    M["inner"] = solid_tex(texdir, "BreadInner", (0.92, 0.80, 0.58), 0.03, 3, 16, inner)
    M["limb"] = solid_tex(texdir, "Limb", (0.25, 0.14, 0.07), 0.03, 4)
    M["eye"] = solid_tex(texdir, "EyeWhite", (0.94, 0.90, 0.80), 0.02, 5, 8)
    M["pupil"] = solid_tex(texdir, "Pupil", (0.07, 0.05, 0.04), 0.015, 6, 8)
    M["mouth"] = solid_tex(texdir, "Mouth", (0.14, 0.07, 0.04), 0.02, 7, 8)
    M["wood"] = solid_tex(texdir, "Toothpick", (0.84, 0.64, 0.34), 0.03, 8, 16, wood)
    M["flag"] = solid_tex(texdir, "Flag", (0.88, 0.28, 0.14), 0.03, 9, 16)
    M["cheese"] = solid_tex(texdir, "Cheese", (0.97, 0.74, 0.14), 0.03, 10, 16, cheese)
    M["tomato"] = solid_tex(texdir, "Tomato", (0.83, 0.18, 0.10), 0.03, 11, 16, tomato)
    M["lettuce"] = solid_tex(texdir, "Lettuce", (0.50, 0.68, 0.18), 0.04, 12, 16, lettuce)
    return M


# --------------------------------------------------------------------------- geometry

def slice_outline(W, D, s=1.0):
    pts = [(-W / 2, -D / 2), (W / 2, -D / 2), (W / 2, D / 2 - 0.2)]
    n = 10
    for i in range(n + 1):
        a = math.pi * i / n
        x = math.cos(a) * (W / 2 + 0.035 * math.sin(a) ** 0.5)
        y = (D / 2 - 0.2) + 0.2 * (abs(math.sin(a)) ** 0.6) + 0.025 * math.sin(2 * a) ** 2
        pts.append((x, y))
    pts.append((-W / 2, D / 2 - 0.2))
    # drop near-duplicates
    out = []
    for p in pts:
        if not out or (Vector(p) - Vector(out[-1])).length > 1e-3:
            out.append(p)
    if (Vector(out[0]) - Vector(out[-1])).length < 1e-3:
        out.pop()
    return [(x * s, y * s) for x, y in out]


def bread_slice(name, c, z0, yaw, M, bone, seed):
    bm = bm_extrude_poly(slice_outline(c["W"], c["D"]), z0, z0 + c["T"])
    top = max(bm.faces, key=lambda f: f.calc_center_median().z)
    bot = min(bm.faces, key=lambda f: f.calc_center_median().z)
    rim = [e for e in bm.edges if top in e.link_faces or bot in e.link_faces]
    bmesh.ops.bevel(bm, geom=rim, offset=0.028, segments=1, affect='EDGES', profile=0.5)
    bm.faces.ensure_lookup_table()
    top = max(bm.faces, key=lambda f: (f.normal.z, f.calc_center_median().z))
    bot = min(bm.faces, key=lambda f: (f.normal.z, -f.calc_center_median().z))
    for f in bm.faces:
        f.material_index = 1
    for f, d in ((top, 0.012), (bot, 0.0)):
        bmesh.ops.inset_region(bm, faces=[f], thickness=0.04, depth=d)
        f.material_index = 0
    flat_jitter(bm, 0.005, seed)
    bmesh.ops.rotate(bm, verts=bm.verts, cent=(0, 0, 0), matrix=Matrix.Rotation(math.radians(yaw), 3, 'Z'))
    box_uv(bm, 1.3, (seed * 0.37, seed * 0.11))
    return Part(name, bm, [M["crumb"], M["crust"]], bone).ob


def zigzag_outline(W, D, teeth=26, amp=0.035):
    base = slice_outline(W, D, 1.0)
    # resample perimeter evenly, push alternate points out
    per = []
    for a, b in zip(base, base[1:] + base[:1]):
        per.append((Vector(a), Vector(b)))
    total = sum((b - a).length for a, b in per)
    out = []
    n = teeth * 2
    for i in range(n):
        d = total * i / n
        for a, b in per:
            L = (b - a).length
            if d <= L:
                p = a.lerp(b, d / L)
                break
            d -= L
        out.append(p * (1.0 + (amp if i % 2 == 0 else -amp * 0.3)))
    return [(p.x, p.y) for p in out]


def filling(kind, c, z0, h, M, seed):
    W, D = c["W"], c["D"]
    if kind == "inner":
        bm = bm_extrude_poly(slice_outline(W * 0.95, D * 0.94), z0, z0 + h)
    elif kind == "lettuce":
        bm = bm_extrude_poly(zigzag_outline(W * 1.02, D * 1.0), z0, z0 + h)
        # crinkle: push alternate rim verts up/down
        for i, v in enumerate(bm.verts):
            v.co.z += 0.012 * math.sin(i * 1.7)
    elif kind == "tomato":
        bm = bm_extrude_poly(slice_outline(W * 0.96, D * 0.95), z0, z0 + h)
    elif kind == "cheese":
        s = W * 0.52
        sq = [(-s, -s), (s, -s), (s, s), (-s, s)]
        r = math.radians(6)  # corners poke out at the four bread corners, clear of the face
        sq = [(x * math.cos(r) - y * math.sin(r), x * math.sin(r) + y * math.cos(r) + 0.13) for x, y in sq]
        bm = bm_extrude_poly(sq, z0, z0 + h)
        bmesh.ops.subdivide_edges(bm, edges=[e for e in bm.edges if abs(e.verts[0].co.z - e.verts[1].co.z) < 1e-4],
                                  cuts=2, use_grid_fill=True)
        lim = Vector((W / 2, D / 2))
        for v in bm.verts:  # corners that poke out of the bread droop
            over = max(abs(v.co.x) - W * 0.46, abs(v.co.y) - D * 0.44, 0)
            v.co.z -= min(over * 0.9, 0.07)
    flat_jitter(bm, 0.004, seed)
    box_uv(bm, 2.0, (seed * 0.21, 0))
    return Part(kind, bm, [M[kind]], "body").ob


def flag_poly(kind, L, H):
    if kind == "pennant":
        return [(0, 0), (L, H * 0.45), (0, H)]
    return [(0, 0), (L, 0.0), (L * 0.6, H * 0.5), (L, H), (0, H)]


def build(variant):
    c = cfg_toast() if variant == "toast" else cfg_club()
    reset_scene()
    out = os.path.join(ROOT, c["folder"])
    texdir = os.path.join(out, "textures")
    M = make_mats(texdir)
    W, D, T = c["W"], c["D"], c["T"]
    zb = c["z_bottom"]

    parts = []
    parts.append(bread_slice("slice_bottom", c, zb, 0, M, "body", 1))
    z = zb + T
    for kind, h in c["layers"]:
        parts.append(filling(kind, c, z, h, M, len(parts)))
        z += h
    z_lid = z
    parts.append(bread_slice("slice_top", c, z_lid, c["lid_yaw"], M, "lid", 2))
    z_top = z_lid + T
    mid = (zb + T + z_lid) / 2  # centre of the filling gap

    # eyes peek out of the gap
    ez = c["eye_z"] or mid + 0.01
    front = -D / 2
    for side, sx in (("L", 1), ("R", -1)):
        ex = c["eye_x"] * sx
        er = c["eye_r"]
        parts.append(Part(f"eye_{side}", bm_sphere(er, (ex, front + 0.01, ez), (1, 0.55, 1), 10, 7), [M["eye"]], f"eye_{side}").ob)
        pr = c["pupil_r"]
        parts.append(Part(f"pupil_{side}", bm_sphere(pr, (ex - 0.012 * sx, front + 0.01 - er * 0.55 + pr * 0.25, ez - c["pupil_drop"]),
                                                       (1, 0.45, 1), 8, 6), [M["pupil"]], f"eye_{side}").ob)
        if c["brows"]:
            hi = ez + er * 0.85
            a = (ex - 0.11 * sx, front - 0.03, hi - 0.05)
            b = (ex + 0.12 * sx, front - 0.03, hi + 0.04)
            parts.append(Part(f"brow_{side}", bm_beam(a, b, 0.07, 0.07), [M["crust"]], "lid").ob)

    # mouth: little frown on the bottom slice's front
    kind, mw, mh = c["mouth"]
    mz = zb + T * 0.42
    my = front - 0.03
    pts = [(-mw, my, mz - mh * 0.6), (-mw * 0.4, my, mz + mh * 0.3), (mw * 0.4, my, mz + mh * 0.3), (mw, my, mz - mh * 0.6)]
    for i, (a, b) in enumerate(zip(pts, pts[1:])):
        parts.append(Part(f"mouth{i}", bm_beam(a, b, 0.018, 0.02), [M["mouth"]], "body").ob)

    # legs + boots
    hip_z = zb + 0.02
    hinge = Vector((0, D / 2 - 0.05, z_lid))
    face = Vector((0, front, ez))
    seam = Vector((0, 0, zb + T))
    fwd = Vector((0, 0.1, 0))  # +Y bones with no roll = axes identical to the mesh
    bones = [("root", (0, 0, 0), (0, 0, 0.15), None),
             ("body", (0, 0, zb), (0, 0, z_lid), "root"),
             ("stack_base", tuple(seam), tuple(seam + fwd), "body"),       # first filling attaches here
             ("lid_lift", tuple(hinge), tuple(hinge + fwd), "body"),       # game raises this by stack height
             ("lid", tuple(hinge), tuple(hinge + fwd), "lid_lift"),        # animated top slice (hinged at the back)
             ("face_lift", tuple(face), tuple(face + fwd), "body")]        # game raises this by half the stack
    fx, fy, fz = c["foot"]
    for side, sx in (("L", 1), ("R", -1)):
        hx = c["hip_x"] * sx
        kx = hx + c["stance"] * sx * 0.6
        ax = hx + c["stance"] * sx
        hip, knee, ankle = (hx, 0.0, hip_z), (kx, -0.03, hip_z * 0.5), (ax, 0.0, fz * 0.9)
        parts.append(limb_tube(f"leg_{side}", [hip, knee, ankle], [c["leg_r"]] * 3,
                               [f"leg_upper_{side}", f"leg_lower_{side}"], M["limb"]))
        parts.append(Part(f"boot_{side}", bm_box((fx, fy, fz), (ax, -fy * 0.22, fz / 2), bevel=0.02), [M["limb"]], f"foot_{side}").ob)
        bones += [(f"leg_upper_{side}", hip, knee, "body"),
                  (f"leg_lower_{side}", knee, ankle, f"leg_upper_{side}"),
                  (f"foot_{side}", ankle, (ax, -fy * 0.6, fz * 0.5), f"leg_lower_{side}")]
        e = Vector((ex := c["eye_x"] * sx, front + 0.01, ez))
        bones.append((f"eye_{side}", tuple(e), tuple(e + Vector((0, -0.1, 0))), "face_lift"))

    # arms + fists
    for side, key in (("L", "armL"), ("R", "armR")):
        sh, el, wr = c[key]
        shoulder = Vector((sh[0], sh[1], mid))
        elbow = Vector((el[0], el[1], mid + el[2]))
        wrist = Vector((wr[0], wr[1], mid + wr[2]))
        parts.append(limb_tube(f"arm_{side}", [shoulder, elbow, wrist], [c["arm_r"]] * 3,
                               [f"arm_upper_{side}", f"arm_lower_{side}"], M["limb"]))
        d = (wrist - elbow).normalized()
        fist = wrist + d * c["fist_r"] * 0.6
        parts.append(Part(f"fist_{side}", bm_sphere(c["fist_r"], tuple(fist), (1, 0.9, 0.95), 7, 5), [M["limb"]], f"hand_{side}").ob)
        parts.append(Part(f"thumb_{side}", bm_sphere(c["fist_r"] * 0.45, tuple(fist + Vector((0, -c["fist_r"] * 0.8, c["fist_r"] * 0.3))),
                                                     (1, 1, 1), 6, 4), [M["limb"]], f"hand_{side}").ob)
        bones += [(f"arm_upper_{side}", tuple(shoulder), tuple(elbow), "body"),
                  (f"arm_lower_{side}", tuple(elbow), tuple(wrist), f"arm_upper_{side}"),
                  (f"hand_{side}", tuple(wrist), tuple(wrist + d * c["fist_r"] * 1.6), f"arm_lower_{side}")]
        if side == "L":
            grip = fist

    # toothpick + flag in the left fist (own "prop" bone so it can be hidden or swapped)
    plen, pr = c["pick"]
    lean = Vector((0.05, 0, 1)).normalized() if variant == "club" else Vector((0, 0, 1))
    p0 = grip - lean * plen * 0.3
    p1 = grip + lean * plen * 0.7
    parts.append(Part("toothpick", bm_beam(tuple(p0), tuple(p1), pr, segs=5), [M["wood"]], "prop").ob)
    tip = p1 - lean * 0.03
    fk, fl, fh = c["flag"]
    poly = flag_poly(fk, fl, fh)
    fb = bm_extrude_poly(poly, -0.006, 0.006)
    bmesh.ops.rotate(fb, verts=fb.verts, cent=(0, 0, 0), matrix=Matrix.Rotation(math.radians(90), 3, 'X'))
    for i, v in enumerate(fb.verts):  # little wave in the cloth
        v.co.y += 0.02 * math.sin(v.co.x * 18)
    bmesh.ops.translate(fb, vec=tip - lean * fh, verts=fb.verts)
    box_uv(fb, 3)
    parts.append(Part("flag", fb, [M["flag"]], "prop").ob)
    parts.append(Part("flag_band", bm_cyl(pr * 1.6, 0.025, tuple(tip - lean * (fh + 0.03)), segs=6), [M["flag"]], "prop").ob)
    bones.append(("prop", tuple(grip), tuple(grip + lean * 0.25), "hand_L"))

    # death rolls the sandwich onto its side, so it lies the same way at any stack height
    c["_side_dz"] = (W / 2 + 0.045) - zb
    arm, body = build_rig(c["name"], bones, parts)
    animate(arm, c)

    os.makedirs(out, exist_ok=True)
    export_all(c["name"], out, arm, body)

    # previews
    extras = setup_render((480, 480))
    add_camera((0, 0, (z_top) * 0.55), 3.4 if variant == "toast" else 3.9, 1.2, fov=30, yaw=-22)
    render_still(os.path.join(out, "preview.png"), 2)
    render_sheet(arm, os.path.join(out, "anim_sheet.png"), ["Idle", "Run", "Attack", "Hit", "Death"], cols=6, cell=(200, 200))
    finish_for_checking(arm, out, z_top * 0.5, 3.2 if variant == 'toast' else 3.8)
    for o in extras + [bpy.data.objects["_Cam"]]:
        bpy.data.objects.remove(o, do_unlink=True)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out, f"{c['name']}.blend"))
    print("BUILT", c["name"], "verts", len(body.data.vertices), "tris",
          sum(len(p.vertices) - 2 for p in body.data.polygons))


# --------------------------------------------------------------------------- animation

def animate(arm, c):
    wind, strike = c["attack"]["wind"], c["attack"]["strike"]

    def idle(t, f):
        s = sin(t, 2)
        blink = 1.0 - 0.9 * (env(t, 0.70, 0.73) - env(t, 0.75, 0.78))
        return {
            "body": dict(loc=(0, 0, 0.008 * s), scale=(1 + 0.025 * s, 1 + 0.025 * s, 1 - 0.03 * s)),
            "lid": dict(loc=(0, 0, 0.01 * sin(t, 2, 0.12)), rot=[('X', 1.5 * sin(t, 2, 0.1))]),
            "eye_L": dict(scale=(1, 1, blink)), "eye_R": dict(scale=(1, 1, blink)),
            "arm_upper_L": dict(rot=[('X', 4 * sin(t, 1)), ('Y', -3 * sin(t, 2))]),
            "arm_upper_R": dict(rot=[('X', -4 * sin(t, 1)), ('Y', 3 * sin(t, 2))]),
            "prop": dict(rot=[('Y', 4 * sin(t, 1, 0.2))]),
        }

    def run(t, f):
        ph = 2 * math.pi * t
        pose = {}
        for side, off in (("L", 0.0), ("R", math.pi)):
            F = 34 * math.sin(ph + off)              # + = leg forward
            knee = 10 + 55 * max(0.0, math.cos(ph + off))
            pose[f"leg_upper_{side}"] = dict(rot=[('X', -F)])
            pose[f"leg_lower_{side}"] = dict(rot=[('X', knee)])
            pose[f"foot_{side}"] = dict(rot=[('X', (F - knee) * 0.7)])
            amp = 0.45 if side == "L" else 0.9      # left hand carries the toothpick
            pose[f"arm_upper_{side}"] = dict(rot=[('X', F * amp)])
            pose[f"arm_lower_{side}"] = dict(rot=[('X', -15)])
        bob = 0.03 * (0.5 + 0.5 * math.cos(2 * ph))
        pose["body"] = dict(loc=(0, 0, bob), rot=[('X', 8), ('Z', 5 * math.sin(ph))],
                            scale=(1, 1, 1 + 0.03 * math.cos(2 * ph)))
        pose["lid"] = dict(loc=(0, 0, 0.015 * (0.5 + 0.5 * math.cos(2 * ph - 0.9))))
        pose["prop"] = dict(rot=[('X', 10 + 6 * math.sin(ph))])
        return pose

    def attack(t, f):
        k = lambda i: keys(t, [(0, 0), (0.3, wind[i]), (0.45, strike[i]), (0.62, strike[i]), (1.0, 0)])
        return {
            "arm_upper_L": dict(rot=[('X', k(0))]),
            "arm_lower_L": dict(rot=[('X', k(1))]),
            "prop": dict(rot=[('X', k(2))]),
            "body": dict(rot=[('X', keys(t, [(0, 0), (0.3, -8), (0.45, 14), (0.62, 14), (1, 0)])),
                              ('Z', keys(t, [(0, 0), (0.3, 14), (0.45, -16), (0.62, -16), (1, 0)]))],
                         loc=(0, keys(t, [(0, 0), (0.3, 0.03), (0.45, -0.07), (0.62, -0.07), (1, 0)]), 0),
                         scale=(1, 1, keys(t, [(0, 1), (0.3, 1.06), (0.45, 0.92), (0.6, 1.0), (1, 1)]))),
            "lid": dict(loc=(0, 0, keys(t, [(0, 0), (0.42, 0), (0.5, 0.05), (0.7, 0), (1, 0)]))),
            "arm_upper_R": dict(rot=[('X', keys(t, [(0, 0), (0.3, -20), (0.45, 30), (0.62, 30), (1, 0)]))]),
            "leg_upper_L": dict(rot=[('X', keys(t, [(0, 0), (0.45, -18), (0.62, -18), (1, 0)]))]),
            "leg_upper_R": dict(rot=[('X', keys(t, [(0, 0), (0.45, 14), (0.62, 14), (1, 0)]))]),
        }

    def hit(t, f):
        a = keys(t, [(0, 0), (0.2, 1), (1, 0)])
        return {
            "body": dict(rot=[('X', -16 * a)], loc=(0, 0.06 * a, 0), scale=(1 + 0.08 * a, 1 + 0.08 * a, 1 - 0.12 * a)),
            "lid": dict(loc=(0, 0, 0.06 * a), rot=[('X', -10 * a)]),
            "eye_L": dict(scale=(1 + 0.25 * a,) * 3), "eye_R": dict(scale=(1 + 0.25 * a,) * 3),
            "arm_upper_L": dict(rot=[('Y', -50 * a)]), "arm_upper_R": dict(rot=[('Y', 50 * a)]),
            "arm_lower_L": dict(rot=[('Y', -20 * a)]), "arm_lower_R": dict(rot=[('Y', 20 * a)]),
        }

    def death(t, f):
        # hop, roll onto its right side (works at any stack height), legs kick then go limp
        roll = keys(t, [(0, 0), (0.1, 0), (0.42, 1.0)])
        hop = keys(t, [(0, 0), (0.1, -0.03), (0.25, 0.22), (0.42, 0.0)])
        land = keys(t, [(0, 0), (0.42, 0), (0.48, 1), (0.6, 0)])
        kick = keys(t, [(0, 0), (0.48, 0), (0.58, 1), (0.68, 0.2), (0.78, 0.8), (1.0, 0.3)])
        eyes = keys(t, [(0, 1), (0.42, 1), (0.52, 0.12)])
        return {
            "body": dict(rot=[('Y', -90 * roll)], loc=(0, 0, hop + c["_side_dz"] * roll),
                         scale=(1 - 0.12 * land, 1 + 0.06 * land, 1 + 0.06 * land)),
            "lid": dict(rot=[('X', -12 * land)]),
            "leg_upper_L": dict(rot=[('X', -35 * kick)]), "leg_upper_R": dict(rot=[('X', 35 * kick)]),
            "leg_lower_L": dict(rot=[('X', 40 * kick)]), "leg_lower_R": dict(rot=[('X', 40 * (1 - kick))]),
            "arm_upper_L": dict(rot=[('Y', -85 * roll), ('X', -15 * kick)]),   # top arm waves up
            "arm_upper_R": dict(rot=[('X', -65 * roll)]),                       # bottom arm flops forward
            "eye_L": dict(scale=(1, 1, eyes)), "eye_R": dict(scale=(1, 1, eyes)),
        }

    make_action(arm, "Idle", 48, True, idle)
    make_action(arm, "Run", 16, True, run)
    make_action(arm, "Attack", 20, False, attack)
    make_action(arm, "Hit", 12, False, hit)
    make_action(arm, "Death", 36, False, death)


if __name__ == "__main__":
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else ["toast"]
    build(argv[0])
