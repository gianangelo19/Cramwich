"""Assembles assets/levels/fridge/Fridge_Level_Preview.pdf from the preview renders.
Needs reportlab + Pillow:  python3 -m pip install reportlab pillow
Run:  python3 assets/levels/_build/make_pdf.py
"""
import os, json, glob, tempfile
from PIL import Image
from reportlab.pdfgen import canvas
from reportlab.lib.colors import HexColor, Color
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.lib.utils import simpleSplit

HERE = os.path.dirname(os.path.abspath(__file__))
LEVEL = os.path.abspath(os.path.join(HERE, "..", "fridge"))
PRE = os.path.join(LEVEL, "previews")
OUT = os.path.join(LEVEL, "Fridge_Level_Preview.pdf")
TMP = tempfile.mkdtemp()

PW, PH = 960, 540
INK, BLUE, PAPER = HexColor("#1d2b3a"), HexColor("#3f86d1"), HexColor("#f4f7fb")
RED, GOLD, GREEN, MUTED = HexColor("#e0453a"), HexColor("#f2b632"), HexColor("#3fae4a"), HexColor("#5d6b7a")

HEAD = "Helvetica-Bold"
for path in ("/System/Library/Fonts/Supplemental/Arial Rounded Bold.ttf",):
    if os.path.exists(path):
        pdfmetrics.registerFont(TTFont("Rounded", path))
        HEAD = "Rounded"
BODY, BOLD = "Helvetica", "Helvetica-Bold"

stats = json.load(open(os.path.join(LEVEL, "stats.json")))
markers = {m["name"]: m for m in json.load(open(os.path.join(LEVEL, "markers.json")))["markers"]}


def faded(name, frac=0.45, strength=0.9):
    """Full-bleed image with a smooth dark fade along the bottom for a title."""
    from PIL import ImageDraw
    im = Image.open(os.path.join(PRE, name + ".png")).convert("RGB").resize((1920, 1080), Image.LANCZOS)
    grad = Image.new("L", im.size, 0)
    d = ImageDraw.Draw(grad)
    h0 = int(im.height * (1 - frac))
    for y in range(h0, im.height):
        t = (y - h0) / (im.height - h0)
        d.line([(0, y), (im.width, y)], fill=int(255 * strength * t ** 1.4))
    im = Image.composite(Image.new("RGB", im.size, (18, 28, 41)), im, grad)
    dst = os.path.join(TMP, name + "_faded.jpg")
    im.save(dst, quality=88)
    return dst


def jpg(name, max_w=2400):
    src = os.path.join(PRE, name + ".png")
    im = Image.open(src).convert("RGB")
    if im.width > max_w:
        im = im.resize((max_w, round(im.height * max_w / im.width)), Image.LANCZOS)
    dst = os.path.join(TMP, name + ".jpg")
    im.save(dst, quality=88)
    return dst, im.size


c = canvas.Canvas(OUT, pagesize=(PW, PH))
c.setTitle("The Fridge - Cramwich level preview")
c.setAuthor("Cramwich team")
page_no = [0]


def new_page(bg=PAPER):
    if page_no[0]:
        c.showPage()
    page_no[0] += 1
    c.setFillColor(bg)
    c.rect(0, 0, PW, PH, stroke=0, fill=1)


def footer(dark=False):
    c.setFont(BODY, 8)
    c.setFillColor(HexColor("#c9d3de") if dark else MUTED)
    c.drawString(28, 11, "CRAMWICH  ·  LEVEL 1: THE FRIDGE  ·  map preview")
    c.drawRightString(PW - 28, 11, str(page_no[0]))


def text_block(x, y, w, txt, size=10.5, lead=14.5, font=BODY, color=INK):
    c.setFont(font, size)
    c.setFillColor(color)
    for para in txt.split("\n"):
        for line in simpleSplit(para, font, size, w):
            c.drawString(x, y, line)
            y -= lead
        y -= lead * 0.45
    return y


def heading(x, y, txt, size=30, color=INK):
    c.setFont(HEAD, size)
    c.setFillColor(color)
    c.drawString(x, y, txt)


def pill(x, y, txt, fill=BLUE, fg=HexColor("#ffffff"), size=9):
    w = pdfmetrics.stringWidth(txt, BOLD, size) + 16
    c.setFillColor(fill)
    c.roundRect(x, y - 4, w, size + 9, (size + 9) / 2, stroke=0, fill=1)
    c.setFillColor(fg)
    c.setFont(BOLD, size)
    c.drawString(x + 8, y + 1, txt)
    return x + w + 6


def image(name, x, y, w, h=None, radius=10):
    path, (iw, ih) = jpg(name)
    if h is None:
        h = w * ih / iw
    c.saveState()
    p = c.beginPath()
    p.roundRect(x, y, w, h, radius)
    c.clipPath(p, stroke=0, fill=0)
    # cover-fit
    s = max(w / iw, h / ih)
    dw, dh = iw * s, ih * s
    c.drawImage(path, x + (w - dw) / 2, y + (h - dh) / 2, dw, dh)
    c.restoreState()
    return h


def badge(x, y, n, fill=INK, r=11, fg=HexColor("#ffffff"), size=11):
    c.setFillColor(HexColor("#ffffff"))
    c.circle(x, y, r + 2, stroke=0, fill=1)
    c.setFillColor(fill)
    c.circle(x, y, r, stroke=0, fill=1)
    c.setFillColor(fg)
    c.setFont(HEAD, size)
    c.drawCentredString(x, y - size * 0.36, str(n))


# --------------------------------------------------------------------------- 1. cover

new_page(INK)
c.drawImage(faded("00_hero"), 0, 0, PW, PH)
heading(40, 112, "THE FRIDGE", 62, HexColor("#ffffff"))
c.setFont(HEAD, 17)
c.setFillColor(HexColor("#9fd0ff"))
c.drawString(44, 82, "Cramwich  |  Level 1  |  map preview")
c.setFont(BODY, 10.5)
c.setFillColor(HexColor("#dfe8f1"))
c.drawString(44, 56, f"{stats['size_m'][0]:.0f} m x {stats['size_m'][1]:.0f} m floor  ·  {stats['objects']} props  ·  "
                     f"{stats['triangles']:,} triangles  ·  {stats['textures']} pixel textures  ·  built in Blender for Unreal Engine 5")
c.setFont(BODY, 8)
c.setFillColor(HexColor("#b8c6d4"))
c.drawRightString(PW - 24, 20, "Dollhouse view: the door and the glass shelf overhead are hidden so you can see in")

# --------------------------------------------------------------------------- 2. the idea

new_page()
heading(40, 486, "A sandwich-sized survival arena", 26)
y = text_block(40, 450, 360, (
    "The whole level is the bottom shelf of a fridge, seen from the height of a slice of bread. "
    "Toast is 0.85 m tall in the game, so everything else is giant: eggs come up to its chin, broccoli is a tree "
    "and the crisper drawer is a two-storey building.\n"
    "This is the bigger fridge: 2.7 times the floor of the first version, with a glacier, a broccoli bluff, "
    "snowbanks and frost hills for elevation, and six new landmarks to climb. The plaza in the middle stays open "
    "for dodging swarms, like a Megabonk map; the climbing is around it, and every tall thing you can stand on "
    "has a lunchbox or a better view."), 11, 15.5)
y -= 6
facts = [("Floor", "120 m x 92 m (was 72 x 56), glass shelf 26 m up"), ("Style", "Low-poly, flat-shaded, 16-128 px textures, nearest filtering"),
         ("Elevation", "Glacier 2.8 m, bluff 2.2 m, 5 snowbanks, 14 hills"),
         ("Lunchboxes", "6, each on a different climb"), ("Bounce pads", "5 jello moulds"),
         ("Enemy spawns", "Pickle jar, soda six-pack, 10 wave points"), ("Hazards", "Sticky jam; slippery milk, yolk, fizz, juice, ice"),
         ("Budget", f"{stats['triangles']:,} triangles across {stats['objects']} meshes")]
for k, v in facts:
    c.setFont(BOLD, 9.5)
    c.setFillColor(BLUE)
    c.drawString(40, y, k.upper())
    c.setFont(BODY, 10)
    c.setFillColor(INK)
    c.drawString(130, y, v)
    y -= 17
image("02_overview_back", 430, 196, 500, 258)
c.setFont(BODY, 8.5)
c.setFillColor(MUTED)
c.drawString(432, 182, "From the front-right corner, looking back toward the crisper drawer and the Deli Counter.")
image("13_player_eye", 430, 40, 245, 132, 8)
image("14_carton_view", 685, 40, 245, 132, 8)
footer()

# --------------------------------------------------------------------------- 3. the map

_proj = json.load(open(os.path.join(PRE, "shots.json")))["map_projection"]
MAP_W, MAP_H = _proj["res"]
SPAN_X = float(_proj["ortho_scale_m"])
SPAN_Y = SPAN_X * MAP_H / MAP_W


def map_xy(x, y, ox, oy, w):
    h = w * MAP_H / MAP_W
    return ox + (x / SPAN_X + 0.5) * w, oy + (y / SPAN_Y + 0.5) * h


# --------------------------------------------------------------------------- 3. bigger: before / after

new_page()
heading(40, 500, "The fridge got bigger", 24)
c.setFont(BODY, 10)
c.setFillColor(MUTED)
c.drawString(40, 482, "Both maps at the same scale. The first version was 72 m x 56 m; the new floor is 120 m x 92 m, 2.7 times the area.")
OLD_SPAN = 80.0                                   # the first top-down render covered 80 m across
nw = 520
nh = nw * MAP_H / MAP_W
ow = nw * OLD_SPAN / SPAN_X
old_path = os.path.join(PRE, "before_72x56_topdown.png")
if os.path.exists(old_path):
    oim = Image.open(old_path).convert("RGB")
    oh = ow * oim.height / oim.width
    oim.save(os.path.join(TMP, "before.jpg"), quality=88)
    ox, oy = 40, 450 - oh
    c.saveState()
    p = c.beginPath()
    p.roundRect(ox, oy, ow, oh, 8)
    c.clipPath(p, stroke=0, fill=0)
    c.drawImage(os.path.join(TMP, "before.jpg"), ox, oy, ow, oh)
    c.restoreState()
    pill(ox, oy + oh + 8, "BEFORE  72 x 56 m", MUTED)
    y = oy - 26
else:
    y = 430
nx0, ny0 = PW - 40 - nw, 450 - nh
path_new, _ = jpg("01_map_topdown", MAP_W)
c.saveState()
p = c.beginPath()
p.roundRect(nx0, ny0, nw, nh, 10)
c.clipPath(p, stroke=0, fill=0)
c.drawImage(path_new, nx0, ny0, nw, nh)
c.restoreState()
pill(nx0, ny0 + nh + 8, "NOW  120 x 92 m", BLUE)
c.setFont(BOLD, 9)
c.setFillColor(BLUE)
c.drawString(40, y, "WHAT'S NEW")
y -= 16
for line in ["The Glacier: a 2.8 m ice mesa", "Broccoli Bluff: a 2.2 m raised grove",
             "Snowbanks and 14 frost hills", "Cake Hill, Lasagna Dish, Tupperware",
             "Mushroom Steps, Fallen Juice Bottle", "2 more lunchboxes, 2 more jello pads",
             "5 more enemy spawn points"]:
    c.setFillColor(GOLD)
    c.circle(44, y + 3, 2.6, stroke=0, fill=1)
    c.setFont(BODY, 9.5)
    c.setFillColor(INK)
    c.drawString(54, y, line)
    y -= 14.5
footer()

ZONES = [
    (1, "Spill Plaza", (6, -6), "Open floor, player start, slippery milk"),
    (2, "Crisper Drawer", (-45, 37), "Glass-lid rooftop, cheese ramp, cracker stairs"),
    (3, "Milk Carton Climb", (18.5, 29.5), "Butter > eggs > cheddar > carton"),
    (4, "Jam Jar Tunnel", (-37, -23.5), "Run through a jar, sticky floor"),
    (5, "Leftovers Corner", (23.5, -29.5), "Pizza-slice ramp onto takeout"),
    (6, "Door Bin Balcony", (-8, -44), "Ledge with bottles and a lunchbox"),
    (7, "Deli Counter", (-10, 39), "The rat's shop: spend Tips here"),
    (8, "Pickle Jar", (-55, 2), "Enemy spawner: pickle runners"),
    (9, "Soda Six-Pack", (55, 6.2), "Enemy spawner: soda can brutes"),
    (10, "Broccoli Bluff", (-53, -38), "Raised grove, ice cliffs, two ramps"),
    (11, "The Glacier", (50, -31), "2.8 m ice mesa with a slippery top"),
    (12, "Cake Hill", (44, 31), "Two tiers, wafer ramp, lunchbox on top"),
    (13, "Lasagna Dish", (-14, 18), "Noodle ramp up to a 2.3 m plateau"),
    (14, "Tupperware Terraces", (-36, -5), "Celery ramp, three lids up, lunchbox"),
    (15, "Fallen Juice Bottle", (36, 1.5), "A 10 m wall and a slippery spill"),
    (16, "Mushroom Steps", (-22, -34), "Five caps up to 3.3 m"),
    (17, "Snowbanks", (0, -25), "Frost ridges with passes between"),
]

new_page()
heading(40, 506, "Top-down map", 24)
c.setFont(BODY, 10)
c.setFillColor(MUTED)
c.drawString(40, 489, "Looking straight down with the glass shelf removed. The fridge door is at the bottom, the back wall at the top.")
mw = 584
mh = mw * MAP_H / MAP_W
mx, my = 36, 24
path, _ = jpg("01_map_topdown", MAP_W)
c.saveState()
p = c.beginPath()
p.roundRect(mx, my, mw, mh, 10)
c.clipPath(p, stroke=0, fill=0)
c.drawImage(path, mx, my, mw, mh)
c.restoreState()
for n, name, (x, y), _ in ZONES:
    px, py = map_xy(x, y, mx, my, mw)
    badge(px, py, n)
# scale bar + labels
x0, y0 = 668, 26
x1 = x0 + 10 / SPAN_X * mw
c.setStrokeColor(INK)
c.setLineWidth(2.5)
c.line(x0, y0, x1, y0)
c.line(x0, y0 - 3, x0, y0 + 3)
c.line(x1, y0 - 3, x1, y0 + 3)
c.setFont(BOLD, 8)
c.setFillColor(INK)
c.drawString(x1 + 6, y0 - 3, "10 m  (Toast is 0.85 m)")
c.setFont(BOLD, 8)
c.setFillColor(MUTED)
c.drawCentredString(mx + mw / 2, my + mh - 11, "BACK WALL")
c.drawCentredString(mx + mw / 2, my + 5, "FRIDGE DOOR")
ly = 474
for n, name, _, desc in ZONES:
    badge(668, ly + 3, n, r=8, size=8)
    c.setFont(BOLD, 10)
    c.setFillColor(INK)
    c.drawString(684, ly + 1, name)
    c.setFont(BODY, 8.3)
    c.setFillColor(MUTED)
    c.drawString(684, ly - 9, desc)
    ly -= 24.5
footer()

# --------------------------------------------------------------------------- 4. gameplay layer

new_page()
heading(40, 506, "Routes, spawns and hazards", 24)
c.setFont(BODY, 10)
c.setFillColor(MUTED)
c.drawString(40, 489, "The same map with the gameplay markers that ship inside the FBX (as empties) and in markers.json.")
c.saveState()
p = c.beginPath()
p.roundRect(mx, my, mw, mh, 10)
c.clipPath(p, stroke=0, fill=0)
c.drawImage(path, mx, my, mw, mh)
c.setFillColor(Color(1, 1, 1, alpha=0.38))
c.rect(mx, my, mw, mh, stroke=0, fill=1)
c.restoreState()


def route(pts, col, dash=(5, 3), width=2.6, arrow=True):
    c.setStrokeColor(col)
    c.setLineWidth(width)
    c.setDash(*dash)
    q = [map_xy(x, y, mx, my, mw) for x, y in pts]
    pth = c.beginPath()
    pth.moveTo(*q[0])
    for a in q[1:]:
        pth.lineTo(*a)
    c.drawPath(pth, stroke=1, fill=0)
    c.setDash()
    if arrow:
        (ax, ay), (bx, by) = q[-2], q[-1]
        import math
        ang = math.atan2(by - ay, bx - ax)
        s = 7
        c.setFillColor(col)
        a = c.beginPath()
        a.moveTo(bx, by)
        a.lineTo(bx - s * math.cos(ang - 0.45), by - s * math.sin(ang - 0.45))
        a.lineTo(bx - s * math.cos(ang + 0.45), by - s * math.sin(ang + 0.45))
        a.close()
        c.drawPath(a, stroke=0, fill=1)


def arc(a, b, col, lift=7):
    (ax, ay), (bx, by) = a, b
    mxp, myp = (ax + bx) / 2, (ay + by) / 2 + lift
    pts = []
    for i in range(9):
        t = i / 8
        pts.append(((1 - t) ** 2 * ax + 2 * (1 - t) * t * mxp + t * t * bx, (1 - t) ** 2 * ay + 2 * (1 - t) * t * myp + t * t * by))
    route(pts, col, dash=(2, 2.5), width=2.2)


ORANGE, PURPLE = HexColor("#f08a24"), HexColor("#9b51e0")
route([(8.5, 22.0), (15, 25.5), (20.5, 31.2), (22.8, 35.3)], ORANGE)
route([(-51, 21.0), (-51, 29.0), (-46, 36.5)], ORANGE)
route([(-35, 21.6), (-35, 29.3), (-44, 36.8)], ORANGE)
route([(18.4, -31.2), (24.6, -28.6)], ORANGE)
route([(-30.8, -21.6), (-34.3, -22.5), (-37.6, -23.3)], ORANGE)
route([(33.9, 23.9), (40.3, 28.4), (39.8, 31.0), (43.2, 31.8)], ORANGE)
route([(-20, -7.4), (-30, -7.4), (-34, -5.5), (-36.6, -4.7)], ORANGE)
route([(-29, -31.5), (-27, -34.8), (-23.4, -36.6), (-19.6, -35.6), (-16.4, -32.2)], ORANGE)
route([(-16, 4.5), (-15, 12.5)], ORANGE)
route([(33.5, -31), (41.5, -31)], ORANGE)
route([(49.5, -11.5), (49.8, -19.5)], ORANGE)
route([(-38, -38), (-45.5, -38)], ORANGE)
route([(-53, -24.5), (-53, -30)], ORANGE)
arc((-41, 24), (-42, 33.5), PURPLE)
arc((28, 27.5), (25, 35), PURPLE)
arc((0, -37.5), (8, -44), PURPLE, 5)
arc((-30, 4), (-35, -3), PURPLE)
arc((51.5, 21), (45.5, 29.5), PURPLE)
for m in markers.values():
    x, y = m["blender_m"][0], m["blender_m"][1]
    px, py = map_xy(x, y, mx, my, mw)
    n = m["name"]
    if n.startswith("ZONE_"):
        slow = "Slow" in n
        r = {"ZONE_Slow_Jam": 4.0, "ZONE_Slip_Milk": 5.6, "ZONE_Slip_Yolk": 2.0, "ZONE_Slip_Fizz": 2.4,
             "ZONE_Slip_Juice": 2.8, "ZONE_Slip_Glacier": 8.0}[n] / SPAN_X * mw
        c.setStrokeColor(RED if slow else BLUE)
        c.setFillColor(Color(*(0.88, 0.27, 0.23) if slow else (0.25, 0.53, 0.82), alpha=0.18))
        c.setDash(3, 2)
        c.setLineWidth(1.4)
        c.circle(px, py, r, stroke=1, fill=1)
        c.setDash()
for m in markers.values():
    x, y = m["blender_m"][0], m["blender_m"][1]
    px, py = map_xy(x, y, mx, my, mw)
    n = m["name"]
    if n.startswith("LUNCHBOX"):
        c.setFillColor(GOLD)
        c.setStrokeColor(INK)
        c.setLineWidth(1.2)
        c.rect(px - 6, py - 5, 12, 10, stroke=1, fill=1)
        c.line(px - 3, py + 5, px - 3, py + 8)
        c.line(px + 3, py + 5, px + 3, py + 8)
        c.line(px - 3, py + 8, px + 3, py + 8)
    elif n == "PLAYER_START":
        c.setFillColor(GREEN)
        c.setStrokeColor(HexColor("#ffffff"))
        c.setLineWidth(1.5)
        tri = c.beginPath()
        tri.moveTo(px, py + 9)
        tri.lineTo(px - 8, py - 6)
        tri.lineTo(px + 8, py - 6)
        tri.close()
        c.drawPath(tri, stroke=1, fill=1)
    elif n.startswith("SPAWN"):
        c.setFillColor(RED)
        c.setStrokeColor(HexColor("#ffffff"))
        c.setLineWidth(1.5)
        c.circle(px, py, 6.5, stroke=1, fill=1)
        c.setStrokeColor(HexColor("#ffffff"))
        c.line(px - 3, py - 3, px + 3, py + 3)
        c.line(px - 3, py + 3, px + 3, py - 3)
    elif n.startswith("BOUNCE"):
        c.setFillColor(PURPLE)
        c.setStrokeColor(HexColor("#ffffff"))
        c.circle(px, py, 5.5, stroke=1, fill=1)
    elif n == "NPC_DeliRat":
        c.setFillColor(INK)
        c.setStrokeColor(HexColor("#ffffff"))
        c.rect(px - 5, py - 5, 10, 10, stroke=1, fill=1)

legend = [
    ("start", GREEN, "Player start (Toast)"), ("spawn", RED, "Enemy spawn point (12)"),
    ("box", GOLD, "Lunchbox / chest (6)"), ("bounce", PURPLE, "Jello bounce pad + launch"),
    ("route", ORANGE, "Ramp or climb route"), ("slip", BLUE, "Slippery: milk, yolk, fizz, juice, ice"),
    ("slow", RED, "Sticky jam: slows you down"), ("npc", INK, "Deli rat (shop NPC)"),
]
ly = 448
for kind, col, label in legend:
    x = 672
    if kind == "route":
        c.setStrokeColor(col)
        c.setLineWidth(2.6)
        c.setDash(5, 3)
        c.line(x - 8, ly + 4, x + 10, ly + 4)
        c.setDash()
    elif kind in ("slip", "slow"):
        c.setStrokeColor(col)
        c.setFillColor(Color(col.red, col.green, col.blue, alpha=0.2))
        c.setDash(3, 2)
        c.circle(x, ly + 4, 7, stroke=1, fill=1)
        c.setDash()
    elif kind == "box":
        c.setFillColor(col)
        c.setStrokeColor(INK)
        c.rect(x - 6, ly - 1, 12, 10, stroke=1, fill=1)
    elif kind == "npc":
        c.setFillColor(col)
        c.rect(x - 5, ly - 1, 10, 10, stroke=0, fill=1)
    else:
        c.setFillColor(col)
        c.circle(x, ly + 4, 6, stroke=0, fill=1)
    c.setFont(BODY, 10)
    c.setFillColor(INK)
    c.drawString(690, ly, label)
    ly -= 24
text_block(664, ly - 6, 262, (
    "High routes are optional and slow: you climb while the swarm catches up. The reward is a lunchbox "
    "and a clear look at the next wave.\n"
    "Bounce pads are the shortcut: one hop puts you on the roof you would otherwise climb to."), 9.5, 13, color=MUTED)
footer()

# --------------------------------------------------------------------------- 5+. zones

ZONE_PAGES = [
    ("13_player_eye", 1, "Spill Plaza", "Where every run starts",
     "The open middle of the fridge. Toast spawns here facing the crisper drawer, with a milk puddle to one side and "
     "a cookie and two bottle caps as low cover. Nothing tall blocks the camera, so this is where you kite the swarm.",
     [("Milk puddle", "~12 m across, slippery (low friction)"), ("Cookie", "0.6 m tall, round, hop-on platform"),
      ("Bottle caps", "0.6 m, knee-high obstacles"), ("Cracked egg", "Yolk + white: a second slippery patch")]),
    ("03_crisper", 2, "Crisper Drawer", "The tallest climb in the level",
     "A frosted-green drawer full of lettuce, carrots and tomatoes you can see but not reach. Its glass lid is a "
     "26 m x 15 m rooftop at 6 m, with Lunchbox 01 in the middle. Two ways up: the Swiss-cheese wedge ramp (walk) or "
     "the cracker staircase (eight 0.75 m hops). The red jello pad is the shortcut.",
     [("Lid height", "6.0 m"), ("Cheese ramp", "9 m long, 34 degrees, walkable"),
      ("Cracker stairs", "8 steps, 0.75 m rise each"), ("Reward", "Lunchbox 01 on the lid")]),
    ("04_milk_climb", 3, "Milk Carton Climb", "Four jumps, each a little higher",
     "The route the design notes describe: a stick of butter (1.1 m), the egg carton (eggs top out at 1.8 m), a "
     "cheddar block (2.8 m), then the milk carton lying on its side (4.2 m) with Lunchbox 02 on top. Two eggs are "
     "missing from the carton and one is cracked on the floor. The green jello pad skips the whole thing.",
     [("Steps", "1.1 > 1.8 > 2.8 > 4.2 m"), ("Milk carton", "11 m flat top, 4.2 m up"),
      ("Shortcut", "Green jello pad, ~5 m launch"), ("Reward", "Lunchbox 02 on the carton")]),
    ("05_jam_tunnel", 4, "Jam Jar Tunnel", "A shortcut with a cost",
     "A glass jam jar lying on its side, open end facing the plaza. You can run inside it, but the floor is jam: "
     "sticky and slow. Lunchbox 04 sits deep inside, so grabbing it means getting cornered in a tube. The spilled "
     "jam outside slows anything that walks through, including enemies.",
     [("Jar", "4.2 m wide, 5.7 m long, hollow"), ("Inside", "Jam floor, ~3 m headroom"),
      ("Hazard", "Sticky jam: slow zone"), ("Reward", "Lunchbox 04 inside")]),
    ("06_leftovers", 5, "Leftovers Corner", "A pizza slice is a ramp",
     "A takeout box with noodles flopping over the rim, and a pepperoni slice leaning on it. Walk up the slice to "
     "the 3.8 m rim and look out over the glacier. Two giant chopsticks lie across the floor nearby as low walls.",
     [("Pizza ramp", "7.4 m, ~30 degrees"), ("Takeout box", "3.8 m tall, open top"),
      ("Chopsticks", "9.5 m long, low cover"), ("View", "Over the glacier and the door bin")]),
    ("07_door_bin", 6, "Door Bin Balcony", "A ledge on the inside of the door",
     "The door's bottom shelf hangs 4.4 m above the floor and runs 52 m along the front of the arena: ketchup, "
     "mustard, juice and hot sauce bottles stand in it, and Lunchbox 03 waits right of the middle. The orange jello pad "
     "underneath is the only way in. The upper door bin is set dressing.",
     [("Bin floor", "4.7 m up, 52 m long"), ("Way in", "Orange jello pad, ~6 m launch"),
      ("Cover", "Seven bottles, 3-7 m tall"), ("Reward", "Lunchbox 03")]),
    ("08_deli", 7, "Deli Counter", "The rat's shop",
     "A cracker-box counter on a cutting board, with toothpick posts, a striped awning, a DELI sign and a paper "
     "chef's hat. The rat in the paper hat stands behind the counter (marker NPC_DeliRat). It sells rerolls and small "
     "boosts for Tips, never fillings.",
     [("Platform", "9 m x 5.8 m cutting board, 0.6 m"), ("Counter", "2.5 m high, bell on top"),
      ("NPC marker", "NPC_DeliRat"), ("Placement", "Back wall, between the two climbs")]),
    ("09_pickle_jar", 8, "Pickle Jar", "Spawner for the pickle runners",
     "An open jar of brine with pickles floating in it, the lid knocked off and two pickles already out on the floor. "
     "Pickle runners pour out toward the plaza from the SPAWN_PickleJar marker in front of it.",
     [("Jar", "4.8 m wide, 5.6 m tall"), ("Spawn", "SPAWN_PickleJar"),
      ("Enemy", "Pickle (1.0 m, fast)"), ("Hazard", "Brine puddle, cosmetic")]),
    ("10_soda_pack", 9, "Soda Six-Pack", "Spawner for the soda can brutes",
     "Four cans still in their plastic rings, two empty slots and one can tipped over and leaking fizz. The big, "
     "slow Soda Can enemies step out of the empty slots. The fizz puddle is slippery.",
     [("Cans", "3.6 m tall each"), ("Spawn", "SPAWN_SodaPack"),
      ("Enemy", "Soda Can (2.0 m, slow brute)"), ("Hazard", "Fizz puddle: slippery")]),
    ("11_bluff", 10, "Broccoli Bluff", "A raised grove in the corner",
     "The front-left corner is now a 2.2 m frost mesa with blue ice cliffs and broccoli trees on top. Two ramps "
     "lead up, one from the east and one from the north. A wave spawns on the top, so enemies come pouring down "
     "the ramps, and the jam jar sits at its foot.",
     [("Mesa", "About 16 x 17 m, 2.2 m high"), ("Ramps", "East (11 m) and north (9 m)"),
      ("Cover", "Broccoli trees on top"), ("Spawn", "SPAWN_Corner_FrontLeft, on top")]),
    ("12_glacier", 11, "The Glacier", "The highest ground on the floor",
     "A 2.8 m slab of blue ice fills the front-right corner, with frozen peas and ice-shard clusters on its top. "
     "Walk up the long ramp from the west or the shorter one from the north. From up there you can see the whole "
     "fridge, but the top is a sheet of ice and your feet slide.",
     [("Top", "About 21 x 26 m, 2.8 m up"), ("Ramps", "West (13 m) and north (11 m)"),
      ("Hazard", "Slippery ice across the top"), ("Spawn", "SPAWN_Corner_FrontRight")]),
    ("15_cake_hill", 12, "Cake Hill", "A birthday cake with a slice missing",
     "Two tiers of sponge and pink frosting on a cake board, with candles, strawberries and piped stars around "
     "the rims. A wafer leans on the first tier as a ramp, a macaron is the step up to the second, and Lunchbox 05 "
     "waits on top. The purple jello pad launches you straight up.",
     [("Tiers", "2.65 m and 4.55 m"), ("Way up", "Wafer ramp, then a macaron step"),
      ("Shortcut", "Purple jello pad"), ("Reward", "Lunchbox 05 on the top tier")]),
    ("16_lasagna", 13, "Lasagna Dish", "Climb onto the noodles",
     "A glass dish of lasagna with one portion already served. A noodle that slid out over the rim is the ramp "
     "up from the plaza side. The seven portions left make a 2.3 m plateau with a gap in it, and a wave spawns "
     "just behind the dish.",
     [("Dish", "14 x 9 m, 2.3 m tall"), ("Way up", "The noodle ramp"),
      ("Top", "Seven portions, one missing"), ("Spawn", "SPAWN_Lasagna")]),
    ("17_tupperware", 14, "Tupperware Terraces", "Three lids, stacked",
     "Three leftover tubs stacked like terraces: rice under a blue lid, sauce under green and guacamole under "
     "red. A celery stick leans on the bottom tub as a ramp, then you hop up lid by lid to Lunchbox 06. The blue "
     "jello pad next to it skips the climb.",
     [("Lids", "1.7 > 3.3 > 4.9 m"), ("Ramp", "Celery stick, 10 m"),
      ("Shortcut", "Blue jello pad"), ("Reward", "Lunchbox 06 on the top lid")]),
    ("19_juice_spill", 15, "Fallen Juice Bottle", "A wall across the right side",
     "An orange-juice bottle lying on its side between the plaza and the soda six-pack, with its cap rolled away "
     "and juice pooling at the neck. The bottle is a long low wall to run around or hide behind, and the spill "
     "is slippery.",
     [("Bottle", "About 10 m long, on its side"), ("Hazard", "Juice spill: slippery"),
      ("Use", "Cover between the plaza and the soda pack"), ("Nearby", "Soda six-pack spawner")]),
    ("18_mushrooms", 16, "Mushroom Steps", "Hop from cap to cap",
     "Button mushrooms grow out of the frost between the jam jar and the door bin. Five of them rise in a curve, "
     "from 0.9 m to 3.3 m, so you can hop cap to cap up to a lookout over the snowbanks. A wave spawns just past "
     "the smallest ones.",
     [("Caps", "0.9, 1.5, 2.1, 2.7, 3.3 m"), ("Hops", "0.6 m rise each, easy jumps"),
      ("View", "Over the snowbanks and the plaza"), ("Spawn", "SPAWN_Mushrooms")]),
]

for img, n, title, sub, body, facts in ZONE_PAGES:
    new_page()
    image(img, 28, 28, 590, 484)
    badge(52, 486, n, r=15, size=15)
    x = 646
    c.setFont(BOLD, 9)
    c.setFillColor(BLUE)
    c.drawString(x, 486, f"ZONE {n}")
    heading(x, 456, title, 25)
    c.setFont(HEAD, 12)
    c.setFillColor(MUTED)
    c.drawString(x, 436, sub)
    y = text_block(x, 410, 285, body, 10.5, 15)
    y -= 4
    c.setStrokeColor(HexColor("#d3dbe4"))
    c.setLineWidth(1)
    c.line(x, y + 8, PW - 28, y + 8)
    y -= 10
    for k, v in facts:
        c.setFont(BOLD, 8.5)
        c.setFillColor(BLUE)
        c.drawString(x, y, k.upper())
        c.setFont(BODY, 10)
        c.setFillColor(INK)
        c.drawString(x, y - 13, v)
        y -= 32
    # small locator map
    lw = 150
    lh = lw * MAP_H / MAP_W
    lx, ly0 = PW - 28 - lw, 34
    c.saveState()
    p = c.beginPath()
    p.roundRect(lx, ly0, lw, lh, 6)
    c.clipPath(p, stroke=0, fill=0)
    c.drawImage(path, lx, ly0, lw, lh)
    c.restoreState()
    zx, zy = next(z[2] for z in ZONES if z[0] == n)
    px, py = map_xy(zx, zy, lx, ly0, lw)
    c.setStrokeColor(RED)
    c.setLineWidth(2)
    c.circle(px, py, 9, stroke=1, fill=0)
    footer()

# --------------------------------------------------------------------------- view from the top

new_page(INK)
c.drawImage(faded("14_carton_view", 0.3, 0.85), 0, 0, PW, PH)
heading(36, 54, "The view from the milk carton", 24, HexColor("#ffffff"))
c.setFont(BODY, 10.5)
c.setFillColor(HexColor("#dfe8f1"))
c.drawString(38, 32, "Club Sandwich standing on Lunchbox 02's platform, 4.2 m up, looking back across the plaza toward the door bin.")

# --------------------------------------------------------------------------- textures

new_page()
heading(40, 500, "Pixel textures", 24)
c.setFont(BODY, 10)
c.setFillColor(MUTED)
c.drawString(40, 482, f"{stats['textures']} tiny textures (16-128 px), painted by the build script and drawn with nearest filtering, the same way as the characters.")
pick = ["FridgeFloor", "Frost", "FridgeWall", "Glass", "CrisperPlastic", "Cheese", "Cheddar", "Cracker", "MilkLabel",
        "EggCarton", "Egg", "ButterWrap", "Jello", "JelloGreen", "Jam", "JamLabel", "Gingham", "PizzaTop", "Pepperoni",
        "Takeout", "Noodles", "Broccoli", "Lettuce", "Carrot", "Pickle", "Ice", "Ketchup", "Mustard", "SodaCan",
        "Wood", "Cardboard", "Awning", "DeliSign", "Lunchbox", "LunchboxLid", "Cookie",
        "FrostSlope", "IceSheet", "IceCliff", "Sponge", "Frosting", "Wafer", "MacaronPink", "Strawberry", "Candle",
        "LasagnaLayers", "Pasta", "Basil", "TupperPlastic", "LidBlue", "Rice", "Guac", "Celery", "Juice",
        "MushroomCap", "Olive", "JelloBlue", "JelloPurple"]
pick = [n for n in pick if os.path.exists(os.path.join(LEVEL, "textures", f"T_{n}.png"))]
cols, cell, gap = 12, 56, 18
x0, y0 = 40, 452
for i, name in enumerate(pick):
    src = os.path.join(LEVEL, "textures", f"T_{name}.png")
    if not os.path.exists(src):
        continue
    im = Image.open(src).convert("RGB")
    s = max(1, round(cell * 3 / max(im.size)))
    im = im.resize((im.width * s, im.height * s), Image.NEAREST)
    dst = os.path.join(TMP, f"tex_{name}.png")
    im.save(dst)
    cx, cy = x0 + (i % cols) * (cell + gap), y0 - (i // cols) * (cell + 20) - cell
    w = cell if im.width >= im.height else cell * im.width / im.height
    h = cell * im.height / im.width if im.width >= im.height else cell
    c.drawImage(dst, cx + (cell - w) / 2, cy + (cell - h) / 2, w, h)
    c.setStrokeColor(HexColor("#d3dbe4"))
    c.rect(cx, cy, cell, cell, stroke=1, fill=0)
    c.setFont(BODY, 7)
    c.setFillColor(INK)
    c.drawCentredString(cx + cell / 2, cy - 9, name)
footer()

# --------------------------------------------------------------------------- unreal

new_page()
heading(40, 492, "Getting it into Unreal Engine 5", 26)
steps = [
    ("1", "Import the whole level at once", "In the Content Browser make a folder (e.g. /Game/Levels/Fridge). Then File > Import Into Level and pick SM_FridgeLevel.fbx. Unreal creates one Static Mesh per prop and places them where they were in Blender."),
    ("2", "Keep the scale", "Leave Import Uniform Scale at 1.0. The FBX is already in centimeters, so the floor comes in at 12000 x 9200 uu."),
    ("3", "Turn on collision", "Select all the imported meshes, right-click > Asset Actions > Bulk Edit via Property Matrix, and set Collision Complexity to Use Complex Collision As Simple. The ramps, jar tunnel and frost drifts then collide exactly as they look."),
    ("4", "Keep the pixel look", "Select the imported textures and set Filter to Nearest (same as the characters)."),
    ("5", "Fix the see-through parts", "Glass, the crisper drawer, the door bin, ice, jello, brine and juice come in opaque. Set those materials' Blend Mode to Translucent (or Masked for a cheap dithered look)."),
    ("6", "Light it", "One cool Directional Light, a Sky Light, a Rect Light at SM_FridgeLamp and a little blue Exponential Height Fog. The emissive lamp and chest-glow materials already glow."),
    ("7", "Wire up gameplay", "The empties (PLAYER_START, SPAWN_*, LUNCHBOX_*, BOUNCE_*, ZONE_*) import as actors at the right spots. markers.json lists the same points in Unreal coordinates."),
]
y = 452
for n, t, d in steps:
    badge(52, y - 2, n, BLUE, r=10, size=10)
    c.setFont(BOLD, 11)
    c.setFillColor(INK)
    c.drawString(72, y - 6, t)
    y = text_block(72, y - 21, 440, d, 9.3, 12.5, color=MUTED) - 2
x = 560
c.setFont(BOLD, 9)
c.setFillColor(BLUE)
c.drawString(x, 452, "FILES IN assets/levels/fridge/")
files = [("SM_FridgeLevel.fbx", "Import this: every prop + markers, textures embedded"),
         ("Fridge.blend", "Blender source, opens looking into the fridge"),
         ("FridgeLevel.glb", "Same level for any glTF viewer"),
         ("textures/", f"The {stats['textures']} pixel textures"),
         ("markers.json", "Gameplay points, Blender + Unreal coords"),
         ("previews/", "Every render in this PDF")]
y = 432
for f, d in files:
    c.setFont("Courier-Bold", 9.5)
    c.setFillColor(INK)
    c.drawString(x, y, f)
    c.setFont(BODY, 9)
    c.setFillColor(MUTED)
    c.drawString(x + 120, y, d)
    y -= 17
y -= 12
c.setFont(BOLD, 9)
c.setFillColor(BLUE)
c.drawString(x, y, "KEY POINTS (UNREAL CM, Y FLIPPED FROM BLENDER)")
y -= 18
for name in ["PLAYER_START", "LUNCHBOX_01", "LUNCHBOX_02", "LUNCHBOX_03", "LUNCHBOX_04", "LUNCHBOX_05",
             "LUNCHBOX_06", "SPAWN_PickleJar", "SPAWN_SodaPack", "BOUNCE_Red", "BOUNCE_Green", "BOUNCE_Orange",
             "BOUNCE_Blue", "BOUNCE_Purple", "NPC_DeliRat"]:
    m = markers[name]
    ux, uy, uz = m["unreal_cm"]
    c.setFont("Courier", 8.6)
    c.setFillColor(INK)
    c.drawString(x, y, f"{name:<17}")
    c.drawRightString(x + 230, y, f"{ux:>8.0f}")
    c.drawRightString(x + 290, y, f"{uy:>8.0f}")
    c.drawRightString(x + 340, y, f"{uz:>6.0f}")
    y -= 12
c.setFont(BODY, 8)
c.setFillColor(MUTED)
c.drawString(x, y - 6, "Columns: X, Y, Z. Check one against the imported empty; flip the Y sign if your import differs.")
footer()

c.save()
print("WROTE", OUT, os.path.getsize(OUT) // 1024, "KB,", page_no[0], "pages")
