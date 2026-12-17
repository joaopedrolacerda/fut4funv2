"""Import individualized human athletes, PBR materials, hair meshes and football animations into Unreal Engine 5.9."""
from pathlib import Path
import traceback
import unreal as u

ROOT = "/Game/Fut4Fun/"
BASE = Path(__file__).resolve().parent
LIB = u.EditorAssetLibrary
ASSETS = u.AssetToolsHelpers.get_asset_tools()
MAT = u.MaterialEditingLibrary
FAILED = []


def run(label, fn, *args):
    try:
        fn(*args)
        u.log("Fut4Fun Realism OK: " + label)
    except Exception:
        FAILED.append(label)
        u.log_error("Fut4Fun Realism FAILED: " + label + "\n" + traceback.format_exc())


def required(val, label):
    if not val:
        raise RuntimeError(f"Missing required asset/object: {label}")
    return val


def ensure_folder(path):
    if not LIB.does_directory_exist(path):
        LIB.make_directory(path)


def create_or_load(pkg_path, cls, factory, configure=None, rebuild=False):
    if LIB.does_asset_exist(pkg_path):
        obj = required(LIB.load_asset(pkg_path), pkg_path)
        if not isinstance(obj, cls):
            raise TypeError(f"{pkg_path} exists with unexpected type {type(obj)}")
        if rebuild and configure:
            configure(obj)
            required(LIB.save_loaded_asset(obj, False), pkg_path)
        return obj
    folder, name = pkg_path.rsplit("/", 1)
    ensure_folder(folder)
    obj = required(ASSETS.create_asset(name, folder, cls, factory), pkg_path)
    if configure:
        configure(obj)
    required(LIB.save_loaded_asset(obj, False), pkg_path)
    return obj


def import_textures():
    tex_src = BASE / "Sources" / "Textures"
    dest = ROOT + "Textures"
    ensure_folder(dest)
    tasks = []
    for src in sorted(tex_src.glob("T_Fut_*.png")):
        if LIB.does_asset_exist(dest + "/" + src.stem):
            continue
        task = u.AssetImportTask()
        task.set_editor_property("filename", str(src))
        task.set_editor_property("destination_path", dest)
        task.set_editor_property("automated", True)
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("save", True)
        tasks.append(task)
    if tasks:
        ASSETS.import_asset_tasks(tasks)
    for task in tasks:
        paths = list(task.get_editor_property("imported_object_paths"))
        required(paths, task.get_editor_property("filename"))
        for p in paths:
            tex = required(LIB.load_asset(p), p)
            name = tex.get_name()
            changed = False
            if name.endswith("_N"):
                tex.set_editor_property("compression_settings", u.TextureCompressionSettings.TC_NORMALMAP)
                tex.set_editor_property("srgb", False)
                changed = True
            elif name.endswith("_ORM"):
                tex.set_editor_property("compression_settings", u.TextureCompressionSettings.TC_MASKS)
                tex.set_editor_property("srgb", False)
                changed = True
            elif name == "T_Fut_Digits":
                tex.set_editor_property("address_x", u.TextureAddress.TA_CLAMP)
                tex.set_editor_property("address_y", u.TextureAddress.TA_CLAMP)
                tex.set_editor_property("srgb", False)
                tex.set_editor_property("mip_gen_settings", u.TextureMipGenSettings.TMGS_NO_MIPMAPS)
                changed = True
            if changed:
                required(LIB.save_loaded_asset(tex, False), p)


def build_eye_material(mat):
    MAT.delete_all_material_expressions(mat)
    mat.set_editor_property("used_with_skeletal_mesh", True)

    def node(cls, x, y, **props):
        obj = required(MAT.create_material_expression(mat, cls, x, y), str(cls))
        for k, v in props.items():
            obj.set_editor_property(k, v)
        return obj

    def link(src, out_pin, dst, in_pin):
        required(MAT.connect_material_expressions(src, out_pin, dst, in_pin), f"{out_pin}->{in_pin}")

    def out(src, out_pin, prop):
        required(MAT.connect_material_property(src, out_pin, getattr(u.MaterialProperty, "MP_" + prop)), prop)

    albedo = node(
        u.MaterialExpressionTextureSampleParameter2D, -1000, -400,
        parameter_name="Albedo",
        texture=required(LIB.load_asset(ROOT + "Textures/T_Fut_Eye_Albedo"), "T_Fut_Eye_Albedo"),
        sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR,
    )
    white = node(u.MaterialExpressionConstant3Vector, -1000, -150, constant=u.LinearColor(1, 1, 1, 1))
    tint = node(u.MaterialExpressionVectorParameter, -1000, 40, parameter_name="Tint",
                default_value=u.LinearColor(0.35, 0.22, 0.12, 1))
    iris_tint = node(u.MaterialExpressionLinearInterpolate, -620, -120)
    link(white, "", iris_tint, "A")
    link(tint, "", iris_tint, "B")
    link(albedo, "A", iris_tint, "Alpha")

    color = node(u.MaterialExpressionMultiply, -320, -280)
    link(albedo, "", color, "A")
    link(iris_tint, "", color, "B")
    out(color, "", "BASE_COLOR")

    orm = node(
        u.MaterialExpressionTextureSampleParameter2D, -1000, 260,
        parameter_name="ORM",
        texture=required(LIB.load_asset(ROOT + "Textures/T_Fut_Eye_ORM"), "T_Fut_Eye_ORM"),
        sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS,
    )
    rough = node(u.MaterialExpressionScalarParameter, -620, 320, parameter_name="Roughness", default_value=0.08)
    rough_mul = node(u.MaterialExpressionMultiply, -320, 300)
    link(orm, "G", rough_mul, "A")
    link(rough, "", rough_mul, "B")
    out(orm, "R", "AMBIENT_OCCLUSION")
    out(rough_mul, "", "ROUGHNESS")
    out(node(u.MaterialExpressionScalarParameter, -320, 460, parameter_name="Specular", default_value=0.72), "", "SPECULAR")

    nrm = node(
        u.MaterialExpressionTextureSampleParameter2D, -620, 580,
        parameter_name="Normal",
        texture=required(LIB.load_asset(ROOT + "Textures/T_Fut_Eye_N"), "T_Fut_Eye_N"),
        sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL,
    )
    out(nrm, "", "NORMAL")
    MAT.recompile_material(mat)


def build_kit_material(mat):
    MAT.delete_all_material_expressions(mat)
    mat.set_editor_property("used_with_skeletal_mesh", True)
    mat.set_editor_property("used_with_static_mesh", True)
    mat.set_editor_property("two_sided", True)

    def node(cls, x, y, **props):
        obj = required(MAT.create_material_expression(mat, cls, x, y), str(cls))
        for k, v in props.items():
            obj.set_editor_property(k, v)
        return obj

    def link(src, out_pin, dst, in_pin):
        required(MAT.connect_material_expressions(src, out_pin, dst, in_pin), f"{out_pin}->{in_pin}")

    def out(src, out_pin, prop):
        required(MAT.connect_material_property(src, out_pin, getattr(u.MaterialProperty, "MP_" + prop)), prop)

    uv0 = node(u.MaterialExpressionTextureCoordinate, -1600, -500, coordinate_index=0)
    uv1 = node(u.MaterialExpressionTextureCoordinate, -1600, -100, coordinate_index=1)
    tex_scale = node(u.MaterialExpressionScalarParameter, -1600, 320, parameter_name="TexScale", default_value=18.0)
    uv_tiled = node(u.MaterialExpressionMultiply, -1350, 280)
    link(uv0, "", uv_tiled, "A")
    link(tex_scale, "", uv_tiled, "B")

    # Kit primary vs accent blend based on UV0.x (0.16 base vs 0.50 accent trim)
    team_col = node(u.MaterialExpressionVectorParameter, -1200, -760, parameter_name="TeamColor",
                    default_value=u.LinearColor(0.08, 0.34, 0.95, 1))
    accent_col = node(u.MaterialExpressionVectorParameter, -1200, -580, parameter_name="AccentColor",
                      default_value=u.LinearColor(0.95, 0.80, 0.25, 1))
    num_col = node(u.MaterialExpressionVectorParameter, -1200, -400, parameter_name="NumberColor",
                   default_value=u.LinearColor(0.96, 0.97, 0.99, 1))

    zone_custom = node(u.MaterialExpressionCustom, -940, -640)
    zone_custom.set_editor_property("output_type", u.CustomMaterialOutputType.CMOT_FLOAT1)
    zone_custom.set_editor_property("description", "ZoneMask")
    zone_custom.set_editor_property("code", "return saturate((UV0.x - 0.30) * 12.0);")
    inp_uv0 = u.CustomInput()
    inp_uv0.set_editor_property("input_name", "UV0")
    zone_custom.set_editor_property("inputs", [inp_uv0])
    link(uv0, "", zone_custom, "UV0")

    base_cloth = node(u.MaterialExpressionLinearInterpolate, -700, -660)
    link(team_col, "", base_cloth, "A")
    link(accent_col, "", base_cloth, "B")
    link(zone_custom, "", base_cloth, "Alpha")

    # Digit UV + mask via Custom HLSL expression
    tens = node(u.MaterialExpressionScalarParameter, -1350, -200, parameter_name="Tens", default_value=10.0)
    ones = node(u.MaterialExpressionScalarParameter, -1350, -100, parameter_name="Ones", default_value=7.0)
    show_num = node(u.MaterialExpressionScalarParameter, -1350, 0, parameter_name="ShowNumber", default_value=1.0)

    digit_custom = node(u.MaterialExpressionCustom, -1050, -140)
    digit_custom.set_editor_property("output_type", u.CustomMaterialOutputType.CMOT_FLOAT3)
    digit_custom.set_editor_property("description", "DigitUVMask")
    digit_custom.set_editor_property("code", (
        "if (Show < 0.5) return float3(0.95, 0.5, 0.0);\n"
        "float u = UV1.x;\n"
        "float v = UV1.y;\n"
        "if (v <= 0.08 || v >= 0.92 || u <= 0.06 || u >= 0.94) return float3(0.95, 0.5, 0.0);\n"
        "float vn = saturate((v - 0.10) / 0.80);\n"
        "bool two = (Tens >= 0.0 && Tens < 9.5);\n"
        "float digit = Ones;\n"
        "float un = 0.0;\n"
        "if (two) {\n"
        "    if (u < 0.50) { digit = Tens; un = (u - 0.06) / 0.43; }\n"
        "    else { digit = Ones; un = (u - 0.51) / 0.43; }\n"
        "} else {\n"
        "    un = (u - 0.25) / 0.50;\n"
        "}\n"
        "if (un <= 0.02 || un >= 0.98) return float3(0.95, 0.5, 0.0);\n"
        "float d = clamp(floor(digit + 0.5), 0.0, 9.0);\n"
        "return float3((d + un) / 16.0, vn, 1.0);\n"
    ))
    custom_inputs = []
    for nm in ("UV1", "Tens", "Ones", "Show"):
        ci = u.CustomInput()
        ci.set_editor_property("input_name", nm)
        custom_inputs.append(ci)
    digit_custom.set_editor_property("inputs", custom_inputs)
    link(uv1, "", digit_custom, "UV1")
    link(tens, "", digit_custom, "Tens")
    link(ones, "", digit_custom, "Ones")
    link(show_num, "", digit_custom, "Show")

    uv_mask = node(u.MaterialExpressionComponentMask, -820, -220, r=True, g=True, b=False, a=False)
    valid_mask = node(u.MaterialExpressionComponentMask, -820, -60, r=False, g=False, b=True, a=False)
    link(digit_custom, "", uv_mask, "")
    link(digit_custom, "", valid_mask, "")

    digits_tex = node(
        u.MaterialExpressionTextureSampleParameter2D, -640, -260,
        parameter_name="Digits",
        texture=required(LIB.load_asset(ROOT + "Textures/T_Fut_Digits"), "T_Fut_Digits"),
        sampler_type=u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR,
    )
    link(uv_mask, "", digits_tex, "UVs")

    digit_alpha = node(u.MaterialExpressionMultiply, -420, -200)
    link(digits_tex, "R", digit_alpha, "A")
    link(valid_mask, "", digit_alpha, "B")

    final_col = node(u.MaterialExpressionLinearInterpolate, -220, -480)
    pattern = node(u.MaterialExpressionCustom, -470, -830)
    pattern.set_editor_property("output_type", u.CustomMaterialOutputType.CMOT_FLOAT3)
    pattern.set_editor_property("description", "Jersey panels and club shield")
    pattern.set_editor_property("code", """
        if (Jersey < 0.5) return Cloth.rgb;
        float x = frac(Coord.x) - 0.5;
        float y = Coord.y;
        float side = abs(x);
        float aa = max(0.001, fwidth(x));
        float seam = side - (0.164 - 0.046 * y);
        float shoulder = y + side * 0.74;
        float3 fabric = Team.rgb * (0.94 - 0.49 * smoothstep(0.38, 1.0, y));
        float rib = abs(frac(x * 36.0) - 0.5);
        fabric *= 1.0 - 0.22 * (1.0 - smoothstep(0.02,0.10,rib)) * saturate(1.0-aa*45.0);
        float panel = max(smoothstep(-aa,aa,seam),1.0-smoothstep(0.23,0.25,shoulder));
        fabric = lerp(fabric, Team.rgb * 0.26, panel);
        float edge = min(abs(seam),abs(shoulder - 0.25));
        fabric = lerp(fabric, Trim.rgb, 1.0-smoothstep(0.002,0.003+aa,edge));
        if (Coord.x < 1.0) {
            float2 p = float2(x-0.081,(y-0.35)*0.54);
            float shield = max(abs(p.x)-0.029, max(-p.y-0.028,p.y+abs(p.x)*0.58-0.038));
            float3 badge = lerp(Trim.rgb,Team.rgb*0.10,1.0-smoothstep(-0.006,-0.003,shield));
            badge = lerp(badge,Trim.rgb,1.0-smoothstep(0.013,0.016,abs(p.x)+abs(p.y)));
            fabric = lerp(fabric,badge,1.0-smoothstep(-aa,aa,shield));
        }
        return fabric;
    """)
    sources = {"Coord": uv0, "Team": team_col, "Trim": accent_col, "Cloth": base_cloth, "Jersey": show_num}
    pins = []
    for name in sources:
        pin = u.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    pattern.set_editor_property("inputs", pins)
    for name, source in sources.items():
        link(source, "", pattern, name)
    link(pattern, "", final_col, "A")
    link(num_col, "", final_col, "B")
    link(digit_alpha, "", final_col, "Alpha")
    out(final_col, "", "BASE_COLOR")

    orm = node(
        u.MaterialExpressionTextureSampleParameter2D, -980, 260,
        parameter_name="ORM",
        texture=required(LIB.load_asset(ROOT + "Textures/T_Fut_Fabric_ORM"), "T_Fut_Fabric_ORM"),
        sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS,
    )
    link(uv_tiled, "", orm, "UVs")
    out(orm, "R", "AMBIENT_OCCLUSION")

    rough_param = node(u.MaterialExpressionScalarParameter, -980, 440, parameter_name="Roughness", default_value=0.80)
    rough_mul = node(u.MaterialExpressionMultiply, -640, 320)
    link(orm, "G", rough_mul, "A")
    link(rough_param, "", rough_mul, "B")
    out(rough_mul, "", "ROUGHNESS")

    metal_param = node(u.MaterialExpressionScalarParameter, -980, 560, parameter_name="Metallic", default_value=0.0)
    metal_mul = node(u.MaterialExpressionMultiply, -640, 500)
    link(orm, "B", metal_mul, "A")
    link(metal_param, "", metal_mul, "B")
    out(metal_mul, "", "METALLIC")

    out(node(u.MaterialExpressionScalarParameter, -420, 560, parameter_name="Specular", default_value=0.38), "", "SPECULAR")

    nrm = node(
        u.MaterialExpressionTextureSampleParameter2D, -980, 720,
        parameter_name="Normal",
        texture=required(LIB.load_asset(ROOT + "Textures/T_Fut_Fabric_N"), "T_Fut_Fabric_N"),
        sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL,
    )
    link(uv_tiled, "", nrm, "UVs")
    out(nrm, "", "NORMAL")
    MAT.recompile_material(mat)


def set_mi(mi, parent, scalars=None, vectors=None, textures=None):
    MAT.set_material_instance_parent(mi, parent)
    for k, v in (scalars or {}).items():
        MAT.set_material_instance_scalar_parameter_value(mi, k, float(v))
    for k, v in (vectors or {}).items():
        MAT.set_material_instance_vector_parameter_value(mi, k, v)
    for k, tex_path in (textures or {}).items():
        tex = required(LIB.load_asset(tex_path), tex_path)
        MAT.set_material_instance_texture_parameter_value(mi, k, tex)
    MAT.update_material_instance(mi)


def setup_materials():
    m_skin = required(LIB.load_asset(ROOT + "Materials/M_FutSkin"), "M_FutSkin")
    m_surface = required(LIB.load_asset(ROOT + "Materials/M_FutSurface"), "M_FutSurface")
    if not m_surface.get_editor_property("used_with_skeletal_mesh"):
        m_surface.set_editor_property("used_with_skeletal_mesh", True)
        MAT.recompile_material(m_surface)
        LIB.save_loaded_asset(m_surface, False)

    m_eye = create_or_load(ROOT + "Materials/M_FutEye", u.Material, u.MaterialFactoryNew(), build_eye_material, rebuild=False)
    m_kit = create_or_load(ROOT + "Materials/M_FutKit", u.Material, u.MaterialFactoryNew(), build_kit_material, rebuild=False)
    if not m_kit.get_editor_property("two_sided"):
        m_kit.set_editor_property("two_sided", True)
        MAT.recompile_material(m_kit)
        required(LIB.save_loaded_asset(m_kit, False), "M_FutKit two_sided")

    instances = {
        "MI_Fut_Skin": (m_skin,
            {"Roughness": 0.72, "Specular": 0.28, "SSSMask": 0.85},
            {"Tint": u.LinearColor(0.50, 0.25, 0.14, 1.0)},
            {"Albedo": ROOT + "Textures/T_Fut_Skin_Albedo", "Normal": ROOT + "Textures/T_Fut_Skin_N", "ORM": ROOT + "Textures/T_Fut_Skin_ORM"}),
        "MI_Fut_Eye": (m_eye,
            {"Roughness": 0.08, "Specular": 0.72},
            {"Tint": u.LinearColor(0.35, 0.22, 0.12, 1.0)},
            {}),
        "MI_Fut_Mouth": (m_surface,
            {"Roughness": 0.32, "Specular": 0.55},
            {"Tint": u.LinearColor(0.42, 0.18, 0.18, 1.0)},
            {}),
        "MI_Fut_Hair": (m_surface,
            {"Roughness": 0.44, "Anisotropy": 0.72, "Specular": 0.45},
            {"Tint": u.LinearColor(0.03, 0.025, 0.02, 1.0)},
            {"Albedo": ROOT + "Textures/T_Fut_Hair_Albedo", "Normal": ROOT + "Textures/T_Fut_Hair_N", "ORM": ROOT + "Textures/T_Fut_Hair_ORM"}),
        "MI_Fut_Jersey": (m_kit,
            {"ShowNumber": 1.0, "Tens": 10.0, "Ones": 9.0, "TexScale": 18.0, "Roughness": 0.82, "Specular": 0.35},
            {"TeamColor": u.LinearColor(0.02, 0.24, 0.95, 1.0), "AccentColor": u.LinearColor(0.95, 0.82, 0.28, 1.0)},
            {}),
        "MI_Fut_Shorts": (m_kit,
            {"ShowNumber": 0.0, "TexScale": 16.0, "Roughness": 0.80, "Specular": 0.35},
            {"TeamColor": u.LinearColor(0.035, 0.055, 0.10, 1.0), "AccentColor": u.LinearColor(0.95, 0.82, 0.28, 1.0)},
            {}),
        "MI_Fut_Socks": (m_kit,
            {"ShowNumber": 0.0, "TexScale": 18.0, "Roughness": 0.84, "Specular": 0.30},
            {"TeamColor": u.LinearColor(0.84, 0.86, 0.90, 1.0), "AccentColor": u.LinearColor(0.95, 0.82, 0.28, 1.0)},
            {}),
        "MI_Fut_Boots": (m_kit,
            {"ShowNumber": 0.0, "TexScale": 4.0, "Roughness": 0.34, "Specular": 0.58},
            {"TeamColor": u.LinearColor(0.04, 0.05, 0.07, 1.0), "AccentColor": u.LinearColor(0.95, 0.82, 0.28, 1.0)},
            {"Normal": ROOT + "Textures/T_Fut_Boots_N", "ORM": ROOT + "Textures/T_Fut_Boots_ORM"}),
        "MI_Fut_Accessory": (m_kit,
            {"ShowNumber": 0.0, "TexScale": 6.0, "Roughness": 0.45, "Specular": 0.48},
            {"TeamColor": u.LinearColor(0.95, 0.82, 0.28, 1.0), "AccentColor": u.LinearColor(0.95, 0.82, 0.28, 1.0)},
            {}),
    }
    mi_map = {}
    for mi_name, (parent, sc, vec, tx) in instances.items():
        mi = create_or_load(
            ROOT + "Materials/" + mi_name,
            u.MaterialInstanceConstant,
            u.MaterialInstanceConstantFactoryNew(),
            lambda m, p=parent, s=sc, v=vec, t=tx: set_mi(m, p, s, v, t),
            rebuild=False,
        )
        if mi_name == "MI_Fut_Skin":
            set_mi(mi, parent, sc, vec, tx)
            required(LIB.save_loaded_asset(mi, False), mi_name)
        mi_map[mi_name] = mi
    return mi_map


SLOT_TO_MI = {
    "Skin": "MI_Fut_Skin",
    "Eye": "MI_Fut_Eye",
    "Mouth": "MI_Fut_Mouth",
    "Hair": "MI_Fut_Hair",
    "KitJersey": "MI_Fut_Jersey",
    "KitShorts": "MI_Fut_Shorts",
    "KitSocks": "MI_Fut_Socks",
    "Boots": "MI_Fut_Boots",
    "Accessory": "MI_Fut_Accessory",
}


def import_characters(refresh=False):
    skeleton = required(LIB.load_asset("/Game/Characters/Mannequins/Meshes/SK_Mannequin"), "SK_Mannequin")
    char_dest = ROOT + "Characters"
    hair_dest = ROOT + "Characters/Hair"
    ensure_folder(char_dest)
    ensure_folder(hair_dest)

    src_dir = BASE / "Sources" / "Meshes" / "Players"
    skm_tasks = []
    for src in sorted(src_dir.glob("SKM_Fut_*.fbx")):
        if not refresh and LIB.does_asset_exist(char_dest + "/" + src.stem):
            continue
        ui = u.FbxImportUI()
        ui.set_editor_property("import_mesh", True)
        ui.set_editor_property("import_as_skeletal", True)
        ui.set_editor_property("import_animations", False)
        ui.set_editor_property("import_materials", False)
        ui.set_editor_property("import_textures", False)
        ui.set_editor_property("skeleton", skeleton)
        ui.set_editor_property("mesh_type_to_import", u.FBXImportType.FBXIT_SKELETAL_MESH)
        sk_data = ui.get_editor_property("skeletal_mesh_import_data")
        sk_data.set_editor_property("import_morph_targets", False)
        sk_data.set_editor_property("update_skeleton_reference_pose", False)
        sk_data.set_editor_property("use_t0_as_ref_pose", False)
        task = u.AssetImportTask()
        task.set_editor_property("filename", str(src))
        task.set_editor_property("destination_path", char_dest)
        task.set_editor_property("automated", True)
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("save", True)
        task.set_editor_property("options", ui)
        skm_tasks.append(task)
    if skm_tasks:
        ASSETS.import_asset_tasks(skm_tasks)

    loaded_mis = {k: required(LIB.load_asset(ROOT + "Materials/" + k), k) for k in set(SLOT_TO_MI.values())}
    for src in sorted(src_dir.glob("SKM_Fut_*.fbx")):
        p = char_dest + "/" + src.stem
        mesh = required(LIB.load_asset(p), p)
        if not isinstance(mesh, u.SkeletalMesh):
            continue
        mats = list(mesh.get_editor_property("materials"))
        for slot in mats:
            sname = str(slot.get_editor_property("material_slot_name"))
            matched = next((mi for prefix, mi in SLOT_TO_MI.items() if prefix in sname), None)
            if matched:
                slot.set_editor_property("material_interface", loaded_mis[matched])
        mesh.set_editor_property("materials", mats)
        required(LIB.save_loaded_asset(mesh, False), p)

    sm_tasks = []
    for src in sorted(src_dir.glob("SM_Fut_Hair_*.fbx")):
        if not refresh and LIB.does_asset_exist(hair_dest + "/" + src.stem):
            continue
        ui = u.FbxImportUI()
        ui.set_editor_property("import_mesh", True)
        ui.set_editor_property("import_as_skeletal", False)
        ui.set_editor_property("import_animations", False)
        ui.set_editor_property("import_materials", False)
        ui.set_editor_property("import_textures", False)
        ui.set_editor_property("mesh_type_to_import", u.FBXImportType.FBXIT_STATIC_MESH)
        task = u.AssetImportTask()
        task.set_editor_property("filename", str(src))
        task.set_editor_property("destination_path", hair_dest)
        task.set_editor_property("automated", True)
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("save", True)
        task.set_editor_property("options", ui)
        sm_tasks.append(task)
    if sm_tasks:
        ASSETS.import_asset_tasks(sm_tasks)
    for src in sorted(src_dir.glob("SM_Fut_Hair_*.fbx")):
        p = hair_dest + "/" + src.stem
        sm = required(LIB.load_asset(p), p)
        if isinstance(sm, u.StaticMesh):
            sm.set_material(0, loaded_mis["MI_Fut_Hair"])
            required(LIB.save_loaded_asset(sm, False), p)


def import_animations():
    skeleton = required(LIB.load_asset("/Game/Characters/Mannequins/Meshes/SK_Mannequin"), "SK_Mannequin")
    anim_dest = ROOT + "Animations"
    ensure_folder(anim_dest)
    src_dir = BASE / "Sources" / "Animations"

    tasks = []
    for src in sorted(src_dir.glob("AS_Fut_*.fbx")):
        if LIB.does_asset_exist(anim_dest + "/" + src.stem):
            continue
        ui = u.FbxImportUI()
        ui.set_editor_property("import_mesh", False)
        ui.set_editor_property("import_as_skeletal", False)
        ui.set_editor_property("import_animations", True)
        ui.set_editor_property("import_materials", False)
        ui.set_editor_property("import_textures", False)
        ui.set_editor_property("skeleton", skeleton)
        ui.set_editor_property("mesh_type_to_import", u.FBXImportType.FBXIT_ANIMATION)
        ui.set_editor_property("automated_import_should_detect_type", False)
        anim_data = ui.get_editor_property("anim_sequence_import_data")
        anim_data.set_editor_property("animation_length", u.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
        task = u.AssetImportTask()
        task.set_editor_property("filename", str(src))
        task.set_editor_property("destination_path", anim_dest)
        task.set_editor_property("automated", True)
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("save", True)
        task.set_editor_property("options", ui)
        tasks.append(task)
    if tasks:
        ASSETS.import_asset_tasks(tasks)
    for task in tasks:
        required(list(task.get_editor_property("imported_object_paths")), task.get_editor_property("filename"))

    # Configure BS_Fut_Locomotion BlendSpace via UBlendSpaceController
    def configure_bs(bs):
        ctrl = bs.get_controller()
        ctrl.open_bracket(u.Text("Configure BS_Fut_Locomotion"), False, False)
        try:
            ctrl.clear_samples(False, False)
            p_dir = u.BlendParameter()
            p_dir.set_editor_property("display_name", "Direction")
            p_dir.set_editor_property("min", -180.0)
            p_dir.set_editor_property("max", 180.0)
            p_dir.set_editor_property("grid_num", 4)
            p_spd = u.BlendParameter()
            p_spd.set_editor_property("display_name", "Speed")
            p_spd.set_editor_property("min", 0.0)
            p_spd.set_editor_property("max", 1140.0)
            p_spd.set_editor_property("grid_num", 4)
            ctrl.set_axis_parameter(0, p_dir, False, False)
            ctrl.set_axis_parameter(1, p_spd, False, False)
            samples = [
                ("AS_Fut_Idle", 0.0, 0.0),
                ("AS_Fut_Idle", -180.0, 0.0),
                ("AS_Fut_Idle", 180.0, 0.0),
                ("AS_Fut_Walk_Fwd", 0.0, 260.0),
                ("AS_Fut_Jog_Fwd", 0.0, 580.0),
                ("AS_Fut_Jog_Left", -90.0, 580.0),
                ("AS_Fut_Jog_Right", 90.0, 580.0),
                ("AS_Fut_Jog_Bwd", -180.0, 580.0),
                ("AS_Fut_Jog_Bwd", 180.0, 580.0),
                ("AS_Fut_Sprint_Fwd", 0.0, 1140.0),
                ("AS_Fut_Sprint_Fwd", -90.0, 1140.0),
                ("AS_Fut_Sprint_Fwd", 90.0, 1140.0),
            ]
            for clip_name, dir_val, spd_val in samples:
                seq = required(LIB.load_asset(anim_dest + "/" + clip_name), clip_name)
                idx = ctrl.add_animation_sample(seq, u.Vector(dir_val, spd_val, 0.0), False, False)
                if idx < 0:
                    raise RuntimeError(f"Failed adding BlendSpace sample {clip_name} ({dir_val}, {spd_val})")
        finally:
            ctrl.close_bracket(False)

    bs_factory = u.BlendSpaceFactoryNew()
    bs_factory.set_editor_property("target_skeleton", skeleton)
    create_or_load(anim_dest + "/BS_Fut_Locomotion", u.BlendSpace, bs_factory, configure_bs, rebuild=True)


def upgrade_inputs():
    imc = LIB.load_asset(ROOT + "Input/IMC_Fut")
    ia_cam = LIB.load_asset(ROOT + "Input/IA_Camera")
    if imc and ia_cam:
        dkm = imc.get_editor_property("default_key_mappings")
        mappings = list(dkm.get_editor_property("mappings"))
        has_cam_pad = any(
            m.get_editor_property("action") == ia_cam
            and str(m.get_editor_property("key").get_editor_property("key_name")) == "Gamepad_FaceButton_Top"
            for m in mappings
        )
        if not has_cam_pad:
            k = u.Key()
            k.set_editor_property("key_name", "Gamepad_FaceButton_Top")
            imc.map_key(ia_cam, k)
            LIB.save_loaded_asset(imc, False)


if "-RefreshPlayers" in u.SystemLibrary.get_command_line():
    create_or_load(ROOT + "Materials/M_FutMatchJersey", u.Material, u.MaterialFactoryNew(), build_kit_material)
    jersey = required(LIB.load_asset(ROOT + "Materials/MI_Fut_Jersey"), "MI_Fut_Jersey")
    MAT.set_material_instance_parent(jersey, LIB.load_asset(ROOT + "Materials/M_FutMatchJersey"))
    required(LIB.save_loaded_asset(jersey, False), "Jersey")
    run("Characters", import_characters, True)
else:
    run("Textures", import_textures)
    run("Materials", setup_materials)
    run("Characters", import_characters)
    run("Animations", import_animations)
    run("Inputs", upgrade_inputs)

if FAILED:
    raise RuntimeError("Fut4Fun realism import failed: " + ", ".join(FAILED))
u.log("Fut4Fun realism import DONE")
