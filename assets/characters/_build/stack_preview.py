"""Assembles Toast + fillings exactly the way the game will, to check they fit and follow the animations.

Game logic being imitated (see README "Building the sandwich in Unreal"):
  filling #1 snaps to Toast's `stack_base` bone, filling #n snaps to filling #n-1's "Top" socket,
  `lid_lift` goes up by the stack height, `face_lift` by half of it.

Writes:
  fillings/stack_progression.png  - empty Toast, then one more filling per step
  fillings/loaded_animations.mp4  - fully loaded sandwich playing every clip
"""
import sys, os, json
sys.path.insert(0, os.path.dirname(__file__))
from common import *
from mathutils import Vector

CHARS = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
FILL = os.path.join(CHARS, "fillings")
ORDER = ["Lettuce", "Tomato", "Cheese", "Pickle", "Ham", "Butter"]


def load_toast():
    with bpy.data.libraries.load(os.path.join(CHARS, "toast", "Toast.blend"), link=False) as (src, dst):
        dst.objects = ["Armature", "SK_Toast"]
    for o in dst.objects:
        bpy.context.scene.collection.objects.link(o)
    return dst.objects[0] if dst.objects[0].type == 'ARMATURE' else dst.objects[1]


def load_filling(name):
    p = os.path.join(FILL, name.lower(), f"SM_Filling_{name}.blend")
    with bpy.data.libraries.load(p, link=False) as (src, dst):
        dst.objects = [f"SM_Filling_{name}", "SOCKET_Top"]
    for o in dst.objects:
        bpy.context.scene.collection.objects.link(o)
    ob = [o for o in dst.objects if o.type == 'MESH'][0]
    sock = [o for o in dst.objects if o.type == 'EMPTY'][0]
    return ob, sock


def copy_toast(arm):
    a = arm.copy()
    bpy.context.scene.collection.objects.link(a)
    for ch in arm.children:
        m = ch.copy()
        bpy.context.scene.collection.objects.link(m)
        m.parent = a
        m.modifiers["Armature"].object = a
    return a


def copy_filling(ob, sock):
    o = ob.copy()
    s = sock.copy()
    bpy.context.scene.collection.objects.link(o)
    bpy.context.scene.collection.objects.link(s)
    s.parent = o
    o.hide_render = o.hide_viewport = False
    return o, s


def snap(child, target, bone=None):
    """Like Unreal's AttachToComponent(..., SnapToTarget): child sits exactly on the target's frame."""
    child.location = (0, 0, 0)
    child.rotation_euler = (0, 0, 0)
    c = child.constraints.new('CHILD_OF')
    c.target = target
    if bone:
        c.subtarget = bone
    c.inverse_matrix = Matrix.Identity(4)


def assemble(arm, names, protos):
    """Stack `names` on this Toast. Returns total stack height and the objects created."""
    prev_sock, height, made = None, 0.0, []
    for n in names:
        ob, sock = copy_filling(*protos[n])
        made += [ob, sock]
        if prev_sock is None:
            snap(ob, arm, "stack_base")
        else:
            snap(ob, prev_sock)
        prev_sock = sock
        height += sock.location.z
    arm.pose.bones["lid_lift"].location = (0, 0, height)        # bone-local Z = up for these bones
    arm.pose.bones["face_lift"].location = (0, 0, height * 0.5)
    return height, made


reset_scene()
toast = load_toast()
protos = {n: load_filling(n) for n in ORDER}
for ob, sock in protos.values():          # prototypes stay hidden
    ob.hide_render = ob.hide_viewport = True

# ---- progression: 0..6 fillings
extras = setup_render((1120, 340))
rigs = []
for i in range(len(ORDER) + 1):
    a = toast if i == 0 else copy_toast(toast)
    a.location.x = (i - len(ORDER) / 2) * 1.4
    h, made = assemble(a, ORDER[:i], protos)
    rigs.append((a, h, made))
bpy.context.scene.frame_set(1)
add_camera((0, 0, 0.5), 15.5, 1.6, fov=38, yaw=0)
render_still(os.path.join(FILL, "stack_progression.png"), 2)
heights = {ORDER[i - 1] if i else "(empty)": round(h * 100, 1) for i, (a, h, _) in enumerate(rigs)}

# ---- loaded sandwich playing every clip
loaded = rigs[-1][0]
for a, h, made in rigs[:-1]:
    for o in made + list(a.children) + [a]:
        bpy.data.objects.remove(o, do_unlink=True)
loaded.location.x = 0
sc = bpy.context.scene
sc.timeline_markers.clear()
end = 1
for t in loaded.animation_data.nla_tracks:
    for s in t.strips:
        sc.timeline_markers.new(s.name, frame=int(s.frame_start))
        end = max(end, int(s.frame_end))
sc.frame_start, sc.frame_end = 1, end
bpy.data.objects.remove(bpy.data.objects["_Cam"], do_unlink=True)
add_camera((0, 0, 0.6), 4.2, 1.2, fov=30, yaw=-22)
render_video(os.path.join(FILL, "loaded_animations.mp4"))
print("STACK_HEIGHTS_CM", json.dumps(heights))
