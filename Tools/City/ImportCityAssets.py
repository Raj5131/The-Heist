"""Import the Port Alamar assets into /Game/Art/City and build their materials.

Run headless (close the editor first):
  UnrealEditor-Cmd Heist.uproject -run=pythonscript -script="$PWD/Tools/City/ImportCityAssets.py" -EnablePlugins=PythonScriptPlugin -unattended

Prereqs: python3 Tools/City/MakeCityTextures.py and Blender Tools/City/BuildPawnShop.py.

Materials (all parameters live in material instances named MI_<slot>):
  M_HeistSurface        opaque, UVs in metres / TileSize, colour + mask + normal textures,
                        a world-space macro variation to hide tiling, optional metal
  M_HeistGraphic        opaque image on 0-1 UVs (signs, posters, screens), optional glow
  M_HeistGraphicMasked  two-sided alpha-tested image (palm fronds, window vinyl)
  M_HeistGlass          thin translucent glass with per-pixel lighting
  M_HeistEmissive       unlit light diffusers, LEDs, neon
Meshes: Nanite off (on this Mac only the coarse fallback mesh renders), 3 LODs for
anything over 1500 triangles, complex-as-simple collision for static architecture and
box collision for props that simulate physics.
"""
import json
import os

import unreal

ROOT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SRC = os.path.join(ROOT, "ArtSource", "City")
TEX_DST = "/Game/Art/City/Textures"
MAT_DST = "/Game/Art/City/Materials"
MESH_DST = "/Game/Art/City/Meshes"
VAULT_TEX = "/Game/Art/VaultStartScreen/Textures"

mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
# Every layout's meshes are imported (the pawn shop block and the Las Palmas street).
LAYOUTS = [json.load(open(os.path.join(SRC, f))) for f in ("PawnShopLayout.json", "LasPalmasLayout.json", "CityLayout.json") if os.path.exists(os.path.join(SRC, f))]
layout = dict(meshes={}, instances=[])
for _l in LAYOUTS:
    layout["meshes"].update(_l["meshes"])
    layout["instances"] += _l["instances"]


def log(msg):
    unreal.log_warning("HEIST_CITY " + msg)


# ------------------------------------------------------------------ textures
def import_files(files, dest):
    tasks = []
    for f in files:
        t = unreal.AssetImportTask()
        t.filename = f
        t.destination_path = dest
        t.automated = True
        t.replace_existing = True
        t.save = True
        tasks.append(t)
    tools.import_asset_tasks(tasks)
    return tasks


tex_dir = os.path.join(SRC, "Textures")
pngs = sorted(os.path.join(tex_dir, f) for f in os.listdir(tex_dir) if f.endswith(".png"))
import_files(pngs, TEX_DST)
for f in pngs:
    name = os.path.splitext(os.path.basename(f))[0]
    tex = unreal.load_asset("%s/%s" % (TEX_DST, name))
    if not tex:
        log("missing texture " + name)
        continue
    if name.endswith("_N"):
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        tex.set_editor_property("srgb", False)
    elif name.endswith("_M"):
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
        tex.set_editor_property("srgb", False)
    else:
        tex.set_editor_property("srgb", True)
    # Everything streams; 1024 is the cap for tiling sets, graphics keep their size.
    tex.set_editor_property("max_texture_size", 1024 if name.endswith(("_C", "_M", "_N")) else 2048)
    tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD if not name.endswith("_N") else unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP)
    if name == "T_Vignette":
        continue  # UI texture, imported separately below
    if name == "T_PalmFrond":
        # Keep the same share of opaque leaflet pixels in every mip, so distant fronds stay
        # see-through instead of averaging into solid green shapes.
        try:
            tex.set_editor_property("do_scale_mips_for_alpha_coverage", True)
            tex.set_editor_property("alpha_coverage_thresholds", unreal.Vector4(0, 0, 0, 0.33))
        except Exception as e:  # noqa: BLE001
            log("alpha coverage not available: %s" % e)
    eal.save_loaded_asset(tex)
log("textures %d" % len(pngs))

# Title-screen vignette lives with the other UI art (no mips, UI compression, sRGB).
vig = os.path.join(tex_dir, "T_Vignette.png")
if os.path.exists(vig):
    import_files([vig], "/Game/Art/UI")
    v = unreal.load_asset("/Game/Art/UI/T_Vignette")
    v.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    v.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    v.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    eal.save_loaded_asset(v)
    eal.delete_asset("%s/T_Vignette" % TEX_DST) if eal.does_asset_exist("%s/T_Vignette" % TEX_DST) else None
    log("vignette imported")


# The in-game map (minimap and pause map): a UI texture with mips so the minimap stays clean when scaled.
_map = os.path.join(ROOT, "ArtSource", "UI", "T_HeistMap.png")
if os.path.exists(_map):
    import_files([_map], "/Game/Art/UI")
    m = unreal.load_asset("/Game/Art/UI/T_HeistMap")
    m.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    m.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
    m.set_editor_property("never_stream", True)
    m.set_editor_property("srgb", True)
    eal.save_loaded_asset(m)
    log("game map imported")


def tex(name):
    path = name if name.startswith("/") else "%s/%s" % (TEX_DST, name)
    t = unreal.load_asset(path)
    if not t:
        log("WARNING texture not found " + path)
    return t


# ------------------------------------------------------------------ master materials
def new_material(name):
    path = "%s/%s" % (MAT_DST, name)
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    mat = tools.create_asset(name, MAT_DST, unreal.Material, unreal.MaterialFactoryNew())
    # HLOD stand-ins draw buildings as instanced meshes: without this flag a packaged game would show
    # the default material on every distant building.
    for flag in ("used_with_instanced_static_meshes",):
        try:
            mat.set_editor_property(flag, True)
        except Exception as e:  # noqa: BLE001
            log("usage flag %s: %s" % (flag, e))
    return mat


NODE_INPUTS = {}


def custom(mat, code, out_type, names, x, y, desc):
    e = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, x, y)
    e.set_editor_property("code", code)
    e.set_editor_property("output_type", out_type)
    e.set_editor_property("description", desc)
    ins = []
    for n in names:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", n)
        ins.append(ci)
    e.set_editor_property("inputs", ins)
    NODE_INPUTS[e.get_name()] = list(names)
    return e


def scalar(mat, name, value, x, y):
    e = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, x, y)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("default_value", value)
    return e


def vector(mat, name, value, x, y):
    e = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, x, y)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("default_value", unreal.LinearColor(*value))
    return e


def tex_object(mat, name, texture, x, y, sampler):
    e = mel.create_material_expression(mat, unreal.MaterialExpressionTextureObjectParameter, x, y)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("texture", texture)
    e.set_editor_property("sampler_type", sampler)
    return e


def mask(mat, src, channels, x, y):
    m = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, x, y)
    for c in "rgba":
        m.set_editor_property(c, c in channels)
    mel.connect_material_expressions(src, "", m, "")
    return m


def build_surface():
    mat = new_material("M_HeistSurface")
    S = unreal.MaterialSamplerType
    color = tex_object(mat, "ColorTex", tex("/Engine/EngineResources/WhiteSquareTexture"), -1500, -400, S.SAMPLERTYPE_COLOR)
    masks = tex_object(mat, "MaskTex", tex("T_WallPaint_M"), -1500, -150, S.SAMPLERTYPE_MASKS)
    normal = tex_object(mat, "NormalTex", tex("T_WallPaint_N"), -1500, 350, S.SAMPLERTYPE_NORMAL)
    uv = mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -1500, 100)
    wp = mel.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1500, 200)
    tint = vector(mat, "Tint", (0.6, 0.6, 0.6, 1), -1200, -600)
    p = {n: scalar(mat, n, v, -1200, -500 + i * 70) for i, (n, v) in enumerate(
        [("TileSize", 1.0), ("AlbedoVar", 0.3), ("RoughMin", 0.4), ("RoughMax", 0.8), ("Grime", 0.4), ("MacroVar", 0.4), ("NormalStrength", 1.0)])}
    surf = custom(mat, """
float2 uv = UV / max(TileSize, 0.01);
float3 c = Texture2DSample(ColorTex, ColorTexSampler, uv).rgb;
float3 m = Texture2DSample(MaskTex, MaskTexSampler, uv).rgb;
float macro = Texture2DSample(MaskTex, MaskTexSampler, WP.xy / 900.0).r;
float grime = saturate(m.b * Grime);
float3 col = c * Tint.rgb * max(0.0, 1.0 + (m.r - 0.5) * 2.0 * AlbedoVar);
col *= lerp(1.0, 0.8 + 0.4 * macro, MacroVar);
col *= lerp(1.0, 0.6, grime);
float rough = saturate(lerp(RoughMin, RoughMax, m.g) + grime * 0.15);
return float4(col, rough);
""", unreal.CustomMaterialOutputType.CMOT_FLOAT4, ["ColorTex", "MaskTex", "UV", "WP", "Tint", "TileSize", "AlbedoVar", "RoughMin", "RoughMax", "Grime", "MacroVar"], -700, -300, "Surface")
    for n, src in (("ColorTex", color), ("MaskTex", masks), ("UV", uv), ("WP", wp), ("Tint", tint)):
        mel.connect_material_expressions(src, "", surf, n)
    for n in ("TileSize", "AlbedoVar", "RoughMin", "RoughMax", "Grime", "MacroVar"):
        mel.connect_material_expressions(p[n], "", surf, n)
    nrm = custom(mat, """
float3 n = Texture2DSample(NormalTex, NormalTexSampler, UV / max(TileSize, 0.01)).rgb;
n.xy = n.xy * 2.0 - 1.0;
n.z = sqrt(saturate(1.0 - dot(n.xy, n.xy)));
return normalize(float3(n.xy * Strength, n.z));
""", unreal.CustomMaterialOutputType.CMOT_FLOAT3, ["NormalTex", "UV", "TileSize", "Strength"], -700, 300, "Normal")
    for n, src in (("NormalTex", normal), ("UV", uv), ("TileSize", p["TileSize"]), ("Strength", p["NormalStrength"])):
        mel.connect_material_expressions(src, "", nrm, n)
    mel.connect_material_property(mask(mat, surf, "rgb", -300, -350), "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(mask(mat, surf, "a", -300, -200), "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(scalar(mat, "Metallic", 0.0, -300, 0), "", unreal.MaterialProperty.MP_METALLIC)
    mel.connect_material_property(scalar(mat, "Specular", 0.5, -300, 80), "", unreal.MaterialProperty.MP_SPECULAR)
    mel.connect_material_property(nrm, "", unreal.MaterialProperty.MP_NORMAL)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    return mat


def build_graphic(masked):
    mat = new_material("M_HeistGraphicMasked" if masked else "M_HeistGraphic")
    if masked:
        mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
        mat.set_editor_property("two_sided", True)
    sample = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -900, -100)
    sample.set_editor_property("parameter_name", "Image")
    sample.set_editor_property("texture", tex("T_Poster_WeBuy"))
    tint = vector(mat, "Tint", (1, 1, 1, 1), -900, -300)
    col = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -500, -200)
    mel.connect_material_expressions(sample, "RGB", col, "A")
    mel.connect_material_expressions(tint, "", col, "B")
    mel.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    glow = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -500, 50)
    mel.connect_material_expressions(col, "", glow, "A")
    mel.connect_material_expressions(scalar(mat, "Glow", 0.0, -900, 150), "", glow, "B")
    mel.connect_material_property(glow, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.connect_material_property(scalar(mat, "Roughness", 0.6, -500, 200), "", unreal.MaterialProperty.MP_ROUGHNESS)
    if masked:
        mel.connect_material_property(sample, "A", unreal.MaterialProperty.MP_OPACITY_MASK)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    return mat


def build_glass():
    mat = new_material("M_HeistGlass")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    mel.connect_material_property(vector(mat, "Tint", (0.85, 0.92, 0.92, 1), -500, -200), "", unreal.MaterialProperty.MP_BASE_COLOR)
    fres = mel.create_material_expression(mat, unreal.MaterialExpressionFresnel, -700, 100)
    base = scalar(mat, "Opacity", 0.12, -700, 0)
    op = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -400, 50)
    mel.connect_material_expressions(base, "", op, "A")
    one = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -700, 200)
    one.set_editor_property("r", 0.6)
    mel.connect_material_expressions(one, "", op, "B")
    mel.connect_material_expressions(fres, "", op, "Alpha")
    mel.connect_material_property(op, "", unreal.MaterialProperty.MP_OPACITY)
    mel.connect_material_property(scalar(mat, "Roughness", 0.04, -500, 300), "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(scalar(mat, "Specular", 0.6, -500, 380), "", unreal.MaterialProperty.MP_SPECULAR)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    return mat


def build_emissive():
    mat = new_material("M_HeistEmissive")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    e = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -400, 0)
    mel.connect_material_expressions(vector(mat, "Color", (1, 0.97, 0.92, 1), -700, -100), "", e, "A")
    mel.connect_material_expressions(scalar(mat, "Intensity", 50.0, -700, 50), "", e, "B")
    mel.connect_material_property(e, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    return mat


def build_curtain():
    """Procedural facade: curtain wall (Mode 0) or punched windows in a wall (Mode 1), from metre UVs.

    Per pane: a hashed tint, roughness and tiny normal tilt (so reflections break up like real
    glazing), blinds lowered to a random height, and a few lit interiors (seen at dusk)."""
    mat = new_material("M_HeistCurtainWall")
    uv = mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -1500, 0)
    names = [("PanelW", 1.5), ("FloorH", 3.6), ("SpandrelH", 0.9), ("MullionW", 0.08), ("Mode", 0.0), ("WinW", 0.45), ("WinZ0", 0.28),
             ("WinZ1", 0.8), ("Seed", 0.0), ("Blinds", 0.45), ("LitChance", 0.12), ("GlassRough", 0.06), ("FrameRough", 0.4),
             ("FrameMetal", 0.8), ("GlassMetal", 1.0), ("TiltAmount", 0.035), ("LitIntensity", 6.0)]
    p = {n: scalar(mat, n, v, -1300, -800 + i * 60) for i, (n, v) in enumerate(names)}
    tint = vector(mat, "GlassTint", (0.20, 0.30, 0.38, 1), -1300, 300)
    frame = vector(mat, "FrameColor", (0.5, 0.5, 0.52, 1), -1300, 400)
    common = """
float2 g = float2(UV.x / PanelW, UV.y / FloorH);
float2 cell = floor(g);
float2 f = frac(g);
float h1 = frac(sin(dot(cell + Seed, float2(12.9898, 78.233))) * 43758.5453);
float h2 = frac(sin(dot(cell + Seed * 1.7, float2(39.346, 11.135))) * 24634.6345);
float h3 = frac(sin(dot(cell + Seed * 2.3, float2(73.156, 52.235))) * 13758.937);
float2 aa = max(fwidth(g) * 1.2, 1e-4);
float gx, gz;
if (Mode < 0.5) {
    float mx = 0.5 * MullionW / PanelW;
    float sp = SpandrelH / FloorH;
    gx = smoothstep(mx - aa.x, mx + aa.x, f.x) * (1 - smoothstep(1 - mx - aa.x, 1 - mx + aa.x, f.x));
    gz = smoothstep(sp - aa.y, sp + aa.y, f.y) * (1 - smoothstep(0.985 - aa.y, 0.985 + aa.y, f.y));
} else {
    float wx = 0.5 * (1 - WinW);
    gx = smoothstep(wx - aa.x, wx + aa.x, f.x) * (1 - smoothstep(1 - wx - aa.x, 1 - wx + aa.x, f.x));
    gz = smoothstep(WinZ0 - aa.y, WinZ0 + aa.y, f.y) * (1 - smoothstep(WinZ1 - aa.y, WinZ1 + aa.y, f.y));
}
float glass = gx * gz;
float top = (Mode < 0.5) ? 0.985 : WinZ1;
float bot = (Mode < 0.5) ? SpandrelH / FloorH : WinZ0;
float blindLine = lerp(top, bot + 0.15 * (top - bot), h2);
float blind = (h3 < Blinds) ? smoothstep(blindLine - aa.y, blindLine + aa.y, f.y) * glass : 0.0;
"""
    a_node = custom(mat, common + """
float3 gcol = GlassTint.rgb * (0.82 + 0.36 * h1);
float3 bcol = float3(0.42, 0.41, 0.38) * (0.85 + 0.3 * h2);
float3 col = lerp(FrameColor.rgb, lerp(gcol, bcol, blind * 0.8), glass);
float rough = lerp(FrameRough, lerp(GlassRough * (0.6 + 0.8 * h1), 0.45, blind * 0.7), glass);
return float4(col, rough);
""", unreal.CustomMaterialOutputType.CMOT_FLOAT4, ["UV", "PanelW", "FloorH", "SpandrelH", "MullionW", "Mode", "WinW", "WinZ0", "WinZ1", "Seed", "Blinds",
                                                   "GlassTint", "FrameColor", "GlassRough", "FrameRough"], -700, -300, "Facade colour")
    b_node = custom(mat, common + """
float lit = (h1 * 0.7 + h3 * 0.3 < LitChance) ? 1.0 : 0.0;
float metal = lerp(FrameMetal, GlassMetal * (1 - 0.6 * blind), glass);
float e = lit * glass * (1 - blind) * LitIntensity;
return float4(metal, e, 0, 0);
""", unreal.CustomMaterialOutputType.CMOT_FLOAT4, ["UV", "PanelW", "FloorH", "SpandrelH", "MullionW", "Mode", "WinW", "WinZ0", "WinZ1", "Seed", "Blinds",
                                                   "LitChance", "FrameMetal", "GlassMetal", "LitIntensity"], -700, 100, "Facade metal and glow")
    n_node = custom(mat, common + """
float2 t = (float2(h1, h3) - 0.5) * 2.0 * TiltAmount * glass;
return normalize(float3(t, 1.0));
""", unreal.CustomMaterialOutputType.CMOT_FLOAT3, ["UV", "PanelW", "FloorH", "SpandrelH", "MullionW", "Mode", "WinW", "WinZ0", "WinZ1", "Seed", "Blinds", "TiltAmount"],
        -700, 400, "Pane tilt")
    for node in (a_node, b_node, n_node):
        mel.connect_material_expressions(uv, "", node, "UV")
        for nm in NODE_INPUTS[node.get_name()]:
            if nm in p:
                mel.connect_material_expressions(p[nm], "", node, nm)
    mel.connect_material_expressions(tint, "", a_node, "GlassTint")
    mel.connect_material_expressions(frame, "", a_node, "FrameColor")
    mel.connect_material_property(mask(mat, a_node, "rgb", -300, -350), "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(mask(mat, a_node, "a", -300, -250), "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(mask(mat, b_node, "r", -300, 50), "", unreal.MaterialProperty.MP_METALLIC)
    glow = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -300, 150)
    mel.connect_material_expressions(mask(mat, b_node, "g", -500, 150), "", glow, "A")
    mel.connect_material_expressions(vector(mat, "LitColor", (1.0, 0.78, 0.52, 1), -500, 220), "", glow, "B")
    mel.connect_material_property(glow, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.connect_material_property(n_node, "", unreal.MaterialProperty.MP_NORMAL)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    return mat


def build_water():
    """Calusa Bay. Opaque and glossy (cheap), with:
      * three travelling waves moving the vertices of the shore tiles (World Position Offset),
      * normals from the same waves plus two panning ripple maps,
      * a foam line where the water meets seawalls, pilings and hulls (global distance field),
      * darker green-teal looking down, lighter and bluer at grazing angles."""
    mat = new_material("M_HeistWater")
    S = unreal.MaterialSamplerType
    ntex = tex_object(mat, "RippleTex", tex("T_Water_N"), -1600, 300, S.SAMPLERTYPE_NORMAL)
    noise = tex_object(mat, "FoamTex", tex("T_Concrete_M"), -1600, 400, S.SAMPLERTYPE_MASKS)
    wp = mel.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1600, 0)
    tm = mel.create_material_expression(mat, unreal.MaterialExpressionTime, -1600, 100)
    dist = mel.create_material_expression(mat, unreal.MaterialExpressionDistanceToNearestSurface, -1600, 200)
    names = [("ScaleA", 900.0), ("ScaleB", 2300.0), ("SpeedA", 0.012), ("SpeedB", 0.007), ("NormalStrength", 0.55), ("Roughness", 0.05),
             ("WaveHeight", 1.0), ("FoamWidth", 90.0)]
    p = {n: scalar(mat, n, v, -1300, -500 + i * 60) for i, (n, v) in enumerate(names)}
    deep = vector(mat, "DeepColor", (0.008, 0.035, 0.040, 1), -1300, -700)
    graze = vector(mat, "GrazeColor", (0.045, 0.115, 0.125, 1), -1300, -620)
    waves = """
// Three travelling sine waves (direction xy, wavelength cm, amplitude cm, speed cm/s); returns
// height and slope at a world position, shared by the vertex offset and the normal.
float2 D[3] = { normalize(float2(0.8, 0.6)), normalize(float2(-0.3, 1.0)), normalize(float2(1.0, -0.45)) };
float L[3] = { 1400.0, 730.0, 370.0 };
float A[3] = { 11.0, 6.0, 3.0 };
float h = 0; float2 g = 0;
for (int i = 0; i < 3; i++) {
    float k = 6.2831853 / L[i];
    float c = sqrt(980.0 / k);
    float ph = k * (dot(D[i], WP.xy) - c * Time * 0.35);
    h += A[i] * Height * sin(ph);
    g += A[i] * Height * k * cos(ph) * D[i];
}
"""
    wpo = custom(mat, waves + "return float3(0, 0, h);", unreal.CustomMaterialOutputType.CMOT_FLOAT3, ["WP", "Time", "Height"], -700, 500, "Waves")
    nrm = custom(mat, waves + """
float2 uva = WP.xy / ScaleA + float2(Time * SpeedA, Time * SpeedA * 0.6);
float2 uvb = WP.xy / ScaleB + float2(-Time * SpeedB * 0.7, Time * SpeedB);
float3 a = Texture2DSample(RippleTex, RippleTexSampler, uva).rgb * 2 - 1;
float3 b = Texture2DSample(RippleTex, RippleTexSampler, uvb).rgb * 2 - 1;
float2 xy = (a.xy + b.xy) * Strength - g;
return normalize(float3(xy, 1.0));
""", unreal.CustomMaterialOutputType.CMOT_FLOAT3, ["RippleTex", "WP", "Time", "Height", "ScaleA", "ScaleB", "SpeedA", "SpeedB", "Strength"], -700, 200, "Wave normal")
    foam = custom(mat, """
float n = Texture2DSample(FoamTex, FoamTexSampler, WP.xy / 300.0 + float2(Time * 0.01, 0)).r;
float edge = saturate(1.0 - Dist / max(Width, 1.0));
return saturate(edge * edge * 1.6 - (1.0 - n) * 0.6);
""", unreal.CustomMaterialOutputType.CMOT_FLOAT1, ["FoamTex", "WP", "Time", "Dist", "Width"], -700, -100, "Shore foam")
    for node, conns in ((wpo, (("WP", wp), ("Time", tm), ("Height", p["WaveHeight"]))),
                        (nrm, (("RippleTex", ntex), ("WP", wp), ("Time", tm), ("Height", p["WaveHeight"]), ("ScaleA", p["ScaleA"]), ("ScaleB", p["ScaleB"]),
                               ("SpeedA", p["SpeedA"]), ("SpeedB", p["SpeedB"]), ("Strength", p["NormalStrength"]))),
                        (foam, (("FoamTex", noise), ("WP", wp), ("Time", tm), ("Dist", dist), ("Width", p["FoamWidth"])))):
        for n, src in conns:
            mel.connect_material_expressions(src, "", node, n)
    fres = mel.create_material_expression(mat, unreal.MaterialExpressionFresnel, -700, -300)
    col = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -450, -450)
    mel.connect_material_expressions(deep, "", col, "A")
    mel.connect_material_expressions(graze, "", col, "B")
    mel.connect_material_expressions(fres, "", col, "Alpha")
    white = vector(mat, "FoamColor", (0.75, 0.78, 0.78, 1), -700, -500)
    col2 = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -250, -400)
    mel.connect_material_expressions(col, "", col2, "A")
    mel.connect_material_expressions(white, "", col2, "B")
    mel.connect_material_expressions(foam, "", col2, "Alpha")
    rough = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -250, -200)
    mel.connect_material_expressions(p["Roughness"], "", rough, "A")
    one = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -450, -150)
    one.set_editor_property("r", 0.7)
    mel.connect_material_expressions(one, "", rough, "B")
    mel.connect_material_expressions(foam, "", rough, "Alpha")
    mel.connect_material_property(col2, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(scalar(mat, "Specular", 0.8, -250, 0), "", unreal.MaterialProperty.MP_SPECULAR)
    mel.connect_material_property(nrm, "", unreal.MaterialProperty.MP_NORMAL)
    mel.connect_material_property(wpo, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    return mat


def build_water_far():
    """The bay beyond the shore tiles (always loaded, horizon-wide): colour, fresnel and two panning ripple
    maps only. No vertex waves and no distance-field foam: the plane fills much of the screen, so its
    pixel cost must stay tiny, and nothing out there is close enough to show either."""
    mat = new_material("M_HeistWaterFar")
    S = unreal.MaterialSamplerType
    ntex = tex_object(mat, "RippleTex", tex("T_Water_N"), -1200, 200, S.SAMPLERTYPE_NORMAL)
    wp = mel.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1200, 0)
    tm = mel.create_material_expression(mat, unreal.MaterialExpressionTime, -1200, 100)
    nrm = custom(mat, """
float2 uva = WP.xy / 1800.0 + float2(Time * 0.008, Time * 0.005);
float2 uvb = WP.xy / 4200.0 + float2(-Time * 0.004, Time * 0.006);
float3 a = Texture2DSample(RippleTex, RippleTexSampler, uva).rgb * 2 - 1;
float3 b = Texture2DSample(RippleTex, RippleTexSampler, uvb).rgb * 2 - 1;
return normalize(float3((a.xy + b.xy) * 0.45, 1.0));
""", unreal.CustomMaterialOutputType.CMOT_FLOAT3, ["RippleTex", "WP", "Time"], -700, 200, "Ripples")
    for n, src in (("RippleTex", ntex), ("WP", wp), ("Time", tm)):
        mel.connect_material_expressions(src, "", nrm, n)
    fres = mel.create_material_expression(mat, unreal.MaterialExpressionFresnel, -700, -200)
    col = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -400, -300)
    mel.connect_material_expressions(vector(mat, "DeepColor", (0.008, 0.035, 0.040, 1), -700, -400), "", col, "A")
    mel.connect_material_expressions(vector(mat, "GrazeColor", (0.045, 0.115, 0.125, 1), -700, -320), "", col, "B")
    mel.connect_material_expressions(fres, "", col, "Alpha")
    mel.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(scalar(mat, "Roughness", 0.06, -400, 0), "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(scalar(mat, "Specular", 0.8, -400, 60), "", unreal.MaterialProperty.MP_SPECULAR)
    mel.connect_material_property(nrm, "", unreal.MaterialProperty.MP_NORMAL)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    return mat


MASTERS = {"curtain": build_curtain(), "water": build_water(), "waterfar": build_water_far(), "surface": build_surface(), "graphic": build_graphic(False), "masked": build_graphic(True), "glass": build_glass(), "emissive": build_emissive()}
log("masters built")

# ------------------------------------------------------------------ material instances
def surf(tint, texset="WallPaint", tile=1.0, rough=(0.4, 0.8), var=0.3, grime=0.4, macro=0.4, metal=0.0, nstr=1.0, color=False, spec=0.5, vault=False):
    folder = VAULT_TEX if vault else TEX_DST
    d = dict(kind="surface", Tint=tint, TileSize=tile, RoughMin=rough[0], RoughMax=rough[1], AlbedoVar=var, Grime=grime,
             MacroVar=macro, Metallic=metal, NormalStrength=nstr, Specular=spec,
             MaskTex="%s/T_%s_M" % (folder, texset), NormalTex="%s/T_%s_N" % (folder, texset))
    if color:
        d["ColorTex"] = "%s/T_%s_C" % (TEX_DST, texset)
    return d


def graphic(image, glow=0.0, rough=0.6, masked=False, tint=(1, 1, 1)):
    return dict(kind="masked" if masked else "graphic", Image="%s/%s" % (TEX_DST, image), Glow=glow, Roughness=rough, Tint=tint)


def glass(opacity, tint=(0.85, 0.92, 0.92), rough=0.04):
    return dict(kind="glass", Opacity=opacity, Tint=tint, Roughness=rough)


def light_mat(color, intensity):
    return dict(kind="emissive", Color=color, Intensity=intensity)


def curtain(tint, frame=(0.5, 0.5, 0.52), floor_h=3.6, spandrel=0.9, panel=1.5, seed=0.0, rough=0.06, blinds=0.45, metal=1.0):
    return dict(kind="curtain", GlassTint=tint, FrameColor=frame, FloorH=floor_h, SpandrelH=spandrel, PanelW=panel, Seed=seed,
                GlassRough=rough, Blinds=blinds, GlassMetal=metal, Mode=0.0)


def punched(wall, seed=0.0, panel=3.0, floor_h=3.2, win_w=0.45, z0=0.28, z1=0.8):
    return dict(kind="curtain", GlassTint=(0.10, 0.13, 0.15), FrameColor=wall, FloorH=floor_h, PanelW=panel, Seed=seed, Mode=1.0,
                WinW=win_w, WinZ0=z0, WinZ1=z1, FrameRough=0.88, FrameMetal=0.0, GlassMetal=0.55, GlassRough=0.08, Blinds=0.55, TiltAmount=0.02)


def car_paint(color, metal=0.0, rough=0.16):
    return surf(color, "WallPaint", 1.0, (rough, rough + 0.08), 0.02, 0.05, 0.03, metal=metal, nstr=0.05)


# Linear albedos chosen from measured real-world values (stucco ~0.6, asphalt ~0.1, etc.).
MI = {
    "Stucco_Cream": surf((0.74, 0.65, 0.50), "Stucco", 2.0, (0.75, 0.95), 0.25, 0.5, 0.5, nstr=1.4),
    "Stucco_Teal": surf((0.09, 0.32, 0.33), "Stucco", 2.0, (0.7, 0.92), 0.2, 0.5, 0.4, nstr=1.2),
    "Stucco_White": surf((0.84, 0.83, 0.79), "Stucco", 2.0, (0.7, 0.9), 0.2, 0.4, 0.4),
    "Paint_Wall": surf((0.64, 0.61, 0.55), "WallPaint", 2.5, (0.6, 0.8), 0.06, 0.25, 0.12, nstr=0.5),
    "Paint_Door": surf((0.50, 0.47, 0.42), "WallPaint", 1.5, (0.35, 0.55), 0.15, 0.6),
    "Paint_Trim": surf((0.70, 0.68, 0.63), "WallPaint", 1.5, (0.35, 0.55), 0.1, 0.5),
    "Vinyl_Floor": surf((1, 1, 1), "VinylTile", 1.2, (0.22, 0.5), 0.2, 0.6, 0.5, color=True, nstr=0.6),
    "Concrete_Floor": surf((0.40, 0.38, 0.35), "Concrete", 3.0, (0.5, 0.75), 0.2, 0.4, 0.3, nstr=0.4),
    "Concrete_Sidewalk": surf((0.55, 0.54, 0.51), "Concrete", 1.5, (0.7, 0.95), 0.4, 0.7, 0.6, nstr=1.2),
    "Concrete_Curb": surf((0.60, 0.60, 0.58), "Concrete", 1.0, (0.7, 0.95), 0.3, 0.6),
    "Concrete_Pole": surf((0.50, 0.50, 0.48), "Concrete", 1.0, (0.6, 0.9), 0.3, 0.6),
    "Asphalt_Road": surf((0.11, 0.11, 0.115), "Asphalt", 4.0, (0.62, 0.95), 0.5, 0.6, 0.6, nstr=1.3),
    "Asphalt_Lot": surf((0.13, 0.13, 0.13), "Asphalt", 4.0, (0.65, 0.95), 0.5, 0.7, 0.6, nstr=1.3),
    "Ceiling_Tile": surf((0.76, 0.75, 0.72), "CeilingTile", 1.2, (0.85, 1.0), 0.08, 0.3, 0.15),
    "Metal_TBar": surf((0.80, 0.80, 0.78), "WallPaint", 1.0, (0.35, 0.5), 0.05, 0.1),
    "Roof_Membrane": surf((0.45, 0.45, 0.45), "Concrete", 3.0, (0.7, 0.9), 0.4, 0.8),
    "Tile_Barrel": surf((0.42, 0.17, 0.09), "Stucco", 0.6, (0.55, 0.85), 0.35, 0.6),
    "Wood_Counter": surf((1, 1, 1), "Wood", 1.2, (0.3, 0.55), 0.2, 0.3, 0.3, color=True, nstr=0.6),
    "Wood_Neck": surf((0.95, 0.82, 0.70), "Wood", 0.6, (0.3, 0.5), 0.2, 0.2, 0.2, color=True, nstr=0.4),
    "Wood_Door": surf((0.55, 0.48, 0.44), "Wood", 1.2, (0.35, 0.6), 0.2, 0.3, 0.3, color=True, nstr=0.6),
    "Wood_Board": surf((0.95, 0.88, 0.76), "Wood", 1.5, (0.65, 0.9), 0.3, 0.5, 0.4, color=True, nstr=0.8),
    "Laminate_Black": surf((0.025, 0.025, 0.027), "WallPaint", 1.0, (0.28, 0.48), 0.2, 0.4),
    "Laminate_Grey": surf((0.32, 0.32, 0.31), "WallPaint", 1.0, (0.3, 0.5), 0.2, 0.4),
    "Plastic_Black": surf((0.02, 0.02, 0.022), "WallPaint", 0.6, (0.35, 0.55), 0.2, 0.3),
    "Plastic_White": surf((0.75, 0.75, 0.73), "WallPaint", 0.6, (0.3, 0.5), 0.1, 0.3),
    "Plastic_Grey": surf((0.25, 0.26, 0.27), "WallPaint", 0.6, (0.35, 0.55), 0.2, 0.3),
    "Plastic_Case": surf((0.06, 0.06, 0.07), "WallPaint", 0.5, (0.35, 0.55), 0.2, 0.3),
    "Plastic_CaseRed": surf((0.45, 0.04, 0.03), "WallPaint", 0.5, (0.3, 0.5), 0.2, 0.3),
    "Plastic_CaseTeal": surf((0.03, 0.25, 0.26), "WallPaint", 0.5, (0.3, 0.5), 0.2, 0.3),
    "Rubber_Black": surf((0.02, 0.02, 0.02), "Concrete", 0.5, (0.85, 0.95), 0.2, 0.3),
    "Rubber_Mat": surf((0.03, 0.03, 0.03), "Fabric", 0.3, (0.88, 0.98), 0.3, 0.6),
    "Metal_Brushed": surf((0.56, 0.56, 0.58), "BrushedSteel", 0.5, (0.22, 0.45), 0.2, 0.3, 0.2, metal=1.0, nstr=0.5, vault=True),
    "Metal_Chrome": surf((0.80, 0.80, 0.80), "BrushedSteel", 0.5, (0.05, 0.12), 0.05, 0.1, 0.1, metal=1.0, nstr=0.1, vault=True),
    "Metal_Aluminum": surf((0.20, 0.17, 0.14), "BrushedSteel", 0.8, (0.3, 0.45), 0.1, 0.2, 0.2, metal=1.0, nstr=0.2, vault=True),
    "Metal_PaintedGrey": surf((0.30, 0.31, 0.32), "PowderCoat", 0.8, (0.4, 0.6), 0.3, 0.4, 0.3, nstr=0.4, vault=True),
    "Metal_PaintedBlack": surf((0.03, 0.03, 0.032), "PowderCoat", 0.8, (0.4, 0.6), 0.3, 0.4, 0.3, nstr=0.4, vault=True),
    "Metal_Safe": surf((0.05, 0.12, 0.08), "PowderCoat", 0.8, (0.35, 0.55), 0.3, 0.5, 0.3, nstr=0.4, vault=True),
    "Metal_Rack": surf((0.05, 0.12, 0.30), "PowderCoat", 0.8, (0.4, 0.6), 0.3, 0.5, 0.3, nstr=0.4, vault=True),
    "Metal_Copper": surf((0.93, 0.62, 0.52), "BrushedSteel", 0.5, (0.3, 0.5), 0.2, 0.4, 0.2, metal=1.0, vault=True),
    "Fabric_Awning": surf((0.05, 0.24, 0.25), "Fabric", 0.5, (0.85, 1.0), 0.3, 0.5, 0.5, nstr=0.6),
    "Fabric_Velvet": surf((0.012, 0.012, 0.014), "Fabric", 0.2, (0.9, 1.0), 0.2, 0.2),
    "Fabric_Grille": surf((0.03, 0.03, 0.03), "Fabric", 0.1, (0.85, 1.0), 0.2, 0.2, nstr=1.5),
    "Fabric_Seat": surf((0.04, 0.045, 0.06), "Fabric", 0.15, (0.85, 1.0), 0.2, 0.3),
    "Slatwall_White": surf((0.74, 0.73, 0.70), "Slatwall", 1.2, (0.4, 0.6), 0.1, 0.4, 0.2),
    "Pegboard": surf((0.42, 0.33, 0.22), "Slatwall", 0.6, (0.6, 0.8), 0.2, 0.4, 0.2),
    "Guitar_Body": surf((0.35, 0.02, 0.02), "WallPaint", 0.5, (0.08, 0.16), 0.05, 0.1, 0.1),
    "Guitar_Red": surf((0.35, 0.02, 0.02), "WallPaint", 0.5, (0.08, 0.16), 0.05, 0.1, 0.1),
    "Guitar_Black": surf((0.01, 0.01, 0.011), "WallPaint", 0.5, (0.08, 0.16), 0.05, 0.1, 0.1),
    "Guitar_White": surf((0.80, 0.78, 0.72), "WallPaint", 0.5, (0.08, 0.16), 0.05, 0.1, 0.1),
    "Guitar_Teal": surf((0.05, 0.30, 0.30), "WallPaint", 0.5, (0.08, 0.16), 0.05, 0.1, 0.1),
    "Guitar_Sunburst": surf((1.10, 0.75, 0.45), "Wood", 0.8, (0.12, 0.25), 0.2, 0.1, 0.2, color=True, nstr=0.3),
    "Leather_Brown": surf((0.12, 0.06, 0.03), "Fabric", 0.3, (0.5, 0.7), 0.3, 0.4),
    "Paper": surf((0.80, 0.79, 0.75), "WallPaint", 0.5, (0.8, 0.9), 0.1, 0.2),
    "Tape": surf((0.50, 0.40, 0.25), "WallPaint", 0.5, (0.3, 0.45), 0.1, 0.2),
    "Cardboard": surf((0.42, 0.30, 0.18), "Fabric", 1.0, (0.85, 0.95), 0.3, 0.5, 0.3, nstr=0.3),
    "Porcelain_White": surf((0.82, 0.82, 0.80), "WallPaint", 0.5, (0.05, 0.15), 0.05, 0.1),
    "Mirror": surf((0.95, 0.95, 0.95), "BrushedSteel", 1.0, (0.01, 0.03), 0.0, 0.0, 0.0, metal=1.0, nstr=0.0, vault=True),
    "Paint_Red": surf((0.50, 0.03, 0.02), "PowderCoat", 0.5, (0.4, 0.6), 0.2, 0.5, vault=True),
    "Paint_White": surf((0.80, 0.80, 0.78), "Asphalt", 2.0, (0.6, 0.8), 0.3, 0.6),
    "Paint_Yellow": surf((0.62, 0.45, 0.05), "Asphalt", 2.0, (0.6, 0.8), 0.3, 0.6),
    "Paint_Dumpster": surf((0.06, 0.18, 0.08), "PowderCoat", 1.0, (0.45, 0.7), 0.4, 0.8, vault=True),
    "Screen_Off": surf((0.005, 0.005, 0.006), "WallPaint", 1.0, (0.05, 0.1), 0.0, 0.1),
    "Glass_Dark": surf((0.01, 0.01, 0.012), "WallPaint", 1.0, (0.04, 0.08), 0.0, 0.0),
    "Mulch": surf((1, 1, 1), "Mulch", 1.0, (0.8, 0.98), 0.3, 0.4, color=True),
    "Grass": surf((1, 1, 1), "Grass", 2.0, (0.75, 0.95), 0.4, 0.4, 0.7, color=True),
    "PalmTrunk": surf((0.27, 0.22, 0.17), "Stucco", 0.8, (0.8, 0.95), 0.4, 0.6, 0.4, nstr=2.0),
    # Las Palmas
    "Stucco_Coral": surf((0.72, 0.38, 0.28), "Stucco", 2.0, (0.75, 0.95), 0.25, 0.5, 0.5, nstr=1.4),
    "Stucco_Pink": surf((0.76, 0.50, 0.50), "Stucco", 2.0, (0.75, 0.95), 0.25, 0.5, 0.5, nstr=1.4),
    "Stucco_Mint": surf((0.48, 0.66, 0.54), "Stucco", 2.0, (0.75, 0.95), 0.25, 0.5, 0.5, nstr=1.4),
    "Stucco_Peach": surf((0.80, 0.58, 0.42), "Stucco", 2.0, (0.75, 0.95), 0.25, 0.6, 0.6, nstr=1.4),
    "Stucco_Sky": surf((0.48, 0.62, 0.72), "Stucco", 2.0, (0.75, 0.95), 0.25, 0.5, 0.5, nstr=1.4),
    "Fabric_AwningRed": surf((0.40, 0.04, 0.03), "Fabric", 0.5, (0.85, 1.0), 0.3, 0.5, 0.5, nstr=0.6),
    "Fabric_AwningNavy": surf((0.03, 0.06, 0.16), "Fabric", 0.5, (0.85, 1.0), 0.3, 0.5, 0.5, nstr=0.6),
    "Fabric_Tarp": surf((0.03, 0.12, 0.38), "Fabric", 0.6, (0.4, 0.6), 0.2, 0.4, 0.3, nstr=0.8),
    "Fabric_Sandbag": surf((0.38, 0.33, 0.24), "Fabric", 0.3, (0.85, 1.0), 0.3, 0.5),
    "Plywood": surf((1.15, 1.05, 0.85), "Wood", 1.2, (0.7, 0.9), 0.3, 0.6, 0.5, color=True, nstr=0.5),
    "Glass_Storefront": surf((0.015, 0.02, 0.025), "WallPaint", 1.0, (0.03, 0.08), 0.0, 0.0, 0.0, spec=1.0),
    "Glass_Window": surf((0.03, 0.04, 0.05), "WallPaint", 1.0, (0.04, 0.1), 0.0, 0.0, 0.2, spec=1.0),
    "Metal_Shutter": surf((0.45, 0.46, 0.47), "Slatwall", 0.6, (0.35, 0.55), 0.2, 0.6, 0.4, metal=0.6, nstr=1.2),
    "Paint_Interior": surf((0.66, 0.62, 0.55), "WallPaint", 2.0, (0.6, 0.8), 0.05, 0.2, 0.1, nstr=0.4),
    "Paint_Shutter": surf((0.06, 0.24, 0.21), "WallPaint", 1.0, (0.4, 0.6), 0.2, 0.5, 0.3),
    "Paint_Blue": surf((0.04, 0.12, 0.40), "PowderCoat", 0.5, (0.35, 0.55), 0.2, 0.5, vault=True),
    "StopSign": graphic("T_StopSign", 0.0, 0.3, masked=True),
    "Mural_NoSeVende": graphic("T_Mural_NoSeVende", 0.0, 0.85),
    "Mural_Turtle": graphic("T_Mural_Turtle", 0.0, 0.85),
    "Mural_Rebuild": graphic("T_Mural_Rebuild", 0.0, 0.85),
    "Graffiti_1": graphic("T_Graffiti_1", 0.0, 0.5, masked=True),
    "Graffiti_2": graphic("T_Graffiti_2", 0.0, 0.5, masked=True),
    "ChainLink": graphic("T_ChainLink", 0.0, 0.4, masked=True, tint=(0.8, 0.8, 0.78)),
    "Sign_NoTrespass": graphic("T_Sign_NoTrespass", 0.0, 0.5),
    "Foliage_Hedge": surf((0.30, 0.50, 0.26), "Grass", 0.5, (0.7, 0.9), 0.4, 0.4, 0.3, color=True, nstr=1.5),
    "Foliage_Croton": surf((0.95, 0.42, 0.14), "Grass", 0.4, (0.5, 0.75), 0.5, 0.3, 0.3, color=True, nstr=1.5),
    "Glass_Clear": glass(0.10),
    "Glass_Display": glass(0.06, (0.95, 0.98, 0.98)),
    "Glass_Water": glass(0.35, (0.55, 0.75, 0.95), 0.1),
    "Light_Troffer": light_mat((1.0, 0.96, 0.90), 320.0),
    "Light_Emergency": light_mat((1.0, 0.10, 0.05), 90.0),
    "Light_Gold": light_mat((1.0, 0.74, 0.42), 220.0),
    "Metal_Gold": surf((1.0, 0.70, 0.30), "BrushedSteel", 0.5, (0.12, 0.24), 0.08, 0.04, 0.08, metal=1.0, nstr=0.12, vault=True),
    "Fabric_Velvet": surf((0.20, 0.012, 0.022), "Fabric", 0.4, (0.75, 0.95), 0.15, 0.1, 0.2, nstr=0.6),
    "Gem_Ruby": surf((0.50, 0.01, 0.03), "WallPaint", 1.0, (0.02, 0.05), 0.0, 0.0, 0.0, spec=1.0),
    "Gem_Emerald": surf((0.01, 0.32, 0.10), "WallPaint", 1.0, (0.02, 0.05), 0.0, 0.0, 0.0, spec=1.0),
    "Light_Warm": light_mat((1.0, 0.72, 0.42), 160.0),
    "LED_Strip": light_mat((0.95, 0.97, 1.0), 140.0),
    "Light_Street": light_mat((0.55, 0.55, 0.52), 0.4),
    "Sign_Quintero": graphic("T_Sign_Quintero", 0.0, 0.7),
    "Sign_Meridian": graphic("T_Sign_Meridian", 0.0, 0.6),
    "Window_Vinyl": graphic("T_WindowVinyl", 0.0, 0.4, masked=True),
    "Neon_Open": graphic("T_NeonOpen", 420.0, 0.3),
    "Poster_WeBuy": graphic("T_Poster_WeBuy"),
    "Poster_Layaway": graphic("T_Poster_Layaway"),
    "Poster_NoRefunds": graphic("T_Poster_NoRefunds"),
    "Poster_Fight": graphic("T_Poster_Fight"),
    "Screen_Weather": graphic("T_Screen_Weather", 90.0, 0.1),
    "Screen_CCTV": graphic("T_Screen_CCTV", 60.0, 0.1),
    "Mural": graphic("T_Mural_LasPalmas", 0.0, 0.85),
    "StreetSign_Flores": graphic("T_StreetSign_Flores", 0.0, 0.35),
    "StreetSign_8th": graphic("T_StreetSign_8th", 0.0, 0.35),
    "BusStopSign": graphic("T_BusStopSign", 0.0, 0.35),
    "ExitSign": graphic("T_ExitSign", 220.0, 0.3),
    "CorkBoard": graphic("T_CorkBoard", 0.0, 0.85),
    "PalmFrond": graphic("T_PalmFrond", 0.0, 0.65, masked=True, tint=(0.85, 0.9, 0.8)),
    # Port Alamar beyond Las Palmas (BuildCity.py)
    "Curtain_Blue": curtain((0.20, 0.30, 0.38), seed=1.0),
    "Curtain_Green": curtain((0.22, 0.34, 0.30), seed=2.0),
    "Curtain_Silver": curtain((0.44, 0.46, 0.48), (0.62, 0.62, 0.64), seed=3.0, rough=0.08),
    "Curtain_Bronze": curtain((0.30, 0.23, 0.16), (0.12, 0.10, 0.09), seed=4.0),
    "Curtain_Teal": curtain((0.15, 0.32, 0.34), (0.78, 0.78, 0.76), seed=5.0),
    "Curtain_Condo": curtain((0.24, 0.33, 0.36), (0.80, 0.80, 0.78), floor_h=3.2, spandrel=0.3, seed=6.0, blinds=0.6, metal=0.9),
    "Punched_Cream": punched((0.74, 0.65, 0.50), 7.0),
    "Punched_White": punched((0.80, 0.80, 0.77), 8.0, panel=2.5, win_w=0.5),
    "Punched_Grey": punched((0.48, 0.48, 0.47), 9.0, panel=1.8, floor_h=3.6, win_w=0.6, z0=0.3, z1=0.85),
    "Punched_Pink": punched((0.76, 0.52, 0.50), 10.0),
    "Punched_Sand": punched((0.70, 0.60, 0.46), 11.0),
    "Concrete_White": surf((0.62, 0.61, 0.58), "Concrete", 3.0, (0.6, 0.85), 0.15, 0.35, 0.3, nstr=0.4),
    "Concrete_Raw": surf((0.45, 0.44, 0.42), "Concrete", 2.0, (0.75, 0.95), 0.3, 0.6, 0.5),
    "Metal_Fin": surf((0.62, 0.63, 0.64), "BrushedSteel", 1.0, (0.25, 0.4), 0.1, 0.2, 0.2, metal=1.0, nstr=0.3, vault=True),
    "Metal_PanelWhite": surf((0.75, 0.75, 0.74), "PowderCoat", 1.0, (0.3, 0.45), 0.1, 0.2, 0.2, nstr=0.3, vault=True),
    "Rail_Glass": surf((0.10, 0.16, 0.17), "WallPaint", 1.0, (0.03, 0.08), 0.0, 0.0, 0.0, spec=1.0, nstr=0.1),
    "Pool_Water": surf((0.04, 0.32, 0.40), "WallPaint", 1.0, (0.02, 0.05), 0.0, 0.0, 0.0, spec=1.0, nstr=0.2),
    "Pavers": surf((1, 1, 1), "Pavers", 1.0, (0.6, 0.9), 0.3, 0.5, 0.4, color=True, nstr=1.0),
    "Stucco_Lemon": surf((0.80, 0.72, 0.42), "Stucco", 2.0, (0.75, 0.95), 0.25, 0.5, 0.5, nstr=1.4),
    "Stucco_Sand": surf((0.70, 0.60, 0.46), "Stucco", 2.0, (0.75, 0.95), 0.25, 0.5, 0.5, nstr=1.4),
    "Stucco_Lavender": surf((0.62, 0.55, 0.70), "Stucco", 2.0, (0.75, 0.95), 0.25, 0.5, 0.5, nstr=1.4),
    "Shingle_Grey": surf((0.22, 0.22, 0.23), "Asphalt", 0.8, (0.75, 0.95), 0.4, 0.6, 0.5, nstr=1.5),
    "Metal_Roof": surf((0.55, 0.56, 0.57), "Slatwall", 0.6, (0.35, 0.55), 0.2, 0.5, 0.4, metal=0.8, nstr=1.0),
    # Stage 14: yards and streetscape.
    "Wood_Fence": surf((0.62, 0.52, 0.40), "Wood", 1.0, (0.7, 0.9), 0.35, 0.5, 0.4, color=True, nstr=0.9),
    "Bark": surf((0.30, 0.25, 0.20), "Concrete", 0.6, (0.8, 0.95), 0.4, 0.6, 0.3, nstr=1.6),
    "Foliage_Tree": surf((0.20, 0.36, 0.14), "Grass", 0.6, (0.75, 0.95), 0.5, 0.5, 0.4, color=True, nstr=1.8),
    "Foliage_Bougainvillea": surf((0.75, 0.10, 0.42), "Grass", 0.35, (0.6, 0.85), 0.4, 0.3, 0.3, color=True, nstr=1.6),
    "Metal_Iron": surf((0.12, 0.12, 0.12), "Asphalt", 0.5, (0.45, 0.7), 0.3, 0.7, 0.3, metal=0.6, nstr=1.4),
    "Roof_Shingle": surf((0.28, 0.27, 0.26), "Asphalt", 1.0, (0.75, 0.95), 0.3, 0.6, 0.4, nstr=1.4),
    "Wood_Siding": surf((0.80, 0.78, 0.72), "Slatwall", 0.3, (0.5, 0.7), 0.2, 0.5, 0.4, nstr=1.2),
    "Court_Green": surf((0.08, 0.25, 0.15), "Asphalt", 3.0, (0.6, 0.8), 0.2, 0.3, 0.3),
    "Canvas_White": surf((0.82, 0.80, 0.76), "Fabric", 0.5, (0.8, 0.95), 0.1, 0.3),
    "Car_White": car_paint((0.78, 0.78, 0.77)),
    "Car_Silver": car_paint((0.55, 0.56, 0.57), metal=0.7, rough=0.22),
    "Car_Black": car_paint((0.015, 0.015, 0.017), rough=0.1),
    "Car_Red": car_paint((0.45, 0.03, 0.03)),
    "Car_Blue": car_paint((0.03, 0.08, 0.28)),
    "Car_Grey": car_paint((0.18, 0.18, 0.19), metal=0.5, rough=0.22),
    "Car_Sand": car_paint((0.55, 0.48, 0.36)),
    "Car_Teal": car_paint((0.04, 0.24, 0.25)),
    "Car_Taxi": car_paint((0.70, 0.50, 0.03)),
    "Car_Glass": surf((0.01, 0.012, 0.014), "WallPaint", 1.0, (0.03, 0.06), 0.0, 0.0, 0.0, spec=1.0, nstr=0.05),
    "Car_LightFront": surf((0.80, 0.80, 0.78), "WallPaint", 1.0, (0.05, 0.1), 0.0, 0.0, 0.0, spec=1.0),
    "Car_LightRear": surf((0.50, 0.02, 0.02), "WallPaint", 1.0, (0.05, 0.1), 0.0, 0.0, 0.0, spec=1.0),
    "Signal_Red": light_mat((1.0, 0.08, 0.04), 400.0),
    "Signal_Yellow": light_mat((1.0, 0.45, 0.02), 3.0),
    "Signal_Green": light_mat((0.1, 1.0, 0.55), 3.0),
    "Signal_Off": surf((0.02, 0.02, 0.02), "WallPaint", 1.0, (0.1, 0.2), 0.0, 0.0, 0.0),
    "Light_Crown": light_mat((0.75, 0.88, 1.0), 80.0),
    "Water_Bay": dict(kind="water"),
    "Water_Far": dict(kind="waterfar"),
    "Plaque_Delphine": graphic("T_Plaque_Delphine", 0.0, 0.4),
    "Screen_CheeseHole": graphic("T_Screen_CheeseHole", 0.0, 0.85, masked=True),
    "Screen_BreezeBlock": graphic("T_Screen_BreezeBlock", 0.0, 0.9, masked=True),
}


# One graphic instance per Avenida Flores business sign.
try:
    import sys as _sys
    _sys.path.insert(0, os.path.join(ROOT, "Tools", "City"))
    from LasPalmasData import SIGNS as _SIGNS
    for _name in _SIGNS:
        if _name != "StopSign":
            MI[_name] = graphic("T_" + _name, 0.0, 0.55)
    from CityPlan import CITY_SIGNS as _CS
    for _name, (_l, _bg, _fg, _style) in _CS.items():
        MI[_name] = graphic("T_" + _name, {"deco": 40.0, "script": 40.0, "crown": 6.0}.get(_style, 0.0), 0.5)
except ImportError as _e:
    log("Las Palmas sign data missing: %s" % _e)


def make_mi(name, cfg):
    path = "%s/MI_%s" % (MAT_DST, name)
    mi = unreal.load_asset(path) if eal.does_asset_exist(path) else \
        tools.create_asset("MI_" + name, MAT_DST, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, MASTERS[cfg["kind"]])
    for k, v in cfg.items():
        if k == "kind":
            continue
        if isinstance(v, str):
            t = tex(v)
            if t:
                mel.set_material_instance_texture_parameter_value(mi, k, t)
        elif isinstance(v, (tuple, list)):
            mel.set_material_instance_vector_parameter_value(mi, k, unreal.LinearColor(v[0], v[1], v[2], 1.0))
        else:
            mel.set_material_instance_scalar_parameter_value(mi, k, float(v))
    mel.update_material_instance(mi)
    eal.save_loaded_asset(mi)
    return mi


for name, cfg in MI.items():
    make_mi(name, cfg)
log("material instances %d" % len(MI))

# The start-screen brass plate goes dark nickel: no gold anywhere on the title screen.
brass = unreal.load_asset("/Game/Art/VaultStartScreen/Materials/MI_Brass")
if brass:
    mel.set_material_instance_vector_parameter_value(brass, "Tint", unreal.LinearColor(0.30, 0.30, 0.31, 1.0))
    mel.update_material_instance(brass)
    eal.save_loaded_asset(brass)
    log("vault brass plate -> dark nickel")

# ------------------------------------------------------------------ meshes
mesh_dir = os.path.join(SRC, "Meshes")
all_names = sorted(layout["meshes"].keys())
# Incremental import: a mesh is re-imported only when its geometry hash (written by the Blender
# scripts) or, for meshes without one, its .glb modification time changed since the last import,
# or when the asset is missing. Pass -HeistFullImport to re-import everything.
CACHE = os.path.join(ROOT, "Saved", "ImportCache.json")
cache = json.load(open(CACHE)) if os.path.exists(CACHE) and "-HeistFullImport" not in unreal.SystemLibrary.get_command_line() else {}


def mesh_key(n):
    info = layout["meshes"][n]
    if info.get("hash"):
        return info["hash"]
    f = os.path.join(mesh_dir, n + ".glb")
    return "mtime:%d" % int(os.path.getmtime(f)) if os.path.exists(f) else "missing"


def asset_exists(n):
    return eal.does_asset_exist("%s/%s/StaticMeshes/%s" % (MESH_DST, n, n)) or eal.does_asset_exist("%s/%s" % (MESH_DST, n))


names = [n for n in all_names if cache.get(n) != mesh_key(n) or not asset_exists(n)]
log("meshes to import: %d of %d (unchanged skipped)" % (len(names), len(all_names)))
tasks = import_files([os.path.join(mesh_dir, n + ".glb") for n in names], MESH_DST) if names else []

physics_meshes = {i["mesh"] for i in layout["instances"] if i.get("physics")}
# The subsystem is not available in every commandlet; the older library has the same calls.
sm_sub = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.EditorStaticMeshLibrary
missing_slots = set()
for n in names:
    path = "%s/%s/StaticMeshes/%s" % (MESH_DST, n, n)
    mesh = unreal.load_asset(path)
    if not mesh:
        # Interchange may place it directly in the destination folder.
        mesh = unreal.load_asset("%s/%s" % (MESH_DST, n))
    if not mesh:
        log("ERROR mesh not imported " + n)
        continue
    nanite = mesh.get_editor_property("nanite_settings")
    if nanite.enabled:
        nanite.enabled = False
        mesh.set_editor_property("nanite_settings", nanite)
    for i, slot in enumerate(mesh.static_materials):
        sname = str(slot.material_slot_name)
        mi = unreal.load_asset("%s/MI_%s" % (MAT_DST, sname))
        if mi:
            mesh.set_material(i, mi)
        else:
            missing_slots.add(sname)
    # Collision: boxes for physics props, the render mesh itself for static geometry.
    body = mesh.get_editor_property("body_setup")
    if n in physics_meshes or n.startswith("SM_Car_"):
        sm_sub.remove_collisions(mesh)
        sm_sub.add_simple_collisions(mesh, unreal.ScriptingCollisionShapeType.BOX)
        if body:
            body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_DEFAULT)
    elif body:
        body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    # Distance fields: sharper for the big architectural pieces (sky occlusion indoors).
    try:
        bs = sm_sub.get_lod_build_settings(mesh, 0)
        flat = n.startswith(("SM_City_Marks", "SM_City_Water", "SM_City_FarLand", "SM_Car_", "SM_City_Island", "SM_City_Causeway"))
        bs.set_editor_property("distance_field_resolution_scale", 3.0 if n in ("SM_PawnShop_Shell", "SM_Lot_Ground", "SM_PawnShop_Ceiling") else (0.0 if flat else 1.0))
        sm_sub.set_lod_build_settings(mesh, 0, bs)
    except Exception as e:  # noqa: BLE001
        log("build settings %s: %s" % (n, e))
    # LODs for anything detailed enough to benefit.
    if layout["meshes"][n]["tris"] > 1500 and n not in ("SM_PawnShop_Shell", "SM_Lot_Ground") and not n.startswith(("SM_City_Ground", "SM_City_Marks", "SM_LP_Ground")):
        opts = unreal.EditorScriptingMeshReductionOptions()
        opts.set_editor_property("auto_compute_lod_screen_size", False)
        opts.set_editor_property("reduction_settings", [
            unreal.EditorScriptingMeshReductionSettings(1.0, 1.0),
            unreal.EditorScriptingMeshReductionSettings(0.45, 0.35),
            unreal.EditorScriptingMeshReductionSettings(0.18, 0.12)])
        if hasattr(sm_sub, "set_lods_with_notification"):
            sm_sub.set_lods_with_notification(mesh, opts, True)
        else:
            sm_sub.set_lods(mesh, opts)
    eal.save_loaded_asset(mesh)

# Remove the throwaway materials glTF import created next to each mesh.
removed = 0
for n in names:
    folder = "%s/%s/Materials" % (MESH_DST, n)
    if eal.does_directory_exist(folder):
        eal.delete_directory(folder)
        removed += 1
log("meshes %d imported, %d temp material folders removed, missing slots: %s" % (len(names), removed, sorted(missing_slots)))
for n in names:
    if asset_exists(n):
        cache[n] = mesh_key(n)
os.makedirs(os.path.dirname(CACHE), exist_ok=True)
json.dump(cache, open(CACHE, "w"), indent=0)

# Axis probe: tells BuildPortAlamar.py how glTF import mapped Blender axes.
shell = unreal.load_asset("%s/SM_PawnShop_Shell/StaticMeshes/SM_PawnShop_Shell" % MESH_DST) or unreal.load_asset("%s/SM_PawnShop_Shell" % MESH_DST)
if shell:
    b = shell.get_bounding_box()
    log("AXIS shell bounds min=(%.0f, %.0f, %.0f) max=(%.0f, %.0f, %.0f)" % (b.min.x, b.min.y, b.min.z, b.max.x, b.max.y, b.max.z))
log("IMPORT_DONE")
