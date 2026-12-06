"""Dump every character's and filling's materials (texture, roughness, metal, emission) to JSON
so the Unreal prototype can rebuild them as pixel-filtered material instances.

Run:  blender -b <file.blend> --python assets/characters/_build/unreal_manifest.py -- <out.json>
"""
import bpy, json, os, sys
out = sys.argv[sys.argv.index("--") + 1]
data = json.load(open(out)) if os.path.exists(out) else {}
key = os.path.splitext(os.path.basename(bpy.data.filepath))[0]
mats = {}
for o in bpy.data.objects:
    if o.type != 'MESH':
        continue
    for s in o.material_slots:
        m = s.material
        if not m or m.name in mats:
            continue
        info = {"texture": None, "rough": 0.8, "metal": 0.0, "emit": 0.0, "alpha": 1.0}
        for n in m.node_tree.nodes:
            if n.type == 'TEX_IMAGE' and n.image:
                info["texture"] = os.path.relpath(bpy.path.abspath(n.image.filepath), os.path.dirname(out))
            if n.type == 'BSDF_PRINCIPLED':
                info["rough"] = round(n.inputs["Roughness"].default_value, 3)
                info["metal"] = round(n.inputs["Metallic"].default_value, 3)
                info["emit"] = round(n.inputs["Emission Strength"].default_value, 3)
                info["alpha"] = round(n.inputs["Alpha"].default_value, 3)
        mats[m.name] = info
data[key] = {"file": os.path.relpath(bpy.data.filepath, os.path.dirname(out)), "materials": mats,
             "meshes": [o.name for o in bpy.data.objects if o.type == 'MESH']}
json.dump(data, open(out, "w"), indent=1)
print("MANIFEST", key, list(mats))
