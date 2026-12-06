"""Export the fridge level for the Unreal prototype.

Run:  blender -b assets/levels/fridge/Fridge.blend --python assets/levels/_build/export_unreal.py -- <out_dir>

Writes into <out_dir>:
  meshes/<Object>.fbx   one FBX per prop, world transform baked into the vertices, so every
                        prop is placed at the Unreal origin with no rotation math to get wrong
  meshes/SM_Lunchbox_Body.fbx, SM_Lunchbox_Lid.fbx, SM_Lunchbox_Glow.fbx
                        the lunchbox split into parts at its own origin; the lid pivots on its hinge
  level_manifest.json   props, their material slots, materials (texture + roughness/metal/alpha/emission)
                        and the gameplay markers in Unreal centimetres
"""
import bpy
import bmesh
import json
import os
import sys
from mathutils import Matrix, Vector

argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OUT = os.path.abspath(argv[0] if argv else "unreal_export")
MESH_DIR = os.path.join(OUT, "meshes")
os.makedirs(MESH_DIR, exist_ok=True)

BLEND_DIR = os.path.dirname(bpy.data.filepath)

# props the sandwich can walk through (flat decals) or that are pure decoration far away
NO_COLLISION = {"SM_Fridge_Vent", "SM_TempDial", "SM_UpperShelf_Groceries", "SM_FridgeLamp"}
LUNCHBOX_PREFIX = "SM_Lunchbox_"


def export_fbx(path, objs):
    bpy.ops.object.select_all(action='DESELECT')
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.export_scene.fbx(
        filepath=path, use_selection=True, object_types={'MESH'},
        apply_scale_options='FBX_SCALE_UNITS', mesh_smooth_type='FACE',
        use_mesh_modifiers=True, path_mode='STRIP', embed_textures=False, bake_anim=False)


def baked_copy(ob, name, matrix=None):
    """A single-user copy of ob with modifiers applied and `matrix` (default: world) baked in."""
    dg = bpy.context.evaluated_depsgraph_get()
    me = bpy.data.meshes.new_from_object(ob.evaluated_get(dg), preserve_all_data_layers=True, depsgraph=dg)
    me.transform(matrix if matrix is not None else ob.matrix_world)
    if (matrix if matrix is not None else ob.matrix_world).determinant() < 0:
        me.flip_normals()
    me.name = name
    cp = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(cp)
    return cp


def mat_info(m):
    info = {"texture": None, "rough": 0.8, "metal": 0.0, "alpha": 1.0, "emit": 0.0}
    if m and m.use_nodes:
        for n in m.node_tree.nodes:
            if n.type == 'TEX_IMAGE' and n.image:
                info["texture"] = os.path.basename(bpy.path.abspath(n.image.filepath))
            if n.type == 'BSDF_PRINCIPLED':
                info["rough"] = round(n.inputs["Roughness"].default_value, 3)
                info["metal"] = round(n.inputs["Metallic"].default_value, 3)
                info["alpha"] = round(n.inputs["Alpha"].default_value, 3)
                info["emit"] = round(n.inputs["Emission Strength"].default_value, 3)
    return info


manifest = {"props": [], "materials": {}, "markers": [], "lunchbox": {}}
used_mats = set()

for ob in list(bpy.data.objects):
    if ob.type != 'MESH' or ob.name.startswith(LUNCHBOX_PREFIX):
        continue
    cp = baked_copy(ob, ob.name)
    slots = [s.material.name if s.material else None for s in ob.material_slots]
    used_mats.update(s for s in slots if s)
    path = os.path.join(MESH_DIR, ob.name + ".fbx")
    export_fbx(path, [cp])
    manifest["props"].append({
        "name": ob.name, "fbx": os.path.relpath(path, OUT), "materials": slots,
        "collection": ob.users_collection[0].name if ob.users_collection else "",
        "collision": ob.name not in NO_COLLISION,
        "hidden": ob.hide_render,
    })
    bpy.data.objects.remove(cp)

# ---- the lunchbox, split into body / lid / glow at its own origin
src = bpy.data.objects["SM_Lunchbox_01"]
HINGE = Vector((0.0, 0.55, 0.78))       # back edge of the lid (front faces -Y, the latches are at y=-0.56)
groups = {"Body": {"M_Lunchbox", "M_Gold"}, "Lid": {"M_LunchboxLid", "M_Handle"}, "Glow": {"M_ChestGlow"}}
for part, keep in groups.items():
    offset = Matrix.Translation(-HINGE) if part == "Lid" else Matrix.Identity(4)
    cp = baked_copy(src, f"SM_Lunchbox_{part}", offset)
    bm = bmesh.new()
    bm.from_mesh(cp.data)
    mats = [m.name if m else "" for m in cp.data.materials]
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if mats[f.material_index] not in keep], context='FACES')
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context='VERTS')
    bm.to_mesh(cp.data)
    bm.free()
    # drop the unused material slots so Unreal only sees this part's materials
    for i in reversed(range(len(cp.data.materials))):
        if cp.data.materials[i] is None or cp.data.materials[i].name not in keep:
            cp.data.materials.pop(index=i)
    used_mats.update(keep)
    path = os.path.join(MESH_DIR, f"SM_Lunchbox_{part}.fbx")
    export_fbx(path, [cp])
    manifest["lunchbox"][part] = {"fbx": os.path.relpath(path, OUT), "materials": [m.name for m in cp.data.materials]}
manifest["lunchbox"]["hinge_cm"] = [HINGE.x * 100, -HINGE.y * 100, HINGE.z * 100]

for name in sorted(used_mats):
    manifest["materials"][name] = mat_info(bpy.data.materials.get(name))

# ---- gameplay markers (same conversion as markers.json: Y flipped, metres -> cm)
for ob in bpy.data.objects:
    if ob.type == 'EMPTY':
        t = ob.matrix_world.translation
        manifest["markers"].append({
            "name": ob.name, "cm": [round(t.x * 100, 1), round(-t.y * 100, 1), round(t.z * 100, 1)],
            "yaw_ue": round(-ob.matrix_world.to_euler().z * 57.29578, 2),
            "radius_cm": round(ob.empty_display_size * max(ob.scale) * 100, 1),
            "shape": ob.empty_display_type,
        })

with open(os.path.join(OUT, "level_manifest.json"), "w") as f:
    json.dump(manifest, f, indent=1)
print(f"EXPORTED {len(manifest['props'])} props, {len(manifest['materials'])} materials, "
      f"{len(manifest['markers'])} markers -> {OUT}")
