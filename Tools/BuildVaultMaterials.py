"""Build realistic PBR materials for the vault and assign them to the imported meshes.

Run inside Unreal (Python), headless:
  UnrealEditor-Cmd Heist.uproject -run=pythonscript -script="Tools/BuildVaultMaterials.py"

Prereqs: Tools/ImportStartScreenAssets.py (meshes) and Tools/MakeVaultTextures.py (textures).

M_VaultSurface projects tileable textures triplanar in *object* space, so the
pattern stays glued to the door while it swings, and adds grime that builds up
near the floor. Each surface type is a material instance of it.
"""
import os

import unreal

ROOT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
TEX_SRC = os.path.join(ROOT, "Content", "Art", "VaultStartScreen", "Textures")
TEX_DST = "/Game/Art/VaultStartScreen/Textures"
MAT_DST = "/Game/Art/VaultStartScreen/Materials"
MESHES = "/Game/Art/VaultStartScreen/Meshes"
SURFACES = ["BrushedSteel", "MachinedSteel", "PowderCoat", "PaintedPlate", "Concrete"]

mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()

# --- textures -------------------------------------------------------------
tasks = []
for s in SURFACES:
    for suffix in ("M", "N"):
        t = unreal.AssetImportTask()
        t.filename = os.path.join(TEX_SRC, "T_%s_%s.png" % (s, suffix))
        t.destination_path = TEX_DST
        t.automated = True
        t.replace_existing = True
        t.save = True
        tasks.append(t)
tools.import_asset_tasks(tasks)
for s in SURFACES:
    for suffix in ("M", "N"):
        tex = unreal.load_asset("%s/T_%s_%s" % (TEX_DST, s, suffix))
        tex.set_editor_property("srgb", False)
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
        eal.save_loaded_asset(tex)

# --- master material ------------------------------------------------------
MASTER = MAT_DST + "/M_VaultSurface"
if eal.does_asset_exist(MASTER):
    eal.delete_asset(MASTER)
mat = tools.create_asset("M_VaultSurface", MAT_DST, unreal.Material, unreal.MaterialFactoryNew())
mat.set_editor_property("tangent_space_normal", False)  # the triplanar node returns a world normal


def expr(cls, x, y):
    return mel.create_material_expression(mat, cls, x, y)


def scalar(name, value, x, y):
    e = expr(unreal.MaterialExpressionScalarParameter, x, y)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("default_value", value)
    return e


def tex_param(name, path, x, y):
    e = expr(unreal.MaterialExpressionTextureObjectParameter, x, y)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("texture", unreal.load_asset(path))
    e.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    return e


def custom(code, out_type, names, x, y, desc):
    e = expr(unreal.MaterialExpressionCustom, x, y)
    e.set_editor_property("code", code)
    e.set_editor_property("output_type", out_type)
    e.set_editor_property("description", desc)
    inputs = []
    for n in names:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", n)
        inputs.append(ci)
    e.set_editor_property("inputs", inputs)
    return e


TRIPLANAR = """
float3 n = normalize(N);
float3 w = pow(abs(n), 4.0); w /= max(w.x + w.y + w.z, 1e-4);
float3 p = P / max(TileSize, 1.0);
"""

SURFACE_HLSL = TRIPLANAR + """
float3 t = Texture2DSample(PackedTex, PackedTexSampler, p.yz).rgb * w.x
         + Texture2DSample(PackedTex, PackedTexSampler, p.xz).rgb * w.y
         + Texture2DSample(PackedTex, PackedTexSampler, p.xy).rgb * w.z;
float floorBand = saturate(1.0 - H.z / 160.0);
float grime = saturate(t.b * Grime + FloorGrime * floorBand * (0.6 + 0.4 * t.b));
float3 col = Tint.rgb * max(0.0, 1.0 + (t.r - 0.5) * 2.0 * AlbedoVar);
col *= lerp(1.0, 0.6, grime);
float rough = saturate(lerp(RoughMin, RoughMax, t.g) + grime * 0.3);
return float4(col, rough);
"""

NORMAL_HLSL = TRIPLANAR + """
float3 tx = Texture2DSample(NormalTex, NormalTexSampler, p.yz).rgb * 2.0 - 1.0;
float3 ty = Texture2DSample(NormalTex, NormalTexSampler, p.xz).rgb * 2.0 - 1.0;
float3 tz = Texture2DSample(NormalTex, NormalTexSampler, p.xy).rgb * 2.0 - 1.0;
tx.xy *= Strength; ty.xy *= Strength; tz.xy *= Strength;
tx = float3(tx.xy + n.zy, abs(tx.z) * n.x);   // whiteout blend per projection
ty = float3(ty.xy + n.xz, abs(ty.z) * n.y);
tz = float3(tz.xy + n.xy, abs(tz.z) * n.z);
return normalize(tx.zyx * w.x + ty.xzy * w.y + tz.xyz * w.z);
"""

packed = tex_param("PackedTex", TEX_DST + "/T_BrushedSteel_M", -1400, -200)
normal_tex = tex_param("NormalTex", TEX_DST + "/T_BrushedSteel_N", -1400, 400)

local_pos = expr(unreal.MaterialExpressionLocalPosition, -1400, 100)
vnormal = expr(unreal.MaterialExpressionVertexNormalWS, -1700, 250)
to_local = expr(unreal.MaterialExpressionTransform, -1400, 250)
to_local.set_editor_property("transform_source_type", unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD)
to_local.set_editor_property("transform_type", unreal.MaterialVectorCoordTransform.TRANSFORM_LOCAL)
mel.connect_material_expressions(vnormal, "", to_local, "")

# Height above the actor origin (the vault floor), shared by every part of the set.
world_pos = expr(unreal.MaterialExpressionWorldPosition, -1700, 600)
actor_pos = expr(unreal.MaterialExpressionActorPositionWS, -1700, 700)
height = expr(unreal.MaterialExpressionSubtract, -1400, 650)
mel.connect_material_expressions(world_pos, "", height, "A")
mel.connect_material_expressions(actor_pos, "", height, "B")

tint = expr(unreal.MaterialExpressionVectorParameter, -1400, -450)
tint.set_editor_property("parameter_name", "Tint")
tint.set_editor_property("default_value", unreal.LinearColor(0.5, 0.5, 0.5, 1.0))
params = {
    "TileSize": scalar("TileSize", 120.0, -1100, -600),
    "AlbedoVar": scalar("AlbedoVar", 0.3, -1100, -500),
    "RoughMin": scalar("RoughMin", 0.25, -1100, -400),
    "RoughMax": scalar("RoughMax", 0.55, -1100, -300),
    "Grime": scalar("Grime", 0.5, -1100, -200),
    "FloorGrime": scalar("FloorGrime", 0.0, -1100, -100),
    "Strength": scalar("NormalStrength", 0.6, -1100, 600),
}
metallic = scalar("Metallic", 1.0, -400, 200)
specular = scalar("Specular", 0.5, -400, 300)

surface = custom(SURFACE_HLSL, unreal.CustomMaterialOutputType.CMOT_FLOAT4,
                 ["PackedTex", "P", "N", "H", "TileSize", "Tint", "AlbedoVar", "RoughMin", "RoughMax", "Grime", "FloorGrime"],
                 -700, -200, "Triplanar surface")
for name, src in [("PackedTex", packed), ("P", local_pos), ("N", to_local), ("H", height), ("Tint", tint)]:
    mel.connect_material_expressions(src, "", surface, name)
for name in ["TileSize", "AlbedoVar", "RoughMin", "RoughMax", "Grime", "FloorGrime"]:
    mel.connect_material_expressions(params[name], "", surface, name)

tri_normal = custom(NORMAL_HLSL, unreal.CustomMaterialOutputType.CMOT_FLOAT3,
                    ["NormalTex", "P", "N", "TileSize", "Strength"], -700, 400, "Triplanar normal (local)")
for name, src in [("NormalTex", normal_tex), ("P", local_pos), ("N", to_local),
                  ("TileSize", params["TileSize"]), ("Strength", params["Strength"])]:
    mel.connect_material_expressions(src, "", tri_normal, name)
to_world = expr(unreal.MaterialExpressionTransform, -400, 400)
to_world.set_editor_property("transform_source_type", unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL)
to_world.set_editor_property("transform_type", unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
mel.connect_material_expressions(tri_normal, "", to_world, "")

rgb = expr(unreal.MaterialExpressionComponentMask, -400, -250)
rgb.set_editor_property("r", True); rgb.set_editor_property("g", True); rgb.set_editor_property("b", True)
alpha = expr(unreal.MaterialExpressionComponentMask, -400, -100)
alpha.set_editor_property("a", True)
mel.connect_material_expressions(surface, "", rgb, "")
mel.connect_material_expressions(surface, "", alpha, "")

mel.connect_material_property(rgb, "", unreal.MaterialProperty.MP_BASE_COLOR)
mel.connect_material_property(alpha, "", unreal.MaterialProperty.MP_ROUGHNESS)
mel.connect_material_property(metallic, "", unreal.MaterialProperty.MP_METALLIC)
mel.connect_material_property(specular, "", unreal.MaterialProperty.MP_SPECULAR)
mel.connect_material_property(to_world, "", unreal.MaterialProperty.MP_NORMAL)
mel.recompile_material(mat)
eal.save_loaded_asset(mat)

# --- surface instances ----------------------------------------------------
# Real-world albedos (linear): bare steel ~0.5-0.6, dark paint ~0.04-0.1, concrete ~0.2.
INSTANCES = {
    "MI_BrushedSteel": dict(tex="BrushedSteel", Tint=(0.56, 0.56, 0.58), Metallic=1.0, TileSize=140, AlbedoVar=0.25,
                            RoughMin=0.22, RoughMax=0.48, Grime=0.3, FloorGrime=0.0, NormalStrength=0.5),
    "MI_MachinedSteel": dict(tex="MachinedSteel", Tint=(0.30, 0.30, 0.32), Metallic=1.0, TileSize=70, AlbedoVar=0.35,
                             RoughMin=0.25, RoughMax=0.55, Grime=0.6, FloorGrime=0.0, NormalStrength=0.8),
    "MI_Brass": dict(tex="BrushedSteel", Tint=(0.80, 0.62, 0.34), Metallic=1.0, TileSize=60, AlbedoVar=0.2,
                     RoughMin=0.25, RoughMax=0.45, Grime=0.5, FloorGrime=0.0, NormalStrength=0.3),
    "MI_ScuffSteel": dict(tex="MachinedSteel", Tint=(0.78, 0.77, 0.75), Metallic=1.0, TileSize=40, AlbedoVar=0.2,
                          RoughMin=0.12, RoughMax=0.3, Grime=0.0, FloorGrime=0.0, NormalStrength=0.3),
    "MI_PowderCoat": dict(tex="PowderCoat", Tint=(0.040, 0.043, 0.047), Metallic=0.0, TileSize=160, AlbedoVar=0.5,
                          RoughMin=0.38, RoughMax=0.62, Grime=0.5, FloorGrime=0.7, NormalStrength=0.45),
    "MI_PaintedPlate": dict(tex="PaintedPlate", Tint=(0.085, 0.092, 0.10), Metallic=0.0, TileSize=520, AlbedoVar=0.4,
                            RoughMin=0.5, RoughMax=0.8, Grime=0.4, FloorGrime=0.8, NormalStrength=0.2),
    "MI_Concrete": dict(tex="Concrete", Tint=(0.19, 0.19, 0.185), Metallic=0.0, TileSize=320, AlbedoVar=0.7,
                        RoughMin=0.68, RoughMax=0.96, Grime=0.8, FloorGrime=0.0, NormalStrength=1.0),
}
master = unreal.load_asset(MASTER)
for name, cfg in INSTANCES.items():
    path = "%s/%s" % (MAT_DST, name)
    mi = unreal.load_asset(path) if eal.does_asset_exist(path) else \
        tools.create_asset(name, MAT_DST, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, master)
    mel.set_material_instance_texture_parameter_value(mi, "PackedTex", unreal.load_asset("%s/T_%s_M" % (TEX_DST, cfg["tex"])))
    mel.set_material_instance_texture_parameter_value(mi, "NormalTex", unreal.load_asset("%s/T_%s_N" % (TEX_DST, cfg["tex"])))
    mel.set_material_instance_vector_parameter_value(mi, "Tint", unreal.LinearColor(*cfg["Tint"], 1.0))
    for key in ("Metallic", "TileSize", "AlbedoVar", "RoughMin", "RoughMax", "Grime", "FloorGrime", "NormalStrength"):
        mel.set_material_instance_scalar_parameter_value(mi, key, float(cfg[key]))
    mel.update_material_instance(mi)
    eal.save_loaded_asset(mi)

# --- assign to the vault meshes (glTF slot name -> surface) ----------------
SLOT_TO_MI = {
    "Brushed_vault_metal": "MI_BrushedSteel",
    "Machined_black_edge": "MI_MachinedSteel",
    "Worn_steel_scuff": "MI_ScuffSteel",
    "Brass_plate": "MI_Brass",
    "Black_powder-coated_steel": "MI_PowderCoat",
    "Shadow_steel": "MI_PaintedPlate",
    "Dark_concrete": "MI_Concrete",
}
for part in ("SM_VaultRoom", "SM_VaultDoor", "SM_VaultWheel", "SM_VaultDial", "SM_VaultBolts", "SM_VaultLightBars"):
    mesh = unreal.load_asset("%s/%s/StaticMeshes/%s" % (MESHES, part, part))
    # Nanite is on by default for imports; where it is unsupported, Unreal draws a
    # heavily simplified fallback and the round parts turn polygonal. These are small meshes.
    nanite = mesh.get_editor_property("nanite_settings")
    if nanite.enabled:
        nanite.enabled = False
        mesh.set_editor_property("nanite_settings", nanite)
        unreal.log("HEIST_NANITE_OFF %s" % part)
    for i, slot in enumerate(mesh.static_materials):
        target = SLOT_TO_MI.get(str(slot.material_slot_name))
        if target:
            mesh.set_material(i, unreal.load_asset("%s/%s" % (MAT_DST, target)))
            unreal.log("HEIST_ASSIGN %s[%d] %s -> %s" % (part, i, slot.material_slot_name, target))
    eal.save_loaded_asset(mesh)
unreal.log("HEIST_MATERIALS_DONE")
