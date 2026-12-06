"""Renders the preview shots of THE FRIDGE (assets/levels/fridge/previews/), with the
characters dropped in for scale. Run after fridge_level.py.  Optional: -- shotname shotname ...
"""
import sys, os, json, math
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.abspath(os.path.join(HERE, "..", "..", "characters", "_build")))
import bpy
from mathutils import Vector
from common import srgb_to_lin, pixelate

LEVEL = os.path.abspath(os.path.join(HERE, "..", "fridge"))
CHARS = os.path.abspath(os.path.join(HERE, "..", "..", "characters"))
OUT = os.path.join(LEVEL, "previews")
os.makedirs(OUT, exist_ok=True)
rad = math.radians

bpy.ops.wm.open_mainfile(filepath=os.path.join(LEVEL, "Fridge.blend"))
sc = bpy.context.scene
vl = bpy.context.view_layer
for lc in vl.layer_collection.children:
    lc.hide_viewport = False
    lc.exclude = False
vl.layer_collection.children["Gameplay_Markers"].exclude = True


# --------------------------------------------------------------------------- characters for scale

def load_char(folder, name):
    path = os.path.join(CHARS, folder, f"{name}.blend")
    with bpy.data.libraries.load(path, link=False) as (src, dst):
        dst.objects = [n for n in src.objects if n == "Armature" or n == f"SK_{name}"]
    arm = next(o for o in dst.objects if o.type == 'ARMATURE')
    return arm, [o for o in dst.objects]


cast = bpy.data.collections.new("Cast")
sc.collection.children.link(cast)


def pose(arm, clip, frame):
    """Hold one frame of a clip: a single NLA strip shifted so scene frame 1 shows `frame`."""
    ad = arm.animation_data
    if not ad:
        return
    act = next((st.action for tr in ad.nla_tracks for st in tr.strips if st.name == clip), None)
    for tr in list(ad.nla_tracks):
        ad.nla_tracks.remove(tr)
    ad.action = None
    if act:
        st = ad.nla_tracks.new().strips.new(clip, 1 - frame, act)
        st.extrapolation = 'HOLD'


def spawn(folder, name, loc, face, clip="Idle", frame=1, scale=1.0):
    """face: world point the character should look at (characters face -Y at rest)."""
    arm, obs = load_char(folder, name)
    for o in obs:
        cast.objects.link(o)
    d = Vector(face).to_2d() - Vector(loc).to_2d()
    arm.location = loc
    arm.rotation_euler = (0, 0, math.atan2(d.x, -d.y))
    arm.scale = (scale,) * 3
    pose(arm, clip, frame)
    return arm


CAST = [
    ("toast", "Toast", (-2.0, -9.0, 0.0), (-6, 4), "Run", 3),
    ("pickle", "Pickle", (-25.5, -2.5, 0.0), (-2, -9), "Run", 2),
    ("pickle", "Pickle", (-24.0, -5.0, 0.0), (-2, -9), "Run", 6),
    ("pickle", "Pickle", (-23.0, -0.5, 0.0), (-2, -9), "Run", 9),
    ("pickle", "Pickle", (-5.5, -5.5, 0.0), (-2, -9), "Attack", 6),
    ("pickle", "Pickle", (1.5, -6.0, 0.0), (-2, -9), "Run", 4),
    ("soda_can", "SodaCan", (26.5, 2.5, 0.0), (-2, -9), "Run", 5),
    ("club_sandwich", "ClubSandwich", (18.2, 20.9, 4.2), (10, 0), "Idle", 1),
]
arms = [spawn(*c) for c in CAST]
sc.frame_set(1)

# --------------------------------------------------------------------------- look

sc.render.engine = 'BLENDER_EEVEE'
sc.view_settings.view_transform = 'Standard'
sc.view_settings.exposure = 0.05
ee = sc.eevee
for attr, val in (("taa_render_samples", 64), ("use_shadows", True), ("use_gtao", True),
                  ("use_raytracing", True), ("shadow_resolution_scale", 1.0)):
    try:
        setattr(ee, attr, val)
    except Exception:
        pass
w = bpy.data.worlds.new("FridgeAir")
sc.world = w
w.use_nodes = True
bg = w.node_tree.nodes["Background"]
bg.inputs[0].default_value = (*[srgb_to_lin(c) for c in (0.70, 0.80, 0.88)], 1)
bg.inputs[1].default_value = 0.62

lights = bpy.data.collections.new("Preview_Lights")
sc.collection.children.link(lights)


def light(name, kind, energy, rot=(0, 0, 0), loc=(0, 0, 0), color=(1, 1, 1), shadow=True, **kw):
    ld = bpy.data.lights.new(name, kind)
    ld.energy = energy
    ld.color = color
    ld.use_shadow = shadow
    for k, v in kw.items():
        setattr(ld, k, v)
    ob = bpy.data.objects.new(name, ld)
    lights.objects.link(ob)
    ob.location, ob.rotation_euler = loc, tuple(rad(r) for r in rot)
    return ob


light("Key", 'SUN', 2.9, (38, 0, -28), color=(0.97, 0.99, 1.0), angle=rad(2.5))
light("Fill", 'SUN', 0.7, (60, 0, 150), color=(1.0, 0.93, 0.86), shadow=False)
light("FridgeLamp", 'AREA', 9000, (90, 0, 0), (-14, 25.6, 19.4), color=(0.88, 0.95, 1.0), shape='RECTANGLE', size=6, size_y=1.4)
light("ChestGlow_01", 'POINT', 250, loc=(-21.0, 19.0, 7.3), color=(1.0, 0.8, 0.35), shadow=False)

# the shell and ceiling don't block the sun in previews (in Unreal the team lights it themselves)
for name in ("SM_Fridge_Walls", "SM_Fridge_Door", "SM_GlassShelf", "SM_UpperShelf_Groceries",
             "SM_Fridge_ShelfRails", "SM_Fridge_Vent", "SM_FridgeLamp", "SM_TempDial", "SM_DoorBin_High"):
    bpy.data.objects[name].visible_shadow = False

cam_data = bpy.data.cameras.new("PreviewCam")
cam = bpy.data.objects.new("PreviewCam", cam_data)
sc.collection.objects.link(cam)
sc.camera = cam
cam_data.clip_end = 500


def show(names, on):
    for n in names:
        lc = vl.layer_collection.children.get(n)
        if lc:
            lc.hide_viewport = not on
        for o in bpy.data.collections[n].objects:
            o.hide_render = not on


def frame(loc, target, lens=28, ortho=None):
    cam.location = loc
    cam.rotation_euler = (Vector(target) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()
    if ortho:
        cam_data.type, cam_data.ortho_scale = 'ORTHO', ortho
    else:
        cam_data.type, cam_data.lens = 'PERSP', lens


# name, title, cam, target, lens, hidden collections, (w, h), pixel factor
CUT = ["Ceiling", "Fridge_Door"]
SHOTS = [
    ("00_hero", (19, -47, 31), (-1, 2, 0), 26, CUT + ["Door_Bins"], (1280, 720), 2),
    ("01_map_topdown", (0, 0, 80), (0, 0, 0), None, CUT + ["Cast"], (1560, 1200), 1),
    ("02_overview_back", (31, -23, 15), (-14, 12, 1), 20, ["Cast"], (1280, 720), 2),
    ("03_crisper", (-3, -5, 9.5), (-20, 13, 3), 24, [], (1280, 720), 2),
    ("04_milk_climb", (1.5, -1.5, 7), (17, 15, 2.5), 26, [], (1280, 720), 2),
    ("05_jam_tunnel", (-11.5, -9.5, 3.6), (-24.5, -12.8, 1.6), 30, [], (1280, 720), 2),
    ("06_leftovers", (11, -5, 7.5), (23, -15.5, 2.0), 28, [], (1280, 720), 2),
    ("07_door_bin", (15, -14, 11), (2, -26, 5.0), 22, ["Ceiling"], (1280, 720), 2),
    ("08_deli", (7.5, 12.5, 4.5), (1, 23, 2.8), 30, [], (1280, 720), 2),
    ("09_pickle_jar", (-19.5, -6.5, 5), (-30, -1.5, 2.4), 30, [], (1280, 720), 2),
    ("10_soda_pack", (20.5, -2, 5), (31, 4.5, 2.0), 30, [], (1280, 720), 2),
    ("11_grove", (-7, -12, 5.5), (-25, -22.5, 2), 26, [], (1280, 720), 2),
    ("12_ice_field", (34, -14, 6), (22, -25, 0.3), 28, [], (1280, 720), 2),
    ("13_player_eye", (-1.0, -12.4, 2.0), (-4.3, -1.3, 0.9), 30, [], (1280, 720), 2),
    ("14_carton_view", (23.5, 22.5, 7.6), (-2, -6, 0.5), 30, [], (1280, 720), 2),
]

want = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
meta = {}
for name, cam_loc, tgt, lens, hidden, res, px in SHOTS:
    if want and name not in want:
        continue
    show([c.name for c in bpy.data.collections if c.name in vl.layer_collection.children], True)
    show(hidden, False)
    frame(cam_loc, tgt, lens or 28, 80 if lens is None else None)
    sc.render.resolution_x, sc.render.resolution_y = res
    sc.render.resolution_percentage = 100
    path = os.path.join(OUT, name + ".png")
    sc.render.filepath = path
    sc.render.image_settings.file_format = 'PNG'
    bpy.ops.render.render(write_still=True)
    if px > 1:
        pixelate(path, px)
    meta[name] = {"res": res, "px": px}
    print("RENDERED", name)

if not want or "01_map_topdown" in want:
    meta["map_projection"] = {"ortho_scale_m": 80, "center": [0, 0], "res": [1560, 1200],
                              "note": "px = (x/80 + 0.5) * 1560 ; py_from_top = (0.5 - y/(80*1200/1560)) * 1200"}
    with open(os.path.join(OUT, "shots.json"), "w") as f:
        json.dump(meta, f, indent=2)
