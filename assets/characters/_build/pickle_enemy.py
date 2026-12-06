"""Pickle: fast, angry little runner enemy.

  /Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python assets/characters/_build/pickle_enemy.py
"""
import sys, os, math, random
sys.path.insert(0, os.path.dirname(__file__))
import importlib, common
importlib.reload(common)
from common import *
import bmesh
from mathutils import Vector

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
NAME, FOLDER = "Pickle", "pickle"

Z0, Z1 = 0.24, 1.01      # body bottom / top
ZS = 0.62                # where the lower body bone meets the chest bone


def bend(z):
    """Pickles are a bit curved: offset along X by height."""
    return 0.035 * math.sin(math.pi * (z - Z0) / (Z1 - Z0))


def spine_w(co):
    w = ease((co.z - 0.5) / 0.25)
    return {"body": 1 - w, "chest": w}


def build():
    reset_scene()
    out = os.path.join(ROOT, FOLDER)
    tex = os.path.join(out, "textures")

    skin = solid_tex(tex, "PickleSkin", (0.38, 0.55, 0.14), 0.02, 21, 32,
                     lambda t: t.blotch((0.28, 0.42, 0.09), 8, 1.5, 3, 0.35)
                                .speckle((0.52, 0.66, 0.2), 0.03).speckle((0.24, 0.36, 0.06), 0.015))
    wart = solid_tex(tex, "PickleWart", (0.25, 0.38, 0.07), 0.03, 22, 8)
    limb = solid_tex(tex, "PickleLimb", (0.31, 0.46, 0.11), 0.03, 23, 16)
    eye = solid_tex(tex, "EyeWhite", (0.94, 0.90, 0.80), 0.02, 5, 8)
    pupil = solid_tex(tex, "Pupil", (0.07, 0.05, 0.04), 0.015, 6, 8)
    mouth = solid_tex(tex, "PickleMouth", (0.12, 0.16, 0.04), 0.02, 24, 8)
    tooth = solid_tex(tex, "Tooth", (0.94, 0.90, 0.76), 0.02, 25, 8)
    brow = solid_tex(tex, "PickleBrow", (0.18, 0.29, 0.05), 0.02, 26, 8)

    parts = []
    # ---- body: lathed capsule, slightly curved, flattened front-to-back
    prof = [(0.0, Z0), (0.09, 0.25), (0.15, 0.31), (0.175, 0.42), (0.182, 0.6),
            (0.177, 0.76), (0.158, 0.89), (0.11, 0.975), (0.0, Z1)]
    bm = bm_lathe(prof, segs=9, scale=(1, 0.88, 1), phase=math.pi / 9)
    for v in bm.verts:
        v.co.x += bend(v.co.z)
    flat_jitter(bm, 0.006, 3)
    box_uv(bm, 2.6)
    parts.append(Part("body", bm, [skin], weights=spine_w).ob)

    # ---- warts scattered over the skin, keeping the face clear
    rng = random.Random(7)
    placed = 0
    while placed < 22:
        z = rng.uniform(0.3, 0.95)
        a = rng.uniform(-math.pi, math.pi)
        if abs(a) < 0.9 and 0.62 < z < 0.97:
            continue
        r = 0.178 * math.sqrt(max(0.0, 1 - ((z - 0.62) / 0.42) ** 2)) + 0.004
        n = Vector((math.sin(a), -math.cos(a) * 0.88, 0)).normalized()
        c = Vector((math.sin(a) * r + bend(z), -math.cos(a) * r * 0.88, z))
        w = bm_cyl(0.03, 0.042, segs=5, r2=0.008)
        q = Vector((0, 0, 1)).rotation_difference(n)
        bmesh.ops.transform(w, matrix=q.to_matrix().to_4x4(), verts=w.verts)
        bmesh.ops.translate(w, vec=c, verts=w.verts)
        box_uv(w, 4)
        parts.append(Part(f"wart{placed}", w, [wart], weights=spine_w).ob)
        placed += 1

    # ---- face
    ez, front = 0.84, -0.142
    bones = [("root", (0, 0, 0), (0, 0, 0.15), None),
             ("body", (0, 0, Z0), (0, 0, ZS), "root"),
             ("chest", (0, 0, ZS), (0, 0, Z1), "body")]
    bx = bend(ez)
    for side, sx in (("L", 1), ("R", -1)):
        ex = bx + 0.066 * sx
        parts.append(Part(f"eye_{side}", bm_sphere(0.06, (ex, front, ez), (1, 0.6, 1), 8, 6), [eye], f"eye_{side}").ob)
        parts.append(Part(f"pupil_{side}", bm_sphere(0.032, (ex - 0.012 * sx, front - 0.03, ez - 0.012), (1, 0.5, 1), 6, 4),
                          [pupil], f"eye_{side}").ob)
        a = (bx + 0.012 * sx, front - 0.02, ez + 0.035)
        b = (bx + 0.13 * sx, front + 0.0, ez + 0.085)
        parts.append(Part(f"brow_{side}", bm_beam(a, b, 0.032, 0.03), [brow], "chest").ob)
        bones.append((f"eye_{side}", (ex, front, ez), (ex, front - 0.08, ez), "chest"))
    mz, my = 0.73, -0.158
    mpts = [(bx - 0.06, my, mz - 0.018), (bx - 0.02, my - 0.004, mz + 0.004), (bx + 0.02, my - 0.004, mz + 0.004), (bx + 0.06, my, mz - 0.018)]
    for i, (a, b) in enumerate(zip(mpts, mpts[1:])):
        parts.append(Part(f"mouth{i}", bm_beam(a, b, 0.016, 0.02), [mouth], "chest").ob)
    for sx in (-1, 1):
        parts.append(Part(f"tooth{sx}", bm_box((0.026, 0.014, 0.034), (bx + 0.015 * sx, my - 0.006, mz - 0.016), bevel=0.003),
                          [tooth], "chest").ob)

    # ---- arms (fists up, boxer guard) and legs
    for side, sx in (("L", 1), ("R", -1)):
        sh = Vector((0.15 * sx + bend(0.68), 0.0, 0.68))
        el = Vector((0.27 * sx, -0.04, 0.58))
        wr = Vector((0.29 * sx, -0.14, 0.67))
        parts.append(limb_tube(f"arm_{side}", [sh, el, wr], [0.022] * 3, [f"arm_upper_{side}", f"arm_lower_{side}"], limb, 5))
        d = (wr - el).normalized()
        fist = wr + d * 0.03
        parts.append(Part(f"fist_{side}", bm_sphere(0.046, tuple(fist), (1, 0.95, 1), 6, 5), [limb], f"hand_{side}").ob)
        bones += [(f"arm_upper_{side}", tuple(sh), tuple(el), "chest"),
                  (f"arm_lower_{side}", tuple(el), tuple(wr), f"arm_upper_{side}"),
                  (f"hand_{side}", tuple(wr), tuple(wr + d * 0.08), f"arm_lower_{side}")]

        hip = Vector((0.075 * sx, 0.0, 0.3))
        knee = Vector((0.09 * sx, -0.05, 0.17))
        ank = Vector((0.09 * sx, 0.0, 0.05))
        parts.append(limb_tube(f"leg_{side}", [hip, knee, ank], [0.026] * 3, [f"leg_upper_{side}", f"leg_lower_{side}"], limb, 5))
        parts.append(Part(f"foot_{side}", bm_box((0.075, 0.14, 0.055), (ank.x, -0.035, 0.0275), bevel=0.012), [limb], f"foot_{side}").ob)
        bones += [(f"leg_upper_{side}", tuple(hip), tuple(knee), "body"),
                  (f"leg_lower_{side}", tuple(knee), tuple(ank), f"leg_upper_{side}"),
                  (f"foot_{side}", tuple(ank), (ank.x, -0.11, 0.02), f"leg_lower_{side}")]

    arm, body = build_rig(NAME, bones, parts)
    animate(arm)
    export_all(NAME, out, arm, body)

    extras = setup_render((480, 480))
    add_camera((0, 0, 0.55), 3.1, 0.9, fov=30, yaw=-25)
    render_still(os.path.join(out, "preview.png"), 2)
    render_sheet(arm, os.path.join(out, "anim_sheet.png"), ["Idle", "Run", "Attack", "Hit", "Death"], 6, (200, 200))
    finish_for_checking(arm, out, 0.55, 2.6)
    for o in extras + [bpy.data.objects["_Cam"]]:
        bpy.data.objects.remove(o, do_unlink=True)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out, f"{NAME}.blend"))
    print("BUILT", NAME, "verts", len(body.data.vertices), "tris", sum(len(p.vertices) - 2 for p in body.data.polygons))


def animate(arm):
    def blink(t, at):
        return 1.0 - 0.9 * (env(t, at, at + 0.04) - env(t, at + 0.06, at + 0.1))

    def idle(t, f):
        s = sin(t, 2)
        b = blink(t, 0.6)
        return {
            "body": dict(loc=(0, 0, 0.012 * abs(sin(t, 2))), scale=(1 - 0.02 * s, 1 - 0.02 * s, 1 + 0.025 * s)),
            "chest": dict(rot=[('Z', 5 * sin(t, 1)), ('X', 3 * sin(t, 2, 0.2))]),
            "arm_upper_L": dict(rot=[('X', -6 * sin(t, 2, 0.1))]),
            "arm_upper_R": dict(rot=[('X', -6 * sin(t, 2, 0.6))]),
            "leg_upper_L": dict(rot=[('X', 3 * s)]), "leg_upper_R": dict(rot=[('X', -3 * s)]),
            "eye_L": dict(scale=(1, 1, b)), "eye_R": dict(scale=(1, 1, b)),
        }

    def run(t, f):
        ph = 2 * math.pi * t
        pose = {}
        for side, off in (("L", 0.0), ("R", math.pi)):
            F = 42 * math.sin(ph + off)
            knee = 12 + 70 * max(0.0, math.cos(ph + off))
            pose[f"leg_upper_{side}"] = dict(rot=[('X', -F)])
            pose[f"leg_lower_{side}"] = dict(rot=[('X', knee)])
            pose[f"foot_{side}"] = dict(rot=[('X', (F - knee) * 0.6)])
            pose[f"arm_upper_{side}"] = dict(rot=[('X', F * 1.1)])
            pose[f"arm_lower_{side}"] = dict(rot=[('X', -10)])
        pose["body"] = dict(rot=[('X', 14), ('Z', 6 * math.sin(ph))],
                            loc=(0, 0, 0.035 * (0.5 + 0.5 * math.cos(2 * ph))),
                            scale=(1, 1, 1 + 0.04 * math.cos(2 * ph)))
        pose["chest"] = dict(rot=[('X', 6), ('Z', -9 * math.sin(ph))])
        return pose

    def attack(t, f):  # wind back, lunge with a right hook
        k = lambda *p: keys(t, list(p))
        return {
            "body": dict(rot=[('X', k((0, 0), (0.3, -10), (0.45, 22), (0.65, 22), (1, 0)))],
                         loc=(0, k((0, 0), (0.3, 0.04), (0.45, -0.12), (0.65, -0.12), (1, 0)), 0)),
            "chest": dict(rot=[('X', k((0, 0), (0.3, -12), (0.45, 16), (0.65, 16), (1, 0))),
                               ('Z', k((0, 0), (0.3, -25), (0.45, 30), (0.65, 30), (1, 0)))]),
            "arm_upper_R": dict(rot=[('X', k((0, 0), (0.3, 35), (0.45, -70), (0.65, -70), (1, 0)))]),
            "arm_lower_R": dict(rot=[('X', k((0, 0), (0.3, -20), (0.45, 45), (0.65, 45), (1, 0)))]),
            "arm_upper_L": dict(rot=[('X', k((0, 0), (0.3, -15), (0.45, 25), (0.65, 25), (1, 0)))]),
            "leg_upper_L": dict(rot=[('X', k((0, 0), (0.45, -30), (0.65, -30), (1, 0)))]),
            "leg_upper_R": dict(rot=[('X', k((0, 0), (0.45, 25), (0.65, 25), (1, 0)))]),
            "leg_lower_R": dict(rot=[('X', k((0, 0), (0.45, 20), (0.65, 20), (1, 0)))]),
        }

    def hit(t, f):
        a = keys(t, [(0, 0), (0.2, 1), (1, 0)])
        return {
            "body": dict(rot=[('X', -10 * a)], loc=(0, 0.05 * a, 0), scale=(1 + 0.1 * a, 1 + 0.1 * a, 1 - 0.12 * a)),
            "chest": dict(rot=[('X', -22 * a), ('Z', 8 * a)]),
            "eye_L": dict(scale=(1 + 0.3 * a,) * 3), "eye_R": dict(scale=(1 + 0.3 * a,) * 3),
            "arm_upper_L": dict(rot=[('Y', -40 * a)]), "arm_upper_R": dict(rot=[('Y', 40 * a)]),
        }

    def death(t, f):  # topples onto its back, bounces, legs twitch
        fall = keys(t, [(0, 0), (0.15, 0.1), (0.45, 1.0), (0.55, 0.9), (0.65, 1.0)])
        twitch = keys(t, [(0, 0), (0.5, 0), (0.6, 1), (0.7, 0.3), (0.8, 0.9), (1, 0.4)])
        eyes = keys(t, [(0, 1), (0.45, 1), (0.55, 0.1)])
        return {
            "body": dict(rot=[('X', -90 * fall)], loc=(0, 0.05 * fall, -0.07 * fall)),
            "chest": dict(rot=[('X', -8 * fall)]),
            "leg_upper_L": dict(rot=[('X', -60 * twitch)]), "leg_upper_R": dict(rot=[('X', -35 * (1 - twitch) - 20 * fall)]),
            "leg_lower_L": dict(rot=[('X', 40 * twitch)]),
            "arm_upper_L": dict(rot=[('Y', -70 * fall)]), "arm_upper_R": dict(rot=[('Y', 70 * fall)]),
            "arm_lower_L": dict(rot=[('X', 30 * fall)]), "arm_lower_R": dict(rot=[('X', 30 * fall)]),
            "eye_L": dict(scale=(1, 1, eyes)), "eye_R": dict(scale=(1, 1, eyes)),
        }

    make_action(arm, "Idle", 32, True, idle)
    make_action(arm, "Run", 12, True, run)
    make_action(arm, "Attack", 16, False, attack)
    make_action(arm, "Hit", 10, False, hit)
    make_action(arm, "Death", 30, False, death)


if __name__ == "__main__":
    build()
