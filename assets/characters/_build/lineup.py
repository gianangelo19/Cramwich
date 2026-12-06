"""Renders all characters side by side (like the concept sheet) to assets/characters/lineup.png."""
import sys, os
sys.path.insert(0, os.path.dirname(__file__))
from common import *

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
CHARS = [("toast", "Toast", -2.95), ("club_sandwich", "ClubSandwich", -1.15), ("pickle", "Pickle", 0.25), ("soda_can", "SodaCan", 1.75)]

reset_scene()
for folder, name, x in CHARS:
    path = os.path.join(ROOT, folder, f"{name}.blend")
    with bpy.data.libraries.load(path, link=False) as (src, dst):
        dst.objects = [n for n in src.objects if n == "Armature" or n == f"SK_{name}"]
    for ob in dst.objects:
        bpy.context.scene.collection.objects.link(ob)
        if ob.type == 'ARMATURE':
            ob.location.x = x

setup_render((960, 480))
add_camera((-0.3, 0, 0.85), 13.5, 1.6, fov=30, yaw=-6)
render_still(os.path.join(ROOT, "lineup.png"), 2)
