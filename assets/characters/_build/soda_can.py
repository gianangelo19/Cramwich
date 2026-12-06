"""Soda Can: big, slow, dented brute enemy with oversized fists.

  /Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python assets/characters/_build/soda_can.py
"""
import sys, os, math
sys.path.insert(0, os.path.dirname(__file__))
import importlib, common
importlib.reload(common)
from common import *
import bmesh
import numpy as np
from mathutils import Vector, Matrix

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
NAME, FOLDER = "SodaCan", "soda_can"

ZB, ZT = 0.55, 1.85          # can bottom / top
LZ0, LZ1 = 0.66, 1.60        # straight wall, where the printed wrap lives


def can_texture(tex):
    W, H = 96, 64
    t = Tex(W, H, (0.24, 0.40, 0.62), 31).noise(0.025)
    t.blotch((0.17, 0.30, 0.50), 14, 1.5, 4, 0.5)
    t.blotch((0.58, 0.58, 0.58), 16, 0.6, 1.8, 0.65)   # paint chipped to bare metal
    t.blotch((0.50, 0.33, 0.20), 7, 0.6, 1.5, 0.6)     # rust
    rng = np.random.default_rng(32)
    # torn paper label on the front (u=0.5 is the front of the can)
    u0, u1, v0, v1 = 0.27, 0.72, 0.12, 0.74
    lab = np.zeros((H, W), bool)
    left = u0 * W + np.cumsum(rng.integers(-1, 2, H)).clip(-3, 3)
    right = u1 * W + np.cumsum(rng.integers(-1, 2, H)).clip(-4, 2)
    bot = v0 * H + np.cumsum(rng.integers(-1, 2, W)).clip(-2, 3)
    top = v1 * H + np.cumsum(rng.integers(-1, 2, W)).clip(-4, 2)
    for y in range(H):
        for x in range(W):
            if left[y] <= x <= right[y] and bot[x] <= y <= top[x]:
                lab[y, x] = True
    # a ripped corner + a star-shaped hole
    yy, xx = np.mgrid[0:H, 0:W]
    lab &= ~((xx - u1 * W) + (yy - v1 * H) > -9)
    lab &= ~(((xx - 0.36 * W) ** 2 + (yy - 0.58 * H) ** 2) < 5)
    cream = np.array((0.86, 0.79, 0.64))
    t.px[lab] = cream + rng.normal(0, 0.03, (lab.sum(), 1))
    dirt = lab & (rng.random((H, W)) < 0.07)
    t.px[dirt] = (0.66, 0.56, 0.42)
    # red swoosh across the label
    uu, vv = xx / W, yy / H
    centre = 0.40 + (uu - 0.5) * 0.75 + 0.05 * np.sin(uu * 12)
    stripe = lab & (abs(vv - centre) < 0.07)
    t.px[stripe] = np.array((0.80, 0.25, 0.15)) + rng.normal(0, 0.03, (stripe.sum(), 1))
    # dark rim line under the label edge
    edge = ~lab & np.roll(lab, 1, axis=0)
    t.px[edge] *= 0.6
    return material("M_CanBody", t.save(tex, "T_CanBody"), rough=0.55, metal=0.25)


def build():
    reset_scene()
    out = os.path.join(ROOT, FOLDER)
    tex = os.path.join(out, "textures")
    body_m = can_texture(tex)
    metal = solid_tex(tex, "CanMetal", (0.62, 0.62, 0.64), 0.03, 33, 16,
                      lambda t: t.blotch((0.5, 0.36, 0.25), 4, 0.6, 1.5, 0.5).speckle((0.75, 0.75, 0.77), 0.05))
    metal.node_tree.nodes["Principled BSDF"].inputs["Metallic"].default_value = 0.4
    metal.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = 0.5
    armm = solid_tex(tex, "CanArm", (0.53, 0.54, 0.57), 0.03, 34, 32,
                     lambda t: t.blotch((0.26, 0.41, 0.62), 10, 2, 5, 0.85).blotch((0.48, 0.34, 0.24), 6, 0.6, 1.6, 0.6)
                                .speckle((0.68, 0.68, 0.7), 0.04))
    eye = solid_tex(tex, "EyeWhite", (0.92, 0.89, 0.80), 0.02, 5, 8)
    pupil = solid_tex(tex, "Pupil", (0.07, 0.05, 0.04), 0.015, 6, 8)
    dark = solid_tex(tex, "CanDark", (0.09, 0.09, 0.11), 0.015, 35, 8)

    parts = []
    # ---- the can: lathe with neck, rim and recessed lid
    prof = [(0.0, ZB), (0.33, ZB), (0.40, 0.60), (0.42, LZ0), (0.425, 1.13), (0.42, LZ1),
            (0.39, 1.72), (0.355, 1.79), (0.368, 1.83), (0.345, ZT), (0.32, 1.80), (0.0, 1.80)]
    bm = bm_lathe(prof, segs=12, phase=0.0)
    flat_jitter(bm, 0.012, 5, [v for v in bm.verts if LZ0 + 0.02 < v.co.z < LZ1 - 0.02])  # dents
    # a big dent on the upper left
    for v in bm.verts:
        d = (v.co - Vector((-0.3, -0.3, 1.25))).length
        if d < 0.25:
            v.co -= Vector((-0.3, -0.3, 0)).normalized() * 0.05 * (1 - d / 0.25)
    bm.normal_update()
    uvl = bm.loops.layers.uv.verify()
    for f in bm.faces:
        c = f.calc_center_median()
        if LZ0 - 0.005 < c.z < LZ1 + 0.005 and abs(f.normal.z) < 0.6:
            f.material_index = 0
            us = [math.atan2(l.vert.co.x, -l.vert.co.y) / (2 * math.pi) + 0.5 for l in f.loops]
            if max(us) - min(us) > 0.5:
                us = [u + 1 if u < 0.5 else u for u in us]
            for l, u in zip(f.loops, us):
                l[uvl].uv = (u, (l.vert.co.z - LZ0) / (LZ1 - LZ0))
        else:
            f.material_index = 1
            n = f.normal
            for l in f.loops:
                co = l.vert.co
                l[uvl].uv = ((co.x * 2, co.y * 2) if abs(n.z) > 0.6 else (math.atan2(co.x, -co.y) * 0.7, co.z * 2))
    parts.append(Part("can", bm, [body_m, metal], "body").ob)

    # drinking hole + pull tab (own bone so it can flick)
    parts.append(Part("hole", bm_box((0.12, 0.08, 0.02), (0, -0.16, 1.80), bevel=0.01), [dark], "body").ob)
    parts.append(Part("rivet", bm_cyl(0.03, 0.03, (0, 0.0, 1.81), segs=6), [metal], "tab").ob)
    tab = bm_torus(0.07, 0.02, 8, 4, scale=(1.0, 1.45, 0.45))
    bmesh.ops.translate(tab, vec=(0, 0.095, 0), verts=tab.verts)
    bmesh.ops.rotate(tab, verts=tab.verts, cent=(0, 0, 0), matrix=Matrix.Rotation(math.radians(62), 3, 'X'))
    bmesh.ops.translate(tab, vec=(0, -0.02, 1.815), verts=tab.verts)
    box_uv(tab, 3)
    parts.append(Part("tab", tab, [metal], "tab").ob)

    # ---- face: heavy-lidded angry eyes + frown
    ez = 1.53
    bones = [("root", (0, 0, 0), (0, 0, 0.2), None),
             ("body", (0, 0, ZB), (0, 0, ZT), "root"),
             ("tab", (0, -0.02, 1.815), (0, -0.02, 1.95), "body")]
    for side, sx in (("L", 1), ("R", -1)):
        ex = 0.15 * sx
        ey = -math.sqrt(0.42 ** 2 - ex ** 2) + 0.025
        parts.append(Part(f"eye_{side}", bm_sphere(0.1, (ex, ey, ez), (1, 0.5, 1), 8, 6), [eye], f"eye_{side}").ob)
        parts.append(Part(f"pupil_{side}", bm_sphere(0.054, (ex - 0.02 * sx, ey - 0.04, ez - 0.025), (1, 0.45, 1), 6, 4),
                          [pupil], f"eye_{side}").ob)
        # metal lid / brow sitting over the top of each eye
        a = (0.035 * sx, ey - 0.05, ez + 0.01)
        b = (0.27 * sx, ey - 0.01, ez + 0.085)
        parts.append(Part(f"brow_{side}", bm_beam(a, b, 0.075, 0.07), [armm], "body").ob)
        bones.append((f"eye_{side}", (ex, ey, ez), (ex, ey - 0.1, ez), "body"))
    mz, my = 1.40, -0.43
    mp = [(-0.08, my, mz - 0.025), (-0.03, my - 0.005, mz + 0.005), (0.03, my - 0.005, mz + 0.005), (0.08, my, mz - 0.025)]
    for i, (a, b) in enumerate(zip(mp, mp[1:])):
        parts.append(Part(f"mouth{i}", bm_beam(a, b, 0.022, 0.03), [dark], "body").ob)

    # ---- huge arms, chunky fists, short thick legs
    for side, sx in (("L", 1), ("R", -1)):
        sh = Vector((0.5 * sx, 0.0, 1.5))
        el = Vector((0.66 * sx, 0.03, 1.08))
        wr = Vector((0.70 * sx, -0.06, 0.74))
        parts.append(Part(f"shoulder_{side}", bm_sphere(0.17, tuple(sh), (1, 1, 1), 7, 5), [armm], f"arm_upper_{side}").ob)
        parts.append(limb_tube(f"arm_{side}", [sh, el, wr], [0.12, 0.13, 0.17], [f"arm_upper_{side}", f"arm_lower_{side}"], armm, 6, 1.6))
        d = (wr - el).normalized()
        fc = wr + d * 0.12
        parts.append(Part(f"fist_{side}", bm_box((0.27, 0.3, 0.27), tuple(fc), bevel=0.045), [armm], f"hand_{side}").ob)
        parts.append(Part(f"knuckles_{side}", bm_box((0.22, 0.08, 0.1), tuple(fc + Vector((0, -0.15, -0.04))), bevel=0.02),
                          [armm], f"hand_{side}").ob)
        bones += [(f"arm_upper_{side}", tuple(sh), tuple(el), "body"),
                  (f"arm_lower_{side}", tuple(el), tuple(wr), f"arm_upper_{side}"),
                  (f"hand_{side}", tuple(wr), tuple(wr + d * 0.25), f"arm_lower_{side}")]

        hip = Vector((0.2 * sx, 0.0, 0.62))
        knee = Vector((0.22 * sx, -0.04, 0.35))
        ank = Vector((0.23 * sx, 0.0, 0.13))
        parts.append(limb_tube(f"leg_{side}", [hip, knee, ank], [0.12, 0.12, 0.11], [f"leg_upper_{side}", f"leg_lower_{side}"], armm, 6, 1.6))
        parts.append(Part(f"foot_{side}", bm_box((0.3, 0.38, 0.15), (ank.x, -0.06, 0.075), bevel=0.035), [armm], f"foot_{side}").ob)
        bones += [(f"leg_upper_{side}", tuple(hip), tuple(knee), "body"),
                  (f"leg_lower_{side}", tuple(knee), tuple(ank), f"leg_upper_{side}"),
                  (f"foot_{side}", tuple(ank), (ank.x, -0.25, 0.06), f"leg_lower_{side}")]

    arm, body = build_rig(NAME, bones, parts)
    animate(arm)
    export_all(NAME, out, arm, body)

    extras = setup_render((480, 480))
    add_camera((0, 0, 1.0), 6.2, 1.6, fov=30, yaw=-25)
    render_still(os.path.join(out, "preview.png"), 2)
    render_sheet(arm, os.path.join(out, "anim_sheet.png"), ["Idle", "Run", "Attack", "Hit", "Death"], 6, (200, 200))
    finish_for_checking(arm, out, 1.0, 5.5)
    for o in extras + [bpy.data.objects["_Cam"]]:
        bpy.data.objects.remove(o, do_unlink=True)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out, f"{NAME}.blend"))
    print("BUILT", NAME, "verts", len(body.data.vertices), "tris", sum(len(p.vertices) - 2 for p in body.data.polygons))


def animate(arm):
    def idle(t, f):  # heavy breathing, knuckles twitch, tab wobble
        s = sin(t, 1)
        blink = 1.0 - 0.85 * (env(t, 0.8, 0.83) - env(t, 0.86, 0.9))
        return {
            "body": dict(scale=(1 - 0.012 * s, 1 - 0.012 * s, 1 + 0.02 * s), rot=[('Z', 2 * sin(t, 1, 0.25))]),
            "arm_upper_L": dict(rot=[('Y', -3 * s), ('X', 2 * sin(t, 1, 0.3))]),
            "arm_upper_R": dict(rot=[('Y', 3 * s), ('X', -2 * sin(t, 1, 0.3))]),
            "arm_lower_L": dict(rot=[('X', -4 * sin(t, 2))]), "arm_lower_R": dict(rot=[('X', -4 * sin(t, 2, 0.5))]),
            "tab": dict(rot=[('X', 8 * sin(t, 2))]),
            "eye_L": dict(scale=(1, 1, blink)), "eye_R": dict(scale=(1, 1, blink)),
        }

    def run(t, f):  # heavy stomping walk
        ph = 2 * math.pi * t
        pose = {}
        for side, off, sx in (("L", 0.0, 1), ("R", math.pi, -1)):
            F = 26 * math.sin(ph + off)
            knee = 8 + 40 * max(0.0, math.cos(ph + off))
            pose[f"leg_upper_{side}"] = dict(rot=[('X', -F)])
            pose[f"leg_lower_{side}"] = dict(rot=[('X', knee)])
            pose[f"foot_{side}"] = dict(rot=[('X', (F - knee) * 0.7)])
            pose[f"arm_upper_{side}"] = dict(rot=[('X', F * 0.7), ('Y', -6 * sx)])
            pose[f"arm_lower_{side}"] = dict(rot=[('X', -12 + 6 * math.sin(ph + off))])
        impact = abs(math.sin(ph)) ** 6  # sharp dip when a foot lands
        pose["body"] = dict(rot=[('X', 6), ('Y', 6 * math.sin(ph)), ('Z', 7 * math.sin(ph))],
                            loc=(0, 0, 0.05 * (0.5 + 0.5 * math.cos(2 * ph)) - 0.03 * impact),
                            scale=(1 + 0.02 * impact, 1 + 0.02 * impact, 1 - 0.03 * impact))
        pose["tab"] = dict(rot=[('X', 15 * math.cos(2 * ph))])
        return pose

    def attack(t, f):  # double-fist overhead slam
        k = lambda *p: keys(t, list(p))
        up = k((0, 0), (0.4, 1), (0.5, 0), (1, 0))
        arm_x = k((0, 0), (0.4, -165), (0.5, -55), (0.72, -55), (1, 0))
        low_x = k((0, 0), (0.4, -35), (0.5, 0), (0.72, 0), (1, 0))
        pose = {
            "body": dict(rot=[('X', k((0, 0), (0.4, -12), (0.5, 22), (0.72, 22), (1, 0)))],
                         loc=(0, k((0, 0), (0.5, -0.08), (0.72, -0.08), (1, 0)), k((0, 0), (0.4, 0.04), (0.5, -0.06), (0.72, -0.06), (1, 0))),
                         scale=(1, 1, k((0, 1), (0.4, 1.06), (0.5, 0.9), (0.6, 1.0), (1, 1)))),
            "tab": dict(rot=[('X', k((0, 0), (0.48, 0), (0.55, -50), (0.75, 20), (1, 0)))]),
            "leg_upper_L": dict(rot=[('X', k((0, 0), (0.5, -15), (0.72, -15), (1, 0)))]),
            "leg_upper_R": dict(rot=[('X', k((0, 0), (0.5, 15), (0.72, 15), (1, 0)))]),
            "leg_lower_L": dict(rot=[('X', k((0, 0), (0.5, 20), (0.72, 20), (1, 0)))]),
            "leg_lower_R": dict(rot=[('X', k((0, 0), (0.5, 25), (0.72, 25), (1, 0)))]),
        }
        for side, sx in (("L", 1), ("R", -1)):
            pose[f"arm_upper_{side}"] = dict(rot=[('X', arm_x), ('Y', 14 * sx * up)])
            pose[f"arm_lower_{side}"] = dict(rot=[('X', low_x)])
        return pose

    def hit(t, f):
        a = keys(t, [(0, 0), (0.2, 1), (1, 0)])
        return {
            "body": dict(rot=[('X', -9 * a), ('Z', 6 * a)], loc=(0, 0.06 * a, 0), scale=(1 + 0.04 * a, 1 + 0.04 * a, 1 - 0.06 * a)),
            "tab": dict(rot=[('X', -45 * a)]),
            "eye_L": dict(scale=(1 + 0.2 * a,) * 3), "eye_R": dict(scale=(1 + 0.2 * a,) * 3),
            "arm_upper_L": dict(rot=[('Y', -25 * a)]), "arm_upper_R": dict(rot=[('Y', 25 * a)]),
        }

    def death(t, f):  # wobble, then crash face-first, bounce
        k = lambda *p: keys(t, list(p))
        fall = k((0, 0), (0.1, -0.06), (0.2, 0.04), (0.55, 1.0), (0.63, 0.9), (0.72, 1.0))
        eyes = k((0, 1), (0.55, 1), (0.62, 0.1))
        return {
            "body": dict(rot=[('X', 88 * fall), ('Z', k((0, 0), (0.1, 6), (0.2, -6), (0.4, 0)))],
                         loc=(0, -0.1 * fall, -0.12 * fall)),
            "arm_upper_L": dict(rot=[('X', -150 * fall), ('Y', -35 * fall)]),
            "arm_upper_R": dict(rot=[('X', -150 * fall), ('Y', 35 * fall)]),
            "leg_upper_L": dict(rot=[('X', -35 * fall)]), "leg_upper_R": dict(rot=[('X', -20 * fall)]),
            "leg_lower_L": dict(rot=[('X', 45 * fall)]), "leg_lower_R": dict(rot=[('X', 30 * fall)]),
            "tab": dict(rot=[('X', k((0, 0), (0.55, 0), (0.6, 60), (0.75, -20), (0.9, 10), (1, 0)))]),
            "eye_L": dict(scale=(1, 1, eyes)), "eye_R": dict(scale=(1, 1, eyes)),
        }

    make_action(arm, "Idle", 48, True, idle)
    make_action(arm, "Run", 32, True, run)
    make_action(arm, "Attack", 28, False, attack)
    make_action(arm, "Hit", 12, False, hit)
    make_action(arm, "Death", 40, False, death)


if __name__ == "__main__":
    build()
