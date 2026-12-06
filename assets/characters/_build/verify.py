"""Re-imports every exported FBX/GLB into an empty scene and reports what came through."""
import bpy, os, json

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
report = {}
for folder, name in [("toast", "Toast"), ("club_sandwich", "ClubSandwich"), ("pickle", "Pickle"), ("soda_can", "SodaCan")]:
    for ext in ("fbx", "glb"):
        bpy.ops.wm.read_factory_settings(use_empty=True)
        fp = os.path.join(ROOT, folder, f"SK_{name}.{ext}")
        if ext == "fbx":
            bpy.ops.import_scene.fbx(filepath=fp)
        else:
            bpy.ops.import_scene.gltf(filepath=fp)
        arms = [o for o in bpy.data.objects if o.type == 'ARMATURE']
        meshes = sorted([o for o in bpy.data.objects if o.type == 'MESH' and o.parent], key=lambda o: -len(o.data.polygons))
        me = meshes[0].data
        dims = meshes[0].dimensions
        report[f"{name}.{ext}"] = dict(
            size_kb=os.path.getsize(fp) // 1024,
            armatures=len(arms), bones=len(arms[0].data.bones) if arms else 0,
            meshes=len(meshes), tris=sum(len(p.vertices) - 2 for p in me.polygons),
            materials=len(me.materials), images=len([i for i in bpy.data.images if i.size[0] > 0]),
            height_m=round(meshes[0].dimensions.z * meshes[0].matrix_world.to_scale().z, 2),
            actions=sorted(a.name.split("|")[-1] for a in bpy.data.actions),
        )
print("VERIFY " + json.dumps(report, indent=1))
