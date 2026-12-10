"""Cramwich asset pipeline: Blender exports -> Unreal assets and the Fridge map.

Run headless from the project folder (see Tools/build_content.sh):

    UnrealEditor-Cmd CramwichGame.uproject -run=pythonscript -script=Tools/ue_import.py

Stages run in order and can be picked with CRAMWICH_STAGES=textures,materials,props,level_meshes,characters,ui,audio,level
(default: all). Every stage replaces what it made last time, so the script is safe to re-run.

Everything lands under /Game/Cramwich:
  Materials/   M_Pixel (lit, nearest-filtered pixel textures, ISM tint), M_PixelGlass, M_FXAdd, M_Overlay, M_PP_Retro
  Level/       fridge props (one mesh per prop, already in place) + their textures and material instances
  Props/       pickups, projectiles and effect meshes
  Characters/  Toast, Pickle, SodaCan, ClubSandwich (skeletal mesh + 5 clips each) and the 6 fillings
  UI/          icons, logo, minimap, Crumb Pixel font
  Audio/       generated chiptune SFX and music
  Maps/Fridge  the playable level
"""
import json
import os

import unreal

PROJECT = os.path.abspath(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
REPO = os.path.abspath(os.path.join(PROJECT, ".."))
SRC = os.path.join(PROJECT, "SourceArt")
ASSETS = os.path.join(REPO, "assets")
ROOT = "/Game/Cramwich"

STAGES = [s.strip() for s in os.environ.get(
    "CRAMWICH_STAGES", "textures,materials,props,level_meshes,characters,ui,audio,level").split(",") if s.strip()]

tools = unreal.AssetToolsHelpers.get_asset_tools()
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary

# use the classic FBX importer: its options (no materials, named animation clips) are predictable headless
# Interchange handles FBX (the classic importer opens a Slate log window and crashes headless)


def log(*a):
    unreal.log("[cramwich] " + " ".join(str(x) for x in a))


def load_json(path):
    with open(path) as f:
        return json.load(f)


def ensure_dir(path):
    if not eal.does_directory_exist(path):
        eal.make_directory(path)


def import_files(pairs, options=None):
    """pairs: [(file, dest_dir, dest_name)] -> imported asset paths."""
    tasks = []
    for fn, dest, name in pairs:
        ensure_dir(dest)
        t = unreal.AssetImportTask()
        t.set_editor_property("filename", fn)
        t.set_editor_property("destination_path", dest)
        if name:
            t.set_editor_property("destination_name", name)
        t.set_editor_property("automated", True)
        t.set_editor_property("replace_existing", True)
        t.set_editor_property("save", False)
        if options is not None:
            t.set_editor_property("options", options)
        tasks.append(t)
    tools.import_asset_tasks(tasks)
    out = []
    for t in tasks:
        paths = list(t.get_editor_property("imported_object_paths") or [])
        if not paths:
            log("IMPORT FAILED", t.get_editor_property("filename"))
        out.append(paths)
    return out


# ------------------------------------------------------------------ textures

def import_texture(fn, dest, ui=False):
    name = os.path.splitext(os.path.basename(fn))[0]
    import_files([(fn, dest, name)])
    tex = unreal.load_asset(f"{dest}/{name}")
    if tex is None:
        log("missing texture", fn)
        return None
    tex.set_editor_property("filter", unreal.TextureFilter.TF_NEAREST)
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    if ui:
        tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
        tex.set_editor_property("never_stream", True)
    eal.save_loaded_asset(tex)
    return tex


def texture_dirs():
    """(source folder, destination) pairs for every world texture."""
    pairs = [(os.path.join(ASSETS, "levels", "fridge", "textures"), f"{ROOT}/Level/Textures"),
             (os.path.join(ASSETS, "props", "pickups", "textures"), f"{ROOT}/Props/Textures")]
    for ch, folder in (("Toast", "toast"), ("Pickle", "pickle"), ("SodaCan", "soda_can"),
                       ("ClubSandwich", "club_sandwich")):
        pairs.append((os.path.join(ASSETS, "characters", folder, "textures"), f"{ROOT}/Characters/{ch}/Textures"))
    for f in ("lettuce", "tomato", "cheese", "pickle", "ham", "butter"):
        pairs.append((os.path.join(ASSETS, "characters", "fillings", f, "textures"), f"{ROOT}/Fillings/Textures"))
    return pairs


def stage_textures():
    n = 0
    for src, dest in texture_dirs():
        for fn in sorted(os.listdir(src)):
            if fn.lower().endswith(".png"):
                import_texture(os.path.join(src, fn), dest)
                n += 1
    log("textures", n)


# ------------------------------------------------------------------ materials

def new_asset(name, path, cls, factory):
    full = f"{path}/{name}"
    if eal.does_asset_exist(full):
        eal.delete_asset(full)
    ensure_dir(path)
    return tools.create_asset(name, path, cls, factory)


def expr(m, cls, x, y, **props):
    e = mel.create_material_expression(m, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def scalar(m, name, value, x, y):
    return expr(m, unreal.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=value)


def vector(m, name, value, x, y):
    return expr(m, unreal.MaterialExpressionVectorParameter, x, y, parameter_name=name,
                default_value=unreal.LinearColor(*value))


def mul(m, a, b, x, y, a_out="", b_out=""):
    e = expr(m, unreal.MaterialExpressionMultiply, x, y)
    mel.connect_material_expressions(a, a_out, e, "A")
    mel.connect_material_expressions(b, b_out, e, "B")
    return e


def instance_rgb(m, x, y, first=0):
    """PerInstanceCustomData[first..first+2] as a float3 (defaults to white when not instanced)."""
    comps = [expr(m, unreal.MaterialExpressionPerInstanceCustomData, x, y + i * 80, data_index=first + i,
                  const_default_value=1.0) for i in range(3)]
    rg = expr(m, unreal.MaterialExpressionAppendVector, x + 220, y)
    mel.connect_material_expressions(comps[0], "", rg, "A")
    mel.connect_material_expressions(comps[1], "", rg, "B")
    rgb = expr(m, unreal.MaterialExpressionAppendVector, x + 400, y + 40)
    mel.connect_material_expressions(rg, "", rgb, "A")
    mel.connect_material_expressions(comps[2], "", rgb, "B")
    return rgb


def build_pixel_material(name, translucent=False):
    m = new_asset(name, f"{ROOT}/Materials", unreal.Material, unreal.MaterialFactoryNew())
    white = unreal.load_asset("/Engine/EngineResources/WhiteSquareTexture")
    tex = expr(m, unreal.MaterialExpressionTextureSampleParameter2D, -1100, -200, parameter_name="Tex", texture=white)
    tint = vector(m, "Tint", (1, 1, 1, 1), -1100, 100)
    inst = instance_rgb(m, -1300, 300)
    c1 = mul(m, tex, tint, -700, -100, "RGB", "")
    col = mul(m, c1, inst, -500, -50)
    mel.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(scalar(m, "Roughness", 0.8, -500, 150), "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(scalar(m, "Metallic", 0.0, -500, 250), "", unreal.MaterialProperty.MP_METALLIC)
    emis = mul(m, col, scalar(m, "Emissive", 0.0, -700, 400), -300, 350)
    mel.connect_material_property(emis, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    m.set_editor_property("used_with_skeletal_mesh", True)
    m.set_editor_property("used_with_instanced_static_meshes", True)
    if translucent:
        m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
        m.set_editor_property("translucency_lighting_mode",
                              unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
        m.set_editor_property("two_sided", True)
        op = scalar(m, "Opacity", 0.4, -500, 500)
        mel.connect_material_property(op, "", unreal.MaterialProperty.MP_OPACITY)
    mel.recompile_material(m)
    eal.save_loaded_asset(m)
    return m


def build_fx_add():
    """Unlit additive glow for rings, sparks and beacons. ISM custom data: RGB tint, [3] brightness."""
    m = new_asset("M_FXAdd", f"{ROOT}/Materials", unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    m.set_editor_property("used_with_instanced_static_meshes", True)
    m.set_editor_property("two_sided", True)
    col = vector(m, "Color", (1, 0.8, 0.3, 1), -900, -100)
    inten = scalar(m, "Intensity", 3.0, -900, 100)
    inst = instance_rgb(m, -1300, 250)
    alpha = expr(m, unreal.MaterialExpressionPerInstanceCustomData, -900, 500, data_index=3, const_default_value=1.0)
    a = mul(m, col, inten, -600, 0, "RGB", "")
    b = mul(m, a, inst, -400, 100)
    c = mul(m, b, alpha, -200, 200)
    mel.connect_material_property(c, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(m)
    eal.save_loaded_asset(m)


def build_overlay():
    """Hit flash and elite rim light, used as the mesh components' overlay material."""
    m = new_asset("M_Overlay", f"{ROOT}/Materials", unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("used_with_skeletal_mesh", True)
    m.set_editor_property("used_with_instanced_static_meshes", True)
    flash = scalar(m, "Flash", 0.0, -900, -200)
    flash_col = vector(m, "FlashColor", (1, 1, 1, 1), -900, -100)
    rim = scalar(m, "Rim", 0.0, -900, 150)
    rim_col = vector(m, "RimColor", (1, 0.2, 0.1, 1), -900, 250)
    fres = expr(m, unreal.MaterialExpressionFresnel, -900, 450, exponent=2.2)
    rim_amt = mul(m, rim, fres, -650, 300)
    e1 = mul(m, flash_col, flash, -650, -150, "RGB", "")
    e2 = mul(m, rim_col, rim_amt, -450, 250, "RGB", "")
    add = expr(m, unreal.MaterialExpressionAdd, -250, 0)
    mel.connect_material_expressions(e1, "", add, "A")
    mel.connect_material_expressions(e2, "", add, "B")
    mel.connect_material_property(mul(m, add, scalar(m, "Boost", 2.0, -450, 0), -100, 0), "",
                                  unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    op_add = expr(m, unreal.MaterialExpressionAdd, -250, 400)
    mel.connect_material_expressions(flash, "", op_add, "A")
    mel.connect_material_expressions(rim_amt, "", op_add, "B")
    sat = expr(m, unreal.MaterialExpressionSaturate, -100, 400)
    mel.connect_material_expressions(op_add, "", sat, "")
    mel.connect_material_property(sat, "", unreal.MaterialProperty.MP_OPACITY)
    mel.recompile_material(m)
    eal.save_loaded_asset(m)


RETRO_HLSL = r"""
// Cramwich retro filter: chunky pixels, outlines, posterised colour with ordered dither, scanlines, vignette.
// the view's size: only its shape matters below. PostProcessOutput_ViewportSize exists only in the post-process
// pass, and the cook also compiles a variant without it, which fails the whole material in a packaged game.
float2 res = View.ViewSizeAndInvSize.xy;
float2 vp = GetViewportUV(Parameters);
float lines = max(PixelLines, 60.0);
float px = PixelLines < 1.0 ? 1.0 : max(res.y / lines, 1.0);   // 0 = no pixelation (lite mode)
float2 cell = floor(vp * res / px);
float2 cuv = (cell + 0.5) * px / res;
float2 o = px / res;

// subtle chromatic split toward the screen edges
float2 fromC = cuv - 0.5;
float2 ca = fromC * dot(fromC, fromC) * Aberration * 0.02;
float3 c;
c.r = SceneTextureLookup(ViewportUVToSceneTextureUV(cuv + ca, 14), 14, false).r;
c.g = SceneTextureLookup(ViewportUVToSceneTextureUV(cuv, 14), 14, false).g;
c.b = SceneTextureLookup(ViewportUVToSceneTextureUV(cuv - ca, 14), 14, false).b;

// depth outline: darken pixels just behind a nearer silhouette
float d0 = SceneTextureLookup(ViewportUVToSceneTextureUV(cuv, 1), 1, false).r;
float dl = SceneTextureLookup(ViewportUVToSceneTextureUV(cuv + float2(-o.x, 0), 1), 1, false).r;
float dr = SceneTextureLookup(ViewportUVToSceneTextureUV(cuv + float2(o.x, 0), 1), 1, false).r;
float du = SceneTextureLookup(ViewportUVToSceneTextureUV(cuv + float2(0, -o.y), 1), 1, false).r;
float dd = SceneTextureLookup(ViewportUVToSceneTextureUV(cuv + float2(0, o.y), 1), 1, false).r;
float dmin = min(min(dl, dr), min(du, dd));
float edge = saturate(((d0 - dmin) / max(d0, 1.0) - 0.12) * 6.0) * step(dmin, 60000.0);
c = lerp(c, c * 0.18, edge * Outline);

// gameplay outlines from custom stencil: 1 player, 2 enemy, 3 pickup / chest, 4 elite / boss
float s0 = SceneTextureLookup(ViewportUVToSceneTextureUV(cuv, 25), 25, false).r;
float sl = SceneTextureLookup(ViewportUVToSceneTextureUV(cuv + float2(-o.x, 0), 25), 25, false).r;
float sr = SceneTextureLookup(ViewportUVToSceneTextureUV(cuv + float2(o.x, 0), 25), 25, false).r;
float su = SceneTextureLookup(ViewportUVToSceneTextureUV(cuv + float2(0, -o.y), 25), 25, false).r;
float sd = SceneTextureLookup(ViewportUVToSceneTextureUV(cuv + float2(0, o.y), 25), 25, false).r;
float sm = max(max(sl, sr), max(su, sd));
if (s0 < 0.5 && sm > 0.5)
{
    float3 oc = sm < 1.5 ? float3(1.0, 0.95, 0.75) : (sm < 2.5 ? float3(0.12, 0.02, 0.04) : (sm < 3.5 ? float3(1.0, 0.85, 0.2) : float3(1.0, 0.25, 0.85)));
    c = lerp(c, oc, StencilOutline);
}
// x-ray: the player shows through anything in front of it
float cd0 = SceneTextureLookup(ViewportUVToSceneTextureUV(cuv, 13), 13, false).r;
if (s0 > 0.5 && s0 < 1.5 && cd0 > d0 * 1.03 + 5.0)
{
    float hatch = fmod(cell.x + cell.y, 2.0);
    c = lerp(c, float3(1.0, 0.85, 0.45), 0.55 * hatch);
}

// grade
c = max(c, 0.0);
float luma = dot(c, float3(0.299, 0.587, 0.114));
c = lerp(luma.xxx, c, Saturation);
c = saturate((c - 0.5) * Contrast + 0.5);

// posterise with a 4x4 ordered (Bayer) dither in the chunky-pixel grid
uint bx = (uint)fmod(cell.x, 4.0);
uint by = (uint)fmod(cell.y, 4.0);
uint bxy = bx ^ by;
float bayer = (float)(((bxy & 1u) << 3) | ((by & 1u) << 2) | (bxy & 2u) | ((by & 2u) >> 1));
float th = (bayer + 0.5) / 16.0 - 0.5;
float lv = max(Levels, 2.0) - 1.0;
float3 q = floor(c * lv + 0.5 + th * Dither) / lv;
c = lerp(c, saturate(q), step(0.5, Levels > 1.5 ? 1.0 : 0.0));

// scanlines on the chunky rows and a soft vignette
float row = frac(vp.y * res.y / px);
c *= 1.0 - Scanline * step(0.6, row);
float2 v = vp - 0.5;
c *= saturate(1.0 - Vignette * dot(v, v) * 2.4);
return c + Dummy * 0.0;
"""


def build_retro_pp():
    m = new_asset("M_PP_Retro", f"{ROOT}/Materials", unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    m.set_editor_property("blendable_location", unreal.BlendableLocation.BL_SCENE_COLOR_AFTER_TONEMAPPING)
    params = [("PixelLines", 270.0), ("Levels", 28.0), ("Dither", 0.55), ("Scanline", 0.10), ("Vignette", 0.38),
              ("Outline", 0.65), ("StencilOutline", 1.0), ("Aberration", 0.7), ("Saturation", 1.12),
              ("Contrast", 1.06)]
    custom = expr(m, unreal.MaterialExpressionCustom, -300, 0)
    custom.set_editor_property("code", RETRO_HLSL)
    custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    custom.set_editor_property("description", "CramwichRetro")
    inputs = []
    for name, _ in params + [("Dummy", 0)]:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", name)
        inputs.append(ci)
    custom.set_editor_property("inputs", inputs)
    for i, (name, val) in enumerate(params):
        p = scalar(m, name, val, -800, -400 + i * 90)
        mel.connect_material_expressions(p, "", custom, name)
    # reference the scene textures the code reads so the shader binds them
    ids = [unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0, unreal.SceneTextureId.PPI_SCENE_DEPTH,
           unreal.SceneTextureId.PPI_CUSTOM_DEPTH, unreal.SceneTextureId.PPI_CUSTOM_STENCIL]
    acc = None
    for i, sid in enumerate(ids):
        st = expr(m, unreal.MaterialExpressionSceneTexture, -1200, 600 + i * 120, scene_texture_id=sid)
        if acc is None:
            acc = st
            acc_out = "Color"
        else:
            add = expr(m, unreal.MaterialExpressionAdd, -1000, 600 + i * 120)
            mel.connect_material_expressions(acc, acc_out, add, "A")
            mel.connect_material_expressions(st, "Color", add, "B")
            acc, acc_out = add, ""
    mask = expr(m, unreal.MaterialExpressionComponentMask, -800, 700, r=True, g=False, b=False, a=False)
    mel.connect_material_expressions(acc, acc_out, mask, "")
    mel.connect_material_expressions(mask, "", custom, "Dummy")
    mel.connect_material_property(custom, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(m)
    eal.save_loaded_asset(m)


def stage_materials():
    build_pixel_material("M_Pixel")
    build_pixel_material("M_PixelGlass", translucent=True)
    build_fx_add()
    build_overlay()
    build_retro_pp()
    log("materials built")


def make_mi(name, dest, info, tex_path):
    """Material instance of M_Pixel (or M_PixelGlass when see-through) for one Blender material."""
    translucent = info.get("alpha", 1.0) < 0.8
    parent = unreal.load_asset(f"{ROOT}/Materials/" + ("M_PixelGlass" if translucent else "M_Pixel"))
    mi = new_asset(name.replace("M_", "MI_", 1), dest, unreal.MaterialInstanceConstant,
                   unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, parent)
    if tex_path:
        tex = unreal.load_asset(tex_path)
        if tex:
            mel.set_material_instance_texture_parameter_value(mi, "Tex", tex)
    mel.set_material_instance_scalar_parameter_value(mi, "Roughness", float(info.get("rough", 0.8)))
    mel.set_material_instance_scalar_parameter_value(mi, "Metallic", float(info.get("metal", 0.0)))
    if info.get("emit", 0):
        mel.set_material_instance_scalar_parameter_value(mi, "Emissive", float(info["emit"]) * 1.5)
    if translucent:
        mel.set_material_instance_scalar_parameter_value(mi, "Opacity", float(info["alpha"]))
    eal.save_loaded_asset(mi)
    return mi


# ------------------------------------------------------------------ meshes

def fbx_static_options():
    o = unreal.FbxImportUI()
    o.set_editor_property("import_mesh", True)
    o.set_editor_property("import_textures", False)
    o.set_editor_property("import_materials", False)
    o.set_editor_property("import_as_skeletal", False)
    o.set_editor_property("import_animations", False)
    o.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    sm = o.get_editor_property("static_mesh_import_data")
    sm.set_editor_property("combine_meshes", True)
    sm.set_editor_property("generate_lightmap_u_vs", False)
    sm.set_editor_property("auto_generate_collision", False)
    sm.set_editor_property("remove_degenerates", True)
    sm.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    return o


def assign_static_materials(mesh, mats_by_slot):
    statics = mesh.get_editor_property("static_materials")
    for i, sm in enumerate(statics):
        slot = str(sm.get_editor_property("material_slot_name"))
        mi = mats_by_slot.get(slot)
        if mi is None:
            # FBX may append suffixes; match by prefix
            for k, v in mats_by_slot.items():
                if slot.startswith(k):
                    mi = v
                    break
        if mi is not None:
            mesh.set_material(i, mi)
        else:
            log("no material for slot", mesh.get_name(), slot)


def import_static(fbx, dest, name, mats_by_slot, collision=True):
    import_files([(fbx, dest, name)], fbx_static_options())
    mesh = unreal.load_asset(f"{dest}/{name}")
    if mesh is None:
        log("mesh import failed", fbx)
        return None
    assign_static_materials(mesh, mats_by_slot)
    bs = mesh.get_editor_property("body_setup")
    if bs:
        bs.set_editor_property("collision_trace_flag",
                               unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE if collision
                               else unreal.CollisionTraceFlag.CTF_USE_DEFAULT)
    eal.save_loaded_asset(mesh)
    return mesh


def materials_from(manifest_mats, tex_dir_ue, dest):
    out = {}
    for name, info in manifest_mats.items():
        tex = info.get("texture")
        tex_path = f"{tex_dir_ue}/{os.path.splitext(os.path.basename(tex))[0]}" if tex else None
        out[name] = make_mi(name, dest, info, tex_path)
    return out


def stage_props():
    man = load_json(os.path.join(ASSETS, "props", "pickups", "props_manifest.json"))
    mats = materials_from(man["materials"], f"{ROOT}/Props/Textures", f"{ROOT}/Props/Materials")
    for p in man["props"]:
        import_static(os.path.join(ASSETS, "props", "pickups", p["fbx"]), f"{ROOT}/Props/Meshes", p["name"], mats,
                      collision=False)
    # pickle-chip projectile from the fillings set
    chip_mats = materials_from({"M_PickleChip": {"texture": "T_PickleChip.png", "rough": 0.5}},
                               f"{ROOT}/Fillings/Textures", f"{ROOT}/Fillings/Materials")
    import_static(os.path.join(ASSETS, "characters", "fillings", "pickle", "SM_Projectile_PickleChip.fbx"),
                  f"{ROOT}/Props/Meshes", "SM_Projectile_PickleChip", chip_mats, collision=False)
    log("props", len(man["props"]) + 1)


def stage_level_meshes():
    man = load_json(os.path.join(SRC, "Level", "level_manifest.json"))
    mats = materials_from(man["materials"], f"{ROOT}/Level/Textures", f"{ROOT}/Level/Materials")
    for p in man["props"]:
        import_static(os.path.join(SRC, "Level", p["fbx"]), f"{ROOT}/Level/Meshes", p["name"], mats,
                      collision=p["collision"])
    for part, info in man["lunchbox"].items():
        if part == "hinge_cm":
            continue
        import_static(os.path.join(SRC, "Level", info["fbx"]), f"{ROOT}/Level/Meshes", f"SM_Lunchbox_{part}", mats,
                      collision=(part == "Body"))
    log("level meshes", len(man["props"]))


# ------------------------------------------------------------------ characters

CHARACTERS = {"Toast": "toast", "Pickle": "pickle", "SodaCan": "soda_can", "ClubSandwich": "club_sandwich"}
FILLINGS = ["Lettuce", "Tomato", "Cheese", "Pickle", "Ham", "Butter"]


def fbx_skeletal_options():
    o = unreal.FbxImportUI()
    o.set_editor_property("import_mesh", True)
    o.set_editor_property("import_textures", False)
    o.set_editor_property("import_materials", False)
    o.set_editor_property("import_as_skeletal", True)
    o.set_editor_property("import_animations", True)
    o.set_editor_property("create_physics_asset", False)
    o.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
    sk = o.get_editor_property("skeletal_mesh_import_data")
    sk.set_editor_property("import_morph_targets", False)
    sk.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    an = o.get_editor_property("anim_sequence_import_data")
    an.set_editor_property("import_bone_tracks", True)
    an.set_editor_property("remove_redundant_keys", False)
    return o


def stage_characters():
    cm = load_json(os.path.join(SRC, "characters_manifest.json"))
    for name, folder in CHARACTERS.items():
        dest = f"{ROOT}/Characters/{name}"
        mats = materials_from(cm[name]["materials"], f"{dest}/Textures", f"{dest}/Materials")
        fbx = os.path.join(ASSETS, "characters", folder, f"SK_{name}.fbx")
        # a re-import over an existing mesh skips the clips, so start from a clean slate
        for a in eal.list_assets(dest, recursive=False):
            if eal.does_asset_exist(a):
                eal.delete_asset(a)
        import_files([(fbx, dest, f"SK_{name}")], fbx_skeletal_options())
        sk = unreal.load_asset(f"{dest}/SK_{name}")
        if sk is None:
            log("skeletal import failed", name)
            continue
        sk.get_bounds()                      # let the async mesh build finish before touching its materials
        smats = []
        for sm in sk.get_editor_property("materials"):   # elements come back as copies: collect the edited ones
            slot = str(sm.get_editor_property("material_slot_name"))
            mi = mats.get(slot) or next((v for k, v in mats.items() if slot.startswith(k)), None)
            if mi:
                sm.set_editor_property("material_interface", mi)
            else:
                log("no material for", name, slot)
            smats.append(sm)
        sk.set_editor_property("materials", smats)
        eal.save_loaded_asset(sk)
        eal.save_directory(dest, only_if_is_dirty=True, recursive=True)
        anims = []
        for a in eal.list_assets(dest, recursive=False):
            seq = unreal.load_asset(a)
            if not isinstance(seq, unreal.AnimSequence):
                continue
            clip = seq.get_name().split("_")[-1]          # SK_ToastArmature_Run -> Run
            target = f"{dest}/A_{name}_{clip}"
            if seq.get_path_name().split(".")[0] != target:
                if eal.does_asset_exist(target):
                    eal.delete_asset(target)
                eal.rename_asset(seq.get_path_name().split(".")[0], target)
                seq = unreal.load_asset(target)
            seq.set_editor_property("enable_root_motion", False)
            eal.save_loaded_asset(seq)
            anims.append(clip)
        log("character", name, "anims:", anims)
    # fillings: static meshes with the Top socket
    for f in FILLINGS:
        key = f"SM_Filling_{f}"
        mats = materials_from(cm[key]["materials"], f"{ROOT}/Fillings/Textures", f"{ROOT}/Fillings/Materials")
        fbx = os.path.join(ASSETS, "characters", "fillings", f.lower(), f"{key}.fbx")
        mesh = import_static(fbx, f"{ROOT}/Fillings", key, mats, collision=False)
        sock = mesh.find_socket("Top") if mesh else None
        log("filling", f, "Top socket z:", sock.get_editor_property("relative_location").z if sock else "MISSING")


# ------------------------------------------------------------------ UI + audio

def stage_ui():
    ui = os.path.join(SRC, "UI")
    for fn in sorted(os.listdir(os.path.join(ui, "icons"))):
        if fn.endswith(".png"):
            import_texture(os.path.join(ui, "icons", fn), f"{ROOT}/UI/Icons", ui=True)
    for fn in ("T_Logo.png", "T_Minimap.png"):
        import_texture(os.path.join(ui, fn), f"{ROOT}/UI", ui=True)
    logo = unreal.load_asset(f"{ROOT}/UI/T_Logo")
    if logo:  # the logo is smooth art, keep it filtered
        logo.set_editor_property("filter", unreal.TextureFilter.TF_BILINEAR)
        eal.save_loaded_asset(logo)
    # font: Slate loads the TTF straight from Content/Cramwich/Fonts at runtime (importing a font face
    # needs the editor UI, which this headless run doesn't have)
    import shutil
    os.makedirs(os.path.join(PROJECT, "Content", "Cramwich", "Fonts"), exist_ok=True)
    shutil.copy(os.path.join(SRC, "Fonts", "CrumbPixel.ttf"), os.path.join(PROJECT, "Content", "Cramwich", "Fonts"))
    log("ui done")
    return
    ttf = os.path.join(SRC, "Fonts", "CrumbPixel.ttf")
    import_files([(ttf, f"{ROOT}/UI", "FF_CrumbPixel")])
    face = unreal.load_asset(f"{ROOT}/UI/FF_CrumbPixel")
    if face:
        face.set_editor_property("hinting", unreal.FontHinting.NONE)
        eal.save_loaded_asset(face)
        font = new_asset("F_CrumbPixel", f"{ROOT}/UI", unreal.Font, unreal.FontFactory())
        font.set_editor_property("font_cache_type", unreal.FontCacheType.RUNTIME)
        cf = font.get_editor_property("composite_font")
        tf = cf.get_editor_property("default_typeface")
        entry = unreal.TypefaceEntry()
        entry.set_editor_property("name", "Regular")
        fd = entry.get_editor_property("font")
        fd.set_editor_property("font_face_asset", face)
        entry.set_editor_property("font", fd)
        tf.set_editor_property("fonts", [entry])
        cf.set_editor_property("default_typeface", tf)
        font.set_editor_property("composite_font", cf)
        eal.save_loaded_asset(font)
    log("ui done")


def stage_audio():
    src = os.path.join(SRC, "Audio")
    if not os.path.isdir(src):
        log("no audio yet")
        return
    files = sorted(f for f in os.listdir(src) if f.endswith(".wav"))
    import_files([(os.path.join(src, f), f"{ROOT}/Audio", os.path.splitext(f)[0]) for f in files])
    for f in files:
        name = os.path.splitext(f)[0]
        sw = unreal.load_asset(f"{ROOT}/Audio/{name}")
        if sw and name.startswith("MUS_"):
            sw.set_editor_property("looping", True)
        if sw:
            eal.save_loaded_asset(sw)
    log("audio", len(files))


# ------------------------------------------------------------------ level

def stage_level():
    man = load_json(os.path.join(SRC, "Level", "level_manifest.json"))
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    map_path = f"{ROOT}/Maps/Fridge"
    ensure_dir(f"{ROOT}/Maps")
    if eal.does_asset_exist(map_path):
        eal.delete_asset(map_path)
    if eal.does_asset_exist(map_path):
        # when this stage runs on its own the delete above doesn't stick and the old map is still on disk:
        # open it, clear it out and rebuild it in place
        if not les.load_level(map_path):
            raise RuntimeError(f"could not open {map_path}")
        for a in eas.get_all_level_actors():
            if not isinstance(a, unreal.WorldSettings):
                eas.destroy_actor(a)
        log("rebuilding the existing map in place")
    elif not les.new_level(map_path):
        raise RuntimeError(f"could not create {map_path}")

    def spawn(cls, loc=(0, 0, 0), rot=(0, 0, 0), label=None, folder=None):
        a = eas.spawn_actor_from_class(cls, unreal.Vector(*loc), unreal.Rotator(roll=rot[0], pitch=rot[1], yaw=rot[2]))
        if label:
            a.set_actor_label(label)
        if folder:
            a.set_folder_path(folder)
        return a

    for p in man["props"]:
        mesh = unreal.load_asset(f"{ROOT}/Level/Meshes/{p['name']}")
        if mesh is None:
            continue
        a = spawn(unreal.StaticMeshActor, label=p["name"], folder=f"Fridge/{p['collection']}")
        comp = a.get_editor_property("static_mesh_component")
        comp.set_editor_property("static_mesh", mesh)
        comp.set_editor_property("mobility", unreal.ComponentMobility.STATIC)
        if not p["collision"]:
            comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        if p["name"] == "SM_Floor_Terrain":    # waves may spawn anywhere on the floor, frost hills and mesas included
            a.set_editor_property("tags", ["Ground"])
        if p["name"] in ("SM_GlassShelf", "SM_Crisper_Lid", "SM_Crisper_Drawer", "SM_JamJar_Tunnel",
                         "SM_PickleJar_Spawner", "SM_DoorBin_Low", "SM_DoorBin_High"):
            comp.set_editor_property("cast_shadow", p["name"] not in ("SM_GlassShelf",))

    # gameplay markers as tagged target points (radius in a tag) for the game mode to read
    lamp_at = (-1400, -2580, 1780)
    for mk in man["markers"]:
        if mk["name"] == "LIGHT_FridgeLamp":
            lamp_at = tuple(mk["cm"])
            continue
        if mk["name"] == "PLAYER_START":
            ps = spawn(unreal.PlayerStart, (mk["cm"][0], mk["cm"][1], mk["cm"][2] + 60), (0, 0, mk["yaw_ue"]),
                       "PlayerStart", "Gameplay")
            continue
        tp = spawn(unreal.TargetPoint, tuple(mk["cm"]), (0, 0, mk["yaw_ue"]), mk["name"], "Gameplay")
        tp.set_editor_property("tags", [mk["name"], mk["name"].split("_")[0], f"R={mk['radius_cm']}"])

    # lunchboxes are gameplay actors (C++), placed at their markers
    lb_cls = unreal.load_class(None, "/Script/CramwichGame.CramwichLunchbox")
    for mk in man["markers"]:
        if mk["name"].startswith("LUNCHBOX_") and lb_cls:
            spawn(lb_cls, tuple(mk["cm"]), (0, 0, mk["yaw_ue"]), mk["name"].replace("LUNCHBOX", "Lunchbox"), "Gameplay")

    # lighting: cool fridge light from above through the glass shelf, lamp at the back, soft fog
    sun = spawn(unreal.DirectionalLight, (0, 0, 3000), (0, -58, 35), "FridgeLight", "Lighting")
    lc = sun.get_component_by_class(unreal.DirectionalLightComponent)
    lc.set_editor_property("intensity", 7.0)
    lc.set_editor_property("light_color", unreal.Color(r=255, g=246, b=232, a=255))
    lc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    lc.set_editor_property("dynamic_shadow_distance_movable_light", 9000.0)
    sky = spawn(unreal.SkyLight, (0, 0, 1000), (0, 0, 0), "FridgeAmbient", "Lighting")
    sc = sky.get_component_by_class(unreal.SkyLightComponent)
    sc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    sc.set_editor_property("source_type", unreal.SkyLightSourceType.SLS_CAPTURED_SCENE)
    sc.set_editor_property("intensity", 1.6)
    sc.set_editor_property("light_color", unreal.Color(r=210, g=232, b=255, a=255))
    sc.set_editor_property("lower_hemisphere_is_black", False)
    lamp = spawn(unreal.RectLight, lamp_at, (0, -35, -90), "FridgeLamp", "Lighting")
    rc = lamp.get_component_by_class(unreal.RectLightComponent)
    rc.set_editor_property("intensity", 60.0)
    rc.set_editor_property("attenuation_radius", 8000.0)
    rc.set_editor_property("source_width", 700.0)
    rc.set_editor_property("source_height", 200.0)
    rc.set_editor_property("light_color", unreal.Color(r=255, g=244, b=214, a=255))
    rc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    fog = spawn(unreal.ExponentialHeightFog, (0, 0, 0), (0, 0, 0), "FridgeChill", "Lighting")
    fc = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
    fc.set_editor_property("fog_density", 0.02)
    fc.set_editor_property("fog_height_falloff", 0.15)
    fc.set_editor_property("fog_inscattering_luminance", unreal.LinearColor(0.55, 0.72, 0.9, 1))
    fc.set_editor_property("start_distance", 1500.0)
    ppv = spawn(unreal.PostProcessVolume, (0, 0, 0), (0, 0, 0), "FridgePost", "Lighting")
    ppv.set_editor_property("unbound", True)
    s = ppv.get_editor_property("settings")
    s.set_editor_property("override_auto_exposure_method", True)
    s.set_editor_property("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL)
    s.set_editor_property("override_auto_exposure_apply_physical_camera_exposure", True)
    s.set_editor_property("auto_exposure_apply_physical_camera_exposure", False)
    s.set_editor_property("override_auto_exposure_bias", True)
    s.set_editor_property("auto_exposure_bias", 0.0)    # was 1.0: a stop lower keeps the shading on pale frost and ice
    s.set_editor_property("override_bloom_intensity", True)
    s.set_editor_property("bloom_intensity", 0.6)
    s.set_editor_property("override_vignette_intensity", True)
    s.set_editor_property("vignette_intensity", 0.0)
    ppv.set_editor_property("settings", s)

    world = unreal.EditorLevelLibrary.get_editor_world()
    ws = world.get_world_settings()
    gm = unreal.load_class(None, "/Script/CramwichGame.CramwichGameMode")
    if gm:
        ws.set_editor_property("default_game_mode", gm)
    if not les.save_current_level():
        raise RuntimeError(f"could not save {map_path}")
    log("level saved", map_path)


STAGE_FUNCS = {"textures": stage_textures, "materials": stage_materials, "props": stage_props,
               "level_meshes": stage_level_meshes, "characters": stage_characters, "ui": stage_ui,
               "audio": stage_audio, "level": stage_level}

for st in STAGES:
    log("=== stage", st)
    STAGE_FUNCS[st]()
    eal.save_directory(ROOT, only_if_is_dirty=True, recursive=True)
log("ALL DONE", STAGES)
