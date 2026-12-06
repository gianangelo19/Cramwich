"""Builds Cramwich's first level, THE FRIDGE, in Blender (run headless, see build_level.sh).

Same recipe as the characters: low-poly bmesh shapes, flat shading, tiny pixel textures with
nearest filtering. Every prop is its own object with its origin at its base, so Unreal's
"Import Into Level" places one Static Mesh actor per prop.

Conventions: meters, +Z up, +Y = back wall, -Y = fridge door. The playable floor is 72 m x 56 m.
Toast (the player) is 0.85 m tall, so the food is giant on purpose.

Outputs (assets/levels/fridge/):
  Fridge.blend, SM_FridgeLevel.fbx, FridgeLevel.glb, textures/, markers.json, stats.json
"""
import sys, os, json, math, random, zlib
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.abspath(os.path.join(HERE, "..", "..", "characters", "_build")))
import bpy, bmesh
import numpy as np
from mathutils import Vector, Matrix, Euler
from common import Tex, material, box_uv, cyl_uv, reset_scene, bm_extrude_poly, bm_beam, bm_torus, _xform

ROOT = os.path.abspath(os.path.join(HERE, "..", "fridge"))
TEXDIR = os.path.join(ROOT, "textures")
os.makedirs(TEXDIR, exist_ok=True)

W, D, H = 72.0, 56.0, 22.0          # floor width (X), depth (Y), height to the glass shelf
HX, HY = W / 2, D / 2
rad = math.radians

# =========================================================================== textures

FONT = {
    'M': ["10001", "11011", "10101", "10101", "10001", "10001", "10001"],
    'I': ["11111", "00100", "00100", "00100", "00100", "00100", "11111"],
    'L': ["10000", "10000", "10000", "10000", "10000", "10000", "11111"],
    'K': ["10001", "10010", "10100", "11000", "10100", "10010", "10001"],
    'J': ["00111", "00010", "00010", "00010", "00010", "10010", "01100"],
    'A': ["01110", "10001", "10001", "11111", "10001", "10001", "10001"],
    'D': ["11110", "10001", "10001", "10001", "10001", "10001", "11110"],
    'E': ["11111", "10000", "10000", "11110", "10000", "10000", "11111"],
    'O': ["01110", "10001", "10001", "10001", "10001", "10001", "01110"],
    'S': ["01111", "10000", "10000", "01110", "00001", "00001", "11110"],
}


def text(t, s, x, y, col, sc=1):
    """Pixel letters; (x, y) is the bottom-left corner (row 0 = bottom)."""
    cx = x
    for ch in s:
        for r, row in enumerate(FONT[ch]):
            for c, bit in enumerate(row):
                if bit == '1':
                    yy, xx = y + (6 - r) * sc, cx + c * sc
                    t.px[yy:yy + sc, xx:xx + sc] = col
        cx += 6 * sc


def text_w(s, sc):
    return (6 * len(s) - 1) * sc


def rect(t, x0, y0, x1, y1, col, a=1.0):
    t.px[y0:y1, x0:x1] = t.px[y0:y1, x0:x1] * (1 - a) + np.array(col) * a


def hstripes(t, period, width, col, off=0, a=1.0):
    for y in range(off, t.h, period):
        rect(t, 0, y, t.w, min(t.h, y + width), col, a)


def vstripes(t, period, width, col, off=0, a=1.0):
    for x in range(off, t.w, period):
        rect(t, x, 0, min(t.w, x + width), t.h, col, a)


def disc(t, cx, cy, r, col):
    yy, xx = np.mgrid[0:t.h, 0:t.w]
    m = (xx - cx) ** 2 + (yy - cy) ** 2 <= r * r
    t.px[m] = col


MAT = {}


def mat(name, w, h, base, paint=None, noise=0.03, rough=0.8, metal=0.0, alpha=None, emit=0.0):
    t = Tex(w, h, base, zlib.crc32(name.encode()) % 10000)
    if noise:
        t.noise(noise)
    if paint:
        paint(t)
    img = t.save(TEXDIR, "T_" + name)
    m = material("M_" + name, img, rough, metal)
    nt = m.node_tree
    bsdf = nt.nodes["Principled BSDF"]
    tex = [n for n in nt.nodes if n.type == 'TEX_IMAGE'][0]
    if alpha is not None:
        bsdf.inputs["Alpha"].default_value = alpha
        for attr, val in (("surface_render_method", 'DITHERED'), ("blend_method", 'BLEND')):
            try:
                setattr(m, attr, val)
            except Exception:
                pass
        m.diffuse_color = (*m.diffuse_color[:3], alpha)
    if emit:
        nt.links.new(tex.outputs["Color"], bsdf.inputs["Emission Color"])
        bsdf.inputs["Emission Strength"].default_value = emit
    MAT[name] = m
    return m


def make_materials():
    # ---- the fridge itself
    def wall(t):
        hstripes(t, 16, 1, (0.80, 0.85, 0.88), off=0)
        hstripes(t, 16, 1, (0.98, 0.99, 1.0), off=1)
    mat("FridgeWall", 32, 32, (0.82, 0.87, 0.91), wall, 0.012, rough=0.45)

    def floor(t):
        hstripes(t, 8, 2, (0.58, 0.67, 0.75), off=0)
        hstripes(t, 8, 1, (0.86, 0.91, 0.95), off=2)
        t.speckle((0.56, 0.65, 0.74), 0.015)
    mat("FridgeFloor", 32, 32, (0.70, 0.78, 0.85), floor, 0.015, rough=0.4)

    def frost(t):
        t.blotch((0.97, 0.99, 1.0), 26, 1, 2.5)
        t.speckle((0.74, 0.86, 0.96), 0.05)
        t.speckle((1.0, 1.0, 1.0), 0.04)
    mat("Frost", 32, 32, (0.86, 0.93, 0.98), frost, 0.025, rough=0.7)
    mat("Trim", 16, 16, (0.96, 0.97, 0.97), None, 0.01, rough=0.35)
    mat("Rubber", 16, 16, (0.55, 0.59, 0.62), lambda t: hstripes(t, 4, 1, (0.42, 0.46, 0.5)), 0.02, rough=0.9)
    mat("Metal", 16, 16, (0.74, 0.77, 0.80), lambda t: vstripes(t, 5, 1, (0.86, 0.88, 0.9)), 0.03, rough=0.3, metal=0.8)

    def rail(t):
        for y in range(2, 32, 6):
            rect(t, 6, y, 10, y + 3, (0.25, 0.27, 0.3))
    mat("ShelfRail", 16, 32, (0.80, 0.82, 0.85), rail, 0.02, rough=0.3, metal=0.7)
    mat("VentDark", 16, 16, (0.22, 0.25, 0.28), None, 0.03, rough=0.8)
    mat("Lamp", 16, 16, (0.92, 0.97, 1.0), lambda t: hstripes(t, 4, 1, (0.80, 0.90, 1.0)), 0.01, rough=0.2, emit=6.0)

    def dial(t):
        for i in range(0, 16, 4):
            rect(t, i, 0, i + 1, 16, (0.55, 0.62, 0.7))
    mat("Dial", 16, 16, (0.93, 0.95, 0.97), dial, 0.01, rough=0.35)
    mat("Glass", 16, 16, (0.78, 0.90, 0.96), lambda t: t.speckle((0.95, 0.98, 1.0), 0.06), 0.015, rough=0.08, alpha=0.30)
    mat("CrisperPlastic", 16, 16, (0.66, 0.88, 0.76), lambda t: hstripes(t, 8, 1, (0.78, 0.95, 0.85)), 0.015, rough=0.2, alpha=0.48)
    mat("BinPlastic", 16, 16, (0.72, 0.86, 0.96), lambda t: hstripes(t, 8, 1, (0.86, 0.94, 1.0)), 0.015, rough=0.2, alpha=0.55)

    # ---- dairy + eggs
    mat("Egg", 16, 16, (0.97, 0.91, 0.78), lambda t: t.speckle((0.84, 0.74, 0.60), 0.05), 0.02, rough=0.6)

    def pulp(t):
        t.speckle((0.62, 0.58, 0.52), 0.08)
        t.speckle((0.90, 0.87, 0.80), 0.05)
    mat("EggCarton", 32, 32, (0.80, 0.76, 0.68), pulp, 0.04, rough=1.0)

    def milk(t):
        rect(t, 0, 0, 128, 6, (0.36, 0.68, 0.30))               # grass strip
        rect(t, 0, 10, 128, 38, (0.20, 0.44, 0.82))             # blue band
        rect(t, 0, 37, 128, 38, (0.85, 0.15, 0.15))
        tw = text_w("MILK", 3)
        text(t, "MILK", (128 - tw) // 2, 14, (0.98, 0.98, 0.98), 3)
        disc(t, 14, 24, 5, (0.98, 0.98, 0.98))                   # milk drop
        rect(t, 13, 28, 16, 33, (0.98, 0.98, 0.98))
        disc(t, 114, 24, 5, (0.98, 0.98, 0.98))
        rect(t, 113, 28, 116, 33, (0.98, 0.98, 0.98))
        for cx, cy, r in ((30, 43, 2), (60, 42, 3), (96, 44, 2), (8, 7, 1)):
            disc(t, cx, cy, r, (0.12, 0.12, 0.14))              # cow spots
    mat("MilkLabel", 128, 48, (0.97, 0.97, 0.96), milk, 0.012, rough=0.55)
    mat("MilkPlain", 16, 16, (0.95, 0.96, 0.97), lambda t: rect(t, 0, 6, 16, 10, (0.20, 0.44, 0.82)), 0.01, rough=0.55)
    mat("MilkCap", 16, 16, (0.18, 0.40, 0.80), None, 0.02, rough=0.4)
    mat("Butter", 16, 16, (0.99, 0.89, 0.52), None, 0.025, rough=0.45)

    def wrap(t):
        rect(t, 0, 5, 32, 11, (0.25, 0.45, 0.85))
        t.speckle((0.80, 0.82, 0.86), 0.08)
    mat("ButterWrap", 32, 16, (0.95, 0.95, 0.93), wrap, 0.02, rough=0.6)
    mat("Cheese", 32, 32, (1.0, 0.82, 0.30), lambda t: t.blotch((0.86, 0.62, 0.14), 8, 1.5, 3.5), 0.025, rough=0.55)
    mat("CheeseRind", 16, 16, (0.95, 0.66, 0.20), lambda t: t.speckle((0.82, 0.52, 0.12), 0.1), 0.03, rough=0.7)
    mat("CheeseHole", 16, 16, (0.80, 0.55, 0.12), lambda t: t.speckle((0.7, 0.45, 0.08), 0.1), 0.02, rough=0.6)
    mat("Cheddar", 32, 32, (0.98, 0.58, 0.16), lambda t: t.speckle((1.0, 0.72, 0.32), 0.06), 0.025, rough=0.6)

    # ---- carbs + leftovers
    def cracker(t):
        for y in range(3, 32, 8):
            for x in range(3, 32, 8):
                rect(t, x, y, x + 2, y + 2, (0.56, 0.38, 0.18))
                rect(t, x, y - 1, x + 2, y, (0.98, 0.82, 0.52))
    mat("Cracker", 32, 32, (0.89, 0.68, 0.38), cracker, 0.035, rough=0.9)

    def pizza(t):
        t.blotch((1.0, 0.92, 0.56), 10, 1, 3)
        t.speckle((0.25, 0.55, 0.2), 0.012)
    mat("PizzaTop", 32, 32, (1.0, 0.80, 0.36), pizza, 0.03, rough=0.5)
    mat("Pepperoni", 16, 16, (0.76, 0.16, 0.10), lambda t: t.speckle((0.92, 0.55, 0.45), 0.08), 0.03, rough=0.45)
    mat("Crust", 16, 16, (0.86, 0.60, 0.30), lambda t: t.speckle((0.62, 0.40, 0.18), 0.1), 0.03, rough=0.9)

    def takeout(t):
        rect(t, 0, 24, 64, 26, (0.82, 0.12, 0.12))
        rect(t, 0, 27, 64, 28, (0.82, 0.12, 0.12))
        for cx in (8, 24, 40, 56):
            disc(t, cx, 13, 5, (0.82, 0.12, 0.12))
            disc(t, cx, 13, 3, (0.97, 0.96, 0.93))
    mat("Takeout", 64, 32, (0.97, 0.96, 0.93), takeout, 0.012, rough=0.7)
    mat("Noodles", 16, 16, (0.96, 0.82, 0.48), lambda t: hstripes(t, 3, 1, (0.86, 0.68, 0.32)), 0.03, rough=0.5)
    mat("Wood", 32, 32, (0.78, 0.56, 0.33), lambda t: hstripes(t, 5, 1, (0.62, 0.42, 0.22)), 0.03, rough=0.8)
    mat("Toothpick", 16, 16, (0.92, 0.80, 0.56), None, 0.03, rough=0.8)

    def card(t):
        rect(t, 0, 20, 32, 26, (0.82, 0.20, 0.16))
        rect(t, 0, 4, 32, 6, (0.95, 0.85, 0.4))
    mat("Cardboard", 32, 32, (0.74, 0.56, 0.36), card, 0.03, rough=0.95)
    mat("Awning", 16, 16, (0.97, 0.96, 0.94), lambda t: vstripes(t, 8, 4, (0.85, 0.15, 0.15)), 0.01, rough=0.8)
    mat("ChefHat", 16, 16, (0.98, 0.98, 0.97), lambda t: vstripes(t, 4, 1, (0.88, 0.89, 0.9)), 0.01, rough=0.8)

    def sign(t):
        rect(t, 0, 0, 48, 1, (0.95, 0.85, 0.6))
        rect(t, 0, 15, 48, 16, (0.95, 0.85, 0.6))
        text(t, "DELI", (48 - text_w("DELI", 1)) // 2, 4, (0.98, 0.92, 0.75), 1)
    mat("DeliSign", 48, 16, (0.22, 0.15, 0.11), sign, 0.02, rough=0.8)
    mat("Brass", 16, 16, (0.95, 0.72, 0.30), None, 0.03, rough=0.3, metal=0.9)

    # ---- sweet + sticky
    mat("Jello", 16, 16, (0.86, 0.10, 0.16), lambda t: t.speckle((1.0, 0.55, 0.55), 0.05), 0.03, rough=0.12, alpha=0.88)
    mat("JelloGreen", 16, 16, (0.36, 0.86, 0.26), lambda t: t.speckle((0.75, 1.0, 0.6), 0.05), 0.03, rough=0.12, alpha=0.88)
    mat("JelloOrange", 16, 16, (1.0, 0.55, 0.10), lambda t: t.speckle((1.0, 0.85, 0.5), 0.05), 0.03, rough=0.12, alpha=0.88)
    mat("Plate", 16, 16, (0.96, 0.97, 0.98), lambda t: rect(t, 0, 12, 16, 13, (0.3, 0.5, 0.85)), 0.01, rough=0.25)
    mat("Jam", 16, 16, (0.62, 0.03, 0.09), lambda t: t.speckle((0.95, 0.72, 0.3), 0.03), 0.03, rough=0.15)
    mat("JarGlass", 16, 16, (0.84, 0.94, 0.94), lambda t: vstripes(t, 8, 1, (0.97, 1.0, 1.0)), 0.015, rough=0.06, alpha=0.32)

    def jamlabel(t):
        rect(t, 0, 0, 64, 2, (0.82, 0.10, 0.12))
        rect(t, 0, 22, 64, 24, (0.82, 0.10, 0.12))
        for x0 in (0, 32):
            text(t, "JAM", x0 + 3, 8, (0.78, 0.06, 0.1), 1)
            disc(t, x0 + 26, 11, 3, (0.85, 0.1, 0.12))
            rect(t, x0 + 25, 14, x0 + 28, 16, (0.25, 0.6, 0.2))
    mat("JamLabel", 64, 24, (0.96, 0.91, 0.78), jamlabel, 0.012, rough=0.7)

    def gingham(t):
        for y in range(16):
            for x in range(16):
                a = ((x // 4) % 2) + ((y // 4) % 2)
                t.px[y, x] = [(0.98, 0.97, 0.95), (0.92, 0.55, 0.55), (0.82, 0.12, 0.14)][a]
    mat("Gingham", 16, 16, (1, 1, 1), gingham, 0.0, rough=0.8)
    mat("MilkSpill", 16, 16, (1.0, 0.99, 0.94), lambda t: t.speckle((1, 1, 1), 0.1), 0.008, rough=0.05)
    mat("FizzSpill", 16, 16, (0.42, 0.22, 0.10), lambda t: t.speckle((0.8, 0.6, 0.4), 0.05), 0.02, rough=0.08, alpha=0.9)
    mat("Yolk", 16, 16, (1.0, 0.70, 0.08), None, 0.02, rough=0.1)
    mat("EggWhite", 16, 16, (0.97, 0.97, 0.90), None, 0.01, rough=0.08, alpha=0.85)

    # ---- veg
    mat("Broccoli", 32, 32, (0.17, 0.44, 0.15), lambda t: (t.blotch((0.30, 0.60, 0.22), 40, 1, 2), t.speckle((0.07, 0.24, 0.07), 0.08)), 0.03, rough=0.95)
    mat("Stem", 16, 16, (0.56, 0.78, 0.38), lambda t: vstripes(t, 4, 1, (0.68, 0.88, 0.5)), 0.025, rough=0.8)
    mat("Lettuce", 32, 32, (0.52, 0.84, 0.32), lambda t: (vstripes(t, 8, 1, (0.80, 0.96, 0.60)), t.speckle((0.40, 0.70, 0.22), 0.06)), 0.03, rough=0.7)
    mat("Carrot", 16, 16, (0.96, 0.50, 0.10), lambda t: hstripes(t, 4, 1, (0.80, 0.36, 0.06)), 0.03, rough=0.7)
    mat("Tomato", 16, 16, (0.90, 0.14, 0.10), lambda t: t.speckle((1.0, 0.5, 0.4), 0.03), 0.025, rough=0.3)
    mat("Cucumber", 16, 16, (0.16, 0.42, 0.16), lambda t: t.speckle((0.5, 0.75, 0.35), 0.1), 0.03, rough=0.6)
    mat("Pickle", 16, 16, (0.35, 0.58, 0.18), lambda t: t.speckle((0.55, 0.78, 0.3), 0.12), 0.04, rough=0.6)
    mat("Brine", 16, 16, (0.64, 0.80, 0.42), None, 0.02, rough=0.1, alpha=0.55)
    mat("Grape", 16, 16, (0.46, 0.20, 0.55), lambda t: t.speckle((0.7, 0.5, 0.8), 0.05), 0.03, rough=0.3)
    mat("Pea", 16, 16, (0.42, 0.76, 0.22), None, 0.04, rough=0.5)
    mat("Cookie", 16, 16, (0.85, 0.62, 0.32), lambda t: t.speckle((0.65, 0.42, 0.2), 0.08), 0.04, rough=0.9)
    mat("Choc", 16, 16, (0.30, 0.17, 0.09), None, 0.03, rough=0.6)
    mat("Ice", 16, 16, (0.78, 0.92, 0.99), lambda t: (t.speckle((1, 1, 1), 0.1), hstripes(t, 7, 1, (0.92, 0.98, 1.0))), 0.02, rough=0.06, alpha=0.72)

    # ---- bottles + cans
    def bottle(body, label, icon, cap_col):
        def p(t):
            rect(t, 0, 0, 32, 64, body)
            rect(t, 0, 18, 32, 40, label)
            rect(t, 0, 18, 32, 19, cap_col)
            rect(t, 0, 39, 32, 40, cap_col)
            for x0 in (0, 16):
                disc(t, x0 + 8, 29, 4, icon)
                rect(t, x0 + 7, 33, x0 + 10, 35, (0.25, 0.6, 0.2))
        return p
    mat("Ketchup", 32, 64, (0.8, 0.08, 0.06), bottle((0.80, 0.08, 0.06), (0.97, 0.95, 0.9), (0.85, 0.1, 0.08), (0.2, 0.55, 0.2)), 0.015, rough=0.25)
    mat("Mustard", 32, 64, (0.96, 0.78, 0.10), bottle((0.96, 0.78, 0.10), (0.85, 0.16, 0.12), (0.98, 0.85, 0.2), (0.98, 0.95, 0.9)), 0.015, rough=0.25)
    mat("Juice", 32, 64, (1.0, 0.60, 0.10), bottle((1.0, 0.60, 0.10), (0.98, 0.97, 0.92), (1.0, 0.55, 0.05), (0.3, 0.6, 0.2)), 0.015, rough=0.12, alpha=0.9)
    mat("HotSauce", 32, 64, (0.55, 0.05, 0.04), bottle((0.55, 0.05, 0.04), (0.1, 0.1, 0.1), (0.9, 0.2, 0.1), (0.95, 0.8, 0.3)), 0.015, rough=0.2)
    mat("CapWhite", 16, 16, (0.96, 0.96, 0.95), None, 0.01, rough=0.4)
    mat("CapRed", 16, 16, (0.85, 0.12, 0.10), None, 0.02, rough=0.4)

    def soda(t):
        rect(t, 0, 0, 64, 3, (0.80, 0.82, 0.85))
        rect(t, 0, 29, 64, 32, (0.80, 0.82, 0.85))
        for x in range(64):
            y = int(14 + 4 * math.sin(x / 64 * 4 * math.pi))
            rect(t, x, y, x + 1, y + 3, (0.98, 0.98, 0.98))
        for x0 in (4, 36):
            text(t, "SODA", x0, 20, (0.98, 0.98, 0.98), 1)
    mat("SodaCan", 64, 32, (0.82, 0.10, 0.12), soda, 0.015, rough=0.3, metal=0.4)
    mat("CanTop", 16, 16, (0.80, 0.82, 0.85), lambda t: disc(t, 8, 8, 6, (0.70, 0.72, 0.76)), 0.02, rough=0.25, metal=0.9)
    mat("RingPlastic", 16, 16, (0.90, 0.96, 0.96), None, 0.01, rough=0.15, alpha=0.6)
    mat("CapBlue", 16, 16, (0.20, 0.42, 0.82), lambda t: disc(t, 8, 8, 5, (0.96, 0.96, 0.96)), 0.02, rough=0.3, metal=0.6)
    mat("CapGold", 16, 16, (0.93, 0.75, 0.30), lambda t: disc(t, 8, 8, 5, (0.85, 0.15, 0.12)), 0.02, rough=0.3, metal=0.6)
    mat("JarLid", 16, 16, (0.48, 0.62, 0.26), lambda t: hstripes(t, 3, 1, (0.6, 0.75, 0.35)), 0.02, rough=0.35, metal=0.6)

    # ---- the reward chest + misc
    mat("Lunchbox", 32, 32, (0.86, 0.17, 0.14), lambda t: rect(t, 0, 0, 32, 2, (0.62, 0.08, 0.06)), 0.025, rough=0.4)
    mat("LunchboxLid", 32, 32, (0.98, 0.88, 0.58), lambda t: rect(t, 0, 12, 32, 18, (0.86, 0.17, 0.14)), 0.02, rough=0.4)
    mat("Handle", 16, 16, (0.12, 0.12, 0.14), None, 0.02, rough=0.5)
    mat("Gold", 16, 16, (1.0, 0.80, 0.25), None, 0.02, rough=0.25, metal=0.9)
    mat("ChestGlow", 16, 16, (1.0, 0.82, 0.30), lambda t: disc(t, 8, 8, 5, (1.0, 0.95, 0.7)), 0.0, rough=0.5, emit=3.0)
    mat("Yogurt", 16, 16, (0.96, 0.96, 0.98), lambda t: rect(t, 0, 6, 16, 11, (0.55, 0.35, 0.75)), 0.01, rough=0.5)


# =========================================================================== geometry

COLL = {}


def coll(name, parent=None):
    if name not in COLL:
        c = bpy.data.collections.new(name)
        (parent or bpy.context.scene.collection).children.link(c)
        COLL[name] = c
    return COLL[name]


def uv_fit(bm):
    """Each side of the shape shows the whole texture once (labels, signs)."""
    bm.normal_update()
    uvl = bm.loops.layers.uv.verify()
    cs = [v.co for v in bm.verts]
    mn = Vector((min(c.x for c in cs), min(c.y for c in cs), min(c.z for c in cs)))
    mx = Vector((max(c.x for c in cs), max(c.y for c in cs), max(c.z for c in cs)))
    ex = Vector([max(1e-6, e) for e in (mx - mn)])
    for f in bm.faces:
        n = f.normal
        ax = max(range(3), key=lambda i: abs(n[i]))
        for l in f.loops:
            c = l.vert.co - mn
            if ax == 0:
                u, v = c.y / ex.y, c.z / ex.z
                u = u if n.x > 0 else 1 - u
            elif ax == 1:
                u, v = c.x / ex.x, c.z / ex.z
                u = u if n.y < 0 else 1 - u
            else:
                u, v = c.x / ex.x, c.y / ex.y
            l[uvl].uv = (u, v)


def wuv(bm, s=0.5):
    bm.normal_update()
    box_uv(bm, s)
    return bm


def box(size, loc=(0, 0, 0), rot=(0, 0, 0), bevel=0.0, uv='w', s=0.5, segs=1):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.scale(bm, vec=Vector(size), verts=bm.verts)
    if bevel > 0:
        bmesh.ops.bevel(bm, geom=bm.edges[:], offset=bevel, segments=segs, affect='EDGES', profile=0.5)
    if uv == 'fit':
        uv_fit(bm)
    _xform(bm, loc, rot)
    if uv == 'w':
        wuv(bm, s)
    return bm


def lathe(profile, segs=12, loc=(0, 0, 0), rot=(0, 0, 0), cap0=True, cap1=True, uv='cyl', s=0.5,
          rfn=None, phase=0.0, closed=False):
    """Surface of revolution around Z. profile = [(radius, z), ...]. rfn(seg, ring) scales radius."""
    bm = bmesh.new()
    rings = []
    for k, (r, z) in enumerate(profile):
        ring = []
        for i in range(segs):
            a = 2 * math.pi * i / segs + phase
            rr = r * (rfn(i, k) if rfn else 1.0)
            ring.append(bm.verts.new((math.sin(a) * rr, -math.cos(a) * rr, z)))
        rings.append(ring)
    pairs = list(zip(rings, rings[1:]))
    if closed:
        pairs.append((rings[-1], rings[0]))
    for ra, rb in pairs:
        for i in range(segs):
            j = (i + 1) % segs
            bm.faces.new((ra[i], ra[j], rb[j], rb[i]))
    if not closed:
        if cap0 and profile[0][0] > 1e-6:
            bm.faces.new(list(reversed(rings[0])))
        if cap1 and profile[-1][0] > 1e-6:
            bm.faces.new(rings[-1])
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    zs = [z for _, z in profile]
    if uv == 'cyl':
        bm.normal_update()
        cyl_uv(bm, min(zs), max(zs))
    _xform(bm, loc, rot)
    if uv == 'w':
        wuv(bm, s)
    return bm


def shell_profile(outer, t):
    """Outer profile (bottom -> mouth) plus the same wall going back down inside: a hollow vessel."""
    inner = []
    for r, z in reversed(outer):
        inner.append((max(0.0, r - t), max(t, z) if r > 0 else t))
    inner[-1] = (0.0, t)
    return outer + inner


def cyl(r, h, loc=(0, 0, 0), rot=(0, 0, 0), segs=8, r2=None, uv='cyl', s=0.5, phase=0.0):
    """Cylinder with its base at loc (before rotation the axis is +Z)."""
    r2 = r if r2 is None else r2
    return lathe([(r, 0), (r2, h)], segs, loc, rot, uv=uv, s=s, phase=phase)


def ico(r, loc=(0, 0, 0), scale=(1, 1, 1), rot=(0, 0, 0), sub=1, jit=0.0, seed=0, s=0.5):
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=sub, radius=r)
    if jit:
        rng = random.Random(seed)
        for v in bm.verts:
            v.co += Vector((rng.uniform(-jit, jit) for _ in range(3)))
    bmesh.ops.scale(bm, vec=Vector(scale), verts=bm.verts)
    _xform(bm, loc, rot)
    return wuv(bm, s)


def sphere(r, loc=(0, 0, 0), scale=(1, 1, 1), segs=8, rings=6, rot=(0, 0, 0), s=0.5):
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=segs, v_segments=rings, radius=r)
    bmesh.ops.scale(bm, vec=Vector(scale), verts=bm.verts)
    _xform(bm, loc, rot)
    return wuv(bm, s)


def beam(a, b, w, segs=6, s=0.5):
    return wuv(bm_beam(a, b, w, segs=segs), s)


def prism_tri(pts, z0, z1, s=0.5):
    return wuv(bm_extrude_poly(pts, z0, z1), s)


def place(bms, loc, rot):
    for bm in bms:
        _xform(bm, loc, rot)
    return bms


def mk(name, parts, cname, origin='base'):
    """parts: [(bmesh, material or [materials])]. Returns one object, origin at its base centre."""
    big = bmesh.new()
    uvb = big.loops.layers.uv.verify()
    mats = []
    for bm, ms in parts:
        ms = list(ms) if isinstance(ms, (list, tuple)) else [ms]
        idx = []
        for m in ms:
            if m not in mats:
                mats.append(m)
            idx.append(mats.index(m))
        uvl = bm.loops.layers.uv.verify()
        vmap = {v: big.verts.new(v.co) for v in bm.verts}
        for f in bm.faces:
            try:
                nf = big.faces.new([vmap[v] for v in f.verts])
            except Exception:
                continue
            nf.material_index = idx[min(f.material_index, len(idx) - 1)]
            for ls, ld in zip(f.loops, nf.loops):
                ld[uvb].uv = ls[uvl].uv
        bm.free()
    cs = [v.co for v in big.verts]
    if origin == 'base':
        o = Vector(((min(c.x for c in cs) + max(c.x for c in cs)) / 2,
                    (min(c.y for c in cs) + max(c.y for c in cs)) / 2,
                    min(c.z for c in cs)))
    else:
        o = Vector(origin)
    bmesh.ops.translate(big, vec=-o, verts=big.verts)
    big.normal_update()
    me = bpy.data.meshes.new(name)
    big.to_mesh(me)
    big.free()
    for m in mats:
        me.materials.append(m)
    for p in me.polygons:
        p.use_smooth = False
    ob = bpy.data.objects.new(name, me)
    coll(cname).objects.link(ob)
    ob.location = o
    return ob


def dup(src, name, loc, rotz=0.0, scale=1.0, cname=None):
    ob = bpy.data.objects.new(name, src.data)
    coll(cname or src.users_collection[0].name).objects.link(ob)
    ob.location = loc
    ob.rotation_euler = (0, 0, rad(rotz))
    ob.scale = (scale, scale, scale)
    return ob


def set_faces(bm, fn):
    """fn(face) -> material slot index within the part's material list."""
    bm.normal_update()
    for f in bm.faces:
        f.material_index = fn(f)
    return bm


def puddle(cx, cy, r, seed, stretch=(1.0, 1.0), rot=0.0, n=22, thick=0.035):
    rng = random.Random(seed)
    p1, p2, p3 = (rng.uniform(0, 6.28) for _ in range(3))
    c, s_ = math.cos(rad(rot)), math.sin(rad(rot))
    pts = []
    for i in range(n):
        a = 2 * math.pi * i / n
        rr = r * (1 + 0.20 * math.sin(3 * a + p1) + 0.12 * math.sin(5 * a + p2) + 0.06 * math.sin(9 * a + p3))
        x, y = math.cos(a) * rr * stretch[0], math.sin(a) * rr * stretch[1]
        pts.append((cx + x * c - y * s_, cy + x * s_ + y * c))
    return prism_tri(pts, 0.0, thick, 0.5)


# =========================================================================== terrain

MOUNDS = [(26, -21, 5.5, 1.7), (17, -24.5, 4.0, 1.1), (31, -10, 4.5, 1.4), (-30, -22, 5.0, 1.5),
          (-8, -24, 3.5, 0.9), (-33, -12, 4.0, 1.0), (33, 16, 3.5, 1.2), (-19, -26, 3.0, 0.8)]
FLAT = [(-36, 10.5, -7, 28), (-34, -5, -24, 3), (27.5, 0, 35, 8.5), (21.5, 5, 30, 11.5), (-24, -15, -12, -6), (2, 2, 9, 7), (-5, 19.5, 7, 27),
        (11, 17.5, 28, 24.5), (-31, 2, -22.5, 12), (-14, 2, -7, 13), (-28, -15.5, -16, -9), (-16, -16, -7, -9),
        (21.5, -17.5, 29.5, -11.5), (5, 3, 18, 15)]


def smooth01(x):
    x = max(0.0, min(1.0, x))
    return x * x * (3 - 2 * x)


def ground_h(x, y):
    d = min(HX - abs(x), HY - abs(y))
    n = 0.5 + 0.5 * math.sin(0.41 * x + 1.3) * math.cos(0.33 * y + 0.4) * 0.8 + 0.1 * math.sin(1.7 * x - 0.9 * y)
    z = 2.9 * math.exp(-max(d, 0) / 3.0) * (0.6 + 0.8 * n)
    z += sum(hh * math.exp(-((x - mx) ** 2 + (y - my) ** 2) / (r * r)) for mx, my, r, hh in MOUNDS)
    for a, b, c, e in FLAT:
        dist = math.hypot(max(a - x, 0, x - c), max(b - y, 0, y - e))
        z *= smooth01(dist / 2.5)
    return z if z > 0.08 else 0.0


def build_terrain():
    nx, ny = 60, 46
    bm = bmesh.new()
    rng = random.Random(7)
    grid = []
    for j in range(ny + 1):
        row = []
        for i in range(nx + 1):
            x = -HX + W * i / nx
            y = -HY + D * j / ny
            z = ground_h(x, y)
            if z > 0.25 and 0 < i < nx and 0 < j < ny:      # faceted snow, keep the edges straight
                x += rng.uniform(-0.25, 0.25)
                y += rng.uniform(-0.25, 0.25)
                z += rng.uniform(-0.12, 0.12)
            row.append(bm.verts.new((x, y, max(0.0, z))))
        grid.append(row)
    for j in range(ny):
        for i in range(nx):
            a, b, c, d = grid[j][i], grid[j][i + 1], grid[j + 1][i + 1], grid[j + 1][i]
            if (i + j) % 2:
                bm.faces.new((a, b, c))
                bm.faces.new((a, c, d))
            else:
                bm.faces.new((a, b, d))
                bm.faces.new((b, c, d))
    for f in bm.faces:
        f.material_index = 1 if sum(v.co.z for v in f.verts) / 3 > 0.12 else 0
    wuv(bm, 0.5)
    mk("SM_Floor_Terrain", [(bm, [MAT["FridgeFloor"], MAT["Frost"]])], "Fridge_Shell")


# =========================================================================== fridge shell

def chamfer(cx, cy, hgt, mat_):
    sx, sy = math.copysign(1, cx), math.copysign(1, cy)
    n = Vector((-sx, -sy)) / math.sqrt(2)
    th = math.degrees(math.atan2(n.x, -n.y))
    return (box((2.2, 0.6, hgt), (cx - sx * 1.0, cy - sy * 1.0, hgt / 2), (0, 0, th)), mat_)


def build_shell():
    wl, tr = MAT["FridgeWall"], MAT["Trim"]
    parts = [
        (box((W + 2, 1, H + 1), (0, HY + 0.5, (H + 1) / 2)), wl),
        (box((1, D + 2, H + 1), (-HX - 0.5, 0, (H + 1) / 2)), wl),
        (box((1, D + 2, H + 1), (HX + 0.5, 0, (H + 1) / 2)), wl),
        chamfer(HX, HY, H, wl), chamfer(-HX, HY, H, wl),
    ]
    for z in (8.0, 15.0):         # molded ledges where shelves would slot in
        parts.append((box((W - 2, 0.7, 0.45), (0, HY - 0.35, z), bevel=0.08), tr))
        for sx in (-1, 1):
            parts.append((box((0.7, D - 4, 0.45), (sx * (HX - 0.35), 0, z), bevel=0.08), tr))
    mk("SM_Fridge_Walls", parts, "Fridge_Shell")

    rails = []
    for x in (-24, 24):
        rails.append((box((1.0, 0.4, 20), (x, HY - 0.2, 11), uv='fit'), MAT["ShelfRail"]))
    for y in (-14, 14):
        for sx in (-1, 1):
            rails.append((box((0.4, 1.0, 20), (sx * (HX - 0.2), y, 11), uv='fit'), MAT["ShelfRail"]))
    mk("SM_Fridge_ShelfRails", rails, "Fridge_Shell")

    vent = [(box((12.5, 0.5, 4.2), (0, HY - 0.25, 18.5), bevel=0.1), MAT["VentDark"])]
    for i in range(6):
        vent.append((box((11.6, 0.7, 0.28), (0, HY - 0.4, 16.85 + i * 0.66), bevel=0.04), tr))
    mk("SM_Fridge_Vent", vent, "Fridge_Shell")

    mk("SM_FridgeLamp", [
        (box((7.5, 1.8, 2.4), (-14, HY - 0.9, 19.6), bevel=0.25, segs=2), tr),
        (box((6.2, 0.3, 1.4), (-14, HY - 1.85, 19.5), bevel=0.05), MAT["Lamp"]),
    ], "Fridge_Shell")

    dial = [
        (cyl(2.0, 0.35, (HX, 16, 17), (0, -90, 0), segs=16), tr),
        (cyl(1.6, 0.9, (HX - 0.3, 16, 17), (0, -90, 0), segs=16), MAT["Dial"]),
        (box((0.5, 0.5, 2.6), (HX - 1.45, 16, 17), bevel=0.08), tr),
    ]
    for k in range(7):
        a = rad(-120 + 40 * k)
        dial.append((box((0.15, 0.35, 0.35), (HX - 0.1, 16 + 2.5 * math.sin(a), 17 + 2.5 * math.cos(a))), MAT["VentDark"]))
    mk("SM_TempDial", dial, "Fridge_Shell")

    # the closed door's inside liner, with its rubber gasket and molded panel
    door = [(box((W + 2, 1, H + 1), (0, -HY - 0.5, (H + 1) / 2)), wl),
            chamfer(HX, -HY, H, wl), chamfer(-HX, -HY, H, wl),
            (box((W - 3, 0.6, 0.7), (0, -HY + 0.3, H - 0.6)), MAT["Rubber"])]
    for sx in (-1, 1):
        door.append((box((0.7, 0.6, H - 1), (sx * (HX - 2.0), -HY + 0.3, H / 2)), MAT["Rubber"]))
    for z in (2.0, 19.5):
        door.append((box((W - 10, 0.35, 0.35), (0, -HY + 0.15, z), bevel=0.05), tr))
    mk("SM_Fridge_Door", door, "Fridge_Door")

    # glass shelf overhead: the level's ceiling, with groceries above it seen through the frost
    mk("SM_GlassShelf", [
        (box((W, D, 0.4), (0, 0, H + 0.2)), MAT["Glass"]),
        (box((W, 1.0, 1.2), (0, -HY + 1.5, H + 0.1), bevel=0.1), tr),
        (box((W, 1.0, 1.2), (0, HY - 0.5, H + 0.1), bevel=0.1), tr),
    ], "Ceiling")
    mk("SM_UpperShelf_Groceries", [
        (cyl(4.2, 6.5, (-14, 6, H + 0.4), segs=16), MAT["Yogurt"]),
        (cyl(4.4, 0.6, (-14, 6, H + 6.9), segs=16), MAT["Trim"]),
        (box((11, 8, 9), (14, 10, H + 4.9), bevel=0.2), MAT["Takeout"]),
        (cyl(2.6, 5.5, (2, -8, H + 0.4), segs=12), MAT["JarGlass"]),
        (cyl(2.7, 0.8, (2, -8, H + 5.9), segs=12), MAT["CapRed"]),
        (cyl(2.2, 7.0, (24, -12, H + 0.4), segs=12), MAT["Juice"]),
    ], "Ceiling")


# =========================================================================== door bins

def bin_parts(x0, x1, yc, z0, depth=3.5, hgt=2.4):
    L, cx = x1 - x0, (x0 + x1) / 2
    bp = MAT["BinPlastic"]
    return [
        (box((L, depth, 0.3), (cx, yc, z0 + 0.15)), bp),
        (box((L, 0.3, hgt), (cx, yc + depth / 2 - 0.15, z0 + hgt / 2)), bp),
        (box((0.3, depth, hgt), (x0 + 0.15, yc, z0 + hgt / 2)), bp),
        (box((0.3, depth, hgt), (x1 - 0.15, yc, z0 + hgt / 2)), bp),
        (box((L + 0.2, 0.5, 0.35), (cx, yc + depth / 2 - 0.15, z0 + hgt + 0.05), bevel=0.08), MAT["Trim"]),
        (box((0.8, 1.2, 1.2), (x0 + 1.5, -HY + 0.6, z0 - 0.4), bevel=0.15), MAT["Trim"]),     # brackets
        (box((0.8, 1.2, 1.2), (x1 - 1.5, -HY + 0.6, z0 - 0.4), bevel=0.15), MAT["Trim"]),
    ]


SQUEEZE = [(0, 0), (0.85, 0), (1.05, 0.3), (1.12, 2.2), (0.98, 2.9), (0.55, 3.3), (0.5, 3.6)]
SQUEEZE_CAP = [(0.6, 3.5), (0.66, 3.6), (0.66, 4.1), (0.32, 4.4), (0.12, 4.65), (0, 4.65)]


def bottle(name, x, y, z, body, cap, prof=SQUEEZE, cprof=SQUEEZE_CAP, rotz=0):
    parts = [(lathe(prof, 12), MAT[body]), (lathe(cprof, 12, cap0=False), MAT[cap])]
    place([p[0] for p in parts], (x, y, z), (0, 0, rotz))
    return mk(name, parts, "Door_Bins")


def build_door_bins():
    z = 4.4
    mk("SM_DoorBin_Low", bin_parts(-20, 20, -HY + 1.75, z), "Door_Bins")
    yb = -HY + 1.6
    bottle("SM_Bottle_Ketchup_01", -15.5, yb, z + 0.3, "Ketchup", "CapWhite", rotz=10)
    bottle("SM_Bottle_Mustard", -12.6, yb, z + 0.3, "Mustard", "CapRed", rotz=-20)
    bottle("SM_Bottle_Juice", -6.5, yb, z + 0.3, "Juice", "CapRed",
           [(0, 0), (1.0, 0), (1.12, 0.3), (1.12, 4.6), (0.92, 5.4), (0.5, 6.0), (0.48, 6.6)],
           [(0.55, 6.5), (0.6, 6.6), (0.6, 7.2), (0, 7.25)])
    bottle("SM_Bottle_HotSauce", -3.2, yb, z + 0.3, "HotSauce", "CapGold",
           [(0, 0), (0.55, 0), (0.62, 0.2), (0.62, 2.0), (0.32, 2.6), (0.26, 3.2)],
           [(0.3, 3.1), (0.34, 3.2), (0.34, 3.7), (0, 3.75)])
    bottle("SM_Bottle_Ketchup_02", 16.5, yb, z + 0.3, "Ketchup", "CapWhite", rotz=-35)
    # upper bin (set dressing, out of reach)
    zu = 13.0
    parts = bin_parts(-15, 15, -HY + 1.75, zu, 3.2, 2.0)
    for i, x in enumerate((-11, -8, -5)):
        parts.append((lathe([(0, 0), (0.5, 0), (0.55, 0.3), (0.55, 1.5), (0.35, 1.9), (0, 1.95)], 10,
                            (x, -HY + 1.6, zu + 0.3)), MAT["Egg"]))
    parts.append((cyl(1.2, 2.2, (6, -HY + 1.6, zu + 0.3), segs=12), MAT["Yogurt"]))
    parts.append((cyl(1.25, 0.3, (6, -HY + 1.6, zu + 2.5), segs=12), MAT["Trim"]))
    parts.append((box((3.6, 1.2, 1.1), (11, -HY + 1.6, zu + 0.85), bevel=0.1), MAT["Butter"]))
    mk("SM_DoorBin_High", parts, "Fridge_Door")


# =========================================================================== crisper drawer

def build_crisper():
    x0, x1, y0, y1, hh = -35.5, -8.0, 11.5, 27.6, 6.0
    cx, cy, L, Dp = (x0 + x1) / 2, (y0 + y1) / 2, x1 - x0, y1 - y0
    cp, tr = MAT["CrisperPlastic"], MAT["Trim"]
    mk("SM_Crisper_Drawer", [
        (box((L, Dp, 0.3), (cx, cy, 0.15)), cp),
        (box((L, 0.3, 5.4), (cx, y0 + 0.15, 3.0)), cp),
        (box((L, 0.3, 5.4), (cx, y1 - 0.15, 3.0)), cp),
        (box((0.3, Dp, 5.4), (x0 + 0.15, cy, 3.0)), cp),
        (box((0.3, Dp, 5.4), (x1 - 0.15, cy, 3.0)), cp),
        (box((L, 0.8, 0.3), (cx, y0 + 0.4, 5.85)), tr),
        (box((L, 0.8, 0.3), (cx, y1 - 0.4, 5.85)), tr),
        (box((0.8, Dp, 0.3), (x0 + 0.4, cy, 5.85)), tr),
        (box((0.8, Dp, 0.3), (x1 - 0.4, cy, 5.85)), tr),
        (box((10, 0.7, 0.6), (cx - 2, y0 - 0.3, 4.8), bevel=0.15, segs=2), tr),
        (box((3.2, 0.5, 0.7), (x1 - 3.0, y0 - 0.2, 5.0), bevel=0.1), MAT["Stem"]),   # humidity slider
    ], "Crisper")
    mk("SM_Crisper_Lid", [(box((L - 1.6, Dp - 1.6, 0.25), (cx, cy, 5.875)), MAT["Glass"])], "Crisper")

    veg = []
    for (vx, vy, r) in ((-30.5, 21.5, 2.5), (-16.5, 22.5, 2.3)):
        for k in range(8):
            a = 2 * math.pi * k / 8
            veg.append((ico(r * 0.62, (vx + math.cos(a) * r * 0.45, vy + math.sin(a) * r * 0.45, 0.3 + r * 0.55),
                            (1.0, 0.75, 0.9), (0, 0, math.degrees(a)), jit=0.08, seed=k), MAT["Lettuce"]))
        veg.append((ico(r * 0.6, (vx, vy, 0.3 + r * 0.8), jit=0.06, seed=9), MAT["Lettuce"]))
    for k, (vx, vy, a) in enumerate(((-25, 24.5, 10), (-23.5, 19.5, -25), (-12.5, 14.5, 70), (-27, 14.5, 95))):
        veg.append((cyl(0.5, 4.2, (vx, vy, 0.8), (0, 90, a), segs=7, r2=0.1), MAT["Carrot"]))
        tip = Vector((vx, vy, 0.8)) - Vector((math.cos(rad(a)), math.sin(rad(a)), 0)) * 0.2
        veg.append((cyl(0.3, 1.4, tip, (0, -80, a), segs=5, r2=0.05, uv='w'), MAT["Stem"]))
    for (vx, vy) in ((-21.5, 15.5), (-19.8, 17.2), (-11.5, 19.5)):
        veg.append((sphere(1.05, (vx, vy, 1.3), (1, 1, 0.85), 10, 7), MAT["Tomato"]))
        veg.append((cyl(0.15, 0.35, (vx, vy, 2.1), segs=5, uv='w'), MAT["Stem"]))
    veg.append((cyl(0.6, 5.0, (-33.5, 16.5, 0.9), (0, 90, 20), segs=8, uv='w'), MAT["Cucumber"]))
    mk("SM_Crisper_Veg", veg, "Crisper")

    # ramp + stairs up to the lid
    wx0, wx1, wy0, wy1, wz = -30.5, -23.5, 2.5, y0, hh
    bm = bmesh.new()
    v = [bm.verts.new(p) for p in ((wx0, wy0, 0), (wx1, wy0, 0), (wx1, wy1, 0), (wx0, wy1, 0), (wx0, wy1, wz), (wx1, wy1, wz))]
    for f in ((v[0], v[3], v[2], v[1]), (v[3], v[4], v[5], v[2]), (v[0], v[1], v[5], v[4]), (v[0], v[4], v[3]), (v[1], v[2], v[5])):
        bm.faces.new(f)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bmesh.ops.bevel(bm, geom=bm.edges[:], offset=0.1, segments=1, affect='EDGES', profile=0.5)
    wuv(bm, 0.5)
    set_faces(bm, lambda f: 1 if f.normal.y > 0.9 else 0)
    holes = []
    rng = random.Random(3)
    for k in range(9):        # Swiss cheese holes on the slope and sides
        t = rng.uniform(0.15, 0.85)
        x = rng.uniform(wx0 + 1, wx1 - 1)
        y = wy0 + t * (wy1 - wy0)
        holes.append((cyl(rng.uniform(0.35, 0.7), 0.06, (x, y, t * wz - 0.01), (math.degrees(math.atan2(wz, wy1 - wy0)), 0, 0), segs=8, uv='w'), MAT["CheeseHole"]))
    for side, sx in ((wx0, -1), (wx1, 1)):
        for k in range(3):
            y = rng.uniform(wy0 + 4, wy1 - 1)
            z = rng.uniform(0.6, (y - wy0) / (wy1 - wy0) * wz - 0.6)
            holes.append((cyl(rng.uniform(0.3, 0.55), 0.06, (side + sx * 0.0, y, z), (0, sx * 90, 0), segs=8, uv='w'), MAT["CheeseHole"]))
    mk("SM_CheeseWedge_Ramp", [(bm, [MAT["Cheese"], MAT["CheeseRind"]])] + holes, "Crisper")

    crackers = []
    for i in range(8):
        crackers.append((box((3.4, 3.4, 0.7), (-11.0 + 0.4 * math.sin(i * 1.3), 3.6 + i * 1.1, 0.75 * i + 0.4),
                             (0, 0, i * 7 - 20), bevel=0.12), MAT["Cracker"]))
    mk("SM_CrackerStairs", crackers, "Crisper")


# =========================================================================== milk-carton climb

def egg_profile(s=1.0):
    return [(0, 0), (0.36 * s, 0.06 * s), (0.5 * s, 0.3 * s), (0.53 * s, 0.6 * s), (0.47 * s, 0.92 * s),
            (0.32 * s, 1.17 * s), (0.12 * s, 1.3 * s), (0, 1.32 * s)]


def build_milk_route():
    # milk carton lying on its side: the flat top is a 11 m long platform at 4.2 m
    body = box((11, 4.2, 4.2), (5.5, 0, 2.1), uv='fit')
    set_faces(body, lambda f: 1 if abs(f.normal.x) > 0.9 else 0)
    bm = bmesh.new()
    vv = [bm.verts.new(p) for p in ((11, -2.1, 0), (11, 2.1, 0), (11, 2.1, 4.2), (11, -2.1, 4.2), (13, -2.1, 2.1), (13, 2.1, 2.1))]
    for f in ((vv[0], vv[1], vv[2], vv[3]), (vv[0], vv[4], vv[5], vv[1]), (vv[3], vv[2], vv[5], vv[4]), (vv[0], vv[3], vv[4]), (vv[1], vv[5], vv[2])):
        bm.faces.new(f)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    wuv(bm, 0.25)
    parts = [(body, [MAT["MilkLabel"], MAT["MilkPlain"]]), (bm, MAT["MilkPlain"]),
             (box((0.7, 4.2, 0.3), (13.35, 0, 2.1), bevel=0.05), MAT["MilkPlain"]),
             (cyl(0.55, 0.5, (12.0, 1.0, 3.15), (0, 46.4, 0), segs=10), MAT["MilkCap"])]
    place([p[0] for p in parts], (13, 21, 0), (0, 0, -6))
    mk("SM_MilkCarton", parts, "Milk_Climb")

    # egg carton: 10 eggs, 2 missing, lid flopped open behind
    parts = [(box((8.4, 2.9, 0.9), (0, 0, 0.45), bevel=0.1), MAT["EggCarton"])]
    for k in range(1, 6):
        parts.append((cyl(0.38, 0.85, (-4.2 + 1.4 * k, 0, 0.9), segs=4, r2=0.08, phase=math.pi / 4, uv='w'), MAT["EggCarton"]))
    for sx in (-1, 1):
        parts.append((box((0.25, 2.9, 0.5), (sx * 4.1, 0, 1.05), bevel=0.06), MAT["EggCarton"]))
    for i in range(6):
        for sy in (-1, 1):
            if (i, sy) in ((4, 1), (1, -1)):
                parts.append((cyl(0.5, 0.06, (-3.5 + 1.4 * i, sy * 0.72, 0.9), segs=8, uv='w'), MAT["Handle"]))
                continue
            parts.append((lathe(egg_profile(1.0), 10, (-3.5 + 1.4 * i, sy * 0.72, 0.42)), MAT["Egg"]))
    lid = [box((8.4, 2.9, 0.25), (0, -1.45, 0.12), bevel=0.06)] + \
          [box((7.8, 0.35, 0.3), (0, -0.6 - 0.85 * k, 0.35), bevel=0.06) for k in range(3)]
    for b in lid:
        _xform(b, (0, 1.45, 0.9), (162, 0, 0))
        wuv(b, 0.5)
        parts.append((b, MAT["EggCarton"]))
    place([p[0] for p in parts], (12, 10.5, 0), (0, 0, -8))
    mk("SM_EggCarton", parts, "Milk_Climb")

    # cracked egg: two shell halves, a yolk and a slippery white
    cx, cy = 6.0, 4.4
    top = lathe([(0, 1.26), (0.1, 1.25), (0.27, 1.14), (0.41, 0.92), (0.47, 0.6),
                 (0.53, 0.6), (0.47, 0.92), (0.32, 1.17), (0.12, 1.3), (0, 1.32)], 10, uv='w')
    _xform(top, (0, 0, -0.6), (0, 0, 0))
    _xform(top, (cx + 1.6, cy + 0.9, 0.45), (0, 110, 30))
    wuv(top)
    bot = lathe(shell_profile([(0, 0), (0.36, 0.06), (0.5, 0.3), (0.53, 0.6)], 0.06), 10, uv='w')
    _xform(bot, (cx - 1.5, cy - 0.6, 0.0), (20, 0, 0))
    wuv(bot)
    mk("SM_CrackedEgg", [
        (top, MAT["Egg"]), (bot, MAT["Egg"]),
        (puddle(cx, cy, 1.9, 11, (1.3, 0.9), 20, thick=0.04), MAT["EggWhite"]),
        (sphere(0.65, (cx + 0.2, cy, 0.04), (1, 1, 0.38), 10, 6), MAT["Yolk"]),
    ], "Milk_Climb")

    # butter (1.1 m) -> eggs (1.8 m) -> cheddar (2.8 m) -> milk carton (4.2 m)
    parts = [(box((2.6, 1.16, 1.16), (1.3, 0, 0.58), uv='fit'), MAT["ButterWrap"]),
             (box((1.1, 1.08, 1.08), (3.15, 0, 0.54), bevel=0.06), MAT["Butter"]),
             (box((0.3, 1.25, 1.25), (2.6, 0, 0.6), (8, 0, 0)), MAT["ButterWrap"])]
    place([p[0] for p in parts], (5.5, 7.0, 0), (0, 0, 15))
    mk("SM_ButterStick", parts, "Milk_Climb")
    mk("SM_CheddarBlock", [
        (box((2.6, 2.6, 2.8), (17.5, 16.2, 1.4), (0, 0, 20), bevel=0.12), MAT["Cheddar"]),
        (box((2.0, 2.0, 0.12), (17.4, 16.1, 2.86), (0, 0, 32), bevel=0.02), MAT["Cheese"]),
    ], "Milk_Climb")


# =========================================================================== bounce pads

def jello(name, x, y, mname, rotz=0):
    prof = [(1.95, 0.15), (1.9, 0.55), (1.65, 1.0), (1.2, 1.35), (0.75, 1.57), (0, 1.6)]
    j = lathe(prof, 16, (0, 0, 0), rfn=lambda i, k: (1.0 if i % 2 == 0 else 0.86) if k < 5 else 1.0, uv='w')
    plate = lathe([(0, 0), (1.9, 0), (2.6, 0.15), (2.5, 0.2), (0, 0.18)], 16, uv='w')
    parts = [(j, MAT[mname]), (plate, MAT["Plate"])]
    place([p[0] for p in parts], (x, y, 0), (0, 0, rotz))
    return mk(name, parts, "Bounce_Pads")


# =========================================================================== jam-jar tunnel

def build_jam_jar():
    jx, jy, ja = -27.0, -13.0, 15.0
    outer = [(0, 0), (1.9, 0), (2.1, 0.25), (2.1, 4.4), (1.85, 4.9), (1.65, 5.05), (1.65, 5.7)]
    glass = lathe(shell_profile(outer, 0.14), 16, uv='w')
    _xform(glass, (0, 0, 2.1), (0, 90, 0))
    wuv(glass)
    label = lathe([(2.11, 1.5), (2.17, 1.5), (2.17, 3.9), (2.11, 3.9)], 16, closed=True)
    _xform(label, (0, 0, 2.1), (0, 90, 0))
    # jam fill: circular segment below a chord, extruded along the jar
    R, cz, top = 1.94, 2.1, 0.95
    half = math.acos((cz - top) / R)
    pts = [(R * math.sin(a), cz - R * math.cos(a)) for a in np.linspace(-half, half, 9)]
    bm = bmesh.new()
    a_ = [bm.verts.new((0.3, py, pz)) for py, pz in pts]
    b_ = [bm.verts.new((5.4, py, pz)) for py, pz in pts]
    bm.faces.new(list(reversed(a_)))
    bm.faces.new(b_)
    for i in range(len(pts)):
        j = (i + 1) % len(pts)
        bm.faces.new((a_[i], a_[j], b_[j], b_[i]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    wuv(bm)
    parts = [(glass, MAT["JarGlass"]), (label, MAT["JamLabel"]), (bm, MAT["Jam"])]
    place([p[0] for p in parts], (jx, jy, 0), (0, 0, ja))
    mk("SM_JamJar_Tunnel", parts, "Jam_Tunnel")
    lid = mk("SM_JamJar_Lid", [
        (cyl(1.85, 0.5, (0, 0, 0), segs=16), MAT["Brass"]),
        (cyl(1.75, 0.04, (0, 0, 0.5), segs=16, uv='w', s=0.6), MAT["Gingham"]),
    ], "Jam_Tunnel")
    lid.location = (-17.2, -15.8, 1.75)
    lid.rotation_euler = (rad(78), 0, rad(35))
    mouth = Vector((jx, jy)) + 5.9 * Vector((math.cos(rad(ja)), math.sin(rad(ja))))
    mk("SM_Spill_Jam", [(puddle(mouth.x + 2.4, mouth.y + 0.4, 3.0, 5, (1.5, 0.9), ja), MAT["Jam"])], "Jam_Tunnel")
    return jx, jy, ja


# =========================================================================== leftovers corner

def build_leftovers():
    bx, by, ba = 25.5, -14.5, 10
    r2 = math.sqrt(2)
    pail = lathe(shell_profile([(0, 0), (1.5 * r2, 0), (2.0 * r2, 3.8)], 0.12), 4, phase=math.pi / 4, uv='cyl')
    parts = [(pail, MAT["Takeout"]),
             (cyl(1.8 * r2, 0.1, (0, 0, 3.25), segs=4, phase=math.pi / 4, uv='w'), MAT["Noodles"])]
    rng = random.Random(4)
    for k in range(7):
        parts.append((ico(rng.uniform(0.5, 0.8), (rng.uniform(-1.1, 1.1), rng.uniform(-1.1, 1.1), 3.45),
                          (1.3, 0.8, 0.45), (0, 0, rng.uniform(0, 180)), jit=0.06, seed=k), MAT["Noodles"]))
    for side in (0, 90, 180, 270):
        flap = box((3.9, 1.3, 0.07), (0, 0.65, 0), uv='w')
        loc = Matrix.Rotation(rad(side), 3, 'Z') @ Vector((0, 2.0, 3.8))
        _xform(flap, loc, (55, 0, side))
        wuv(flap)
        parts.append((flap, MAT["Takeout"]))
    arc = [Vector((-1.9 + 3.8 * t, 0, 3.6 + 2.4 * math.sin(math.pi * t))) for t in np.linspace(0, 1, 9)]
    for a, b in zip(arc, arc[1:]):
        parts.append((beam(a, b, 0.06, 5), MAT["Metal"]))
    for k in range(5):     # noodles flopping over the rim and onto the floor
        ang = rad(rng.uniform(-60, 60) + (180 if k % 2 else 0))
        d = Vector((math.cos(ang), math.sin(ang), 0))
        pts = [d * 1.6 + Vector((0, 0, 3.7)), d * 2.25 + Vector((0, 0, 3.3)), d * 2.05 + Vector((0, 0, 1.8)),
               d * 1.85 + Vector((0, 0, 0.6)), d * 2.6 + Vector((0, 0, 0.12)), d * 3.4 + Vector((rng.uniform(-0.5, 0.5), 0, 0.12))]
        for a, b in zip(pts, pts[1:]):
            parts.append((beam(a, b, 0.14, 5), MAT["Noodles"]))
    place([p[0] for p in parts], (bx, by, 0), (0, 0, ba))
    mk("SM_TakeoutBox", parts, "Leftovers")

    L, hw = 7.4, 2.4
    slab = bm_extrude_poly([(0, 0), (L, -hw), (L, hw)], 0, 0.35)
    wuv(slab)
    set_faces(slab, lambda f: 0 if f.normal.z > 0.5 else 1)
    parts = [(slab, [MAT["PizzaTop"], MAT["Crust"]]),
             (box((0.95, 2 * hw + 0.3, 0.8), (L, 0, 0.38), bevel=0.3, segs=2), MAT["Crust"])]
    for (px, py) in ((2.6, 0.2), (4.3, -0.95), (4.8, 1.05), (6.0, 0.0), (3.6, -0.15), (6.2, -1.5), (6.2, 1.5)):
        parts.append((cyl(0.48, 0.07, (px, py, 0.34), segs=10, uv='w'), MAT["Pepperoni"]))
    tilt = -math.degrees(math.asin(3.75 / L))
    place([p[0] for p in parts], (17.4, -17.2, 0.05), (0, tilt, 21.8))
    mk("SM_PizzaSlice_Ramp", parts, "Leftovers")

    mk("SM_Chopsticks", [
        (cyl(0.22, 9.5, (9, -21.5, 0.22), (0, 90, 8), segs=4, r2=0.12, uv='w', phase=math.pi / 4), MAT["Toothpick"]),
        (cyl(0.22, 9.5, (9.6, -23.4, 0.22), (0, 88, 18), segs=4, r2=0.12, uv='w', phase=math.pi / 4), MAT["Toothpick"]),
    ], "Leftovers")


# =========================================================================== enemy spawners

PICKLE = [(0, 0), (0.22, 0.06), (0.32, 0.25), (0.35, 0.6), (0.32, 0.95), (0.22, 1.1), (0, 1.15)]


def pickle_bm(loc, rot, seed):
    rng = random.Random(seed)
    j = {}
    return lathe(PICKLE, 8, loc, rot, uv='w', rfn=lambda i, k: j.setdefault((i, k), rng.uniform(0.9, 1.1)))


def build_spawners():
    px, py = -31.0, -1.5
    outer = [(0, 0), (2.2, 0), (2.4, 0.3), (2.4, 4.4), (2.1, 4.9), (1.9, 5.0), (1.9, 5.6)]
    parts = [(lathe(shell_profile(outer, 0.14), 16, (px, py, 0), uv='w'), MAT["JarGlass"]),
             (cyl(2.24, 3.9, (px, py, 0.14), segs=16, uv='w'), MAT["Brine"])]
    rng = random.Random(21)
    for k in range(7):   # pickles floating in the brine, waiting their turn
        a = 2 * math.pi * k / 7
        parts.append((pickle_bm((px + math.cos(a) * 1.2, py + math.sin(a) * 1.2, rng.uniform(0.3, 2.5)),
                                (rng.uniform(-40, 40), rng.uniform(-40, 40), 0), k), MAT["Pickle"]))
    mk("SM_PickleJar_Spawner", parts, "Enemy_Spawners")
    mk("SM_PickleJar_Lid", [(cyl(2.05, 0.55, (0, 0, 0), segs=16), MAT["JarLid"]),
                            (cyl(1.9, 0.03, (0, 0, 0.55), segs=16, uv='w'), MAT["Metal"])], "Enemy_Spawners")
    lid = bpy.data.objects["SM_PickleJar_Lid"]
    lid.location, lid.rotation_euler = (-26.8, -6.0, 0.15), (rad(9), rad(-6), 0)
    mk("SM_Pickles_Spilled", [
        (pickle_bm((-27.5, -1.0, 0.35), (90, 0, 70), 31), MAT["Pickle"]),
        (pickle_bm((-26.6, 1.0, 0.35), (90, 0, 140), 32), MAT["Pickle"]),
        (puddle(-27.6, 0.0, 1.8, 41, (1.4, 1.0), 30), MAT["Brine"]),
    ], "Enemy_Spawners")

    can = [(0, 0), (0.8, 0), (1.0, 0.25), (1.0, 3.2), (0.82, 3.5), (0.78, 3.55), (0, 3.55)]

    def can_parts(loc, rot):
        ps = [(lathe(can[:-1], 14, cap1=False), MAT["SodaCan"]),
              (cyl(0.78, 0.02, (0, 0, 3.53), segs=14, uv='w'), MAT["CanTop"]),
              (box((0.35, 0.6, 0.06), (0, 0.25, 3.58), bevel=0.02), MAT["CanTop"])]
        place([p[0] for p in ps], loc, rot)
        return ps
    sx, sy = 31.0, 4.2
    parts = []
    slots = [(i, j) for i in range(2) for j in range(3)]
    for (i, j) in slots:
        x, y = sx + (i - 0.5) * 2.05, sy + (j - 1) * 2.05
        if (i, j) not in ((0, 0), (1, 2)):
            parts += can_parts((x, y, 0), (0, 0, rng.uniform(0, 360)))
        parts.append((wuv(bm_torus(0.98, 0.07, 14, 4, (x, y, 2.8), scale=(1, 1, 1.6))), MAT["RingPlastic"]))
    mk("SM_SodaPack_Spawner", parts, "Enemy_Spawners")
    tipped = can_parts((0, 0, 0), (0, 0, 0))
    place([p[0] for p in tipped], (0, 0, 1.0), (90, 0, 0))
    place([p[0] for p in tipped], (27.6, 7.6, 0), (0, 0, 205))
    tipped.append((puddle(25.6, 8.6, 1.9, 51, (1.5, 0.9), 25), MAT["FizzSpill"]))
    mk("SM_SodaCan_Tipped", tipped, "Enemy_Spawners")


# =========================================================================== deli counter + lunchboxes

def build_deli():
    cx, cy = 1.0, 23.0
    tr = MAT["Trim"]
    parts = [
        (box((9, 5.8, 0.6), (cx, cy, 0.3), bevel=0.25, segs=2), MAT["Wood"]),
        (box((6.5, 1.6, 1.8), (cx, cy - 1.8, 1.5), bevel=0.06, uv='fit'), MAT["Cardboard"]),
        (box((6.9, 1.9, 0.15), (cx, cy - 1.8, 2.48), bevel=0.04), MAT["Wood"]),
        (box((6.5, 1.0, 3.0), (cx, cy + 2.2, 2.1), bevel=0.06, uv='fit'), MAT["Cardboard"]),
        (box((7.6, 5.6, 0.12), (cx, cy + 0.1, 4.95), (11, 0, 0), uv='fit'), MAT["Awning"]),
        (box((7.6, 0.1, 0.65), (cx, cy - 2.75, 4.35), uv='fit'), MAT["Awning"]),
        (box((4.2, 0.25, 1.4), (cx, cy - 2.9, 5.6), uv='fit'), MAT["DeliSign"]),
        (cyl(0.7, 0.6, (cx, cy - 2.9, 6.3), segs=10), MAT["ChefHat"]),
        (ico(1.0, (cx, cy - 2.9, 7.25), (1.05, 1.05, 0.7), jit=0.05, seed=2), MAT["ChefHat"]),
        (lathe([(0, 0), (0.42, 0), (0.38, 0.12), (0.32, 0.35), (0.12, 0.5), (0, 0.55)], 10, (cx + 2.2, cy - 1.8, 2.55)), MAT["Brass"]),
    ]
    for dx in (-3.4, 3.4):
        for dy, hgt in ((-2.6, 3.8), (2.7, 4.85)):
            parts.append((cyl(0.11, hgt, (cx + dx, cy + dy, 0.6), segs=6, r2=0.07, uv='w'), MAT["Toothpick"]))
    for k, x in enumerate((-1.8, -0.3, 1.2)):
        parts.append((cyl(0.45, 0.9, (cx + x, cy + 2.2, 3.6), segs=10), [MAT["Ketchup"], MAT["Mustard"], MAT["Juice"]][k]))
    mk("SM_DeliCounter", parts, "Deli_Counter")


def build_lunchbox():
    parts = [
        (box((1.7, 1.05, 0.75), (0, 0, 0.42), bevel=0.06), MAT["Lunchbox"]),
        (box((1.76, 1.1, 0.4), (0, 0, 0.98), bevel=0.15, segs=2, uv='fit'), MAT["LunchboxLid"]),
        (beam((-0.45, 0, 1.18), (-0.38, 0, 1.45), 0.06, 6), MAT["Handle"]),
        (beam((0.45, 0, 1.18), (0.38, 0, 1.45), 0.06, 6), MAT["Handle"]),
        (beam((-0.38, 0, 1.45), (0.38, 0, 1.45), 0.07, 6), MAT["Handle"]),
        (box((0.18, 0.08, 0.32), (-0.5, -0.56, 0.78), bevel=0.02), MAT["Gold"]),
        (box((0.18, 0.08, 0.32), (0.5, -0.56, 0.78), bevel=0.02), MAT["Gold"]),
        (cyl(1.25, 0.03, (0, 0, 0.0), segs=16, uv='w', s=0.8), MAT["ChestGlow"]),
    ]
    return mk("SM_Lunchbox_01", parts, "Lunchboxes")


# =========================================================================== scatter (veg, ice, caps)

def broccoli(name, seed, height):
    rng = random.Random(seed)
    s = height / 4.0
    trunk = height * 0.42
    parts = [(cyl(0.55 * s, trunk, (0, 0, -0.2), segs=7, r2=0.42 * s, uv='w'), MAT["Stem"])]
    tips = [Vector((0, 0, trunk + 1.0 * s))]
    for k in range(3):
        a = 2 * math.pi * k / 3 + rng.uniform(-0.3, 0.3)
        tip = Vector((math.cos(a) * 1.0 * s, math.sin(a) * 1.0 * s, trunk + rng.uniform(0.4, 0.8) * s))
        parts.append((beam((0, 0, trunk - 0.3 * s), tip, 0.27 * s, 6), MAT["Stem"]))
        tips.append(tip)
    for t in tips:
        for j in range(4):
            off = Vector((rng.uniform(-0.6, 0.6) * s, rng.uniform(-0.6, 0.6) * s, rng.uniform(0.0, 0.6) * s))
            parts.append((ico(rng.uniform(0.72, 1.0) * s, t + off, jit=0.1 * s, seed=seed * 31 + j), MAT["Broccoli"]))
    return mk(name, parts, "Veg_Scatter")


def lettuce_bush(name, seed, sz):
    rng = random.Random(seed)
    parts = []
    for k in range(7):
        a = 360 * k / 7 + rng.uniform(-15, 15)
        d = Vector((math.cos(rad(a)), math.sin(rad(a)), 0))
        parts.append((ico(sz * 0.75, d * sz * 0.75 + Vector((0, 0, sz * 0.45)), (1.4, 0.55, 1.1),
                          (rng.uniform(-25, -10), 0, a + 90), jit=0.06 * sz, seed=k), MAT["Lettuce"]))
    parts.append((ico(sz * 0.7, (0, 0, sz * 0.75), (1, 1, 1.15), jit=0.05 * sz, seed=99), MAT["Lettuce"]))
    return mk(name, parts, "Veg_Scatter")


def ice_cube(name, seed, sz):
    bm = box((sz, sz, sz), (0, 0, sz / 2), bevel=0.14 * sz)
    rng = random.Random(seed)
    for v in bm.verts:
        v.co += Vector((rng.uniform(-0.04, 0.04) * sz for _ in range(3)))
    wuv(bm)
    return mk(name, [(bm, MAT["Ice"])], "Ice_Scatter")


def bottle_cap(name, mname):
    prof = [(1.08, 0), (1.12, 0.1), (1.0, 0.45), (0.95, 0.55), (0, 0.6)]
    return mk(name, [(lathe(prof, 21, rfn=lambda i, k: (1.0 if i % 2 else 0.9) if k < 2 else 1.0), MAT[mname])], "Props_Small")


def build_scatter():
    br = {"A": broccoli("SM_Broccoli_A", 1, 5.2), "B": broccoli("SM_Broccoli_B", 2, 4.0), "C": broccoli("SM_Broccoli_C", 3, 3.0)}
    used = {k: 0 for k in br}
    for kind, x, y, r in (("A", -31, -21.5, 0), ("B", -25, -25, 40), ("C", -19.5, -21, 80), ("A", -33, -8.5, 120),
                          ("B", 8.5, -18.5, 200), ("A", 33, -3, 10), ("B", 31.5, 18.5, 60), ("C", -14, -26, 150),
                          ("C", 33.5, 11, 250), ("B", -2.5, 10.5, 300)):
        z = ground_h(x, y) - 0.15
        if used[kind] == 0:
            ob = br[kind]
            ob.location, ob.rotation_euler = (x, y, z), (0, 0, rad(r))
            ob.name = f"SM_Broccoli_{kind}_01"
        else:
            dup(br[kind], f"SM_Broccoli_{kind}_{used[kind] + 1:02d}", (x, y, z), r)
        used[kind] += 1

    lb = {"A": lettuce_bush("SM_LettuceBush_A", 5, 1.3), "B": lettuce_bush("SM_LettuceBush_B", 6, 1.0)}
    n = {"A": 0, "B": 0}
    for kind, x, y, r in (("A", 5.5, 15.5, 0), ("B", -4.5, 15.0, 40), ("A", -20, -3, 90), ("B", 14.5, -7, 10),
                          ("A", -9, -20.5, 60), ("B", 22, 2, 200), ("A", 28, -4, 120), ("B", -14.5, 0.5, 300)):
        z = ground_h(x, y)
        if n[kind] == 0:
            ob = lb[kind]
            ob.location, ob.rotation_euler = (x, y, z), (0, 0, rad(r))
            ob.name = f"SM_LettuceBush_{kind}_01"
        else:
            dup(lb[kind], f"SM_LettuceBush_{kind}_{n[kind] + 1:02d}", (x, y, z), r)
        n[kind] += 1

    ic = [ice_cube("SM_IceCube_A", 1, 2.0), ice_cube("SM_IceCube_B", 2, 1.6), ice_cube("SM_IceCube_C", 3, 1.3)]
    rng = random.Random(77)
    spots = [(22, -21, 1.1), (26, -25, 1.25), (30, -19, 0.9), (33, -24, 1.1), (18, -26, 0.8), (34, -15, 0.9),
             (-28, -26, 0.9), (-34, -17, 0.9), (-11, -26.5, 0.8), (14, -12, 0.7), (-7.5, 6, 0.8), (3, 8.5, 0.6),
             (29.5, -21.5, 0.6), (24, -22.5, 0.7)]
    for k, (x, y, sc) in enumerate(spots):
        src = ic[k % 3]
        z = ground_h(x, y) - 0.3 * sc
        if k < 3:
            src.location, src.scale = (x, y, z), (sc, sc, sc)
            src.rotation_euler = (rad(rng.uniform(-12, 12)), rad(rng.uniform(-12, 12)), rad(rng.uniform(0, 90)))
            src.name = src.name + "_01"
        else:
            o = dup(src, f"{src.data.name}_{k // 3 + 1:02d}", (x, y, z), rng.uniform(0, 90), sc)
            o.rotation_euler.x, o.rotation_euler.y = rad(rng.uniform(-12, 12)), rad(rng.uniform(-12, 12))

    peas = []
    for k in range(26):
        x, y = rng.uniform(16, 34), rng.uniform(-27, -16.5)
        peas.append((sphere(0.3, (x, y, ground_h(x, y) + 0.22), (1, 1, 1), 7, 5), MAT["Pea"]))
    mk("SM_FrozenPeas", peas, "Props_Small")
    gx, gy = -13.5, -19.5
    grapes = [(beam((gx, gy, 1.9), (gx + 0.4, gy + 0.2, 2.5), 0.07, 5), MAT["Stem"])]
    for k, (dx, dy, dz) in enumerate(((0, 0, 1.55), (0.5, 0.2, 1.3), (-0.45, 0.3, 1.3), (0.1, -0.5, 1.25), (0, 0, 0.95),
                                      (0.45, -0.25, 0.85), (-0.4, -0.2, 0.85), (0.15, 0.4, 0.8), (0, 0, 0.45))):
        grapes.append((sphere(0.42, (gx + dx, gy + dy, dz), (1, 1, 1.1), 8, 6), MAT["Grape"]))
    mk("SM_Grapes", grapes, "Props_Small")

    c1 = bottle_cap("SM_BottleCap_Blue", "CapBlue")
    c1.location = (-6.5, -1.5, 0)
    c2 = bottle_cap("SM_BottleCap_Gold", "CapGold")
    c2.location, c2.rotation_euler = (10.5, -10.5, 0.6), (rad(180), 0, rad(30))

    # chocolate-chip cookie: a low round platform near the plaza
    ck = [(lathe([(0, 0), (2.5, 0), (2.65, 0.25), (2.5, 0.55), (0, 0.6)], 14, uv='w',
                 rfn=lambda i, k: 1.0 + 0.05 * math.sin(i * 2.1)), MAT["Cookie"])]
    for k in range(9):
        a, r = k * 2.4, 0.6 + (k % 3) * 0.6
        ck.append((ico(0.28, (math.cos(a) * r, math.sin(a) * r, 0.6), (1, 1, 0.6), seed=k), MAT["Choc"]))
    place([p[0] for p in ck], (15.5, -1.5, 0), (0, 0, 0))
    mk("SM_Cookie", ck, "Props_Small")
    # giant carrot lying across the left flank: cover to break line of sight
    cr = [(cyl(1.0, 8.0, (0, 0, 0), (0, 90, 0), segs=8, r2=0.25, uv='w'), MAT["Carrot"])]
    for k in range(3):
        cr.append((cyl(0.35, 2.4, (0, 0, 0), (0, -70 - 12 * k, (k - 1) * 25), segs=5, r2=0.08, uv='w'), MAT["Stem"]))
    place([p[0] for p in cr], (-11.5, -12.5, 1.0), (0, 0, 28))
    mk("SM_CarrotLog", cr, "Veg_Scatter")

    mk("SM_Spill_Milk", [(puddle(6.0, -2.5, 4.6, 2, (1.35, 1.0), 15), MAT["MilkSpill"])], "Props_Small")


# =========================================================================== gameplay markers

MARKERS = []


def marker(name, loc, yaw=0.0, kind='PLAIN_AXES', size=1.5, note=""):
    e = bpy.data.objects.new(name, None)
    e.empty_display_type = kind
    e.empty_display_size = size
    e.location = loc
    e.rotation_euler = (0, 0, rad(yaw))
    coll("Gameplay_Markers").objects.link(e)
    MARKERS.append({"name": name, "blender_m": [round(c, 3) for c in loc], "yaw_deg": yaw, "note": note,
                    "unreal_cm": [round(loc[0] * 100, 1), round(-loc[1] * 100, 1), round(loc[2] * 100, 1)]})
    return e


def build_markers(jar):
    jx, jy, ja = jar
    lb = build_lunchbox()
    carton_top = Vector((13, 21)) + 6.8 * Vector((math.cos(rad(-6)), math.sin(rad(-6))))
    inside = Vector((jx, jy)) + 2.2 * Vector((math.cos(rad(ja)), math.sin(rad(ja))))
    spots = [
        ("01", (-21.0, 19.5, 6.0), 0, "On the crisper lid: climb the cheese ramp or the cracker stairs"),
        ("02", (carton_top.x, carton_top.y, 4.2), -6, "On top of the milk carton: butter, eggs, cheddar, then jump"),
        ("03", (12.0, -26.4, 4.7), 180, "Inside the door bin: green-lit by the jello pad below it"),
        ("04", (inside.x, inside.y, 0.95), ja + 90, "Deep in the jam jar: sticky floor, slow way in"),
    ]
    for k, (idx, loc, yaw, note) in enumerate(spots):
        ob = lb if k == 0 else dup(lb, f"SM_Lunchbox_{idx}", loc, yaw)
        ob.location, ob.rotation_euler = loc, (0, 0, rad(yaw))
        marker(f"LUNCHBOX_{idx}", loc, yaw, 'CUBE', 0.6, note)

    marker("PLAYER_START", (-2.0, -9.0, 0.05), -20, 'SINGLE_ARROW', 2.0, "Toast spawns here, facing the crisper")
    marker("SPAWN_PickleJar", (-27.5, -1.5, 0.05), -90, 'SINGLE_ARROW', 2, "Pickle runners pour out of the jar")
    marker("SPAWN_SodaPack", (28.0, 4.2, 0.05), 90, 'SINGLE_ARROW', 2, "Soda Can brutes step out of the six-pack")
    marker("SPAWN_Corner_FrontLeft", (-30.0, -18.0, 1.0), -45, 'SINGLE_ARROW', 2, "Wave spawn (behind the broccoli grove)")
    marker("SPAWN_Corner_FrontRight", (30.0, -25.0, 1.2), 45, 'SINGLE_ARROW', 2, "Wave spawn (ice field)")
    marker("SPAWN_Corner_BackRight", (32.0, 25.0, 0.6), 135, 'SINGLE_ARROW', 2, "Wave spawn (behind the milk carton)")
    marker("SPAWN_UnderCrisper", (-6.5, 15.5, 0.05), -135, 'SINGLE_ARROW', 2, "Wave spawn (beside the crisper)")
    marker("BOUNCE_Red", (-17.0, 6.0, 1.6), 0, 'SPHERE', 1.2, "Launches onto the crisper lid (~7 m)")
    marker("BOUNCE_Green", (25.0, 12.5, 1.6), 0, 'SPHERE', 1.2, "Launches onto the milk carton (~5 m)")
    marker("BOUNCE_Orange", (0.0, -19.5, 1.6), 0, 'SPHERE', 1.2, "Launches into the door bin (~6 m)")
    marker("NPC_DeliRat", (1.0, 23.4, 0.6), 180, 'SINGLE_ARROW', 1.5, "Rat in a paper hat runs the Deli Counter here")
    marker("ZONE_Slow_Jam", (-17.5, -10.5, 0.0), 0, 'CIRCLE', 3.2, "Sticky: slow movement")
    marker("ZONE_Slip_Milk", (6.0, -2.5, 0.0), 0, 'CIRCLE', 5.5, "Slippery: low friction")
    marker("ZONE_Slip_Yolk", (6.0, 4.4, 0.0), 0, 'CIRCLE', 2.0, "Slippery: low friction")
    marker("ZONE_Slip_Fizz", (25.6, 8.6, 0.0), 0, 'CIRCLE', 2.2, "Slippery: low friction")


# =========================================================================== main

def main():
    reset_scene()
    make_materials()
    build_terrain()
    build_shell()
    build_door_bins()
    build_crisper()
    build_milk_route()
    jello("SM_JelloPad_Red", -17.0, 6.0, "Jello")
    jello("SM_JelloPad_Green", 25.0, 12.5, "JelloGreen", 20)
    jello("SM_JelloPad_Orange", 0.0, -19.5, "JelloOrange", 40)
    jar = build_jam_jar()
    build_leftovers()
    build_spawners()
    build_deli()
    build_scatter()
    build_markers(jar)

    # stats for the preview PDF
    dg = bpy.context.evaluated_depsgraph_get()
    tris, meshes = 0, set()
    per = {}
    for ob in bpy.context.scene.objects:
        if ob.type != 'MESH':
            continue
        n = sum(len(p.vertices) - 2 for p in ob.data.polygons)
        tris += n
        meshes.add(ob.data.name)
        top = ob.users_collection[0].name
        per[top] = per.get(top, 0) + n
    stats = {"objects": sum(1 for o in bpy.context.scene.objects if o.type == 'MESH'),
             "unique_meshes": len(meshes), "triangles": tris, "per_collection": per,
             "materials": len(MAT), "textures": len(MAT), "size_m": [W, D, H]}

    # export: everything except the markers' helper visuals goes to Unreal
    bpy.ops.object.select_all(action='DESELECT')
    for ob in bpy.context.scene.objects:
        ob.select_set(ob.type in ('MESH', 'EMPTY'))
    bpy.ops.export_scene.fbx(
        filepath=os.path.join(ROOT, "SM_FridgeLevel.fbx"), use_selection=True,
        object_types={'MESH', 'EMPTY'}, apply_scale_options='FBX_SCALE_UNITS',
        mesh_smooth_type='FACE', use_mesh_modifiers=True, path_mode='COPY', embed_textures=True,
        bake_anim=False)
    bpy.ops.export_scene.gltf(filepath=os.path.join(ROOT, "FridgeLevel.glb"), export_format='GLB',
                              use_selection=True, export_animations=False)
    bpy.ops.object.select_all(action='DESELECT')

    with open(os.path.join(ROOT, "markers.json"), "w") as f:
        json.dump({"note": "unreal_cm assumes the default FBX import (Y is flipped, meters -> cm)",
                   "markers": MARKERS}, f, indent=2)
    with open(os.path.join(ROOT, "stats.json"), "w") as f:
        json.dump(stats, f, indent=2)

    # open the .blend looking into the fridge with textures on and the ceiling tucked away
    vl = bpy.context.view_layer
    for name in ("Ceiling",):
        vl.layer_collection.children[name].hide_viewport = True
    sc = bpy.context.scene
    sc.render.engine = 'BLENDER_EEVEE'
    for scr in bpy.data.screens:
        for area in scr.areas:
            if area.type == 'VIEW_3D':
                sp = area.spaces.active
                sp.shading.type = 'MATERIAL'
                sp.clip_end = 1000
                r3d = sp.region_3d
                r3d.view_perspective = 'PERSP'
                r3d.view_location = (0, 2, 0)
                r3d.view_distance = 95
                r3d.view_rotation = Euler((rad(55), 0, rad(-20))).to_quaternion()
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ROOT, "Fridge.blend"), compress=True)
    print("LEVEL_STATS", json.dumps(stats))


main()
